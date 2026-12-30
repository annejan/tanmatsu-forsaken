// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// port/f_pack.c against the folder that tools/mkpack.py packed: the same bytes at random places, many files open at
// once, from two threads. tests/run.sh makes the folder.
#include <dirent.h>
#include <pthread.h>
#include <stdarg.h>
#include <time.h>

#include "../components/forsaken/port/f_pack.c"

int64_t f_host_us(void) { return 0; }
void    f_host_progress(void) {}
void    f_log(const char* format, ...) {}
#define CHECK(x) ((x) ? (void)0 : (fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x), exit(1)))
static char names[64][64];
static int  name_count;

static void* reader(void* arg) {
    unsigned seed = (unsigned)(size_t)arg;
    FILE *   a[12] = {0}, *b[12] = {0};
    long     sizes[12];
    for (int i = 0; i < 60000; i++) {
        const int k = rand_r(&seed) % 12;
        if (a[k] == NULL || rand_r(&seed) % 20 == 0) {
            if (a[k] != NULL) CHECK(fclose(a[k]) == 0), fclose(b[k]);
            char upper[64];
            const char* n = names[rand_r(&seed) % name_count];
            for (int c = 0; (upper[c] = n[c]) != 0; c++) if (seed & 64 && c > 4 && n[c] >= 'a' && n[c] <= 'z') upper[c] -= 32;
            a[k] = f_pack_open(upper, "rb"), b[k] = fopen(n, "rb");
            CHECK(a[k] != NULL && b[k] != NULL && (sizes[k] = f_pack_size(n)) >= 0);
        }
        if (rand_r(&seed) % 3 == 0) {
            const int from = rand_r(&seed) % 3, by = from == SEEK_SET ? rand_r(&seed) % 9000 : from == SEEK_END ? -(rand_r(&seed) % 9000) : rand_r(&seed) % 600 - 300;
            const long was = ftell(b[k]);
            const long size = sizes[k], to = from == SEEK_SET ? by : from == SEEK_CUR ? was + by : size + by;
            if (to >= 0 && to <= size) CHECK(fseek(a[k], by, from) == 0 && fseek(b[k], by, from) == 0);
        }
        uint8_t      x[5000], y[5000];
        const size_t n = rand_r(&seed) % 5000, p = fread(x, 1, n, a[k]), q = fread(y, 1, n, b[k]);
        CHECK(p == q && !memcmp(x, y, p) && ftell(a[k]) == ftell(b[k]) && !feof(a[k]) == !feof(b[k]));
    }
    for (int k = 0; k < 12; k++) if (a[k] != NULL) fclose(a[k]), fclose(b[k]);
    return NULL;
}

// Files outside the pack go to the card in pieces of 16 kB: the same as with stdio, in both directions
static void disk(void) {
    unsigned seed = 7;
    static uint8_t x[40000], y[40000];
    for (int round = 0; round < 40; round++) {
        FILE *a = f_pack_open("one.bin", "wb"), *b = fopen("two.bin", "wb");
        CHECK(a != NULL && b != NULL);
        for (int i = 0; i < round * 4; i++) {
            const size_t n = rand_r(&seed) % (i % 5 ? 90 : 40000);
            for (size_t k = 0; k < n; k++) x[k] = (uint8_t)rand_r(&seed);
            CHECK(fwrite(x, 1, n, a) == n && fwrite(x, 1, n, b) == n && ftell(a) == ftell(b));
            if (rand_r(&seed) % 9 == 0) {
                const long to = rand_r(&seed) % (ftell(b) + 1);
                CHECK(fseek(a, to, SEEK_SET) == 0 && fseek(b, to, SEEK_SET) == 0);
            }
        }
        CHECK(fclose(a) == 0 && fclose(b) == 0);
        a = f_pack_open("one.bin", "rb"), b = fopen("two.bin", "rb");
        for (int i = 0; i < 200; i++) {
            const size_t n = rand_r(&seed) % (i % 5 ? 90 : 40000), p = fread(x, 1, n, a), q = fread(y, 1, n, b);
            CHECK(p == q && !memcmp(x, y, p) && ftell(a) == ftell(b));
            if (rand_r(&seed) % 9 == 0) {
                const long to = -(long)(rand_r(&seed) % (ftell(b) + 1));
                CHECK(fseek(a, to, SEEK_CUR) == 0 && fseek(b, to, SEEK_CUR) == 0 && ftell(a) == ftell(b));
            }
        }
        fclose(a), fclose(b);
    }
    FILE* f = f_pack_open("/dev/full", "wb");
    CHECK(f != NULL && fwrite(x, 1, 100, f) == 100 && fclose(f) != 0);  // a full card is not silent
}

int main(int argc, char** argv) {
    CHECK(f_pack_size("data/a/x.mx") == -2);
    CHECK(!f_pack_start("nowhere") && !f_pack_start("bad"));
    CHECK(f_pack_start(""));
    for (int i = 0; i < 40; i++) snprintf(names[name_count++], 64, "data/%s/f%d.mx", i % 3 ? "a" : "b", i);
    CHECK(f_pack_open("data/a/none.mx", "rb") == NULL && f_pack_size("data/a/none.mx") == -1);
    CHECK(f_pack_size("/sd/forsaken/DATA/a/f1.mx") == -2 && f_pack_size("/sd/forsaken/data/a/F1.mx") > 0 && f_pack_size("mydata/a/f1.mx") == -2);
    FILE* f = f_pack_open("other.txt", "w");  // outside: an ordinary file
    CHECK(f != NULL && fputs("x", f) >= 0 && fclose(f) == 0 && f_pack_size("other.txt") == -2);
    disk();
    pthread_t t;
    pthread_create(&t, NULL, reader, (void*)1);
    reader((void*)2);
    pthread_join(t, NULL);
    printf("pack: %u files opened, %u read, all good\n", (unsigned)stats.opens, (unsigned)stats.reads);
    for (int i = 0; i < KEPT; i++) if (kept[i] != NULL) let_go(kept[i]);
    return 0;
}
