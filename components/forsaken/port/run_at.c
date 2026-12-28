// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#include "run_at.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "f_host.h"

#define STOPS_MAX 12  // then the badge stays in the launcher; the next start by hand goes on

static const char* in_folder(const char* name) {
    static char path[128];
    snprintf(path, sizeof(path), "%s%s%s", f_host_dir(), f_host_dir()[0] ? "/" : "", name);
    return path;
}
static bool read_at(int* mission, int* stops, char* name) {  // name has 32 places
    FILE* f  = fopen(in_folder("run-at.txt"), "r");
    bool  ok = f != NULL && fscanf(f, "%d %d %31s", mission, stops, name) == 3;
    if (f != NULL) {
        fclose(f);
    }
    return ok;
}
static void write_at(int mission, int stops, const char* name) {
    FILE* f = fopen(in_folder("run-at.txt"), "w");
    if (f != NULL) {
        fprintf(f, "%d %d %s\n", mission, stops, name);
        fclose(f);
    }
}

int f_run_at(char* name, int room) {
    int  mission, stops;
    char is[32];
    if (!read_at(&mission, &stops, is)) {
        return -1;
    }
    if (room > 0) {
        snprintf(name, room, "%s", is);
    }
    return mission;
}
void f_run_at_set(int mission, const char* name) {
    int  old, stops;
    char is[32];
    if (mission < 0) {
        remove(in_folder("run-at.txt"));
    } else {
        write_at(mission, read_at(&old, &stops, is) ? stops : 0, name);
    }
}
bool f_run_goes_on(void) {
    int   mission, stops;
    char  is[32];
    FILE* f = fopen(in_folder("run.txt"), "r");
    if (f == NULL) {
        return false;
    }
    fclose(f);
    if (!read_at(&mission, &stops, is)) {
        return false;
    }
    const bool on = stops + 1 < STOPS_MAX;
    write_at(mission, on ? stops + 1 : 0, is);
    return on;
}

void f_run_result(const char* format, ...) {
    char    line[400];
    va_list a;
    va_start(a, format);
    vsnprintf(line, sizeof(line), format, a);
    va_end(a);
    f_log("RESULT %s", line);
    FILE* f = fopen(in_folder("run-result.txt"), "a");
    if (f != NULL) {
        fprintf(f, "%s\n", line);
        fclose(f);
    }
}
