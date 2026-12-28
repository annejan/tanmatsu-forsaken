// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Does tpk_raster draw what tanmatsu-descent3's d3_raster.cpp draws? Both draw the same lists, and the pictures are
// compared byte for byte: frames that Descent 3 wrote (D3_DRAW_CAPTURE), and random lists with all that both can do.
// tools/raster/run.sh builds it in 32 bits, with and without D3_PLAY.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "d3_raster.h"
#include "tpk_raster.h"

struct CapturedFace { // D3DrawFace without D3_PLAY, in 32 bits
  uint32_t tex, lm;
  int tw, th, lw, levels;
  float alpha;
  bool key, a4444, world;
  float half_w, half_h;
};
struct Face {
  D3DrawFace f;
  std::vector<D3DrawVert> v;
  int what; // 0: a face, 1: the depth is cleared, 2: a window
  int window[4];
};
static int W = 400, H = 240;
static uint16_t *old_picture, *new_picture;
static RList list;
static RBand band;
static tpk_raster_list_t tlist;
static tpk_raster_band_t tband;
static uint64_t pixels, solid_faces, differ;

static void draw(const std::vector<Face> &faces, const char *name) {
  list.polys = list.edges = list.lost = 0;
#ifdef D3_PLAY
  list.pass = list.pass_start = 0, list.flat = false, list.x0 = list.y0 = 0, list.x1 = W, list.y1 = H;
  r_lines = R_MAX_W * R_BAND / W;
  if (r_lines > R_BAND)
    r_lines = R_BAND;
#endif
  tpk_raster_list_begin(&tlist, W, H);
  for (const Face &g : faces) {
#ifdef D3_PLAY
    if (g.what == 1)
      r_pass(list), tpk_raster_new_depth(&tlist);
    if (g.what == 2) {
      list.x0 = g.window[0], list.y0 = g.window[1], list.x1 = g.window[2], list.y1 = g.window[3];
      tpk_raster_window(&tlist, g.window[0], g.window[1], g.window[2], g.window[3]);
    }
#endif
    if (g.what)
      continue;
    const D3DrawFace &f = g.f;
    r_add(list, g.v.data(), g.v.size(), f, W, H);
    tpk_raster_face_t t = {};
    t.texture = f.tex, t.width = f.tw, t.height = f.th, t.levels = f.levels;
    t.format = f.a4444 ? TPK_RASTER_4444 : TPK_RASTER_1555;
    t.lightmap = f.lm, t.lightmap_size = f.lw, t.alpha = f.alpha, t.holes = f.key, t.depth = f.world;
    static_assert(sizeof(D3DrawVert) == sizeof(tpk_raster_corner_t));
    tpk_raster_add(&tlist, (const tpk_raster_corner_t *)g.v.data(), g.v.size(), &t);
  }
  memset(old_picture, 1, W * H * 2), memset(new_picture, 2, W * H * 2);
  for (int y = 0; y < H; y += R_LINES)
    r_band(list, band, y, W, H), r_copy(old_picture + y * W, band.color, W * (R_LINES < H - y ? R_LINES : H - y));
  int next = 0;
  tpk_raster_draw(&tlist, &tband, &next, new_picture);
  int bad = 0;
  for (int i = 0; i < W * H; i++)
    bad += old_picture[i] != new_picture[i];
  pixels += W * H, differ += bad, solid_faces += tlist.polygons;
  if (bad || list.polys != tlist.polygons || list.lost != tlist.lost)
    printf("DIFFERENT %s: %d pixels, faces %d %d, lost %d %d\n", name, bad, list.polys, tlist.polygons, list.lost, tlist.lost);
}

static void captured(const char *path) {
  FILE *f = fopen(path, "rb");
  std::vector<uint8_t> b(4 << 20);
  b.resize(fread(b.data(), 1, b.size(), f)), fclose(f);
  alignas(16) static uint8_t image[4 << 20];
  memcpy(image, b.data(), b.size());
  uint32_t head[4];
  memcpy(head, image, 16);
  const uint8_t *at = image + 16 + head[1];
  std::vector<Face> faces;
  for (uint32_t k = 0; k < head[0]; k++) {
    int nv;
    CapturedFace c;
    memcpy(&nv, at, 4), memcpy(&c, at + 4, sizeof c), at += 4 + sizeof c;
    std::vector<D3DrawVert> v(nv), in;
    memcpy(v.data(), at, nv * sizeof v[0]), at += nv * sizeof v[0];
    for (int i = 0; i < nv; i++) { // as d3_draw_polygon(): the near plane, then pixels
      const D3DrawVert &a = v[i], &n = v[i + 1 == nv ? 0 : i + 1];
      const bool ia = a.q >= .5f, ib = n.q >= .5f;
      if (ia)
        in.push_back(a);
      if (ia != ib) {
        const float t = (.5f - a.q) / (n.q - a.q);
        D3DrawVert o;
        for (unsigned j = 0; j < sizeof o / 4; j++)
          (&o.x)[j] = (&a.x)[j] + ((&n.x)[j] - (&a.x)[j]) * t;
        in.push_back(o);
      }
    }
    for (D3DrawVert &p : in) {
      const float q = 1 / p.q;
      if (c.world)
        p.x = (p.x * q + 1) * c.half_w, p.y = (1 - p.y * q) * c.half_h;
      p.q = q;
    }
    if (in.size() < 3)
      continue;
    Face g = {};
    g.f.tex = c.tex ? (const uint16_t *)(image + c.tex) : nullptr, g.f.lm = c.lm ? (const uint16_t *)(image + c.lm) : nullptr;
    g.f.tw = c.tw, g.f.th = c.th, g.f.lw = c.lw, g.f.levels = c.levels, g.f.alpha = c.alpha, g.f.key = c.key;
    g.f.a4444 = c.a4444, g.f.world = c.world, g.v = in;
    faces.push_back(g);
  }
  draw(faces, path);
}

static uint32_t seed = 1;
static uint32_t rnd() { return seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; }
static float real(float a, float b) { return a + (b - a) * (rnd() % 100000) / 100000.f; }

static void random_lists(int count) {
  std::vector<uint16_t> noise(1 << 16);
  for (int run = 0; run < count; run++) {
    if (run % 64 == 0) {
      const int smooth = rnd() % 3;
      for (size_t i = 0; i < noise.size(); i++)
        noise[i] = smooth && i ? noise[i - 1] + rnd() % 3 : rnd() >> 7;
    }
#ifdef D3_PLAY
    if (run % 16 == 15)
      W = 640, H = 480;
    else
#endif
      W = 16 * (1 + rnd() % 25), H = 1 + rnd() % 240;
    std::vector<Face> faces(1 + rnd() % 120);
    for (Face &g : faces) {
      g = {};
      const int dice = rnd() % 40;
      if (dice < 2) {
        g.what = 1 + dice;
        int a = rnd() % (W + 1), b = rnd() % (W + 1), c = rnd() % (H + 1), d = rnd() % (H + 1);
        g.window[0] = a < b ? a : b, g.window[2] = a < b ? b : a, g.window[1] = c < d ? c : d, g.window[3] = c < d ? d : c;
        if (rnd() & 1)
          g.window[0] = g.window[1] = 0, g.window[2] = W, g.window[3] = H;
        continue;
      }
      D3DrawFace &f = g.f;
      f.world = rnd() % 5 != 0;
      f.alpha = rnd() & 1 ? 1 : real(0, 1);
      f.key = rnd() % 3 == 0, f.a4444 = rnd() % 6 == 0;
      if (rnd() % 6) {
        const int us = 1 + rnd() % 7, vs = rnd() % 8, least = us < vs ? us : vs;
        f.tw = 1 << us, f.th = 1 << vs;
        f.levels = 1 + (least > 1 ? rnd() % least : 0);
        f.tex = noise.data() + rnd() % 1000;
        if (rnd() & 1)
          f.lw = 2 << rnd() % 6, f.lm = noise.data() + 2000 + rnd() % 1000;
      }
      const int nv = 3 + rnd() % 6;
      const float cx = real(-50, W + 50), cy = real(-50, H + 50), size = rnd() % 4 ? real(2, 120) : real(100, 3000);
      const float q0 = real(0.001f, rnd() % 4 ? .2f : 2), qx = real(-.4f, .4f), qy = real(-.4f, .4f);
      const float us = real(-4, 4), vs = real(-4, 4);
      g.v.resize(nv);
      for (int i = 0; i < nv; i++) {
        static const float c8[8] = {1, .7071f, 0, -.7071f, -1, -.7071f, 0, .7071f}, s8[8] = {0, .7071f, 1, .7071f, 0, -.7071f, -1, -.7071f};
        D3DrawVert &v = g.v[i];
        const float c = c8[i * 8 / nv], s = s8[i * 8 / nv];
        v.x = cx + c * size, v.y = cy + s * size * .7f;
        v.q = f.world ? q0 * (1 + qx * c + qy * s) : 1;
        v.u = us * c, v.v = vs * s, v.lu = .5f + c * .5f, v.lv = .5f + s * .5f;
        v.r = real(0, 1), v.g = real(0, 1), v.b = real(0, 1);
      }
      if (rnd() & 1)
        for (D3DrawVert &v : g.v)
          v.r = g.v[0].r, v.g = g.v[0].g, v.b = g.v[0].b;
    }
    char name[40];
    snprintf(name, sizeof name, "random %d, %d x %d", run, W, H);
    draw(faces, name);
  }
}

int main(int argc, char **argv) {
  list.poly = new RPoly[R_MAX_POLYS], list.rows = new RRows[R_MAX_POLYS], list.edge = new REdge[R_MAX_VERTS];
  band.color = (uint16_t *)aligned_alloc(64, R_MAX_W * R_BAND * 2 + 64 & ~63);
  band.depth = (int32_t *)aligned_alloc(64, R_MAX_W * R_BAND * 4 + 64 & ~63);
  band.bare = (uint16_t *)aligned_alloc(64, R_MAX_W * R_BAND / 8 + 64 & ~63);
  tpk_raster_config_t c = TPK_RASTER_CONFIG_DEFAULT();
#ifndef D3_PLAY
  c.depths = 1;
#endif
  tpk_raster_list_init(&tlist, &c, aligned_alloc(64, tpk_raster_list_bytes(&c)));
  tpk_raster_band_init(&tband, &c, aligned_alloc(64, tpk_raster_band_bytes(&c)));
  old_picture = (uint16_t *)malloc(640 * 480 * 2), new_picture = (uint16_t *)malloc(640 * 480 * 2);
  for (int i = 2; i < argc; i++)
    captured(argv[i]);
  printf("%d captured pictures: %llu faces, %llu pixels, %llu differ\n", argc - 2, (unsigned long long)solid_faces,
         (unsigned long long)pixels, (unsigned long long)differ);
  pixels = solid_faces = differ = 0;
  random_lists(atoi(argv[1]));
  printf("%s random pictures: %llu faces, %llu pixels, %llu differ\n", argv[1], (unsigned long long)solid_faces,
         (unsigned long long)pixels, (unsigned long long)differ);
  const RCounts &a = band.n;
  const tpk_raster_counts_t &b = tband.counts;
  printf("old: visible %u hidden %u holes %u blended %u pieces %u\nnew: visible %u hidden %u holes %u blended %u pieces %u\n",
         a.visible, a.hidden, a.keyed, a.blended, a.pieces, b.visible, b.hidden, b.holes, b.blended, b.pieces);
}
