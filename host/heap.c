// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
// Counts what the engine holds in the heap (-Wl,--wrap=malloc,...); not built with the address checks.
#include <malloc.h>
#include <stddef.h>
size_t mem_now, mem_most;
#ifndef HOST_ASAN
#include <stdint.h>
#include <stdio.h>
// Each block has its size and its caller in front, so heap_report() says who holds what
typedef struct { uint32_t size, from, magic, pad; } Head;
void *__real_calloc(size_t, size_t), __real_free(void*);
static struct { uint32_t from; int blocks; size_t bytes; } who[4096];
static unsigned slot(uint32_t from) { unsigned k = from % 4096; while (who[k].from && who[k].from != from) k = (k + 1) % 4096; who[k].from = from; return k; }
static void* take(size_t n, uint32_t from) {
    Head* h = __real_calloc(1, n + sizeof *h);
    if (!h) return NULL;
    h->size = n; h->from = from; h->magic = 0x4b4c4f42;
    unsigned k = slot(from); ++who[k].blocks; who[k].bytes += n;
    mem_now += (n + 11) & ~7u; if (mem_now > mem_most) mem_most = mem_now;  // the badge's heap: 4 bytes and rounding to 8
    return h + 1;
}
void __wrap_free(void* p) {
    if (!p) return;
    Head* h = (Head*)p - 1;
    if (h->magic != 0x4b4c4f42) { __real_free(p); return; }  // from the C library itself
    unsigned k = slot(h->from); --who[k].blocks; who[k].bytes -= h->size;
    mem_now -= (h->size + 11) & ~7u; h->magic = 0;
    __real_free(h);
}
void* __wrap_malloc(size_t n) { return take(n, (uint32_t)__builtin_return_address(0)); }
void* __wrap_calloc(size_t a, size_t b) { return take(a * b, (uint32_t)__builtin_return_address(0)); }
void* __wrap_realloc(void* p, size_t n) {
    void* q = take(n, (uint32_t)__builtin_return_address(0));
    if (p && q) { size_t o = ((Head*)p - 1)->size; __builtin_memcpy(q, p, o < n ? o : n); __wrap_free(p); }
    return q;
}
void heap_report(void) { for (int i = 0; i < 4096; ++i) if (who[i].bytes) fprintf(stderr, "HEAP %08x %d %zu\n", who[i].from, who[i].blocks, who[i].bytes); }
#else
void heap_report(void) {}
#endif
