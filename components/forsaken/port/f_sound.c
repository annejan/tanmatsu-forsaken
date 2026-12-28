// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The engine's sounds (sound.h) without OpenAL. The speaker's task asks for blocks (f_host_sound()) and mix() makes them
// at once from the files' own samples, so a slow picture never makes a gap. At most VOICES are heard, the loudest; the
// others go on silently and come back when there is room. Files are read by another task (f_host_sound_work()): a sound
// that is not in memory yet starts some milliseconds late, and the game does not wait for the card. What was not heard
// for the longest time leaves the memory first.
#include "f_sound.h"

#include <dirent.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "f_host.h"
#include "f_music.h"
#include "f_pack.h"

#define VOICES    16
#define BLOCK     512              // frames at most in one go
#define LIMIT     (1536 * 1024)    // bytes of samples; more only while all of them are heard
#define KEEP_FREE (768 * 1024)     // of PSRAM, for the engine
#define RATE      44100
#define ONE       (1 << 24)        // a gain of 1

typedef enum { EMPTY, WANTED, LOADING, READY, BAD } state_t;
typedef struct sound_buffer_t {
    struct sound_buffer_t* next;
    void*                  data;    // 8 bits without a sign or 16 bits with one, and the last sample once more
    unsigned               frames, rate, bytes, used_at;
    int                    users;   // sources, also silent ones
    state_t                state;
    bool                   wide;
    char                   path[];
} sound_buffer_t;
typedef struct sound_source_t {
    struct sound_source_t *next, *prev;
    sound_buffer_t*        b;
    unsigned               at, part;       // the sample, and 16 bits between it and the next
    unsigned               step;           // 16.16
    float                  pitch, gain, pan;
    int                    want_l, want_r;  // from gain and pan
    int                    l, r;            // where the last block ended
    bool                   playing, loop, gone;
} sound_source_t;

// All of this under the lock
static sound_buffer_t* buffers;
static sound_source_t  list = {.next = &list, .prev = &list};
static unsigned        bytes, rate = RATE;
static f_sound_stats_t stats;
static int32_t*        sum;
static bool            started;
extern int             sound_minimum_volume;
char*                  convert_path(char*);  // util.c

// ---- The mixer, on the speaker's task ----
static void end_of(sound_source_t* s) {
    s->playing = false;
    s->l = s->r = 0;
}

// Moves on by so many frames without a sound
static void skip(sound_source_t* s, int frames) {
    const uint64_t to = ((uint64_t)s->at << 16 | s->part) + (uint64_t)s->step * (unsigned)frames;
    uint64_t       at = to >> 16;
    s->part           = to & 0xffff;
    if (at >= s->b->frames) {
        if (!s->loop) {
            end_of(s);
            return;
        }
        at %= s->b->frames;
    }
    s->at = (unsigned)at;
    s->l = s->r = 0;
}

static void add(sound_source_t* s, int32_t* out, int frames) {
    const sound_buffer_t* b  = s->b;
    int                   l  = s->l, r = s->r;
    const int             to_l = s->playing ? s->want_l : 0, to_r = s->playing ? s->want_r : 0;
    const int             dl = (to_l - l) / frames, dr = (to_r - r) / frames;  // no clicks
    while (frames > 0) {
        unsigned at = s->at, part = s->part;
        const unsigned step = s->step;
        // How many until the sample goes past the end
        const uint64_t left = (((uint64_t)b->frames << 16) - ((uint64_t)at << 16 | part) + step - 1) / step;
        const int      n    = left < (uint64_t)frames ? (int)left : frames;
        const int32_t* end  = out + n * 2;
#define LOOP(SAMPLES)                                                                                   \
    for (; out != end; out += 2) {                                                                      \
        const int x = (SAMPLES[at]) BIAS, y = (SAMPLES[at + 1]) BIAS;                                   \
        const int v = x SHIFT + ((y - x) * (int)(part >> 1) >> DOWN);                                   \
        out[0] += v * (l >> 9) >> 15;                                                                   \
        out[1] += v * (r >> 9) >> 15;                                                                   \
        l += dl, r += dr;                                                                               \
        part += step;                                                                                   \
        at += part >> 16;                                                                               \
        part &= 0xffff;                                                                                 \
    }
        if (b->wide) {
            const int16_t* d = b->data;
#define BIAS
#define SHIFT
#define DOWN 15
            LOOP(d)
#undef BIAS
#undef SHIFT
#undef DOWN
        } else {
            const uint8_t* d = b->data;
#define BIAS  -128
#define SHIFT * 256
#define DOWN  7
            LOOP(d)
#undef BIAS
#undef SHIFT
#undef DOWN
        }
        frames -= n;
        s->at = at, s->part = part;
        if (at >= b->frames) {
            if (!s->loop) {
                end_of(s);
                return;
            }
            s->at = at % b->frames;
        }
    }
    s->l = to_l, s->r = to_r;
}

static int loudness(const sound_source_t* s) {
    const int now = s->l > s->r ? s->l : s->r, want = s->want_l > s->want_r ? s->want_l : s->want_r;
    return now > want ? now : want;
}

static void mix(int16_t* out, int frames) {
    static float level = 1;  // of the limiter
    const int64_t t     = f_host_us();
    memset(sum, 0, (size_t)frames * 8);
    f_host_sound_lock(true);
    sound_source_t* heard[VOICES];
    int             n = 0, playing = 0;
    for (sound_source_t* s = list.next; s != &list; s = s->next) {
        const bool fades = !s->playing && (s->l | s->r) != 0;  // stopped: down to nothing in this block
        if ((!s->playing && !fades) || s->b->state != READY) {
            continue;
        }
        playing++;
        const int loud = loudness(s);
        if (loud < ONE / 2000) {
            skip(s, frames);
            continue;
        }
        int k = n < VOICES ? n++ : VOICES;
        if (k == VOICES) {
            if (loud <= loudness(heard[VOICES - 1])) {
                skip(s, frames);
                continue;
            }
            skip(heard[--k], frames);
        }
        for (; k > 0 && loudness(heard[k - 1]) < loud; k--) {
            heard[k] = heard[k - 1];
        }
        heard[k] = s;
    }
    for (int i = 0; i < n; i++) {
        add(heard[i], sum, frames);
    }
    stats.most_playing = playing > (int)stats.most_playing ? (unsigned)playing : stats.most_playing;
    stats.most_heard   = n > (int)stats.most_heard ? (unsigned)n : stats.most_heard;
    f_host_sound_lock(false);
    f_music_mix(sum, frames, rate);

    int peak = 0;
    for (int i = 0; i < frames * 2; i++) {
        const int a = sum[i] < 0 ? -sum[i] : sum[i];
        peak        = a > peak ? a : peak;
    }
    const float from = level, need = peak > 32000 ? 32000.0f / peak : 1;
    level            = need < level ? need : level + (need - level) * 0.03f;
    if (from == 1 && level == 1) {
        for (int i = 0; i < frames * 2; i++) {
            out[i] = (int16_t)sum[i];
        }
    } else {
        stats.limited++;
        stats.limited_sum += 1 - level;
        stats.lowest_level = 1 - level > stats.lowest_level ? 1 - level : stats.lowest_level;
        const int g0 = (int)(from * 4096), g1 = (int)(level * 4096);
        for (int i = 0; i < frames; i++) {
            const int g = i < 64 ? g0 + (g1 - g0) * i / 64 : g1;
            for (int k = 0; k < 2; k++) {
                const int v    = (int)((int64_t)sum[i * 2 + k] * g >> 12);
                out[i * 2 + k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
            }
        }
        level = level > 0.999f ? 1 : level;
    }
    const unsigned us = (unsigned)(f_host_us() - t);
    stats.mix_us += us;
    stats.longest_mix_us = us > stats.longest_mix_us ? us : stats.longest_mix_us;
    stats.frames += (unsigned)frames;
}

static void set_step(sound_source_t* s) {
    const float step = s->b->rate * s->pitch * 65536 / rate;
    s->step          = step < 256 ? 256 : step > 16 * 65536 ? 16 * 65536 : (unsigned)step;
}

// The codec does not run at the rate that it is asked for (tpk_audio_ring.h): counted in the first seconds
static void count_rate(int frames) {
    static int64_t  from;
    static unsigned calls, count;
    static bool     known;
    if (known) {
        return;
    }
    const int64_t now = f_host_us();
    if (++calls <= 40) {  // until its own buffers are full
        from = now;
        return;
    }
    count += (unsigned)frames;
    if (now - from > 2000000) {
        const unsigned hz = (unsigned)((uint64_t)count * 1000000 / (uint64_t)(now - from));
        if (hz > RATE * 3 / 4 && hz < RATE * 5 / 4) {
            f_host_sound_lock(true);
            rate = hz;
            for (sound_source_t* s = list.next; s != &list; s = s->next) {
                if (s->b->state == READY) {
                    set_step(s);
                }
            }
            f_host_sound_lock(false);
        }
        stats.rate = hz;
        known      = true;
    }
}

static void fill(int16_t* out, int frames) {
    count_rate(frames);
    while (frames > 0) {
        const int n = frames < BLOCK ? frames : BLOCK;
        mix(out, n);
        out += n * 2;
        frames -= n;
    }
}

// ---- Files, on the task of f_host_sound_work() ----
static unsigned u32(const uint8_t* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24;
}

static bool tight(unsigned n) {
#ifdef ESP_PLATFORM
    f_memory_t m;
    f_host_memory(&m);
    return m.psram < KEEP_FREE + n;
#else
    return false;
#endif
}

// The oldest sounds that nothing plays, until there is room
static void make_room(unsigned n) {
    for (;;) {
        sound_buffer_t* old = NULL;
        for (sound_buffer_t* b = buffers; b != NULL; b = b->next) {
            if (b->state == READY && b->users == 0 && (old == NULL || (int)(b->used_at - old->used_at) < 0)) {
                old = b;
            }
        }
        if ((bytes + n <= LIMIT && !tight(n)) || old == NULL) {
            return;
        }
        free(old->data);
        old->data  = NULL;
        old->state = EMPTY;
        bytes     -= old->bytes;
        stats.thrown_out++;
    }
}

static bool read_wav(sound_buffer_t* b) {
    FILE*    f = f_pack_open(b->path, "rb");
    uint8_t  h[24];
    unsigned channels = 0, bits = 0, hz = 0, size = 0;
    if (f == NULL) {
        return false;
    }
    bool good = fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4);
    while (good && fread(h, 1, 8, f) == 8) {
        const unsigned n = u32(h + 4);
        if (!memcmp(h, "data", 4)) {
            size = n;
            break;
        }
        if (!memcmp(h, "fmt ", 4) && n >= 16) {
            good     = fread(h, 1, 16, f) == 16;
            channels = h[2], hz = u32(h + 4), bits = h[14];
            good     = good && h[0] == 1 && fseek(f, n - 16 + (n & 1), SEEK_CUR) == 0;
        } else {
            good = n < 1 << 24 && fseek(f, n + (n & 1), SEEK_CUR) == 0;
        }
    }
    const unsigned one = bits / 8;
    good               = good && channels == 1 && (one == 1 || one == 2) && hz >= 4000 && hz <= 48000 && size >= one * 8 && size < 4 << 20;
    if (good) {
        size -= size % one;
        f_host_sound_lock(true);
        make_room(size + one);
        f_host_sound_lock(false);
        uint8_t* d = tight(size) ? NULL : malloc(size + one);
        size       = d != NULL ? (unsigned)fread(d, 1, size, f) / one * one : 0;  // a file can be shorter than it says
        good       = size >= one * 8;
        if (good) {
            memcpy(d + size, d + size - one, one);
            b->data = d, b->bytes = size + one, b->frames = size / one, b->rate = hz, b->wide = one == 2;
        } else {
            free(d);
        }
    }
    fclose(f);
    return good;
}

static void load_files(void) {
    for (;;) {
        f_host_sound_lock(true);
        sound_buffer_t* b = buffers;
        while (b != NULL && b->state != WANTED) {
            b = b->next;
        }
        if (b != NULL) {
            b->state = LOADING;
        }
        f_host_sound_lock(false);
        if (b == NULL) {
            return;
        }
        const int64_t t    = f_host_us();
        const bool    good = read_wav(b);
        const unsigned us  = (unsigned)(f_host_us() - t);
        if (!good) {
            f_log("no sound from %s", b->path);
        }
        f_host_sound_lock(true);
        b->state = good ? READY : BAD;
        if (good) {
            bytes += b->bytes;
            stats.loads++;
            stats.load_us += us;
            stats.longest_load_us = us > stats.longest_load_us ? us : stats.longest_load_us;
            stats.most_bytes      = bytes > stats.most_bytes ? bytes : stats.most_bytes;
        }
        for (sound_source_t* s = list.next; s != &list; s = s->next) {
            if (s->b == b) {
                if (good) {
                    set_step(s);
                } else {
                    end_of(s);
                }
            }
        }
        f_host_sound_lock(false);
    }
}

// ---- For the engine, on its task ----
// Sources that faded out; under the lock
static void collect(void) {
    for (sound_source_t *s = list.next, *next; s != &list; s = next) {
        next = s->next;
        if (s->gone && (s->l | s->r) == 0) {
            s->prev->next = s->next, s->next->prev = s->prev;
            s->b->users--;
            s->b->used_at = f_host_ms();
            free(s);
        }
    }
}

bool sound_init(void) {
    sound_minimum_volume = -10000 / 3;  // as the engine's OpenAL side has it: the volumes are scaled with it
    if (!started) {
        sum     = f_host_fast_memory(BLOCK * 8);
        started = sum != NULL && f_host_sound(fill);
    }
    return started;
}

void sound_destroy(void) {
    if (!started) {
        return;
    }
    for (int i = 0; i < 200; i++) {  // the fades end, and the file that is being read
        bool busy = false;
        f_host_sound_lock(true);
        for (sound_source_t* s = list.next; s != &list; s = s->next) {
            s->playing = false;
            s->gone    = true;
            if (s->b->state != READY || i > 20) {
                s->l = s->r = 0;
            }
        }
        collect();
        busy = list.next != &list;
        for (sound_buffer_t *b = buffers, **from = &buffers; b != NULL; b = *from) {
            if (b->state == LOADING || b->users > 0) {
                busy = true;
                from = &b->next;
            } else {
                *from = b->next;
                if (b->state == READY) {
                    bytes -= b->bytes;
                }
                free(b->data);
                free(b);
            }
        }
        f_host_sound_lock(false);
        if (!busy) {
            break;
        }
        f_host_sleep_ms(5);
    }
}

sound_buffer_t* sound_load(char* name) {
    const char*     path = convert_path(name);
    sound_buffer_t* b;
    for (b = buffers; b != NULL; b = b->next) {  // only this task changes the list
        if (!strcmp(b->path, path)) {
            return b;
        }
    }
    b = calloc(1, sizeof(*b) + strlen(path) + 1);
    if (b != NULL) {
        strcpy(b->path, path);
        f_host_sound_lock(true);
        b->next = buffers;
        buffers = b;
        f_host_sound_lock(false);
    }
    return b;
}
void sound_release_buffer(sound_buffer_t* b) { (void)b; }  // make_room() and sound_destroy() do that

sound_source_t* sound_source(sound_buffer_t* b) {
    sound_source_t* s = b != NULL ? calloc(1, sizeof(*s)) : NULL;
    if (s != NULL) {
        s->b     = b;
        s->pitch = s->gain = 1;
        s->want_l = s->want_r = ONE / 2;
        f_host_sound_lock(true);
        collect();
        b->users++;
        s->next = &list, s->prev = list.prev;
        list.prev->next = s;
        list.prev       = s;
        f_host_sound_lock(false);
    }
    return s;
}
static void play(sound_source_t* s, bool loop) {
    if (s == NULL || s->b->state == BAD) {
        return;
    }
    f_host_sound_lock(true);
    s->at = s->part = 0;
    s->loop         = loop;
    s->l = s->want_l, s->r = s->want_r;  // an attack is not to be softened
    s->playing      = true;
    s->b->used_at   = f_host_ms();
    const bool file = s->b->state == EMPTY;
    if (file) {
        s->b->state = WANTED;
    } else if (s->b->state == READY) {
        set_step(s);
    }
    stats.plays++;
    f_host_sound_lock(false);
    if (file) {
        f_host_sound_work(load_files);
    }
}
void sound_play(sound_source_t* s) { play(s, false); }
void sound_play_looping(sound_source_t* s) { play(s, true); }
bool sound_is_playing(sound_source_t* s) { return s != NULL && s->playing; }
void sound_stop(sound_source_t* s) {
    if (s != NULL) {
        f_host_sound_lock(true);
        s->playing = false;
        if (s->b->state != READY) {
            s->l = s->r = 0;
        }
        f_host_sound_lock(false);
    }
}
void sound_release_source(sound_source_t* s) {
    if (s != NULL) {
        sound_stop(s);
        f_host_sound_lock(true);
        s->gone = true;
        collect();
        f_host_sound_lock(false);
    }
}
void sound_set_pitch(sound_source_t* s, float pitch) {
    pitch = pitch != 0 ? pitch : 1;
    if (s != NULL && s->pitch != pitch) {
        f_host_sound_lock(true);
        s->pitch = pitch;
        if (s->b->state == READY) {
            set_step(s);
        }
        f_host_sound_lock(false);
    }
}
static void set_gains(sound_source_t* s) {
    const float x = s->pan, l = s->gain * sqrtf((1 - x) * 0.5f), r = s->gain * sqrtf((1 + x) * 0.5f);
    f_host_sound_lock(true);
    s->want_l = (int)(l * 0.7071f * ONE);  // in the middle: half on each side
    s->want_r = (int)(r * 0.7071f * ONE);
    f_host_sound_lock(false);
}
void sound_volume(sound_source_t* s, long millibels) {
    if (s != NULL) {
        s->gain = millibels >= 0 ? 1 : millibels <= sound_minimum_volume ? 0 : powf(10, millibels * (1 / 2000.0f));
        set_gains(s);
    }
}
void sound_pan(sound_source_t* s, long pan) {
    if (s != NULL) {
        const float x = pan * (1 / 10000.0f);
        s->pan        = x < -1 ? -1 : x > 1 ? 1 : x;
        set_gains(s);
    }
}
void sound_position(sound_source_t* s, float x, float y, float z, float a, float b) {}  // only for Sound3D, which is off
bool sound_listener_position(float x, float y, float z) { return true; }
bool sound_listener_velocity(float x, float y, float z) { return true; }
bool sound_listener_orientation(float a, float b, float c, float d, float e, float f) { return true; }

void f_sound_stats(f_sound_stats_t* to) {
    f_host_sound_lock(true);
    *to       = stats;
    to->bytes = bytes;
    stats.most_playing = stats.most_heard = stats.longest_mix_us = stats.longest_load_us = 0;
    stats.most_bytes = bytes;
    f_host_sound_lock(false);
}

// ---- Which files are there ----
// The engine asks for some 1500 names at each start of a mission, and a card looks through a folder of 659 files for each.
// So each folder of sounds is read once.
static uint32_t* known;
static int       known_count, known_room;
static uint32_t  name_hash(const char* s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) {
        const char c = *s == '\\' ? '/' : *s >= 'A' && *s <= 'Z' ? *s + 32 : *s;
        h            = (h ^ (uint8_t)c) * 16777619u;
    }
    return h;
}
static void know(uint32_t h) {
    if (known_count == known_room) {
        uint32_t* more = realloc(known, (size_t)(known_room + 512) * 4);
        if (more == NULL) {
            return;
        }
        known       = more;
        known_room += 512;
    }
    known[known_count++] = h;
}
static int by_value(const void* a, const void* b) {
    const uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b;
    return x < y ? -1 : x > y;
}
static void read_folder(const char* path, int depth) {
    DIR* d = opendir(path);
    if (d == NULL) {
        return;
    }
    for (struct dirent* e; (e = readdir(d)) != NULL;) {
        char s[300];
        if (e->d_name[0] == '.' || snprintf(s, sizeof(s), "%s/%s", path, e->d_name) >= (int)sizeof(s)) {
            continue;
        }
        const size_t n = strlen(s);
        if (n > 4 && !strcasecmp(s + n - 4, ".wav")) {
            know(name_hash(s));
        } else if (depth > 0 && strchr(e->d_name, '.') == NULL) {
            read_folder(s, depth - 1);
        }
    }
    closedir(d);
}
int f_sound_there(const char* path) {
    const char* p = strstr(path, "data/sound/");
    if (p == NULL || strlen(p) < 5 || strcasecmp(p + strlen(p) - 4, ".wav") != 0) {
        return -1;
    }
    if (known == NULL) {
        char s[300];
        snprintf(s, sizeof(s), "%.*sdata/sound", (int)(p - path), path);
        const int64_t t = f_host_us();
        read_folder(s, 1);
        if (known_count == 0) {
            know(0);  // no sounds: that is known now as well
        }
        qsort(known, known_count, 4, by_value);
        f_log("%d files of sounds, found in %d ms", known_count, (int)((f_host_us() - t) / 1000));
    }
    const uint32_t h = name_hash(path);
    return bsearch(&h, known, known_count, 4, by_value) != NULL;
}
