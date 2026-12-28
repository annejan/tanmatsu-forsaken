// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
// render.h in software: 16-bit colour, a 16-bit depth buffer (1/w, larger is nearer), textures of 8 bits a pixel,
// texture x vertex colour, addition for what shines. It is made to see and to count what the game draws, and to price
// that with the badge's compiler; it is not tuned.
#include "main.h"
#include "render.h"
#include "file.h"
#include "util.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

#define MAXW 800
#define MAXH 480
static uint16_t color_buf[MAXW * MAXH], depth_buf[MAXW * MAXH];
extern render_info_t render_info;
static int W, H;

typedef struct { int w, h, wshift, key; uint32_t pal[256]; void* small; uint8_t px[]; } Tex;
size_t tex_bytes;

// ---- Counts of one picture ----
static struct { int objects, groups, verts, tris, culled, outside, clipped, drawn, tested, written, shine, shine_seen, keyed, tex, two_d, lines, clears, spans, tiny, views; } n;
static const Tex* used[64];
static int log_frames = -1;
#ifdef NO_COUNT
#define COUNT(x)
#else
#define COUNT(x) x
#endif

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
void build_gamma_table(double g) {}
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
    if (W > MAXW || H > MAXH) { fprintf(stderr, "too large: %dx%d\n", W, H); exit(3); }
    info->ok_to_render = true;
    render_viewport_t all = {0, 0, W, H, 0, 1};
    return FSSetViewPort(&all);
}

bool FSSetViewPort(render_viewport_t* v) {
    vp = *v; COUNT(++n.views);
    sx0 = vp.X; sy0 = vp.Y; sx1 = sx0 + (int)vp.Width; sy1 = sy0 + (int)vp.Height;
    if (sx0 < 0) sx0 = 0; if (sy0 < 0) sy0 = 0; if (sx1 > W) sx1 = W; if (sy1 > H) sy1 = H;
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
static void clear(XYRECT* r);
bool FSClear(XYRECT* r) { host_mark(132); clear(r); host_mark(133); return true; }
static void clear(XYRECT* r) {
#ifdef D3RAS
    void d3ras_clear(void); d3ras_clear(); return;
#endif
    COUNT(++n.clears);
    int x0 = r->x1 < 0 ? 0 : r->x1, x1 = r->x2 > W ? W : r->x2;
    for (int y = r->y1 < 0 ? 0 : r->y1; y < r->y2 && y < H && x1 > x0; ++y) { memset(color_buf + y * W + x0, 0, (x1 - x0) * 2); memset(depth_buf + y * W + x0, 0, (x1 - x0) * 2); }
}
bool FSClearBlack(void) {
#ifdef D3RAS
    return true;
#endif
    memset(color_buf, 0, W * H * 2); return true; }
bool FSClearDepth(XYRECT* r) {
#ifdef D3RAS
    void d3ras_clear(void); d3ras_clear(); return true;
#endif
    COUNT(++n.clears); memset(depth_buf, 0, W * H * 2); return true; }

// ---- Buffers ----
#define MAKE(name, field, type, size) bool name(RENDEROBJECT* o, int k) { o->field = calloc(k + !k, size); return o->field != NULL; }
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
bool FSLockIndexBuffer(RENDEROBJECT* o, WORD** p) { *p = o->lpIndexBuffer; return true; }
bool FSLockVertexBuffer(RENDEROBJECT* o, LVERTEX** p) { *p = o->lpVertexBuffer; return true; }
bool FSLockNormalBuffer(RENDEROBJECT* o, NORMAL** p) { *p = normals; return true; }
bool FSLockPretransformedVertexBuffer(RENDEROBJECT* o, TLVERTEX** p) { *p = o->lpVertexBuffer; return true; }
bool FSUnlockIndexBuffer(RENDEROBJECT* o) { return true; }
bool FSUnlockVertexBuffer(RENDEROBJECT* o) { return true; }
bool FSUnlockNormalBuffer(RENDEROBJECT* o) { return true; }
void FSReleaseRenderObject(RENDEROBJECT* o) {
    free(o->lpVertexBuffer); free(o->lpIndexBuffer);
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
    if (!f) { if (getenv("HOST_MISSING")) fprintf(stderr, "MISSING texture %s\n", name); return NULL; }
    if (fread(head, 1, 12, f) != 12 || memcmp(head, "FTX1", 4) || fread(pal, 1, 768, f) != 768) { fclose(f); return NULL; }
    int tw = head[4] | head[5] << 8, th = head[6] | head[7] << 8;
    Tex* t = malloc(sizeof(Tex) + tw * th);
    t->w = tw; t->h = th; t->key = head[8];
    for (t->wshift = 0; 1 << t->wshift < tw; ++t->wshift) {}
    for (int i = 0; i < 256; ++i) t->pal[i] = pal[3 * i] << 16 | pal[3 * i + 1] << 8 | pal[3 * i + 2];
    if (fread(t->px, 1, tw * th, f) != (size_t)(tw * th)) fprintf(stderr, "short texture %s\n", path);
    fclose(f);
#ifdef D3RAS
    void* d3ras_tex(const uint8_t*, const uint32_t*, int, int);
    t->small = d3ras_tex(t->px, t->pal, tw, th);
#endif
    *w = tw; *h = th; *key = t->key;
    tex_bytes += sizeof(Tex) + tw * th;
    return t;
}
bool FSCreateTexture(LPTEXTURE* t, const char* name, u_int16_t* w, u_int16_t* h, int mips, bool* key) { *t = tex_load(name, w, h, key); return true; }
void release_texture(LPTEXTURE t) { if (t) { tex_bytes -= sizeof(Tex) + ((Tex*)t)->w * ((Tex*)t)->h; free(t); } }
bool update_texture_from_file(LPTEXTURE d, const char* name, u_int16_t* w, u_int16_t* h, int mips, bool* key) {
    Tex* t = tex_load(name, w, h, key);
    if (t && d && ((Tex*)d)->w * ((Tex*)d)->h == t->w * t->h) memcpy(d, t, sizeof(Tex) + t->w * t->h);
    release_texture(t);
    return true;
}

// ---- Triangles ----
typedef struct { float x, y, z, w, u, v, r, g, b; } Vert;       // before the division; colour 0 to 255
typedef struct { float x, y, q, u, v, r, g, b; } Scr;           // q = 1/w, u and v times q
static inline int lim(float f) { int i = (int)f; return i < 0 ? 0 : i > 255 << 16 ? 255 << 16 : i; }

static void span(const Tex* t, uint16_t* d, uint16_t* z, int len, float q, float u, float v, float dq, float du, float dv, int r, int g, int b, int dr, int dg, int db) {
    float iq = 1.0f / q, u0 = u * iq, v0 = v * iq;
    const int um = t ? t->w - 1 : 0, vm = t ? t->h - 1 : 0, sh = t ? t->wshift : 0, key = t && t->key;
    while (len > 0) {
        const int k = len > 16 ? 16 : len;
        const float q1 = q + dq * k, iq1 = q1 > 1e-9f ? 1.0f / q1 : iq;
        u += du * k; v += dv * k;
        const float u1 = u * iq1, v1 = v * iq1, step = k == 16 ? 65536.0f / 16 : 65536.0f / k;
        int uf = (int)(u0 * 65536.0f), vf = (int)(v0 * 65536.0f);
        const int us = (int)((u1 - u0) * step), vs = (int)((v1 - v0) * step);
        int zf = (int)(q * 65535.0f * 65536.0f / 4), zs = (int)(dq * 65535.0f * 65536.0f / 4);
        if (blend) {
            for (int i = 0; i < k; ++i, uf += us, vf += vs, zf += zs, r += dr, g += dg, b += db) {
                if (ztest && zf >> 14 <= z[i]) continue;
                const uint32_t c = t ? t->pal[t->px[((vf >> 16) & vm) << sh | ((uf >> 16) & um)]] : 0xffffff;
                if (!c) continue;
                COUNT(++n.shine_seen);
                const uint32_t o = d[i];
                uint32_t R = (o >> 11) + ((c >> 16) * (uint32_t)(r >> 16) >> 11), G = (o >> 5 & 63) + ((c >> 8 & 255) * (uint32_t)(g >> 16) >> 10), B = (o & 31) + ((c & 255) * (uint32_t)(b >> 16) >> 11);
                if (R > 31) R = 31; if (G > 63) G = 63; if (B > 31) B = 31;
                d[i] = R << 11 | G << 5 | B;
            }
            COUNT(n.shine += k);
        } else {
            for (int i = 0; i < k; ++i, uf += us, vf += vs, zf += zs, r += dr, g += dg, b += db) {
                if (ztest && zf >> 14 <= z[i]) continue;
                const uint32_t c = t ? t->pal[t->px[((vf >> 16) & vm) << sh | ((uf >> 16) & um)]] : 0xffffff;
                if (key && !c) continue;
                COUNT(++n.written);
                if (zwrite) z[i] = zf >> 14;
                d[i] = ((c >> 16) * (uint32_t)(r >> 16) >> 11) << 11 | ((c >> 8 & 255) * (uint32_t)(g >> 16) >> 10) << 5 | (c & 255) * (uint32_t)(b >> 16) >> 11;
            }
            COUNT(n.tested += k; if (key) n.keyed += k);
        }
        COUNT(++n.spans);
        d += k; z += k; len -= k; q = q1; iq = iq1; u0 = u1; v0 = v1;
    }
}
#ifdef D3RAS
void* d3ras_tex(const uint8_t*, const uint32_t*, int, int); void d3ras_clear(void); int d3ras_flip(uint16_t*, int, int);
void d3ras_tri(const void*, const Scr*, const Scr*, const Scr*, int, int, int, const int*, int, int);
#endif
#ifdef NO_KEY // the bound: as if no wall had holes
#define KEY 0
#else
#define KEY (t && t->key)
#endif
static void triangle(const Tex* t, const Scr* a, const Scr* b, const Scr* c) {
    const float ax = b->x - a->x, ay = b->y - a->y, bx = c->x - a->x, by = c->y - a->y, area = ax * by - bx * ay;
    if (area == 0 || (cull == 1 && area < 0) || (cull == 2 && area > 0)) { COUNT(++n.culled); return; }
#ifdef D3RAS
    Scr s3[3] = {*a, *b, *c}; const int win[4] = {sx0, sy0, sx1, sy1};
    if (t) for (int i = 0; i < 3; ++i) { s3[i].u /= t->w; s3[i].v /= t->h; }
    d3ras_tri(t ? t->small : 0, &s3[0], &s3[1], &s3[2], blend, KEY, ztest, win, W, H);
    return;
#endif
    const Scr *p = a, *m = b, *l = c, *s;
    if (m->y < p->y) s = p, p = m, m = s;
    if (l->y < p->y) s = p, p = l, l = s;
    if (l->y < m->y) s = m, m = l, l = s;
    int y0 = (int)ceilf(p->y - 0.5f), y1 = (int)ceilf(l->y - 0.5f), ym = (int)ceilf(m->y - 0.5f);
    if (y0 < sy0) y0 = sy0; if (y1 > sy1) y1 = sy1;
    if (y0 >= y1) { COUNT(++n.tiny); return; }
    const float ia = 1.0f / area;
#define GRAD(f) const float d##f##x = ((b->f - a->f) * by - (c->f - a->f) * ay) * ia, d##f##y = ((c->f - a->f) * ax - (b->f - a->f) * bx) * ia
    GRAD(q); GRAD(u); GRAD(v); GRAD(r); GRAD(g); GRAD(b);
    const float sl = (l->x - p->x) / (l->y - p->y), s0 = m->y > p->y ? (m->x - p->x) / (m->y - p->y) : 0, s1 = l->y > m->y ? (l->x - m->x) / (l->y - m->y) : 0;
    COUNT(++n.drawn);
    for (int y = y0; y < y1; ++y) {
        const float yc = y + 0.5f;
        float xa = p->x + (yc - p->y) * sl, xb = y < ym ? p->x + (yc - p->y) * s0 : m->x + (yc - m->y) * s1;
        if (xa > xb) { const float x = xa; xa = xb; xb = x; }
        int x0 = (int)ceilf(xa - 0.5f), x1 = (int)ceilf(xb - 0.5f);
        if (x0 < sx0) x0 = sx0; if (x1 > sx1) x1 = sx1;
        if (x0 >= x1) continue;
        const float ox = x0 + 0.5f - a->x, oy = yc - a->y;
#define AT(f) (a->f + ox * d##f##x + oy * d##f##y)
        float q = AT(q); if (q <= 0) q = 1e-9f;
        const int len = x1 - x0, r = lim(AT(r) * 65536.0f), g = lim(AT(g) * 65536.0f), bl = lim(AT(b) * 65536.0f);
        const float k = 65536.0f * (len > 1 ? 1.0f / (len - 1) : 0);
        const int dr = len > 1 ? (lim((AT(r) + drx * (len - 1)) * 65536.0f) - r) / (len - 1) : 0, dg = len > 1 ? (lim((AT(g) + dgx * (len - 1)) * 65536.0f) - g) / (len - 1) : 0,
                  db = len > 1 ? (lim((AT(b) + dbx * (len - 1)) * 65536.0f) - bl) / (len - 1) : 0;
        (void)k;
        span(t, color_buf + y * W + x0, depth_buf + y * W + x0, len, q, AT(u), AT(v), dqx, dux, dvx, r, g, bl, dr, dg, db);
    }
}
static void project(const Vert* v, Scr* s, const Tex* t) {
    const float q = 1.0f / v->w;
    s->q = q; s->x = vp.X + (v->x * q * 0.5f + 0.5f) * vp.Width; s->y = vp.Y + (0.5f - v->y * q * 0.5f) * vp.Height;
    s->u = v->u * q * (t ? t->w : 1); s->v = v->v * q * (t ? t->h : 1); s->r = v->r; s->g = v->g; s->b = v->b;
}
static uint8_t* outs; static Vert* tv; static Scr* ts; static int room;
static void need_room(int k) { if (k > room) { room = k + 256; outs = realloc(outs, room); tv = realloc(tv, room * sizeof *tv); ts = realloc(ts, room * sizeof *ts); } }

static void color_of(uint32_t c, float* r, float* g, float* b) {
    float a = blend ? (c >> 24) * (1 / 255.0f) : 1;
    *r = (c >> 16 & 255) * a; *g = (c >> 8 & 255) * a; *b = (c & 255) * a;
}
static int most_3d, most_2d; // vertices of one object: how large the shared buffers must be
static bool draw_3d(RENDEROBJECT* o) {
    const LVERTEX* all = o->lpVertexBuffer; const WORD* idx = o->lpIndexBuffer;
    COUNT(++n.objects);
    if (mvp_old) { float m[16]; mul4(world, view, m); mul4(m, proj, mvp); mvp_old = 0; }
    const float* m = mvp;
    if (!all) return true;
    for (int g = 0; g < o->numTextureGroups; ++g) {
        const TEXTUREGROUP* tg = &o->textureGroups[g];
        const Tex* t = tg->texture; const LVERTEX* v = all + tg->startVert;
        int nv = tg->numVerts, ni = idx ? tg->numTriangles * 3 : tg->numVerts;
        if (idx) { nv = 0; for (int i = 0; i < ni; ++i) if (idx[tg->startIndex + i] >= nv) nv = idx[tg->startIndex + i] + 1; }
        if (ni <= 0) continue;
        COUNT(if (tg->startVert + nv > most_3d) most_3d = tg->startVert + nv);
        COUNT(++n.groups; n.verts += nv; n.tris += ni / 3; int k = 0; while (k < n.tex && used[k] != t) ++k; if (k == n.tex && k < 64) used[n.tex++] = t);
        need_room(nv);
        int and = 63;
        for (int i = 0; i < nv; ++i) {
            const float x = v[i].x, y = v[i].y, z = v[i].z;
            Vert* p = &tv[i];
            p->x = x * m[0] + y * m[4] + z * m[8] + m[12]; p->y = x * m[1] + y * m[5] + z * m[9] + m[13];
            p->z = x * m[2] + y * m[6] + z * m[10] + m[14]; p->w = x * m[3] + y * m[7] + z * m[11] + m[15];
            const int c = (p->x < -p->w) | (p->x > p->w) << 1 | (p->y < -p->w) << 2 | (p->y > p->w) << 3 | (p->z < 0) << 4 | (p->z > p->w) << 5;
            outs[i] = c; and &= c;
            p->u = v[i].tu; p->v = v[i].tv; color_of(v[i].color, &p->r, &p->g, &p->b);
            if (!(c & 16)) project(p, &ts[i], t);
        }
        if (and) { COUNT(n.outside += ni / 3); continue; }
        for (int i = 0; i + 2 < ni; i += 3) {
            const int a = idx ? idx[tg->startIndex + i] : i, b = idx ? idx[tg->startIndex + i + 1] : i + 1, c = idx ? idx[tg->startIndex + i + 2] : i + 2;
            if (outs[a] & outs[b] & outs[c]) { COUNT(++n.outside); continue; }
            if (!((outs[a] | outs[b] | outs[c]) & 16)) { triangle(t, &ts[a], &ts[b], &ts[c]); continue; }
            const Vert* in[3] = {&tv[a], &tv[b], &tv[c]}; Scr out[4]; int k = 0;
            for (int j = 0; j < 3; ++j) {
                const Vert *p = in[j], *q = in[(j + 1) % 3];
                if (p->z >= 0) project(p, &out[k++], t);
                if ((p->z >= 0) != (q->z >= 0)) {
                    const float f = p->z / (p->z - q->z); Vert e; const float *pf = &p->x, *qf = &q->x; float* ef = &e.x;
                    for (int l = 0; l < 9; ++l) ef[l] = pf[l] + (qf[l] - pf[l]) * f;
                    if (e.w < 1e-4f) e.w = 1e-4f;
                    project(&e, &out[k++], t);
                }
            }
            COUNT(++n.clipped);
            for (int j = 2; j < k; ++j) triangle(t, &out[0], &out[j - 1], &out[j]);
        }
    }
    return true;
}
static bool draw_2d(RENDEROBJECT* o) {
    const TLVERTEX* all = o->lpVertexBuffer; const WORD* idx = o->lpIndexBuffer;
    const int x0 = sx0, y0 = sy0, x1 = sx1, y1 = sy1, c0 = cull;
    if (!all) return true;
    sx0 = sy0 = 0; sx1 = W; sy1 = H; cull = 0;
    for (int g = 0; g < o->numTextureGroups; ++g) {
        const TEXTUREGROUP* tg = &o->textureGroups[g]; const Tex* t = tg->texture;
        const int ni = idx ? tg->numTriangles * 3 : tg->numVerts;
        COUNT(if (tg->startVert + tg->numVerts > most_2d) most_2d = tg->startVert + tg->numVerts);
        for (int i = 0; i + 2 < ni; i += 3) {
            Scr s[3];
            for (int j = 0; j < 3; ++j) {
                const TLVERTEX* v = all + tg->startVert + (idx ? idx[tg->startIndex + i + j] : i + j);
                s[j].x = v->x; s[j].y = v->y; s[j].q = 0.9f; s[j].u = v->tu * 0.9f * (t ? t->w : 1); s[j].v = v->tv * 0.9f * (t ? t->h : 1);
                color_of(v->color, &s[j].r, &s[j].g, &s[j].b);
            }
            COUNT(++n.two_d);
            triangle(t, &s[0], &s[1], &s[2]);
        }
    }
    sx0 = x0; sy0 = y0; sx1 = x1; sy1 = y1; cull = c0;
    return true;
}
bool draw_object(RENDEROBJECT* o) { host_mark(132); draw_3d(o); host_mark(133); return true; }
bool draw_2d_object(RENDEROBJECT* o) { host_mark(132); draw_2d(o); host_mark(133); return true; }
bool draw_line_object(RENDEROBJECT* o) { COUNT(n.lines += o->numTextureGroups); return true; }

void render_most(void) { fprintf(stderr, "MOST vertices 3d %d 2d %d\n", most_3d, most_2d); }
void render_save(const char* path) {
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; ++i) { const int c = color_buf[i]; const uint8_t p[3] = {(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31}; fwrite(p, 1, 3, f); }
    fclose(f);
}
extern u_int8_t MyGameStatus;
bool render_flip(render_info_t* info) {
#ifdef D3RAS
    host_mark(132); { const int lost = d3ras_flip(color_buf, W, H); if (lost) fprintf(stderr, "LOST %d\n", lost); } host_mark(133);
#endif
    if (log_frames < 0) log_frames = env_int("HOST_LOG", 0);
    if (log_frames && host_frame % log_frames == 0)
        fprintf(stderr, "P %d status %d objects %d groups %d verts %d tris %d culled %d outside %d clipped %d tiny %d drawn %d tested %d written %d shine %d shine_seen %d keyed %d tex %d 2d %d lines %d spans %d views %d voices %d mem %zu\n",
                host_frame, MyGameStatus, n.objects, n.groups, n.verts, n.tris, n.culled, n.outside, n.clipped, n.tiny, n.drawn, n.tested, n.written, n.shine, n.shine_seen, n.keyed, n.tex, n.two_d, n.lines, n.spans, n.views, snd_voices, mem_now);
    memset(&n, 0, sizeof n);
    host_mark(131);
    host_every_frame();
    ++host_frame;
    host_mark(130);
    return true;
}
