// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
// In place of Lua (settings), ENet (network), the list of games and OpenAL.
#include "main.h"
#include "sound.h"
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

// ---- Settings: every answer is the engine's own standard value, HOST_CFG_<name> in the environment comes first ----
static const char* set(const char* n) { char b[80]; snprintf(b, sizeof b, "HOST_CFG_%s", n); return getenv(b); }
int lua_init(void) { return 0; }
void lua_shutdown(void) {}
int config_save(void) { return 0; }
int config_get_int(const char* n, int d) { const char* s = set(n); return s ? atoi(s) : d; }
int config_get_bool(const char* n, int d) { return config_get_int(n, d); }
float config_get_float(const char* n, float d) { const char* s = set(n); return s ? atof(s) : d; }
void config_get_strncpy(char* to, size_t size, const char* n, char* d) { const char* s = set(n); if (!s) s = d; if (s) { strncpy(to, s, size); to[size - 1] = 0; } }
void config_set_int(const char* n, int v) {}
void config_set_bool(const char* n, int v) {}
void config_set_float(const char* n, float v) {}
void config_set_str(const char* n, char* s) {}
void config_set_strn(const char* n, char* s, size_t l) {}

// ---- No network ----
network_state_t network_state;
network_return_t network_setup(char* n, int p) { return NETWORK_OK; }
int network_join(char* a, int p) { return 0; }
void network_host() {}
void network_pump() {}
void network_cleanup() {}
void network_set_player_name(char* n) {}
void network_send(network_player_t* p, void* d, int s, network_flags_t f, int c) {}
void network_broadcast(void* d, int s, network_flags_t f, int c) {}
void send_tracker_update(char* h, int p) {}
void send_tracker_finished(char* h, int p) {}
void games_update(void) {}
int games_length(void) { return 0; }
int games_index_at(char* n) { return 0; }
const char* games_port_at(int i) { return ""; }
const char* games_name_at(int i) { return ""; }
const char* games_ip_at(int i) { return ""; }

// ---- Sound that is only counted: files, bytes, how long each voice would play ----
struct sound_buffer_t { int bytes, rate, bits, channels; };
struct sound_source_t { sound_buffer_t* b; int playing, loop; uint32_t end; float pitch; struct sound_source_t *next, *prev; };
static sound_source_t first;
int snd_voices, snd_voices_most, snd_files;
size_t snd_bytes;
bool sound_init(void) { return true; }
void sound_destroy(void) {}
bool sound_listener_position(float x, float y, float z) { return true; }
bool sound_listener_velocity(float x, float y, float z) { return true; }
bool sound_listener_orientation(float a, float b, float c, float d, float e, float f) { return true; }
sound_buffer_t* sound_load(char* file) {
    FILE* f = file_open(file, "rb");
    uint8_t h[4096] = {0};
    if (!f) return NULL;
    size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    if (n < 44 || memcmp(h, "RIFF", 4)) return NULL;
    sound_buffer_t* b = calloc(1, sizeof *b);
    for (size_t p = 12; p + 8 < n;) {
        uint32_t len; memcpy(&len, h + p + 4, 4);
        if (!memcmp(h + p, "fmt ", 4)) { b->channels = h[p + 10]; memcpy(&b->rate, h + p + 12, 4); b->bits = h[p + 22]; }
        if (!memcmp(h + p, "data", 4)) { b->bytes = len; break; }
        p += 8 + len + (len & 1);
    }
    if (getenv("HOST_SNDLOG")) fprintf(stderr, "SND %s %d bytes %d Hz %d bit %d ch\n", file, b->bytes, b->rate, b->bits, b->channels);
    ++snd_files; snd_bytes += b->bytes;
    return b;
}
sound_source_t* sound_source(sound_buffer_t* b) { sound_source_t* s = calloc(1, sizeof *s); s->b = b; s->pitch = 1; s->next = first.next; s->prev = &first; if (s->next) s->next->prev = s; first.next = s; return s; }
bool sound_is_playing(sound_source_t* s) { if (s && s->playing && !s->loop && host_ms >= s->end) s->playing = 0; return s && s->playing; }
static void play(sound_source_t* s, int loop) {
    if (!s) return;
    int bps = s->b->rate * s->b->channels * s->b->bits / 8;
    s->playing = 1; s->loop = loop; s->end = host_ms + (bps ? s->b->bytes * 1000ll / bps : 0);
    snd_voices = 0;
    for (sound_source_t* k = first.next; k; k = k->next) snd_voices += sound_is_playing(k);
    if (snd_voices > snd_voices_most) snd_voices_most = snd_voices;
}
void sound_play(sound_source_t* s) { play(s, 0); }
void sound_play_looping(sound_source_t* s) { play(s, 1); }
void sound_stop(sound_source_t* s) { if (s) s->playing = 0; }
void sound_release_source(sound_source_t* s) { if (!s) return; s->prev->next = s->next; if (s->next) s->next->prev = s->prev; free(s); }
void sound_release_buffer(sound_buffer_t* b) { if (b) { --snd_files; snd_bytes -= b->bytes; free(b); } }
void sound_set_pitch(sound_source_t* s, float f) {}
void sound_volume(sound_source_t* s, long v) {}
void sound_pan(sound_source_t* s, long p) {}
void sound_position(sound_source_t* s, float x, float y, float z, float a, float b) {}
