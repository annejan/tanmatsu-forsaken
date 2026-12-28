// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// port/f_sound.c with three real threads, as on the badge: the game starts, changes, stops and frees sounds at random
// and ends all of them now and then, while the speaker asks for blocks and the files' task reads. tests/run.sh
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "../components/forsaken/port/f_sound.c"
void f_music_mix(int32_t* sum, int frames, unsigned rate) {}
FILE* f_pack_open(const char* path, const char* mode) { return fopen(path, mode); }

int                    sound_minimum_volume;
static pthread_mutex_t mutex;
static sem_t           files;
static void (*speaker)(int16_t*, int);
static void (*work_now)(void);
static volatile bool over;
int64_t  f_host_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000ll + t.tv_nsec / 1000; }
uint32_t f_host_ms(void) { return (uint32_t)(f_host_us() / 1000); }
void     f_host_sleep_ms(int n) { usleep(n * 100); }
void*    f_host_fast_memory(size_t n) { return calloc(1, n); }
void     f_host_memory(f_memory_t* m) { memset(m, 0, sizeof(*m)); }
void     f_log(const char* format, ...) {}
char*    convert_path(char* s) { return s; }
#define CHECK(x) ((x) ? (void)0 : (fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x), abort()))
void f_host_sound_lock(bool on) { CHECK((on ? pthread_mutex_lock(&mutex) : pthread_mutex_unlock(&mutex)) == 0); }
void f_host_sound_work(void (*work)(void)) { work_now = work; sem_post(&files); }
static void* speaker_main(void* a) { int16_t out[1024]; while (!over) speaker(out, 512); return a; }
static void* files_main(void* a) { for (;;) { sem_wait(&files); if (over) return a; work_now(); } }
bool f_host_sound(void (*fill)(int16_t*, int)) { speaker = fill; return true; }

int main(void) {
    pthread_mutexattr_t kind;
    pthread_mutexattr_init(&kind), pthread_mutexattr_settype(&kind, PTHREAD_MUTEX_ERRORCHECK), pthread_mutex_init(&mutex, &kind);
    sem_init(&files, 0, 0);
    char name[30][24];
    for (int i = 0; i < 30; i++) {  // the last two are not there
        const unsigned n = 2000 + rand() % 200000, h[] = {0x46464952, 0, 0x45564157, 0x20746d66, 16, 0x10001, 22050, 44100, 0x100002, 0x61746164, n * 2};
        snprintf(name[i], sizeof(name[i]), "s%d.wav", i);
        if (i < 28) { FILE* f = fopen(name[i], "wb"); fwrite(h, 4, 11, f); for (unsigned k = 0; k < n; k++) fputc(k, f), fputc(k >> 3, f); fclose(f); } else unlink(name[i]);
    }
    pthread_t a, b;
    CHECK(sound_init());
    pthread_create(&a, NULL, speaker_main, NULL), pthread_create(&b, NULL, files_main, NULL);
    sound_source_t* s[48] = {0};
    const int64_t end = f_host_us() + 15000000;
    unsigned rounds = 0;
    for (; f_host_us() < end; rounds++) {
        const int i = rand() % 48;
        if (s[i] == NULL) { s[i] = sound_source(sound_load(name[rand() % 30])); continue; }
        switch (rand() % 9) {
            case 0: sound_release_source(s[i]), s[i] = NULL; break;
            case 1: sound_stop(s[i]); break;
            case 2: case 3: sound_play(s[i]); break;
            case 4: sound_play_looping(s[i]); break;
            case 5: sound_volume(s[i], -(rand() % 3400)); break;
            case 6: sound_pan(s[i], rand() % 20001 - 10000); break;
            case 7: sound_set_pitch(s[i], (rand() % 300 + 20) / 100.0f); break;
            default: sound_is_playing(s[i]), usleep(rand() % 200);
        }
        if (rand() % 20000 == 0) {
            for (int k = 0; k < 48; k++) sound_release_source(s[k]), s[k] = NULL;
            sound_destroy();
            CHECK(buffers == NULL && bytes == 0 && list.next == &list);
        }
    }
    for (int k = 0; k < 48; k++) sound_release_source(s[k]);
    sound_destroy();
    over = true, sem_post(&files);
    pthread_join(a, NULL), pthread_join(b, NULL);
    printf("sound, three threads: %u rounds, %u plays, %u files read, %u thrown out, all good\n", rounds, stats.plays, stats.loads, stats.thrown_out);
    return 0;
}
