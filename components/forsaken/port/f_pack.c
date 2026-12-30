// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// data.fpk, little endian: "FPK1", number of files, bytes of this head; then for each file, sorted: a hash of its name
// (small letters, from "data/" on), its place and its size. Each file begins at a multiple of 512, a sector of the card.
#include "f_pack.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "f_host.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#define ROOM(n) heap_caps_aligned_alloc(128, n, MALLOC_CAP_SPIRAM)  // aligned_alloc() may take internal RAM
#else
#define ROOM(n) aligned_alloc(128, (n + 127) / 128 * 128)
#endif

#define SECTOR 512
#define KEPT   16           // small files that stay in memory: some are opened thirty times in one load
#define SMALL  (16 * 1024)

typedef struct { uint32_t name, at, size; } entry_t;
typedef struct {
    const entry_t* e;
    uint8_t*       data;
    int            users;
    uint32_t       used;
} open_t;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int             file = -1;
static entry_t*        entries;
static uint32_t        count, clock_;
static open_t*         kept[KEPT];
static f_pack_stats_t  stats;

static uint32_t hash_of(const char* s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) {
        h = (h ^ (uint8_t)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s == '\\' ? '/' : *s)) * 16777619u;
    }
    return h;
}

// To a buffer and from a place that the card's driver can use without a copy
static uint8_t* read_at(uint32_t at, uint32_t size) {
    const uint32_t whole = (size + SECTOR - 1) / SECTOR * SECTOR;
    uint8_t*       d     = ROOM(whole + !whole * SECTOR);
    if (d == NULL || lseek(file, at, SEEK_SET) != (off_t)at) {
        free(d);
        return NULL;
    }
    for (uint32_t have = 0; have < size;) {
        f_host_progress();
        const int n = read(file, d + have, whole - have);
        if (n <= 0) {
            free(d);
            return NULL;
        }
        have += n;
    }
    return d;
}

bool f_pack_start(const char* folder) {
    char path[300];
    snprintf(path, sizeof(path), "%s%sdata.fpk", folder, *folder ? "/" : "");
    if (file >= 0) {
        return true;
    }
    if ((file = open(path, O_RDONLY)) < 0) {
        return false;
    }
    uint32_t* head = (uint32_t*)read_at(0, SECTOR);
    if (head != NULL && !memcmp(head, "FPK1", 4) && head[1] > 0 && head[1] < 100000 && head[2] == 12 + head[1] * sizeof(entry_t)) {
        uint8_t* all = read_at(0, head[2]);
        if (all != NULL) {
            count   = head[1];
            entries = (entry_t*)(all + 12);
        }
    }
    free(head);
    if (entries == NULL) {
        f_log("%s is not a file of tools/mkpack.py", path);
        close(file);
        file = -1;
        return false;
    }
    f_log("%s: %u files", path, (unsigned)count);
    return true;
}

static const entry_t* find(const char* path) {
    const uint32_t h  = hash_of(path);
    uint32_t       lo = 0, hi = count;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (entries[mid].name < h) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < count && entries[lo].name == h ? &entries[lo] : NULL;
}

// "data/..." of a path in the game's folder; NULL: not the pack's business
static const char* inside(const char* path) {
    const char* p = file >= 0 ? strstr(path, "data/") : NULL;
    return p != NULL && (p == path || p[-1] == '/') ? p : NULL;
}

int f_pack_size(const char* path) {
    const char* p = inside(path);
    if (p == NULL) {
        return -2;
    }
    const entry_t* e = find(p);
    return e != NULL ? (int)e->size : -1;
}

static void let_go(open_t* o) {
    if (--o->users == 0) {
        free(o->data);
        free(o);
    }
}

// ---- A FILE that reads from memory ----
typedef struct { open_t* o; uint32_t at; } reader_t;
#ifdef __linux__
static ssize_t reader_read(void* c, char* to, size_t n) {
#else
static int reader_read(void* c, char* to, int n) {
#endif
    reader_t*      r    = c;
    const uint32_t left = r->o->e->size - r->at;
    n                   = (uint32_t)n < left ? n : left;
    memcpy(to, r->o->data + r->at, n);
    r->at += n;
    return n;
}
static bool seek_to(reader_t* r, long long to, int from) {
    to += from == SEEK_SET ? 0 : from == SEEK_CUR ? r->at : r->o->e->size;
    if (to < 0 || to > r->o->e->size) {
        return false;
    }
    r->at = (uint32_t)to;
    return true;
}
static int reader_close(void* c) {
    reader_t* r = c;
    pthread_mutex_lock(&lock);
    let_go(r->o);
    pthread_mutex_unlock(&lock);
    free(r);
    return 0;
}
#ifdef __linux__
static int reader_seek(void* c, off64_t* to, int from) {
    reader_t* r = c;
    if (!seek_to(r, *to, from)) {
        return -1;
    }
    *to = r->at;
    return 0;
}
static FILE* as_file(reader_t* r) {
    return fopencookie(r, "rb", (cookie_io_functions_t){.read = reader_read, .seek = reader_seek, .close = reader_close});
}
#else
#ifdef __PICOLIBC__
typedef __off_t place_t;
#else
typedef fpos_t place_t;
#endif
static place_t reader_seek(void* c, place_t to, int from) {
    reader_t* r = c;
    return seek_to(r, to, from) ? (place_t)r->at : (place_t)-1;
}
static FILE* as_file(reader_t* r) { return funopen(r, reader_read, NULL, reader_seek, reader_close); }
#endif

// Under the lock
static open_t* load(const entry_t* e) {
    int oldest = 0;
    for (int i = 0; i < KEPT; i++) {
        if (kept[i] != NULL && kept[i]->e == e) {
            kept[i]->used = ++clock_;
            kept[i]->users++;
            return kept[i];
        }
        if (kept[oldest] != NULL && (kept[i] == NULL || kept[i]->used < kept[oldest]->used)) {
            oldest = i;
        }
    }
    const int64_t t = f_host_us();
    open_t*       o = calloc(1, sizeof(*o));
    if (o == NULL || (o->data = read_at(e->at, e->size)) == NULL) {
        f_log("cannot read %u bytes at %u of data.fpk", (unsigned)e->size, (unsigned)e->at);
        free(o);
        return NULL;
    }
    stats.reads++;
    stats.bytes   += e->size;
    stats.read_us += (uint32_t)(f_host_us() - t);
    o->e     = e;
    o->users = 1;
    if (e->size <= SMALL) {
        if (kept[oldest] != NULL) {
            let_go(kept[oldest]);
        }
        o->used      = ++clock_;
        o->users++;
        kept[oldest] = o;
    }
    return o;
}

// ---- Files on the card itself: saved games, pilots, settings ----
// In pieces of 16 kB. A file of fopen() has a buffer of CONFIG_FATFS_VFS_FSTAT_BLKSIZE, 8192 bytes in this app: a saved game
// of 400 kB is about 50 writes that way and 25 this way. One of funopen(), as here, has 128 bytes that go to disk_write(), so to
// memory. That small buffer often fills to its last byte, where picolibc 1.8.10 writes one byte too far
// (the port kit has the repair: CONFIG_TPK_PICOLIBC_FIX).
#define PIECE (16 * 1024)
typedef struct {
    int      fd;
    bool     writes, bad;
    uint32_t at, have;  // in the piece; for a file that is written at is the end
    uint8_t* piece;
    uint32_t bytes;
    int64_t  since;
} disk_t;
static bool disk_out(disk_t* d) {
    for (uint32_t done = 0; done < d->at && !d->bad;) {
        f_host_progress();
        const int n = write(d->fd, d->piece + done, d->at - done);
        d->bad      = n <= 0;
        done       += d->bad ? 0 : (uint32_t)n;
    }
    d->bytes += d->at;
    d->at     = 0;
    return !d->bad;
}
#ifdef __linux__
static ssize_t disk_write(void* c, const char* from, size_t n) {
#else
static int disk_write(void* c, const char* from, int n) {
#endif
    disk_t* d = c;
    for (uint32_t done = 0; done < (uint32_t)n;) {
        const uint32_t room = PIECE - d->at, k = (uint32_t)n - done < room ? (uint32_t)n - done : room;
        memcpy(d->piece + d->at, from + done, k);
        d->at += k;
        done  += k;
        if (d->at == PIECE && !disk_out(d)) {
            return -1;
        }
    }
    return n;
}
#ifdef __linux__
static ssize_t disk_read(void* c, char* to, size_t n) {
#else
static int disk_read(void* c, char* to, int n) {
#endif
    disk_t* d = c;
    if (d->at == d->have) {
        f_host_progress();
        const int got = read(d->fd, d->piece, PIECE);
        if (got < 0) {
            return -1;
        }
        d->at = 0, d->have = (uint32_t)got;
    }
    const uint32_t left = d->have - d->at;
    n                   = (uint32_t)n < left ? n : left;
    memcpy(to, d->piece + d->at, n);
    d->at += n;
    return n;
}
static long long disk_to(disk_t* d, long long to, int from) {
    if (d->writes) {
        if (!disk_out(d)) {
            return -1;
        }
    } else {
        to     -= from == SEEK_CUR ? d->have - d->at : 0;
        d->at   = d->have = 0;
    }
    return lseek(d->fd, (off_t)to, from);
}
static int disk_close(void* c) {
    disk_t* d    = c;
    bool    good = !d->writes || disk_out(d);
    good         = close(d->fd) == 0 && good;
    if (d->writes) {
        f_log("a file written: %u bytes in %d ms%s", (unsigned)d->bytes, (int)((f_host_us() - d->since) / 1000), good ? "" : ", FAILED");
    }
    free(d->piece);
    free(d);
    return good ? 0 : -1;
}
#ifdef __linux__
static int disk_seek(void* c, off64_t* to, int from) {
    *to = disk_to(c, *to, from);
    return *to < 0 ? -1 : 0;
}
static FILE* disk_file(disk_t* d) {
    return fopencookie(d, d->writes ? "wb" : "rb",
                       (cookie_io_functions_t){.read = d->writes ? NULL : disk_read, .write = d->writes ? disk_write : NULL, .seek = disk_seek, .close = disk_close});
}
#else
static place_t disk_seek(void* c, place_t to, int from) { return (place_t)disk_to(c, to, from); }
static FILE* disk_file(disk_t* d) { return funopen(d, d->writes ? NULL : disk_read, d->writes ? disk_write : NULL, disk_seek, disk_close); }
#endif
static FILE* disk_open(const char* path, bool writes) {
    disk_t* d = calloc(1, sizeof(*d));
    FILE*   f = NULL;
    if (d == NULL || (d->piece = ROOM(PIECE)) == NULL) {
        free(d);
        return fopen(path, writes ? "wb" : "rb");
    }
    d->writes = writes;
    d->since  = f_host_us();
    d->fd     = writes ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666) : open(path, O_RDONLY);
    if (d->fd >= 0 && (f = disk_file(d)) == NULL) {
        close(d->fd);
    }
    if (f == NULL) {
        free(d->piece);
        free(d);
    }
    return f;
}

FILE* f_pack_open(const char* path, const char* mode) {
    const char* p = mode[0] == 'r' && strchr(mode, '+') == NULL ? inside(path) : NULL;
    if (p == NULL) {
        const bool plain = !strcmp(mode, "r") || !strcmp(mode, "rb") || !strcmp(mode, "w") || !strcmp(mode, "wb");
        return plain ? disk_open(path, mode[0] == 'w') : fopen(path, mode);
    }
    const entry_t* e = find(p);
    FILE*          f = NULL;
    pthread_mutex_lock(&lock);
    stats.opens++;
    stats.missing += e == NULL;
    open_t* o = e != NULL ? load(e) : NULL;
    pthread_mutex_unlock(&lock);
    if (o == NULL) {
        return NULL;
    }
    reader_t* r = malloc(sizeof(*r));
    if (r != NULL) {
        *r = (reader_t){o, 0};
        f  = as_file(r);
    }
    if (f == NULL) {
        free(r);
        pthread_mutex_lock(&lock);
        let_go(o);
        pthread_mutex_unlock(&lock);
    }
    return f;
}

void f_pack_stats(f_pack_stats_t* to) {
    pthread_mutex_lock(&lock);
    *to = stats;
    pthread_mutex_unlock(&lock);
}
