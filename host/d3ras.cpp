// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The measuring build only: draws with the rasteriser of tanmatsu-descent3 (d3_raster.cpp, compiled from its own place
// beside this checkout), to see what it costs in Forsaken's scenes. Additive faces are drawn half-transparent here: the
// rasteriser has no additive mode yet, and the work is the same.
#include "d3_raster.h"
#include <stdlib.h>
#include <string.h>
extern "C" {
typedef struct { float x, y, q, u, v, r, g, b; } Scr;
typedef struct { int tw, th, levels; uint16_t px[]; } Small;
static RList l;
static RBand band;
alignas(64) static uint16_t bcol[400 * R_BAND], bare[25 * R_BAND];
alignas(64) static int32_t bdep[400 * R_BAND];
// 8 bits and a palette, to 1555 with smaller ones after it, at most 128 a side
void* d3ras_tex(const uint8_t* px, const uint32_t* pal, int w, int h) {
    int cut = 0;
    while (w >> cut > 128 || h >> cut > 128) ++cut;
    const int tw = w >> cut, th = h >> cut;
    Small* s = (Small*)malloc(sizeof(Small) + tw * th * 3);
    s->tw = tw; s->th = th; s->levels = 0;
    uint16_t* out = s->px;
    for (int k = cut; w >> k >= 4 && h >> k >= 4 && s->levels < 6; ++k, ++s->levels)
        for (int y = 0; y < h >> k; ++y) for (int x = 0; x < w >> k; ++x) {
            int r = 0, g = 0, b = 0, seen = 0, n = 1 << 2 * k;
            for (int j = 0; j < 1 << k; ++j) for (int i = 0; i < 1 << k; ++i) {
                const uint32_t c = pal[px[((y << k) + j) * w + (x << k) + i]];
                r += c >> 16; g += c >> 8 & 255; b += c & 255; seen += c != 0;
            }
            *out++ = (seen * 2 >= n) << 15 | r / n >> 3 << 10 | g / n >> 3 << 5 | b / n >> 3;
        }
    return s;
}
void d3ras_clear(void) { if (l.polys) r_pass(l); }
void d3ras_tri(const void* tex, const Scr* a, const Scr* b, const Scr* c, int blend, int key, int depth, const int* win, int w, int h) {
    if (!l.poly) { l.poly = (RPoly*)malloc(sizeof(RPoly) * R_MAX_POLYS); l.rows = (RRows*)malloc(sizeof(RRows) * R_MAX_POLYS); l.edge = (REdge*)malloc(sizeof(REdge) * R_MAX_VERTS); }
    const Small* t = (const Small*)tex;
    const Scr* in[3] = {a, b, c};
    D3DrawVert v[3];
    for (int i = 0; i < 3; ++i) {
        const Scr* p = in[i]; const float iq = 1 / p->q; // u and v come in texels of 1 x 1
        v[i] = {p->x, p->y, p->q, p->u * iq, p->v * iq, 0, 0, p->r / 255, p->g / 255, p->b / 255};
    }
    D3DrawFace f = {};
    if (t) f.tex = t->px, f.tw = t->tw, f.th = t->th, f.levels = t->levels;
    f.alpha = blend ? .5f : 1; f.key = key || blend; f.world = depth;
    l.x0 = win[0]; l.y0 = win[1]; l.x1 = win[2]; l.y1 = win[3];
    r_add(l, v, 3, f, w, h);
}
int d3ras_flip(uint16_t* to, int w, int h) {
    band.color = bcol; band.depth = bdep; band.bare = bare;
    for (int y = 0; y < h; y += R_BAND) { r_band(l, band, y, w, h); r_copy(to + y * w, bcol, w * R_BAND); }
    const int lost = l.lost;
    l.polys = l.edges = l.lost = l.pass = l.pass_start = 0; l.flat = false;
    return lost;
}
}
