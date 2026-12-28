// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// In place of Lua (which only kept the settings), ENet with the list of network games, and OpenAL: the settings in a
// text file, no network; the sound is in f_sound.c.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "f_host.h"
#include "file.h"
#include "main.h"
#include "net.h"
#include "util.h"

void f_log(const char* format, ...) {
    static char line[400];
    va_list     args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    f_host_log(line);
}

// ---- Settings: "name=value" in a line ----
#define SETTINGS "configs/settings.txt"
typedef struct {
    char name[40], value[88];
} setting_t;
static setting_t* settings;
static int        count, room;

static setting_t* find(const char* name) {
    for (int i = 0; i < count; i++) {
        if (!strcasecmp(settings[i].name, name)) {
            return &settings[i];
        }
    }
    return NULL;
}

static void keep(const char* name, const char* value) {
    setting_t* s = find(name);
    if (s == NULL) {
        if (count == room) {
            setting_t* more = realloc(settings, (room + 64) * sizeof(setting_t));
            if (more == NULL) {
                return;
            }
            settings  = more;
            room     += 64;
        }
        s = &settings[count++];
        snprintf(s->name, sizeof(s->name), "%s", name);
    }
    snprintf(s->value, sizeof(s->value), "%s", value);
}

int lua_init(void) {
    FILE* f = file_open(SETTINGS, "r");
    char  line[140];
    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        line[strcspn(line, "\r\n")] = 0;
        char* value                 = strchr(line, '=');
        if (value != NULL) {
            *value = 0;
            keep(line, value + 1);
        }
    }
    if (f != NULL) {
        fclose(f);
    }
    return 0;
}
void lua_shutdown(void) {}

int config_save(void) {  // to a new file first: the power can go at any time
    FILE* f = file_open(SETTINGS ".new", "w");
    if (f == NULL) {
        f_log("The settings cannot be written");
        return 1;
    }
    for (int i = 0; i < count; i++) {
        fprintf(f, "%s=%s\n", settings[i].name, settings[i].value);
    }
    const bool good = !ferror(f);
    if (fclose(f) != 0 || !good) {
        return 1;
    }
    char from[300];
    snprintf(from, sizeof(from), "%s", convert_path(SETTINGS ".new"));
    remove(convert_path(SETTINGS));  // FAT does not rename over a file
    return rename(from, convert_path(SETTINGS));
}

static const char* get(const char* name) {
#ifndef ESP_PLATFORM
    char b[80];
    snprintf(b, sizeof(b), "HOST_CFG_%s", name);
    if (getenv(b) != NULL) {
        return getenv(b);
    }
#endif
    const setting_t* s = find(name);
    return s != NULL ? s->value : NULL;
}
int config_get_int(const char* name, int standard) {
    const char* s = get(name);
    return s != NULL ? atoi(s) : standard;
}
int config_get_bool(const char* name, int standard) {
    return config_get_int(name, standard);
}
float config_get_float(const char* name, float standard) {
    const char* s = get(name);
    return s != NULL ? strtof(s, NULL) : standard;
}
void config_get_strncpy(char* to, size_t size, const char* name, char* standard) {
    const char* s = get(name);
    if (s == NULL) {
        s = standard;
    }
    if (s != NULL && size > 0) {
        snprintf(to, size, "%s", s);
    }
}
void config_set_int(const char* name, int v) {
    char s[16];
    snprintf(s, sizeof(s), "%d", v);
    keep(name, s);
}
void config_set_bool(const char* name, int v) {
    config_set_int(name, v != 0);
}
void config_set_float(const char* name, float v) {
    char s[24];
    snprintf(s, sizeof(s), "%.6g", v);
    keep(name, s);
}
void config_set_str(const char* name, char* s) {
    keep(name, s != NULL ? s : "");
}
void config_set_strn(const char* name, char* s, size_t n) {
    char value[88];
    snprintf(value, sizeof(value), "%.*s", (int)n, s != NULL ? s : "");
    keep(name, value);
}

// ---- No network ----
network_state_t  network_state;
network_return_t network_setup(char* n, int p) { return NETWORK_OK; }
int  network_join(char* a, int p) { return 0; }
void network_host() {}
void network_pump() {}
void network_cleanup() {}
void network_set_player_name(char* n) {}
void network_send(network_player_t* p, void* d, int s, network_flags_t f, int c) {}
void network_broadcast(void* d, int s, network_flags_t f, int c) {}
void send_tracker_update(char* h, int p) {}
void send_tracker_finished(char* h, int p) {}
void games_update(void) {}
int  games_length(void) { return 0; }
int  games_index_at(char* n) { return 0; }
const char* games_port_at(int i) { return ""; }
const char* games_name_at(int i) { return ""; }
const char* games_ip_at(int i) { return ""; }
