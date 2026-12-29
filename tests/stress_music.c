// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// port/f_music.c with three threads, as on the badge, in a folder that tests/run.sh made: a tone of 1 s, one of 3 s at 44100 Hz
// with one channel, a file that is cut off, noise and a file that is not there. First the 1 s track must go on without a gap.
#include <pthread.h>
#include <time.h>

#include "../components/forsaken/port/f_music.c"
#define CHECK(x) ((x) ? (void)0 : (fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x), abort()))
const char* f_host_music_dir(void) { return ""; }
int64_t f_host_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000ll + t.tv_nsec / 1000; }
void    f_host_sleep_ms(int n) { usleep(n * 100); }
void    f_log(const char* format, ...) {}
static atomic_bool over;
static void* decode(void* a) {
    while (!over) {
        if (!f_music_step()) {
            usleep(200);
        }
    }
    return NULL;
}
static void* speak(void* a) {
    static int32_t sum[1024];
    while (!over) {
        memset(sum, 0, sizeof(sum));
        f_music_mix(sum, 512, 44106);
        for (int i = 0; i < 1024; i++) {
            CHECK(abs(sum[i]) <= 32768);
        }
        usleep(100);
    }
    return NULL;
}
int main(void) {
    static int32_t sum[1024];
    CHECK(f_music_there());
    f_music_volume(10);
    f_music_level("SHORT");
    for (int i = 0; i < 700; i++) {  // 8 s: eight times the end
        while (f_music_step()) {
        }
        memset(sum, 0, sizeof(sum));
        f_music_mix(sum, 512, 44100);
        double loud = 0;
        for (int k = 0; k < 1024; k++) {
            loud += (double)sum[k] * sum[k];
        }
        CHECK(loud / 1024 > 1000.0 * 1000);
    }
    f_music_stats_t s;
    f_music_stats(&s);
    CHECK(s.gaps == 0 && s.track == 1);
    f_music_volume(0);
    f_music_level("short");
    while (f_music_step()) {
    }
    CHECK(m == NULL);
    pthread_t a, b;
    pthread_create(&a, NULL, decode, NULL);
    pthread_create(&b, NULL, speak, NULL);
    static const char* const names[] = {"short", "one", "cut", "noise", "gone", "other", NULL};
    srand(5);
    for (int i = 0; i < 3000; i++) {
        f_music_volume(rand() % 4 ? rand() % 11 : 0);
        f_music_level(names[rand() % 7]);
        usleep(rand() % 3000);
    }
    over = true;
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    f_music_stats(&s);
    fprintf(stderr, "stress_music: %u steps, %u kB, good\n", (unsigned)s.steps, (unsigned)(s.bytes / 1000));
}
