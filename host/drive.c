// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
// What happens at each picture of a run without a window: the clock, the start of a level, a tour through its rooms, pictures to files.
#include "main.h"
#include "new3d.h"
#include "quat.h"
#include "compobjects.h"
#include "bgobjects.h"
#include "object.h"
#include "mload.h"
#include "networking.h"
#include "ships.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include "host.h"

extern MLOADHEADER Mloadheader;
extern GLOBALSHIP Ships[];
extern BYTE WhoIAm;
extern u_int8_t MyGameStatus;
extern int16_t NewLevelNum, LevelNum;
extern char ShortLevelNames[][32];
extern bool QuitRequested;
extern int16_t NextNewModel;
extern bool GodMode;
extern int GameCompleted;
static int saves;
bool InGameSave(void*), InGameLoadASinglePlayerGame(void*);
bool StartASinglePlayerGame(void*), InitLevels(char*);

void heap_report(void);
void host_every_frame(void) {
    static int ms, level, tour, shots, last, begun = -1, room = -1, in_level;
    if (!ms) { ms = env_int("HOST_MS", 40); level = env_int("HOST_LEVEL", -1); tour = env_int("HOST_TOUR", 0); shots = env_int("HOST_SHOTS", 0); last = env_int("HOST_FRAMES", 300); }
    host_ms += ms;
    if (level >= 0 && host_frame == 3) { InitLevels(getenv("HOST_LIST") ? getenv("HOST_LIST") : "mission.dat"); NewLevelNum = level; fprintf(stderr, "START level %d %s\n", level, ShortLevelNames[level]); StartASinglePlayerGame(NULL); }
    if (MyGameStatus == STATUS_SinglePlayer && begun < 0) {
        begun = host_frame;
        fprintf(stderr, "PLAY %s models %d frame %d groups %d mem %zu most %zu textures %zu sounds %d files %zu bytes\n", ShortLevelNames[LevelNum], NextNewModel, host_frame, Mloadheader.num_groups, mem_now, mem_most, tex_bytes, snd_files, snd_bytes);
        if (getenv("HOST_HEAP")) heap_report();
    }
    if (begun >= 0 && in_level++ == 0 && getenv("HOST_GOD")) GodMode = true;
    // HOST_CAMPAIGN: every level ends after so many pictures; HOST_SAVE: save after so many pictures in a level, and load 30 later
    static int campaign = -1, save, level_was = -1, here; if (campaign < 0) { campaign = env_int("HOST_CAMPAIGN", 0); save = env_int("HOST_SAVE", 0); }
    if (MyGameStatus == STATUS_SinglePlayer) {
        if (LevelNum != level_was && LevelNum >= 0) { level_was = LevelNum; here = 0; fprintf(stderr, "LEVEL %d %s frame %d mem %zu textures %zu\n", LevelNum, ShortLevelNames[LevelNum], host_frame, mem_now, tex_bytes); }
        ++here;
        if (campaign && here == campaign) { fprintf(stderr, "FINISH %d\n", LevelNum); LevelNum = -1; if (NewLevelNum < 31) ++NewLevelNum; else GameCompleted = 1; }
        if (save && here == save && !saves) { saves = 1; fprintf(stderr, "SAVE %d\n", InGameSave(NULL)); }
        if (save && here == save + 30 && saves == 1) { saves = 2; fprintf(stderr, "LOAD %d\n", InGameLoadASinglePlayerGame(NULL)); level_was = -1; }
    }
    if (tour && begun >= 0 && in_level % tour == 1) {
        if (++room >= Mloadheader.num_groups) { QuitRequested = true; return; }
        OBJECT* o = &Ships[WhoIAm].Object;
        const float* c = (const float*)&Mloadheader.Group[room].center; o->Pos.x = c[0]; o->Pos.y = c[1]; o->Pos.z = c[2]; o->Group = room;
        fprintf(stderr, "ROOM %d %s polys %d\n", room, Mloadheader.Group[room].name, 0);
    }
    if (tour && room >= 0 && in_level % 2 == 1) {  // four directions in each room
        static const float turn[4][2] = {{0, 1}, {0.70711f, 0.70711f}, {1, 0}, {0.70711f, -0.70711f}};
        QUAT* q = &Ships[WhoIAm].Object.Quat;
        q->x = q->z = 0; q->y = turn[in_level / 2 % 4][0]; q->w = turn[in_level / 2 % 4][1];
    }
    if (shots && host_frame % shots == shots - 1) { char p[64]; snprintf(p, sizeof p, "shot%05d.ppm", host_frame); render_save(p); }
    if (host_frame >= last) { fprintf(stderr, "END frame %d status %d mem %zu most %zu voices most %d\n", host_frame, MyGameStatus, mem_now, mem_most, snd_voices_most); { void render_most(void); render_most(); } QuitRequested = true; }
}
// HOST_CHECK: how far a loader read, against the size of the file. Models come with a bare name: a level's own folder or the common one.
static long size_of(const char* form, const char* name) {
    char p[300]; struct stat st;
    snprintf(p, sizeof p, form, ShortLevelNames[LevelNum], name);
    for (char* c = p; *c; ++c) *c = *c == '\\' ? '/' : tolower(*c);
    return stat(p, &st) ? -1 : st.st_size;
}
void host_end(const char* kind, const char* name, long read) {
    if (!getenv("HOST_ENDS")) return;
    long a = size_of("%.0s%s", name), b = size_of("data/levels/%s/models/%s", name), c = size_of("%.0sdata/models/%s", name);
    fprintf(stderr, "READ %s %s %ld of %ld %ld %ld%s\n", kind, name, read, a, b, c, read == a || read == b || read == c ? "" : " DIFFERS");
}
