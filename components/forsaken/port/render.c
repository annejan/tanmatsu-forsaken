// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The engine's render.h for a machine without a graphics chip: transform, clip at the near plane, and the triangles to
// port/draw.cpp. Colour is texture x vertex colour; what shines is added to the picture, as in the engine's own back ends.
#include "main.h"
#include "render.h"
#include "file.h"
#include "util.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "f_host.h"

extern render_info_t render_info;
static int W, H;

typedef struct { int w, h, key; draw_tex_t* img; } Tex;
size_t tex_bytes;
int64_t render_us;  // spent in here: transform, clip, set up. The sum of all pictures

// ---- States ----
static int ztest = 1, zwrite = 1, blend, cull = 1;
static float world[16], view[16], proj[16], mvp[16];
static int mvp_old = 1;
static render_viewport_t vp;
static int sx0, sy0, sx1, sy1;

int render_color_blend_red, render_color_blend_green, render_color_blend_blue, render_lighting_enabled, render_lighting_point_lights_only = 1,
    render_lighting_use_only_light_color, render_lighting_use_only_light_color_and_blend, render_light_ambience, render_light_ambience_alpha = 255,
    render_lighting_env_water, render_lighting_env_water_level, render_lighting_env_whiteout;
float render_lighting_env_water_red, render_lighting_env_water_green, render_lighting_env_water_blue;
bool bSquareOnly;
void render_reset_lighting_variables(void) {}
void render_mode_wireframe(void) {}
void render_mode_points(void) {}
void render_mode_fill(void) {}
static uint8_t gamma_of[256];
// The engine's own back ends do the same to every texture (render_gl_shared.c)
void build_gamma_table(double g) {
    const float power = g > 0 ? 1 / (float)g : 1;
    for (int i = 1; i < 256; ++i) { const int k = (int)(255 * powf(i / 255.0f, power)); gamma_of[i] = k ? k : 1; }
}
void render_set_filter(bool r, bool g, bool b) {}
void reset_filtering(void) {}
void reset_trans(void) { blend = 0; }
void reset_zbuff(void) { ztest = zwrite = 1; }
void disable_zbuff_write(void) { zwrite = 0; }
void disable_zbuff(void) { ztest = zwrite = 0; }
void cull_none(void) { cull = 0; }
void cull_cw(void) { cull = 2; }
void reset_cull(void) { cull = 1; }
void set_normal_states(void) { reset_zbuff(); blend = 0; }
void set_alpha_states(void) { zwrite = 0; blend = 1; }
void set_alpha_fx_states(void) { set_alpha_states(); }
void set_whiteout_state(void) { zwrite = 0; blend = 1; }
const char* render_error_description(int e) { return ""; }
bool render_mode_select(render_info_t* i) { return true; }
bool render_reset(render_info_t* i) { return true; }
void render_cleanup(render_info_t* i) {}
bool FSBeginScene(void) { return true; }
bool FSEndScene(void) { return true; }
bool render_init(render_info_t* info) {
    W = info->ThisMode.w; H = info->ThisMode.h;
    if (!draw_start(W, H)) { f_log("no memory to draw %d x %d", W, H); return false; }
    if (!gamma_of[255]) build_gamma_table(1);
    info->ok_to_render = true;
    render_viewport_t all = {0, 0, W, H, 0, 1};
    return FSSetViewPort(&all);
}

bool FSSetViewPort(render_viewport_t* v) {
    vp = *v; 
    sx0 = vp.X; sy0 = vp.Y; sx1 = sx0 + (int)vp.Width; sy1 = sy0 + (int)vp.Height;
    if (sx0 < 0) sx0 = 0; if (sy0 < 0) sy0 = 0; if (sx1 > W) sx1 = W; if (sy1 > H) sy1 = H;
    draw_window(sx0, sy0, sx1, sy1);
    return true;
}
bool FSGetViewPort(render_viewport_t* v) { *v = vp; return true; }
bool FSSetWorld(RENDERMATRIX* m) { memcpy(world, m, 64); mvp_old = 1; return true; }
bool FSGetWorld(RENDERMATRIX* m) { memcpy(m, world, 64); return true; }
bool FSSetView(RENDERMATRIX* m) { memcpy(view, m, 64); mvp_old = 1; return true; }
bool FSSetProjection(RENDERMATRIX* m) { memcpy(proj, m, 64); mvp_old = 1; return true; }
static void mul4(const float* a, const float* b, float* o) {
    for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c)
        o[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + a[r * 4 + 3] * b[12 + c];
}
bool FSClear(XYRECT* r) { draw_clear_depth(); return true; }
bool FSClearBlack(void) { return true; }  // every picture starts black
bool FSClearDepth(XYRECT* r) { draw_clear_depth(); return true; }

// ---- Buffers ----
static void moved(RENDEROBJECT* o) { o->still = 0; }
#define MAKE(name, field, type, size) bool name(RENDEROBJECT* o, int k) { o->field = calloc(k + !k, size); o->boxes = NULL; o->still = 0; o->plain = false; return o->field != NULL; }
MAKE(FSCreateVertexBuffer, lpVertexBuffer, LVERTEX, sizeof(LVERTEX))
MAKE(FSCreateDynamicVertexBuffer, lpVertexBuffer, LVERTEX, sizeof(LVERTEX))
MAKE(FSCreateDynamic2dVertexBuffer, lpVertexBuffer, TLVERTEX, sizeof(TLVERTEX))
// Nothing reads the normals (the engine's GL2 lighting did): all objects write into one buffer
static NORMAL* normals; static int normals_room;
bool FSCreateNormalBuffer(RENDEROBJECT* o, int k) { if (k > normals_room) { normals_room = k; normals = realloc(normals, k * sizeof(NORMAL)); } o->lpNormalBuffer = normals; return true; }
bool FSCreateDynamicNormalBuffer(RENDEROBJECT* o, int k) { return FSCreateNormalBuffer(o, k); }
// The number is of indices; the engine's own back ends take it for triangles and allocate three times as much
MAKE(FSCreateIndexBuffer, lpIndexBuffer, WORD, sizeof(WORD))
MAKE(FSCreateDynamicIndexBuffer, lpIndexBuffer, WORD, sizeof(WORD))
bool FSLockIndexBuffer(RENDEROBJECT* o, WORD** p) { moved(o); *p = o->lpIndexBuffer; return true; }
bool FSLockVertexBuffer(RENDEROBJECT* o, LVERTEX** p) { moved(o); o->plain = false; *p = o->lpVertexBuffer; return true; }
bool FSLockColours(RENDEROBJECT* o, LVERTEX** p) { *p = o->lpVertexBuffer; return true; }
bool FSLockNormalBuffer(RENDEROBJECT* o, NORMAL** p) { *p = normals; return true; }
bool FSLockPretransformedVertexBuffer(RENDEROBJECT* o, TLVERTEX** p) { *p = o->lpVertexBuffer; return true; }
bool FSUnlockIndexBuffer(RENDEROBJECT* o) { return true; }
bool FSUnlockVertexBuffer(RENDEROBJECT* o) { return true; }
bool FSUnlockNormalBuffer(RENDEROBJECT* o) { return true; }
void FSReleaseRenderObject(RENDEROBJECT* o) {
    free(o->lpVertexBuffer); free(o->lpIndexBuffer); free(o->boxes);
    o->boxes = NULL; o->still = 0;
    o->lpVertexBuffer = o->lpNormalBuffer = o->lpIndexBuffer = NULL;
    for (int i = 0; i < o->numTextureGroups; ++i) { o->textureGroups[i].numVerts = o->textureGroups[i].startVert = 0; o->textureGroups[i].texture = NULL; }
    o->numTextureGroups = 0;
}

// ---- Textures: FTX1 files from tools/mkdata.py ----
static Tex* tex_load(const char* name, u_int16_t* w, u_int16_t* h, bool* key) {
    char path[256];
    Change_Ext(name, path, ".PNG");
    FILE* f = file_open(path, "rb");
    uint8_t head[12], pal[768];
    uint32_t colours[256];
    if (!f) { f_log("no texture %s", path); return NULL; }
    if (fread(head, 1, 12, f) != 12 || memcmp(head, "FTX1", 4) || fread(pal, 1, 768, f) != 768) { f_log("%s is not a texture of tools/mkdata.py", path); fclose(f); return NULL; }
    int tw = head[4] | head[5] << 8, th = head[6] | head[7] << 8;
    uint8_t* px = malloc(tw * th);
    Tex* t = calloc(1, sizeof(Tex));
    if (!px || !t || fread(px, 1, tw * th, f) != (size_t)(tw * th)) { f_log("cannot read %s, %d x %d", path, tw, th); fclose(f); free(px); free(t); return NULL; }
    fclose(f);
#ifdef TEX_HALF  // only to measure what the larger textures cost (tools/rvport.sh)
    if (tw > 128) { tw /= 2; th /= 2; for (int y = 0; y < th; ++y) for (int x = 0; x < tw; ++x) px[y * tw + x] = px[y * 4 * tw + x * 2]; }
#endif
    t->w = tw; t->h = th; t->key = head[8];
    for (int i = 0; i < 256; ++i) colours[i] = gamma_of[pal[3 * i]] << 16 | gamma_of[pal[3 * i + 1]] << 8 | gamma_of[pal[3 * i + 2]];
    t->img = draw_tex_make(px, colours, tw, th);
    free(px);
    if (!t->img) { free(t); return NULL; }
    draw_finish();  // the last picture before a load goes to the panel now, not after the load
    *w = head[4] | head[5] << 8; *h = head[6] | head[7] << 8; *key = t->key;
    tex_bytes += draw_tex_size(t->img);
    return t;
}
bool FSCreateTexture(LPTEXTURE* t, const char* name, u_int16_t* w, u_int16_t* h, int mips, bool* key) { *t = tex_load(name, w, h, key); return true; }
void release_texture(LPTEXTURE p) { Tex* t = p; if (t) { tex_bytes -= draw_tex_size(t->img); draw_tex_free(t->img); free(t); } }
bool update_texture_from_file(LPTEXTURE p, const char* name, u_int16_t* w, u_int16_t* h, int mips, bool* key) {
    Tex *t = tex_load(name, w, h, key), *d = p, was;
    if (t && d) { was = *d; *d = *t; *t = was; }  // the engine keeps its pointer
    release_texture(t);
    return true;
}

// ---- Triangles ----
typedef struct { float x, y, z, w, u, v, r, g, b; } Vert;       // before the division; colour 0 to 1
typedef draw_corner_t Scr;
static void triangle(const Tex* t, const Scr* a, const Scr* b, const Scr* c) {
    const float area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (area == 0 || (cull == 1 && area < 0) || (cull == 2 && area > 0)) return;
    draw_triangle(t ? t->img : NULL, a, b, c, (blend ? DRAW_ADD : 0) | (t && t->key ? DRAW_HOLES : 0) | (ztest ? DRAW_DEPTH : 0));
}
static void project(const Vert* v, Scr* s) {
    const float q = 1.0f / v->w;
    s->q = q; s->x = vp.X + (v->x * q * 0.5f + 0.5f) * vp.Width; s->y = vp.Y + (0.5f - v->y * q * 0.5f) * vp.Height;
    s->u = v->u; s->v = v->v; s->r = v->r; s->g = v->g; s->b = v->b;
}
static void color_of(uint32_t c, float* r, float* g, float* b) {
    const float a = blend ? (c >> 24) * (1 / 65025.0f) : 1 / 255.0f;
    *r = (c >> 16 & 255) * a; *g = (c >> 8 & 255) * a; *b = (c & 255) * a;
}

// An object is drawn in pieces of a few triangles that follow each other. The engine sends whole rooms, of which a door
// often shows a corner: a box around each piece says so without a look at its vertices. Boxes are made when an object
// is drawn a second time and nobody has moved a vertex since the first.
#ifndef PIECE
#define PIECE 16           // triangles
#endif
#define SPAN  (PIECE * 6)  // vertices, from the lowest to the highest
typedef struct { float lo[3], hi[3]; int first, vert, span; u_int16_t group, count; } Piece;  // span 0: too far apart, each triangle by itself
typedef struct { int count; float lo[3], hi[3]; Piece piece[]; } Boxes;

// The piece that begins at p->first
static void piece(const WORD* idx, int ni, Piece* p) {
    int lo = 1 << 30, hi = -1, i = p->first;
    if (!idx) { p->count = ni - i < PIECE * 3 ? (ni - i) / 3 : PIECE; p->vert = i; p->span = p->count * 3; return; }
    for (; i + 2 < ni && i < p->first + PIECE * 3; i += 3) {
        int l = lo, h = hi;
        for (int k = 0; k < 3; ++k) { const int n = idx[i + k]; if (n < l) l = n; if (n > h) h = n; }
        if (h - l >= SPAN) {
            if (i == p->first) { p->count = 1; p->vert = p->span = 0; return; }
            break;
        }
        lo = l; hi = h;
    }
    p->count = (i - p->first) / 3; p->vert = lo; p->span = hi - lo + 1;
}
static int corners_of(const TEXTUREGROUP* g, const WORD* idx) { return idx ? g->numTriangles * 3 : g->numVerts; }
static void make_boxes(RENDEROBJECT* o) {
    const WORD* all = o->lpIndexBuffer;
    int count = 0;
    free(o->boxes); o->boxes = NULL;
    for (int pass = 0; pass < 2; ++pass) {
        Boxes* b = o->boxes;
        int n = 0;
        for (int g = 0; g < o->numTextureGroups; ++g) {
            const TEXTUREGROUP* tg = &o->textureGroups[g];
            const WORD* idx = all ? all + tg->startIndex : NULL;
            const LVERTEX* v = (const LVERTEX*)o->lpVertexBuffer + tg->startVert;
            const int ni = corners_of(tg, idx);
            Piece p = {.first = 0, .group = g};
            for (; p.first + 2 < ni; p.first += p.count * 3, ++n) {
                piece(idx, ni, &p);
                if (!b) continue;
                for (int k = 0; k < 3; ++k) { p.lo[k] = 1e30f; p.hi[k] = -1e30f; }
                for (int i = p.first; i < p.first + p.count * 3; ++i) for (int k = 0; k < 3; ++k) {
                    const float x = (&v[idx ? idx[i] : i].x)[k];
                    if (x < p.lo[k]) p.lo[k] = x;
                    if (x > p.hi[k]) p.hi[k] = x;
                }
                for (int k = 0; k < 3; ++k) { if (p.lo[k] < b->lo[k]) b->lo[k] = p.lo[k]; if (p.hi[k] > b->hi[k]) b->hi[k] = p.hi[k]; }
                b->piece[n] = p;
            }
        }
        if (b) return;
        count = n;
        if (!(o->boxes = b = malloc(sizeof(Boxes) + count * sizeof(Piece)))) return;
        *b = (Boxes){count, {1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    }
}
static float plane[6][4];  // of the view, in the object's own space: a point is outside where x*[0] + y*[1] + z*[2] + [3] < 0
static void new_mvp(void) {
    float m[16];
    mul4(world, view, m); mul4(m, proj, mvp); mvp_old = 0;
    for (int k = 0; k < 4; ++k) {
        const float x = mvp[k * 4], y = mvp[k * 4 + 1], z = mvp[k * 4 + 2], w = mvp[k * 4 + 3];
        plane[0][k] = w + x; plane[1][k] = w - x; plane[2][k] = w + y; plane[3][k] = w - y; plane[4][k] = z; plane[5][k] = w - z;
    }
}
static bool outside(const float* lo, const float* hi) {
    for (int p = 0; p < 6; ++p) {
        const float* f = plane[p];  // the corner that is farthest inside; with a little room for rounding
        const float x = f[0] * (f[0] > 0 ? hi[0] : lo[0]), y = f[1] * (f[1] > 0 ? hi[1] : lo[1]), z = f[2] * (f[2] > 0 ? hi[2] : lo[2]);
        if (x + y + z + f[3] < -1e-5f * (fabsf(x) + fabsf(y) + fabsf(z) + fabsf(f[3]))) return true;
    }
    return false;
}
static const Boxes* boxes_of(const RENDEROBJECT* o) { return o->still >= 2 ? o->boxes : NULL; }
bool FSSeen(RENDEROBJECT* o) {
    const Boxes* b = boxes_of(o);
    if (!b) return true;
    if (mvp_old) new_mvp();
    return !outside(b->lo, b->hi);
}

typedef struct { float x, y, z, w; } Clip;
enum { NEAR = 16, ON_SCREEN = 64 };  // of outs[]: beside the six sides, the corner in ts[] is made
static uint8_t outs[SPAN]; static Clip tv[SPAN]; static Scr ts[SPAN];
static void corner(const Clip* p, const LVERTEX* v, Scr* s) {
    const float q = 1.0f / p->w;
    s->q = q; s->x = vp.X + (p->x * q * 0.5f + 0.5f) * vp.Width; s->y = vp.Y + (0.5f - p->y * q * 0.5f) * vp.Height;
    s->u = v->tu; s->v = v->tv; color_of(v->color, &s->r, &s->g, &s->b);
}
static void cut_near(const Tex* t, const LVERTEX* v, const int n[3]) {
    Vert in[3]; Scr out[4]; int k = 0;
    for (int j = 0; j < 3; ++j) {
        const Clip* c = &tv[n[j]]; const LVERTEX* a = &v[n[j]];
        in[j] = (Vert){c->x, c->y, c->z, c->w, a->tu, a->tv}; color_of(a->color, &in[j].r, &in[j].g, &in[j].b);
    }
    for (int j = 0; j < 3; ++j) {
        const Vert *p = &in[j], *q = &in[(j + 1) % 3];
        if (p->z >= 0) project(p, &out[k++]);
        if ((p->z >= 0) != (q->z >= 0)) {
            const float f = p->z / (p->z - q->z); Vert e; const float *pf = &p->x, *qf = &q->x; float* ef = &e.x;
            for (int l = 0; l < 9; ++l) ef[l] = pf[l] + (qf[l] - pf[l]) * f;
            if (e.w < 1e-4f) e.w = 1e-4f;
            project(&e, &out[k++]);
        }
    }
    for (int j = 2; j < k; ++j) triangle(t, &out[0], &out[j - 1], &out[j]);
}
static inline int transform(const LVERTEX* v, int i) {
    const float *m = mvp, x = v->x, y = v->y, z = v->z;
    const float cx = x * m[0] + y * m[4] + z * m[8] + m[12], cy = x * m[1] + y * m[5] + z * m[9] + m[13];
    const float cz = x * m[2] + y * m[6] + z * m[10] + m[14], cw = x * m[3] + y * m[7] + z * m[11] + m[15];
    tv[i] = (Clip){cx, cy, cz, cw};
    return outs[i] = (cx < -cw) | (cx > cw) << 1 | (cy < -cw) << 2 | (cy > cw) << 3 | (cz < 0) << 4 | (cz > cw) << 5;
}
static void one(const Tex* t, const LVERTEX* v, const int n[3]) {
    const int a = outs[n[0]], b = outs[n[1]], c = outs[n[2]];
    if (a & b & c & 63) return;
    if ((a | b | c) & NEAR) { cut_near(t, v, n); return; }
    if (!(a & b & c & ON_SCREEN)) for (int j = 0; j < 3; ++j) if (!(outs[n[j]] & ON_SCREEN)) { outs[n[j]] |= ON_SCREEN; corner(&tv[n[j]], &v[n[j]], &ts[n[j]]); }
    triangle(t, &ts[n[0]], &ts[n[1]], &ts[n[2]]);
}
static void draw_piece(const Tex* t, const LVERTEX* v, const WORD* idx, const Piece* p) {
    if (!p->span) {
        const LVERTEX three[3] = {v[idx[p->first]], v[idx[p->first + 1]], v[idx[p->first + 2]]};
        for (int k = 0; k < 3; ++k) transform(&three[k], k);
        one(t, three, (const int[3]){0, 1, 2});
        return;
    }
    int and = 63;
    v += p->vert;
    for (int i = 0; i < p->span; ++i) and &= transform(&v[i], i);
    if (and) return;
    for (int i = p->first; i < p->first + p->count * 3; i += 3) {
        const int n[3] = {(idx ? idx[i] : i) - p->vert, (idx ? idx[i + 1] : i + 1) - p->vert, (idx ? idx[i + 2] : i + 2) - p->vert};
        one(t, v, n);
    }
}
static bool draw_3d(RENDEROBJECT* o) {
    const LVERTEX* all = o->lpVertexBuffer; const WORD* idx = o->lpIndexBuffer;
    if (!all) return true;
    if (mvp_old) new_mvp();
    if (o->still < 2 && ++o->still == 2) make_boxes(o);
    const Boxes* b = boxes_of(o);
    if (b) {
        if (outside(b->lo, b->hi)) return true;
        for (const Piece *p = b->piece, *end = p + b->count; p != end; ++p) {
            if (outside(p->lo, p->hi)) continue;
            const TEXTUREGROUP* tg = &o->textureGroups[p->group];
            draw_piece(tg->texture, all + tg->startVert, idx ? idx + tg->startIndex : NULL, p);
        }
        return true;
    }
    for (int g = 0; g < o->numTextureGroups; ++g) {
        const TEXTUREGROUP* tg = &o->textureGroups[g];
        const WORD* k = idx ? idx + tg->startIndex : NULL;
        const int ni = corners_of(tg, idx);
        for (Piece p = {.first = 0}; p.first + 2 < ni; p.first += p.count * 3) { piece(k, ni, &p); draw_piece(tg->texture, all + tg->startVert, k, &p); }
    }
    return true;
}
static bool draw_2d(RENDEROBJECT* o) {
    const TLVERTEX* all = o->lpVertexBuffer; const WORD* idx = o->lpIndexBuffer;
    const int x0 = sx0, y0 = sy0, x1 = sx1, y1 = sy1, c0 = cull;
    if (!all) return true;
    sx0 = sy0 = 0; sx1 = W; sy1 = H; cull = 0;
    draw_window(0, 0, W, H);
    for (int g = 0; g < o->numTextureGroups; ++g) {
        const TEXTUREGROUP* tg = &o->textureGroups[g]; const Tex* t = tg->texture;
        const int ni = idx ? tg->numTriangles * 3 : tg->numVerts;
        for (int i = 0; i + 2 < ni; i += 3) {
            Scr s[3];
            for (int j = 0; j < 3; ++j) {
                const TLVERTEX* v = all + tg->startVert + (idx ? idx[tg->startIndex + i + j] : i + j);
                s[j].x = v->x; s[j].y = v->y; s[j].q = 1; s[j].u = v->tu; s[j].v = v->tv;
                color_of(v->color, &s[j].r, &s[j].g, &s[j].b);
            }
            triangle(t, &s[0], &s[1], &s[2]);
        }
    }
    sx0 = x0; sy0 = y0; sx1 = x1; sy1 = y1; cull = c0;
    draw_window(sx0, sy0, sx1, sy1);
    return true;
}
bool draw_object(RENDEROBJECT* o) { const int64_t t = f_host_us(); draw_3d(o); render_us += f_host_us() - t; return true; }
bool draw_2d_object(RENDEROBJECT* o) { const int64_t t = f_host_us(); draw_2d(o); render_us += f_host_us() - t; return true; }
bool draw_line_object(RENDEROBJECT* o) { return true; }
bool render_flip(render_info_t* info) { draw_flip(); run_frame(); return true; }
