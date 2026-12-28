// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
// The few calls that the badge's C library does not have
#ifdef __riscv
#include <glob.h>
#include <sys/stat.h>
#include <sys/timeb.h>
#include <sys/time.h>
int access(const char* p, int m) { struct stat s; return stat(p, &s); }
int ftime(struct timeb* t) { struct timeval v; gettimeofday(&v, 0); t->time = v.tv_sec; t->millitm = v.tv_usec / 1000; return 0; }
int glob(const char* p, int f, int (*e)(const char*, int), glob_t* g) { g->gl_pathc = 0; g->gl_pathv = 0; return GLOB_NOMATCH; }
void globfree(glob_t* g) {}
#include <stdio.h>
#include <string.h>
char* host_getenv(const char* name) {
    static char text[2048]; static int size = -1;
    if (size < 0) { FILE* f = fopen("host.env", "r"); size = f ? fread(text, 1, sizeof text - 1, f) : 0; if (f) fclose(f); for (int i = 0; i < size; ++i) if (text[i] == '\n') text[i] = 0; }
    const int n = strlen(name);
    for (int i = 0; i < size; i += strlen(text + i) + 1) if (!strncmp(text + i, name, n) && text[i + n] == '=') return text + i + n + 1;
    return 0;
}
#endif
