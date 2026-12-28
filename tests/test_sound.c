// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// port/f_sound.c alone on a PC, with sounds that this test writes: tests/run.sh
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../components/forsaken/port/f_sound.c"
void f_music_mix(int32_t* sum, int frames, unsigned rate) {}
FILE* f_pack_open(const char* path, const char* mode) { return fopen(path, mode); }

int             sound_minimum_volume;
static int64_t  us;
static void (*speaker)(int16_t*, int);
static void (*waiting)(void);
static bool at_once = true;
int64_t     f_host_us(void) { return us; }
uint32_t    f_host_ms(void) { return (uint32_t)(us / 1000); }
void        f_host_sleep_ms(int n) { us += n * 1000; }
void*       f_host_fast_memory(size_t n) { return calloc(1, n); }
void        f_host_memory(f_memory_t* m) { memset(m, 0, sizeof(*m)); }
void        f_log(const char* format, ...) {}
char*       convert_path(char* s) { return s; }
bool        f_host_sound(void (*fill)(int16_t*, int)) { speaker = fill; return true; }
static int  locked;
#define CHECK(x) ((x) ? (void)0 : (fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x), exit(1)))
void f_host_sound_lock(bool on) { CHECK(locked == !on); locked = on; }
void f_host_sound_work(void (*work)(void)) { CHECK(!locked); if (at_once) work(); else waiting = work; }

static void put(FILE* f, unsigned v, int n) { for (; n > 0; n--, v >>= 8) fputc(v & 255, f); }
static void wav(const char* name, int hz, int bits, int frames, float tone, int fact) {
    FILE* f = fopen(name, "wb");
    fwrite("RIFF", 1, 4, f), put(f, 0, 4), fwrite("WAVEfmt ", 1, 8, f), put(f, 16, 4), put(f, 1, 2), put(f, 1, 2);
    put(f, hz, 4), put(f, hz * bits / 8, 4), put(f, bits / 8, 2), put(f, bits, 2);
    if (fact) fwrite("fact", 1, 4, f), put(f, 4, 4), put(f, frames, 4);
    fwrite("data", 1, 4, f), put(f, frames * bits / 8, 4);
    for (int i = 0; i < frames; i++) {
        const float v = 0.5f * sinf(i * tone * 2 * (float)M_PI / hz);
        if (bits == 16) put(f, (unsigned)(int)(v * 32767) & 0xffff, 2); else put(f, (unsigned)(int)lrintf(v * 127 + 128), 1);
    }
    fclose(f);
}
static int16_t out[44100 * 4];
static void run(int frames) {
    for (int i = 0; i < frames; i += 512) {
        const int n = frames - i < 512 ? frames - i : 512;
        speaker(out + i * 2, n);
        us += n * 10000000ll / 441000;
    }
}
static float level_at(int channel, int from, int n, float tone) {  // the size of one tone
    double c = 0, s = 0;
    for (int i = 0; i < n; i++) { const double p = (from + i) * tone * 2 * M_PI / 44100; c += out[(from + i) * 2 + channel] * cos(p), s += out[(from + i) * 2 + channel] * sin(p); }
    return (float)(2 * sqrt(c * c + s * s) / n);
}
static sound_source_t* start(char* name, bool loop) {
    sound_source_t* s = sound_source(sound_load(name));
    if (loop) sound_play_looping(s); else sound_play(s);
    return s;
}
static bool near(float a, float b, float share) { return fabsf(a - b) <= b * share; }

int main(void) {
    CHECK(sound_init() && sound_minimum_volume == -3333);
    wav("a16.wav", 22050, 16, 22050, 500, 0), wav("a8.wav", 22050, 8, 22050, 500, 1), wav("b44.wav", 44100, 16, 4410, 1000, 0);
    // Both sizes of samples: half of the file's 16384 on each side, the right tone, silence after the end
    for (int k = 0; k < 2; k++) {
        sound_source_t* s = start(k ? "a8.wav" : "a16.wav", false);
        run(44100 + 512);
        CHECK(near(level_at(0, 0, 44100 - 441, 500), 8192, 0.02f) && near(level_at(1, 0, 44100 - 441, 500), 8192, 0.02f));
        CHECK(level_at(0, 0, 44100 - 441, 700) < 100);
        CHECK(!sound_is_playing(s) && out[2 * 44610] == 0);
        sound_release_source(s);
    }
    // A loop has no hole, at another pitch
    sound_source_t* s = start("a16.wav", true);
    sound_set_pitch(s, 1.5f);
    run(88200);
    CHECK(near(level_at(0, 0, 88200, 750), 8192, 0.03f) && sound_is_playing(s));
    // Volume and pan, after one block of change; -2000 millibels are a tenth
    sound_volume(s, -2000), sound_pan(s, 10000);
    run(44100);
    CHECK(near(level_at(1, 1024, 41160, 750), 8192 * 1.4142f / 10, 0.05f) && level_at(0, 1024, 41160, 750) < 5);
    sound_volume(s, sound_minimum_volume);
    run(2048);
    CHECK(out[2 * 1500 + 1] == 0 && sound_is_playing(s));
    // Stopped: no jump, silent after a block, and freed
    sound_volume(s, 0), sound_pan(s, 0);
    run(2048);
    sound_release_source(s);
    run(1024);
    for (int i = 1; i < 1024; i++) CHECK(abs(out[i * 2] - out[i * 2 - 2]) < 1500);
    CHECK(out[2 * 600] == 0);
    collect();
    CHECK(list.next == &list && sound_load("a16.wav")->users == 0);
    // Many at once: the loudest VOICES are heard, all go on, and nothing wraps round
    sound_source_t* many[40];
    for (int i = 0; i < 40; i++) many[i] = start("b44.wav", true), sound_volume(many[i], i < 20 ? -1500 : 0);
    run(8192);
    CHECK(stats.most_playing == 40 && stats.most_heard == VOICES && stats.limited > 0);
    for (int i = 0; i < 40; i++) CHECK((many[i]->l != 0) == (i >= 20 && many[i]->l != 0)), sound_release_source(many[i]);
    CHECK(level_at(0, 4096, 4096, 1000) > 20000);
    for (int i = 0; i < 4; i++) run(44100);  // the limiter lets go
    // A file that comes later; one that is not there; one that is no sound
    at_once = false;
    wav("late.wav", 22050, 16, 2205, 500, 0);
    s = start("late.wav", false);
    run(1024);
    CHECK(sound_is_playing(s) && out[2 * 500] == 0);
    waiting();
    run(8192);
    CHECK(!sound_is_playing(s) && level_at(0, 0, 4096, 500) > 7000);
    sound_release_source(s);
    s = start("none.wav", true);
    waiting();
    CHECK(!sound_is_playing(s));
    sound_play_looping(s);
    CHECK(!sound_is_playing(s));
    sound_release_source(s);
    FILE* f = fopen("text.wav", "wb"); fputs("sounds[1] =", f); fclose(f);
    s = start("text.wav", false);
    waiting();
    CHECK(!sound_is_playing(s));
    // Released before its file came
    wav("c.wav", 22050, 16, 2205, 500, 0);
    s = start("c.wav", false);
    sound_release_source(s);
    waiting();
    at_once = true;
    // More than the limit: the oldest that nobody plays goes, a playing one stays
    char name[16][24];
    wav("big0.wav", 22050, 16, 150000, 500, 0);
    sound_source_t* keep = start("big0.wav", true);
    for (int i = 1; i < 12; i++) {
        snprintf(name[i], sizeof(name[i]), "g%d.wav", i);
        wav(name[i], 22050, 16, 150000, 500, 0);
        s = start(name[i], false);
        us += 10000;
        sound_release_source(s);
        run(1024);
    }
    CHECK(bytes <= LIMIT && stats.thrown_out >= 6 && keep->b->state == READY && sound_load("g11.wav")->state == READY && sound_load("g1.wav")->state == EMPTY);
    s = start("g1.wav", false);  // and comes back
    run(4096);
    CHECK(level_at(0, 0, 4096, 500) > 7000);
    sound_destroy();
    CHECK(buffers == NULL && list.next == &list && bytes == 0);
    CHECK(sound_init());
    sound_destroy();
    // The list of files
    system("mkdir -p x/data/sound/Mapped && : > x/data/sound/Mapped/Wind.WAV && : > x/data/sound/Mapped/w.txt");
    CHECK(f_sound_there("x/data/sound/mapped/wind.wav") == 1 && f_sound_there("x/data/sound/mapped/wind2.wav") == 0 && f_sound_there("x/data/levels/a.mxv") == -1);
    puts("sound: all good");
    return 0;
}
