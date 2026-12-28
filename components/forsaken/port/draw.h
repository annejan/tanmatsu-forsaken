// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Triangles on the screen, for port/render.c: a list that both cores draw while the engine works on the next picture.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { float x, y, q, u, v, r, g, b; } draw_corner_t;  // pixels; 1/w; the texture's own u and v; colour 0 to 1
typedef struct draw_tex draw_tex_t;
typedef struct {
    uint32_t pictures, triangles, lost;            // the last two of the last picture
    int64_t  own_us, other_us, wait_us, panel_us;  // sums: this core's bands, the other's, waiting for it, for a free picture
} draw_stats_t;

bool draw_start(int w, int h);
// 8 bits a pixel and 256 colours of 0xrrggbb; colour 0 of a texture with holes is not drawn
draw_tex_t* draw_tex_make(const uint8_t* pixels, const uint32_t* colours, int w, int h);
void        draw_tex_free(draw_tex_t* t);
size_t      draw_tex_size(const draw_tex_t* t);
enum { DRAW_ADD = 1, DRAW_HOLES = 2, DRAW_DEPTH = 4 };
void draw_window(int x0, int y0, int x1, int y1);
void draw_triangle(const draw_tex_t* t, const draw_corner_t* a, const draw_corner_t* b, const draw_corner_t* c, int how);
void draw_clear_depth(void);
void draw_flip(void);
void draw_finish(void);  // nothing reads a texture after this
void draw_get_stats(draw_stats_t* s);
const uint16_t* draw_picture(int* w, int* h);  // the last one that is ready
