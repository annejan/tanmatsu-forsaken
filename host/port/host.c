// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The app's side of f_host.h on a PC: no window; sound to a file; a clock that moves with the pictures; keys, pad and mouse from
// a script. PORT_SCRIPT=<file> has lines "<picture> <what> <name> [<how many pictures>]":
//   60 key enter        10 key up 20        60 pad a        60 padtap a, 60 keytap enter (down and up between two pictures)
//   60 axis rx 30000    60 mouse 10 5       60 shot title   60 power      900 quit
//   60 film seq 200 (200 pictures in one file, 16 bits a pixel)
// PORT_MS: milliseconds a picture (40). PORT_DIR: the game's folder.
#ifndef __riscv
#include <pthread.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "f_host.h"
#include "f_music.h"
#include "f_pack.h"

static int      picture;
static uint32_t ms;
static int      step_ms = 40;

const char* f_host_dir(void) {
    const char* s = getenv("PORT_DIR");
    return s != NULL ? s : "";
}
const char* f_host_music_dir(void) {  // and that of data.fpk; PORT_GAME: as in the badge's build for tests
    const char* s = getenv("PORT_GAME");
    return s != NULL ? s : f_host_dir();
}
int64_t f_host_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000ll + t.tv_nsec / 1000;
}
uint32_t f_host_ms(void) { return ms; }
// Real milliseconds, as the badge's stall detector counts them
static int64_t  progress_us;
static uint32_t longest_ms;
void f_host_progress(void) {
    const int64_t  now = f_host_us();
    const uint32_t gap = progress_us != 0 ? (uint32_t)((now - progress_us) / 1000) : 0;
    longest_ms         = gap > longest_ms ? gap : longest_ms;
    progress_us        = now;
}
uint32_t f_host_longest_ms(void) {
    const uint32_t l = longest_ms;
    longest_ms       = 0;
    return l;
}
void     f_host_sleep_ms(int n) { ms += n; }
void     f_host_log(const char* line) {
    const size_t n = strlen(line);
    fprintf(stderr, "%d: %s%s", picture, line, n && line[n - 1] == '\n' ? "" : "\n");
}
void f_host_message(const char* text) { fprintf(stderr, "%d: MESSAGE %s\n", picture, text); }
// The heap in use and the most so far, in place of what is free: without ASAN only (host/port/build.sh wraps malloc)
static size_t heap_now, heap_most;
#ifdef COUNT_HEAP
#include <malloc.h>
void* __real_malloc(size_t n);
void* __real_calloc(size_t n, size_t m);
void* __real_realloc(void* p, size_t n);
void  __real_free(void* p);
static void* more(void* p) {
    if (p != NULL) {
        const size_t now = __atomic_add_fetch(&heap_now, malloc_usable_size(p) + 4, __ATOMIC_RELAXED);
        heap_most        = now > heap_most ? now : heap_most;
    }
    return p;
}
static void less(void* p) {
    if (p != NULL) {
        __atomic_sub_fetch(&heap_now, malloc_usable_size(p) + 4, __ATOMIC_RELAXED);
    }
}
void* __wrap_malloc(size_t n) { return more(__real_malloc(n)); }
void* __real_aligned_alloc(size_t a, size_t n);
void* __wrap_aligned_alloc(size_t a, size_t n) { return more(__real_aligned_alloc(a, n)); }
void* __wrap_calloc(size_t n, size_t m) { return more(__real_calloc(n, m)); }
void* __wrap_realloc(void* p, size_t n) { less(p); return more(__real_realloc(p, n)); }
void  __wrap_free(void* p) { less(p); __real_free(p); }
#endif
void f_host_memory(f_memory_t* m) {
    memset(m, 0, sizeof(*m));
    m->psram = heap_now, m->psram_lowest = heap_most;
}
void f_host_refreshes(uint32_t* all, uint32_t* late) {
    *all = *late = 0;
}
void f_host_exit(int code) {
    fprintf(stderr, "%d: EXIT %d, longest %u ms without a picture or a file, heap at most %u kB, now %u\n", picture, code, (unsigned)longest_ms, (unsigned)(heap_most / 1000), (unsigned)(heap_now / 1000));
    exit(code);
}
void* f_host_fast_memory(size_t n) {
    n       = (n + 63) & ~(size_t)63;
    void* p = aligned_alloc(64, n);
    return p != NULL ? memset(p, 0, n) : NULL;
}

static void (*other_work)(void*);
#ifdef __riscv  // the simulator has one core: that takes all bands, and marks what each part costs (tools/rvport.sh)
static void* other_arg;
static void  mark(int k) {
    register long a0 __asm__("a0") = picture, a1 __asm__("a1") = 0, a7 __asm__("a7") = k;
    __asm__ volatile("ecall" : "+r"(a0) : "r"(a1), "r"(a7) : "memory");
}
void f_host_other_core_start(void (*work)(void*), void* arg) { other_work = work, other_arg = arg; }
void f_host_other_core_wait(void) { other_work(other_arg); }
#include "../../components/forsaken/port/draw.h"
#include "tpk_raster.h"
void __real_tpk_raster_draw(const tpk_raster_list_t* l, tpk_raster_band_t* b, int* next, uint16_t* to);
void __wrap_tpk_raster_draw(const tpk_raster_list_t* l, tpk_raster_band_t* b, int* next, uint16_t* to) {
    mark(132);
    __real_tpk_raster_draw(l, b, next, to);
    mark(133);
}
#ifdef SOUND_PRICE
#define PRICE(k)
#else
#define PRICE(k) mark(k)
#endif
bool __real_draw_object(void* o);
bool __wrap_draw_object(void* o) {
    PRICE(134);
    const bool r = __real_draw_object(o);
    PRICE(135);
    return r;
}
bool __real_draw_2d_object(void* o);
bool __wrap_draw_2d_object(void* o) {
    PRICE(134);
    const bool r = __real_draw_2d_object(o);
    PRICE(135);
    return r;
}
int   __wrap_f_sound_there(const char* path) { return -1; }  // the simulator has no folders to read
char* host_getenv(const char* name);  // from the file host.env (host/badge_libc.c)
#define getenv host_getenv
#else
static pthread_t other;
static void*     other_main(void* arg) {
    other_work(arg);
    return NULL;
}
void f_host_other_core_start(void (*work)(void*), void* arg) {
    other_work = work;
    pthread_create(&other, NULL, other_main, arg);
}
void f_host_other_core_wait(void) { pthread_join(other, NULL); }
#endif

// The sound of each picture is made when the picture is asked for. PORT_WAV=<file> keeps it.
static void (*sound_fill)(int16_t*, int);
bool f_host_sound(void (*fill)(int16_t*, int)) { sound_fill = fill; return true; }
void f_host_sound_lock(bool on) {}
void f_host_sound_work(void (*work)(void)) { work(); }
static void sound_of_a_picture(void) {
    static int16_t s[1024];
    static FILE*   wav;
    static int     left;
    if (sound_fill == NULL) {
        return;
    }
#ifndef __riscv
    static bool asked;
    if (!asked && getenv("PORT_WAV") != NULL && (wav = fopen(getenv("PORT_WAV"), "wb")) != NULL) {
        static const uint8_t head[44] = "RIFF\xff\xff\xff\x7fWAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0data\xdb\xff\xff\x7f";
        fwrite(head, 1, 44, wav);
    }
    asked = true;
#endif
    while (f_music_step()) {
    }
    for (left += step_ms * 441 / 10; left >= 512; left -= 512) {
        sound_fill(s, 512);
        if (wav != NULL) {
            fwrite(s, 4, 512, wav);
        }
    }
}

static int W, H;
bool f_host_panel(uint16_t** b, int n, int w, int h) {
    W = w, H = h;
    for (int i = 0; i < n; i++) {
        b[i] = aligned_alloc(64, (w * h * 2 + 131072 + 63) & ~63);  // the self test's noise is 128 kB
    }
    return true;
}
bool f_host_picture_busy(const uint16_t* p) { return false; }

// ---- The script ----
typedef struct {
    int  at, count;
    char what[12], name[24];
} line_t;
static line_t lines[4000];
static int    line_count;
static void   read_script(void) {
    static bool done;
    if (done) {
        return;
    }
    done       = true;
    step_ms    = getenv("PORT_MS") ? atoi(getenv("PORT_MS")) : 40;
    FILE* f    = getenv("PORT_SCRIPT") ? fopen(getenv("PORT_SCRIPT"), "r") : NULL;
    char  s[120];
    while (f != NULL && fgets(s, sizeof(s), f) != NULL && line_count < 4000) {
        line_t* l = &lines[line_count];
        l->count  = 3;
        l->name[0] = 0;
        line_count += sscanf(s, "%d %11s %23s %d", &l->at, l->what, l->name, &l->count) >= 2;
    }
    if (f != NULL) {
        fclose(f);
    }
}
static const char* const keys[] = {"esc", "\x01", "enter", "\x1c", "space", "\x39", "tab", "\x0f", "a", "\x1e", "w", "\x11", "s", "\x1f", "d", "\x20",
                                   "backspace", "\x0e", "y", "\x15", "n", "\x31", "q", "\x10", "e", "\x12", "f", "\x21", "lshift", "\x2a", "1", "\x02", "2", "\x03", "c", "\x2e", "x", "\x2d", "r", "\x13", "h", "\x23", NULL};
static const char* const arrows[] = {"up", "\x48", "down", "\x50", "left", "\x4b", "right", "\x4d", NULL};
static const char* const buttons[] = {"a", "b", "x", "y", "l1", "r1", "l2", "r2", "select", "start", "l3", "r3", "up", "down", "left", "right"};
static const char* const axes[] = {"lx", "ly", "rx", "ry"};
static uint16_t code_of(const char* name) {
    if (!strcmp(name, "lspace")) {
        return F_KEY_SPACE_L;
    }
    for (int i = 0; keys[i]; i += 2) {
        if (!strcmp(name, keys[i])) {
            return keys[i + 1][0];
        }
    }
    for (int i = 0; arrows[i]; i += 2) {
        if (!strcmp(name, arrows[i])) {
            return 0xe000 | arrows[i + 1][0];
        }
    }
    fprintf(stderr, "no key %s\n", name);
    exit(2);
}
static int button_of(const char* name) {
    for (int i = 0; i < 16; i++) {
        if (!strcmp(name, buttons[i])) {
            return i;
        }
    }
    fprintf(stderr, "no button %s\n", name);
    exit(2);
}

static int key_line, tap_up;
bool f_host_key(f_key_t* key) {
    if (tap_up) {
        key->code = tap_up, key->down = false, tap_up = 0;
        return true;
    }
    while (key_line < line_count) {
        const line_t* l = &lines[key_line++];
        if (!strcmp(l->what, "key") && (l->at == picture || l->at + l->count == picture)) {
            key->code = code_of(l->name);
            key->down = l->at == picture;
            return true;
        }
        if (!strcmp(l->what, "keytap") && l->at == picture) {  // down and up between two pictures
            tap_up = key->code = code_of(l->name);
            key->down          = true;
            return true;
        }
    }
    return false;
}
void f_host_key_done(void) { key_line = 0; }
void f_host_pad(f_pad_t* pad) {
    static uint32_t was;
    memset(pad, 0, sizeof(*pad));
    for (int i = 0; i < line_count; i++) {
        const line_t* l = &lines[i];
        if (!strcmp(l->what, "pad") && picture >= l->at && picture < l->at + l->count) {
            pad->now |= 1u << button_of(l->name);
        }
        if (!strcmp(l->what, "padtap") && picture == l->at) {
            pad->pressed |= 1u << button_of(l->name);
        }
        if (!strcmp(l->what, "axis") && picture >= l->at) {
            for (int k = 0; k < 4; k++) {
                if (!strcmp(l->name, axes[k])) {
                    (&pad->lx)[k] = (int16_t)l->count;
                }
            }
        }
    }
    pad->there    = true;
    pad->pressed |= pad->now & ~was;
    was           = pad->now;
}
bool f_host_mouse(f_mouse_t* m) {
    memset(m, 0, sizeof(*m));
    for (int i = 0; i < line_count; i++) {
        if (!strcmp(lines[i].what, "mouse") && lines[i].at == picture) {
            m->dx = atoi(lines[i].name), m->dy = lines[i].count;
        }
        if (!strcmp(lines[i].what, "click") && picture >= lines[i].at && picture < lines[i].at + 3) {
            m->now = 1, m->pressed = picture == lines[i].at;
        }
    }
    return true;
}
bool f_host_leaving(void) {
    for (int i = 0; i < line_count; i++) {
        if (!strcmp(lines[i].what, "power") && lines[i].at <= picture) {
            return true;
        }
    }
    return false;
}

void f_host_show(const uint16_t* p) {
    f_host_progress();
    read_script();
#ifdef __riscv
#ifdef SOUND_PRICE  // the price of the mixer, in the place of the triangles
    mark(134);
    sound_of_a_picture();
    mark(135);
    mark(131);
#else
    mark(131);
    sound_of_a_picture();
#endif
    picture++;
    mark(130);
#else
    sound_of_a_picture();
    static FILE* sums;  // PORT_SUMS=<file>: a sum of each picture, to compare two builds
    if (sums == NULL && getenv("PORT_SUMS") != NULL) {
        sums = fopen(getenv("PORT_SUMS"), "w");
    }
    if (sums != NULL) {
        uint32_t sum = 2166136261u;
        for (int i = 0; i < W * H; i++) {
            sum = (sum ^ p[i]) * 16777619u;
        }
        fprintf(sums, "%d %08x\n", picture, (unsigned)sum);
    }
    picture++;
#endif
    ms += step_ms;
    for (int i = 0; i < line_count; i++) {  // film: the pictures from this one on, as they are, one after the other in a file
        if (!strcmp(lines[i].what, "film") && picture >= lines[i].at && picture < lines[i].at + lines[i].count) {
            char path[300];
            snprintf(path, sizeof(path), "%s/%s.film", getenv("PORT_SHOTS") ? getenv("PORT_SHOTS") : ".", lines[i].name);
            FILE* f = fopen(path, picture == lines[i].at ? "wb" : "ab");
            fwrite(p, 2, (size_t)W * H, f);
            fclose(f);
        }
    }
    for (int i = 0; i < line_count; i++) {
        if (lines[i].at != picture) {
            continue;
        }
        if (!strcmp(lines[i].what, "quit")) {
            f_host_exit(0);
        }
        if (!strcmp(lines[i].what, "shot")) {
            char path[300];
            snprintf(path, sizeof(path), "%s/%s.ppm", getenv("PORT_SHOTS") ? getenv("PORT_SHOTS") : ".", lines[i].name);
            FILE* f = fopen(path, "wb");
            fprintf(f, "P6 %d %d 255\n", W, H);
            for (int k = 0; k < W * H; k++) {
                const unsigned char c[3] = {(p[k] >> 11) * 255 / 31, (p[k] >> 5 & 63) * 255 / 63, (p[k] & 31) * 255 / 31};
                fwrite(c, 1, 3, f);
            }
            fclose(f);
        }
    }
}

#ifndef __riscv
// PORT_INTERRUPTS=<us>: a signal that often, on the game's own stack. As an interrupt on the badge does, it leaves numbers
// below the stack pointer, so a variable that is read before it is set changes from picture to picture here too.
#include <signal.h>
#include <sys/time.h>
static void interrupt(int n) {
    volatile unsigned char left[1024];
    static unsigned        r = 1;
    for (unsigned i = 0; i < sizeof(left); i++) {
        left[i] = (unsigned char)((r = r * 1103515245u + 12345u) >> 16);
    }
}
static void interrupts(int us) {
    struct sigaction a = {.sa_handler = interrupt, .sa_flags = SA_RESTART};
    struct itimerval t = {{0, us}, {0, us}};
    sigaction(SIGALRM, &a, NULL);
    setitimer(ITIMER_REAL, &t, NULL);
}
#endif

int main(int argc, char** argv) {
    read_script();
#ifndef __riscv
    if (getenv("PORT_INTERRUPTS") != NULL) {
        interrupts(atoi(getenv("PORT_INTERRUPTS")));
    }
#endif
    f_pack_start(f_host_music_dir());
    const int code = forsaken_main(argc, argv);
    f_host_exit(code);
}
