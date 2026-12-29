// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Music from Ogg Vorbis files. One task reads and decodes, one packet at a time, up to 0.7 s ahead into a ring; the
// speaker's task only takes from the ring. A file is read in pieces of 8 kB, so its length does not matter. The files are
// best at 22050 Hz: at 44100 the decoder needs twice the time.
#include "f_music.h"

#include <fcntl.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "f_host.h"

#define STB_VORBIS_HEADER_ONLY
#include "../stb/stb_vorbis.c"

#define RING   16384          // frames, a power of two
#define ARENA  (256 * 1024)   // the decoder's memory: 148 kB at 22050 Hz, 220 kB at 44100
#define PIECE  8192           // read in one go, to an address that the card's controller can write to by itself
#define REST   (3 * PIECE)    // what is left of the pieces before stands in front of it; a packet with its headers fits

typedef struct {
    int16_t ring[RING * 2];
    uint8_t in[REST + PIECE];
    char    arena[ARENA];
} music_t;
static music_t*    m;        // only while music is on
static stb_vorbis* decoder;  // this and the next five: the music's own task
static int         file = -1, playing;
static uint8_t*    from;     // what is not decoded yet
static int         left;
static bool        fresh;    // nothing was decoded since the file was opened

static atomic_int  wanted, volume;
static atomic_uint head, tail;   // frames put in and taken out, since the start
static atomic_uint track_rate;   // 0: silence
static atomic_bool taking;       // the speaker's task is in the ring
static f_music_stats_t stats;

// ---- Which track ----
static struct { char level[24]; int track; } tracks[64];
static int track_count = -1;
static void path_of(char* to, size_t size, const char* name) {
    snprintf(to, size, "%s%smusic/%s", f_host_music_dir(), f_host_music_dir()[0] ? "/" : "", name);
}
bool f_music_there(void) {
    if (track_count < 0) {
        char path[200], line[80];
        path_of(path, sizeof(path), "levels.txt");
        track_count = 0;
        FILE* f     = fopen(path, "r");
        while (f != NULL && track_count < 64 && fgets(line, sizeof(line), f) != NULL) {
            track_count += sscanf(line, "%23s %d", tracks[track_count].level, &tracks[track_count].track) == 2;
        }
        if (f != NULL) {
            fclose(f);
        }
        f_log("music: %d missions have a track", track_count);
    }
    return track_count > 0;
}
void f_music_level(const char* name) {
    int track = 0;
    if (name != NULL && atomic_load(&volume) > 0 && f_music_there()) {
        for (int i = 0; i < track_count; i++) {
            track = strcasecmp(tracks[i].level, name) == 0 ? tracks[i].track : track;
        }
    }
    atomic_store(&wanted, track);
}
void f_music_volume(int v) {
    atomic_store(&volume, v < 0 ? 0 : v > 10 ? 10 : v);
}

// ---- The task ----
static void silence(void) {
    atomic_store(&track_rate, 0);
    while (atomic_load(&taking)) {
        f_host_sleep_ms(1);
    }
    atomic_store(&tail, atomic_load(&head));
}
static void close_track(void) {
    silence();
    decoder = NULL;  // all of it is in the arena
    if (file >= 0) {
        close(file);
    }
    file = -1;
}
// One more piece behind what is left. False: the file is at its end, or a packet is longer than there is room
static bool more(void) {
    if (left > REST) {
        return false;
    }
    memmove(m->in + REST - left, from, (size_t)left);
    from            = m->in + REST - left;
    const int64_t t = f_host_us();
    const int     n = (int)read(file, m->in + REST, PIECE);
    stats.read_us  += (uint32_t)(f_host_us() - t);
    if (n <= 0) {
        return false;
    }
    left        += n;
    stats.bytes += (uint32_t)n;
    return true;
}
static bool open_track(int track) {
    char name[24], path[200];
    snprintf(name, sizeof(name), "track%02d.ogg", track);
    path_of(path, sizeof(path), name);
    file = open(path, O_RDONLY);
    from = m->in + REST;
    left = 0;
    int error = VORBIS_need_more_data;
    while (file >= 0 && error == VORBIS_need_more_data && more()) {
        const stb_vorbis_alloc arena = {m->arena, ARENA};
        int                    used  = 0;
        decoder = stb_vorbis_open_pushdata(from, left, &used, &error, &arena);
        if (decoder != NULL) {
            from += used, left -= used;
            fresh = true;
            atomic_store(&track_rate, stb_vorbis_get_info(decoder).sample_rate);
            return true;
        }
    }
    f_log("music: %s does not play (%s, error %d)", path, file < 0 ? "not there" : "read", error);
    return false;
}
static int16_t sample(float x) {
    const int v = (int)(x * 32767);
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}
static bool step(void) {
    const int track = atomic_load(&volume) > 0 ? atomic_load(&wanted) : 0;
    if (track != playing) {
        close_track();
        playing = stats.track = track;
        if (track == 0) {
            free(m);
            m = NULL;
        } else if ((m == NULL && (m = aligned_alloc(128, (sizeof(*m) + 127) & ~(size_t)127)) == NULL) || !open_track(track)) {
            close_track();  // silent until another track is asked for
        }
        return true;
    }
    if (decoder == NULL || RING - (atomic_load(&head) - atomic_load(&tail)) < 4096) {
        return false;
    }
    float** out;
    int     channels, frames;
    const int used = stb_vorbis_decode_frame_pushdata(decoder, from, left, &channels, &out, &frames);
    from += used, left -= used;
    if (used == 0 && !more()) {  // the end: from the start again
        const bool bad = fresh;
        close(file);
        file = -1, decoder = NULL;
        if (bad || !open_track(track)) {
            close_track();
        }
        return true;
    }
    if (frames > 0) {
        fresh            = false;
        unsigned     at  = atomic_load(&head);
        const float *l   = out[0], *r = out[channels > 1 ? 1 : 0];
        for (int i = 0; i < frames; i++, at++) {
            m->ring[at % RING * 2]     = sample(l[i]);
            m->ring[at % RING * 2 + 1] = sample(r[i]);
        }
        atomic_store(&head, at);
    }
    return true;
}
bool f_music_step(void) {
    const int64_t  t  = f_host_us();
    const bool     r  = step();
    const uint32_t us = (uint32_t)(f_host_us() - t);
    if (r) {
        stats.steps++;
        stats.step_us        += us;
        stats.longest_step_us = us > stats.longest_step_us ? us : stats.longest_step_us;
    }
    return r;
}

// ---- The speaker's task ----
void f_music_mix(int32_t* sum, int frames, unsigned rate) {
    static unsigned part;  // 16 bits between two frames of the ring
    static bool     flows;
    atomic_store(&taking, true);
    const unsigned hz = atomic_load(&track_rate);
    if (hz != 0) {
        const unsigned step = (unsigned)(((uint64_t)hz << 16) / rate);
        const int      gain = atomic_load(&volume) * 13;  // at 10 half of the loudest: the effects need the rest
        unsigned       at   = atomic_load(&tail);
        const unsigned have = atomic_load(&head) - at, need = (unsigned)(((uint64_t)step * (unsigned)frames + part) >> 16) + 2;
        if (have >= (flows ? need : 4096)) {
            const int16_t* ring = m->ring;
            for (int i = 0; i < frames; i++) {
                const int16_t *a = ring + at % RING * 2, *b = ring + (at + 1) % RING * 2;
                const int      k = (int)(part >> 1);
                sum[i * 2]      += (a[0] + ((b[0] - a[0]) * k >> 15)) * gain >> 8;
                sum[i * 2 + 1]  += (a[1] + ((b[1] - a[1]) * k >> 15)) * gain >> 8;
                part            += step;
                at              += part >> 16;
                part            &= 0xffff;
            }
            atomic_store(&tail, at);
            flows = true;
        } else {  // wait until there is enough for some time
            stats.gaps += flows;
            flows       = false;
        }
    } else {
        flows = false;
    }
    atomic_store(&taking, false);
}
void f_music_stats(f_music_stats_t* to) {
    *to                   = stats;
    stats.longest_step_us = 0;
}
