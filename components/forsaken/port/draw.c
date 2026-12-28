// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// See draw.h. The port kit's rasteriser with two lists: the engine fills one while the other core draws the picture
// before from the other. At the end of a picture this core takes bands too.
#include "draw.h"

#include <stdlib.h>
#include <string.h>

#include "f_host.h"
#include "tpk_raster.h"

#define PICTURES 3  // one is drawn, one may wait for the panel, one may be read by it

struct draw_tex {
    int      w, h, levels;
    uint32_t size;
    uint16_t px[];  // 1555, the smaller ones behind it
};

static tpk_raster_list_t lists[2];
static int               filling, width, height;
static tpk_raster_band_t bands[2];
static int*              next_band;  // that nobody has taken yet; both cores count it, so in internal memory
static bool              running;
static uint16_t *        pictures[PICTURES], *target, *ready;
static draw_stats_t      stats;
static int64_t           other_us;

static int64_t draw_bands(int core) {
    const int64_t start = f_host_us();
    tpk_raster_draw(&lists[!filling], &bands[core], next_band, target);
    return f_host_us() - start;
}
static void other_core(void* arg) {
    (void)arg;
    other_us = draw_bands(1);
}

bool draw_start(int w, int h) {
    if (next_band != NULL) {
        return w == width && h == height;
    }
    tpk_raster_config_t config = TPK_RASTER_CONFIG_DEFAULT();
    config.polygons            = 9500;  // the start places need 170 to 1640, some views through a whole mission 9200
    config.corners             = 28500;
    config.band_pixels         = w * 12;
    config.nearest             = 1;  // the engine's near plane is further away, and what is flat on the screen has q = 1
    width = w, height = h;
    for (int i = 0; i < 2; i++) {
        void* list = malloc(tpk_raster_list_bytes(&config));
        void* band = f_host_fast_memory(tpk_raster_band_bytes(&config));
        if (list == NULL || band == NULL) {
            return false;
        }
        tpk_raster_list_init(&lists[i], &config, list);
        tpk_raster_band_init(&bands[i], &config, band);
        tpk_raster_list_begin(&lists[i], w, h);
    }
    if (!f_host_panel(pictures, PICTURES, w, h)) {
        return false;
    }
    const unsigned differ = tpk_raster_test(pictures[0]);
    memset(pictures[0], 0, w * h * sizeof(uint16_t));
    target    = pictures[0];
    next_band = f_host_fast_memory(sizeof(*next_band));
    f_log("renderer: %d x %d, lists %u kB, bands %u kB, vector rows that differ from C: %u", w, h,
          (unsigned)(2 * tpk_raster_list_bytes(&config) / 1000), (unsigned)(2 * tpk_raster_band_bytes(&config) / 1000), differ);
    return next_band != NULL;
}

draw_tex_t* draw_tex_make(const uint8_t* px, const uint32_t* colours, int w, int h) {
    int cut = 0;
    while (w >> cut > 256 || h >> cut > 256) {
        cut++;
    }
    uint32_t texels = 0;
    int      levels = 0;
    for (int k = cut; levels == 0 || (w >> k >= 4 && h >> k >= 4); k++, levels++) {
        texels += (uint32_t)(w >> k) * (h >> k);
    }
    const uint32_t size = sizeof(draw_tex_t) + texels * sizeof(uint16_t);
    draw_tex_t*    t    = malloc(size);
    if (t == NULL) {
        return NULL;
    }
    t->w = w >> cut, t->h = h >> cut, t->levels = levels, t->size = size;
    uint16_t* out = t->px;
    for (int k = cut; k < cut + levels; k++) {
        const int n = 1 << 2 * k;
        for (int y = 0; y < h >> k; y++) {
            for (int x = 0; x < w >> k; x++) {
                unsigned r = 0, g = 0, b = 0, seen = 0;
                for (int j = 0; j < 1 << k; j++) {
                    for (int i = 0; i < 1 << k; i++) {
                        const uint32_t c = colours[px[((y << k) + j) * w + (x << k) + i]];
                        r += c >> 16 & 255, g += c >> 8 & 255, b += c & 255, seen += c != 0;
                    }
                }
                *out++ = (uint16_t)((seen * 2 >= (unsigned)n) << 15 | r / n >> 3 << 10 | g / n >> 3 << 5 | b / n >> 3);
            }
        }
    }
    return t;
}

void draw_tex_free(draw_tex_t* t) {
    if (t != NULL) {
        draw_finish();
        tpk_raster_forget(&lists[filling], t->px);  // a triangle in the list that is being made may ask for it as well
        free(t);
    }
}

size_t draw_tex_size(const draw_tex_t* t) {
    return t != NULL ? t->size : 0;
}

void draw_window(int x0, int y0, int x1, int y1) {
    tpk_raster_window(&lists[filling], x0, y0, x1, y1);
}

void draw_clear_depth(void) {
    tpk_raster_new_depth(&lists[filling]);
}

void draw_triangle(const draw_tex_t* t, const draw_corner_t* a, const draw_corner_t* b, const draw_corner_t* c, int how) {
    const draw_corner_t* const in[3] = {a, b, c};
    const float                full  = 1 / 255.0f;
    tpk_raster_corner_t        v[3];
    float                      light = 0;
    for (int i = 0; i < 3; i++) {
        const draw_corner_t* p = in[i];
        const float          w = 1 / p->q;
        v[i] = (tpk_raster_corner_t){.x = p->x, .y = p->y, .q = p->q, .u = p->u * w, .v = p->v * w,
                                     .r = p->r * full, .g = p->g * full, .b = p->b * full};
        light = light > p->r ? light : p->r;
        light = light > p->g ? light : p->g;
        light = light > p->b ? light : p->b;
    }
    if (how & DRAW_ADD && light < 4) {  // adds nothing that 565 can show
        return;
    }
    const tpk_raster_face_t face = {
        .texture = t != NULL ? t->px : NULL,
        .width   = t != NULL ? t->w : 0,
        .height  = t != NULL ? t->h : 0,
        .levels  = t != NULL ? t->levels : 1,
        .alpha   = 1,
        .holes   = how & DRAW_HOLES,
        .add     = how & DRAW_ADD,
        .depth   = how & DRAW_DEPTH,
    };
    tpk_raster_add(&lists[filling], v, 3, &face);
}

void draw_finish(void) {
    if (!running) {
        return;
    }
    stats.own_us    += draw_bands(0);
    const int64_t t  = f_host_us();
    f_host_other_core_wait();
    running         = false;
    stats.wait_us  += f_host_us() - t;
    stats.other_us += other_us;
    ready           = target;
    f_host_show(ready);
}

void draw_flip(void) {
    draw_finish();
    const int64_t t  = f_host_us();
    uint16_t*     to = NULL;
    while (to == NULL) {
        for (int i = 0; i < PICTURES; i++) {
            if (pictures[i] != ready && !f_host_picture_busy(pictures[i])) {
                to = pictures[i];
            }
        }
        if (to == NULL) {
            f_host_sleep_ms(1);
        }
    }
    stats.panel_us               += f_host_us() - t;
    target                        = to;
    const tpk_raster_list_t* done = &lists[filling];
    stats.pictures++;
    stats.triangles = done->polygons;
    stats.lost      = done->lost;
    filling         = !filling;
    tpk_raster_list_begin(&lists[filling], width, height);
    tpk_raster_window(&lists[filling], done->x0, done->y0, done->x1, done->y1);
    __atomic_store_n(next_band, 0, __ATOMIC_RELEASE);
    running = true;
    f_host_other_core_start(other_core, NULL);
}

void draw_get_stats(draw_stats_t* s) {
    *s = stats;
}

const uint16_t* draw_picture(int* w, int* h) {
    *w = width, *h = height;
    return ready;
}
