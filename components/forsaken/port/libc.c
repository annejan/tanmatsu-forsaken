// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the badge's C library lacks. The engine's file.c is compiled with -Dglob=f_glob -Dglobfree=f_globfree.
#include <dirent.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef ESP_PLATFORM
#include <sys/time.h>
#include <sys/timeb.h>
int ftime(struct timeb* t) {
    struct timeval v;
    gettimeofday(&v, NULL);
    t->time    = v.tv_sec;
    t->millitm = v.tv_usec / 1000;
    return 0;
}
#endif

static int by_name(const void* a, const void* b) {
    return strcasecmp(*(char* const*)a, *(char* const*)b);
}

// For "<folder>/<start>*<end>" and "<folder>/<name>", which is all that the engine asks for
int f_glob(const char* pattern, int flags, int (*error)(const char*, int), glob_t* g) {
    char        folder[300];
    const char* name = strrchr(pattern, '/');
    (void)flags, (void)error;
    g->gl_pathc = 0;
    g->gl_pathv = NULL;
    if (name == NULL || name - pattern >= (int)sizeof(folder)) {
        return GLOB_NOMATCH;
    }
    snprintf(folder, sizeof(folder), "%.*s", (int)(name - pattern), pattern);
    name++;
    const char*  star  = strchr(name, '*');
    const size_t start = star != NULL ? (size_t)(star - name) : strlen(name), end = star != NULL ? strlen(star + 1) : 0;
    DIR*         d     = opendir(folder);
    if (d == NULL) {
        return GLOB_NOMATCH;
    }
    for (struct dirent* e; (e = readdir(d)) != NULL;) {
        const size_t n = strlen(e->d_name);
        if (n < start + end || (star == NULL && n != start) || e->d_name[0] == '.' || strncasecmp(e->d_name, name, start) ||
            (end > 0 && strcasecmp(e->d_name + n - end, star + 1))) {
            continue;
        }
        char** more = realloc(g->gl_pathv, (g->gl_pathc + 1) * sizeof(char*));
        if (more == NULL) {
            break;
        }
        g->gl_pathv = more;
        char* path  = malloc(strlen(folder) + n + 2);
        if (path == NULL) {
            break;
        }
        sprintf(path, "%s/%s", folder, e->d_name);
        more[g->gl_pathc++] = path;
    }
    closedir(d);
    if (g->gl_pathc == 0) {
        return GLOB_NOMATCH;
    }
    qsort(g->gl_pathv, g->gl_pathc, sizeof(char*), by_name);
    return 0;
}

void f_globfree(glob_t* g) {
    for (size_t i = 0; i < (size_t)g->gl_pathc; i++) {
        free(g->gl_pathv[i]);
    }
    free(g->gl_pathv);
    g->gl_pathc = 0;
    g->gl_pathv = NULL;
}
