// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One frame of Descent 3 (D3_DRAW_CAPTURE) drawn by its d3_raster.cpp and by tpk_raster, as the badge's compiler makes
// them, in the simulator of the badge's processor (tanmatsu-descent3 tools/rv/rvsim.c): what each costs, whether the
// pictures are equal, and the self test of the vector code. tools/raster/run.sh
#include <cstdint>
#include <cstring>

#include "d3_raster.h"
#include "tpk_raster.h"

extern "C" char _end[];
static uint32_t call(uint32_t number, uint32_t a, uint32_t b = 0) {
  register uint32_t a0 __asm__("a0") = a;
  register uint32_t a1 __asm__("a1") = b;
  register uint32_t a7 __asm__("a7") = number;
  __asm__ volatile("ecall" : "+r"(a0) : "r"(a1), "r"(a7) : "memory");
  return a0;
}
static char *top = _end;
static void *take(size_t n) {
  char *p = (char *)(((uintptr_t)top + 127) & ~(uintptr_t)127);
  top = p + n;
  return p;
}
constexpr int W = 400, H = 240;
alignas(128) static char inner[400 * R_BAND * 7 * 2]; // the band of both, one after the other
struct Captured {
  uint32_t tex, lm;
  int tw, th, lw, levels;
  float alpha;
  bool key, a4444, world;
  float half_w, half_h;
};
template <class Give> static void feed(uint8_t *image, Give give) {
  uint32_t head[4];
  memcpy(head, image, 16);
  const uint8_t *at = image + 16 + head[1];
  for (uint32_t k = 0; k < head[0]; k++) {
    int nv, n = 0;
    Captured c;
    static D3DrawVert v[64], in[70];
    memcpy(&nv, at, 4), memcpy(&c, at + 4, sizeof c), at += 4 + sizeof c;
    memcpy(v, at, nv * sizeof v[0]), at += nv * sizeof v[0];
    for (int i = 0; i < nv; i++) {
      const D3DrawVert &a = v[i], &b = v[i + 1 == nv ? 0 : i + 1];
      const bool ia = a.q >= .5f, ib = b.q >= .5f;
      if (ia)
        in[n++] = a;
      if (ia != ib) {
        const float t = (.5f - a.q) / (b.q - a.q);
        for (unsigned j = 0; j < sizeof a / 4; j++)
          (&in[n].x)[j] = (&a.x)[j] + ((&b.x)[j] - (&a.x)[j]) * t;
        n++;
      }
    }
    for (int i = 0; i < n; i++) {
      const float q = 1 / in[i].q;
      if (c.world)
        in[i].x = (in[i].x * q + 1) * c.half_w, in[i].y = (1 - in[i].y * q) * c.half_h;
      in[i].q = q;
    }
    if (n >= 3)
      give(in, n, c);
  }
}
extern "C" void begin(uint8_t *image) {
  call(7, (uint32_t)inner, (uint32_t)(inner + sizeof inner));
  uint16_t *a = (uint16_t *)take(W * H * 2), *b = (uint16_t *)take(W * H * 2);
  RList l = {};
  l.poly = (RPoly *)take(R_MAX_POLYS * sizeof(RPoly)), l.rows = (RRows *)take(R_MAX_POLYS * sizeof(RRows));
  l.edge = (REdge *)take(R_MAX_VERTS * sizeof(REdge));
#ifdef D3_PLAY
  l.x1 = W, l.y1 = H;
#endif
  RBand band = {};
  band.color = (uint16_t *)inner, band.depth = (int32_t *)(inner + W * R_BAND * 2), band.bare = (uint16_t *)(inner + W * R_BAND * 6);
  tpk_raster_config_t c = TPK_RASTER_CONFIG_DEFAULT();
#ifndef D3_PLAY
  c.depths = 1;
#endif
  tpk_raster_list_t t;
  tpk_raster_band_t tb;
  tpk_raster_list_init(&t, &c, take(tpk_raster_list_bytes(&c)));
  tpk_raster_band_init(&tb, &c, inner);
  int *next = (int *)(inner + sizeof inner - 16);
  *next = 0;
  const unsigned old_bad = r_test_vectors(image), new_bad = tpk_raster_test(take(1 << 17));
  call(3, 0);
  call(6, (uint32_t) "skip");
  feed(image, [&](const D3DrawVert *v, int n, const Captured &k) {
    D3DrawFace f = {};
    f.tex = k.tex ? (const uint16_t *)(image + k.tex) : nullptr, f.lm = k.lm ? (const uint16_t *)(image + k.lm) : nullptr;
    f.tw = k.tw, f.th = k.th, f.lw = k.lw, f.levels = k.levels, f.alpha = k.alpha, f.key = k.key, f.a4444 = k.a4444, f.world = k.world;
    r_add(l, v, n, f, W, H);
  });
  call(6, (uint32_t) "d3-add");
  for (int y = 0; y < H; y += R_BAND)
    r_band(l, band, y, W, H), r_copy(a + y * W, band.color, W * R_BAND);
  call(6, (uint32_t) "d3-draw");
  tpk_raster_list_begin(&t, W, H);
  feed(image, [&](const D3DrawVert *v, int n, const Captured &k) {
    tpk_raster_face_t f = {};
    f.texture = k.tex ? (const uint16_t *)(image + k.tex) : nullptr, f.lightmap = k.lm ? (const uint16_t *)(image + k.lm) : nullptr;
    f.width = k.tw, f.height = k.th, f.lightmap_size = k.lw, f.levels = k.levels, f.alpha = k.alpha, f.holes = k.key;
    f.format = k.a4444 ? TPK_RASTER_4444 : TPK_RASTER_1555, f.depth = k.world;
    tpk_raster_add(&t, (const tpk_raster_corner_t *)v, n, &f);
  });
  call(6, (uint32_t) "kit-add");
  tpk_raster_draw(&t, &tb, next, b);
  call(6, (uint32_t) "kit-draw");
  call(4, 0);
  int differ = 0;
  for (int i = 0; i < W * H; i++)
    differ += a[i] != b[i];
  call(2, (uint32_t) "rows that differ from C (d3, kit), pixels that differ, faces:");
  call(1, old_bad), call(1, new_bad), call(1, differ), call(1, t.polygons);
  call(5, (uint32_t)b);
  call(0, 0);
}
extern "C" __attribute__((naked, section(".text.start"))) void _start() {
  __asm__(".option push\n.option norelax\nla gp, __global_pointer$\n.option pop\nj begin");
}
