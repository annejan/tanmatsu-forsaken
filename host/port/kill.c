// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Can a mission end? A test in the engine itself (KILLTEST=1 host/port/build.sh, then run.txt with "level x", "still 3000", "view_ms 80"):
//   always           every enemy of the .nme file is in its place, and those that the engine does not have are marked
//   KILL=n           every n pictures one enemy that is awake dies, by KillUsedEnemy(); KILLLOG=1 lists them
//   EVERYWHERE=1     a player who is in all rooms: goes through each area that is on, takes the pickups with a trigger, bumps and shoots the doors.
//                    It does not look whether a way leads there.
//   TRIGS=a=1,b=2    sets variables at picture 100; VARS=1 prints all of them now and then
//   LATE=1           the end does not count before all are dead or nothing has died for 2400 pictures: is the rest of the chain whole?
//   LOOK=n           the player stands before enemy n and looks at it (DIST=250 away), and it is awake; WATCH=n tells about enemy n
//   STAND=x,y,z,room the player stays at this place
//   STOP=1           leaves at the end of the mission, or when nothing has died for a long time
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "main.h"
#include "new3d.h"
#include "quat.h"
#include "compobjects.h"
#include "bgobjects.h"
#include "object.h"
#include "networking.h"
#include "triggers.h"
#include "enemies.h"
#include "ships.h"
extern ENEMY Enemies[]; extern ENEMY* FirstEnemyUsed; extern int16_t NumInitEnemies, NumKilledEnemies; extern int NumOfTrigVars; extern TRIGGERVAR* TrigVars; extern float framelag; extern BYTE MyGameStatus; extern int16_t LevelNum; extern char ShortLevelNames[][32]; extern GLOBALSHIP Ships[]; extern BYTE WhoIAm;
void __real_ProcessEnemies(void); void KillUsedEnemy(ENEMY*); bool __real_HasLevelEnded(void);
static int pic, level = -1, last, ended;
static void places(void) {
    char p[300]; unsigned char b[56]; int i, bad = 0, miss = 0; short n; snprintf(p, sizeof p, "data/levels/%s/%s.nme", ShortLevelNames[LevelNum], ShortLevelNames[LevelNum]);
    FILE* f = fopen(p, "rb"); if (!f) { printf("KILL no %s\n", p); return; }
    fseek(f, 8, 0); fread(&n, 2, 1, f);
    for (i = 0; i < n; i++) { fread(b, 56, 1, f); int t = b[2] | b[3] << 8; t = EnemyTypeOfN64(t); if (t >= MAX_ENEMY_TYPES) { miss++; if (Enemies[i].Used || Enemies[i].Alive || !(Enemies[i].Status & 4)) bad++; } else if (Enemies[i].Type != t || !Enemies[i].Used) bad++; }
    fclose(f); printf("KILL %s: %d enemies, %d missing, %d in a wrong place\n", ShortLevelNames[LevelNum], n, miss, bad);
}
#include "trigarea.h"
#include "pickups.h"
extern TRIGGER_AREA* Zones; extern u_int16_t NumZones; extern BGOBJECT* FirstBGObjectUsed; extern PICKUP Pickups[]; extern u_int16_t FirstPickupUsed; extern MLOADHEADER Mloadheader;
bool TriggerAreaPlayerCheck(VECTOR*, VECTOR*, u_int16_t); void OpenDoor(u_int16_t); void ApplyTriggerMod(TRIGGERMOD*);
// a player who is everywhere: goes into, stays in and leaves each area that is on, takes each pickup, bumps and shoots each door
static void everywhere(void) {
    static int turn; int n = turn++ % 900;
    if (n < NumZones * 3) { if (n % 3) return; n /= 3; TRIGGER_AREA* a = &Zones[n]; VECTOR in = a->pos; if (a->Zone) for (int r = 0; r < 60; r++) for (int j = 0; j < a->num_sides; j++) { TRIGGER_ZONE* z = &a->Zone[j]; float d = z->normal.x * in.x + z->normal.y * in.y + z->normal.z * in.z + z->offset; if (d > -3) { in.x -= z->normal.x * (d + 5); in.y -= z->normal.y * (d + 5); in.z -= z->normal.z * (d + 5); } } VECTOR out = in; out.x += 100000; out.y += 100000; if (a->state) { TriggerAreaPlayerCheck(&out, &in, a->group); TriggerAreaPlayerCheck(&in, &in, a->group); for (BGOBJECT* b = FirstBGObjectUsed; b; b = b->NextUsed) if (b->ShotTrigModPtr) ApplyTriggerMod(b->ShotTrigModPtr); TriggerAreaPlayerCheck(&in, &out, a->group); } return; }
    if (n == 800) for (BGOBJECT* b = FirstBGObjectUsed; b; b = b->NextUsed) { if (!b->Locked && b->OpenedBy & 3) OpenDoor(b->Index); if (b->BumpTrigModPtr) ApplyTriggerMod(b->BumpTrigModPtr); if (b->ShotTrigModPtr) ApplyTriggerMod(b->ShotTrigModPtr); }
    if (n == 801) for (u_int16_t i = FirstPickupUsed; i != (u_int16_t)-1; i = Pickups[i].Prev) if (Pickups[i].TriggerModPtr) { ApplyTriggerMod(Pickups[i].TriggerModPtr); Pickups[i].TriggerModPtr = NULL; }
}
#include "bsp.h"
static void look(ENEMY* e) {
    OBJECT* o = &Ships[WhoIAm].Object; float dist = getenv("DIST") ? atof(getenv("DIST")) : 250; VECTOR up = {0, 1, 0};
    if (!(e->Status & 1)) { if (pic == 40) { e->GenerationDelay = 1; e->GenType = 1; } return; }
    for (int i = 0; i < 24; i++) { float a = i * 6.2832f / 24; VECTOR d = {sinf(a), i & 1 ? .3f : 0, cosf(a)}, p = e->Object.Pos; p.x -= d.x * dist; p.y -= d.y * dist; p.z -= d.z * dist; if (PointInsideSkin(&p, e->Object.Group)) { o->Pos = p; o->Group = e->Object.Group; QuatFromDirAndUp(&d, &up, &o->Quat); return; } }
}
void __wrap_ProcessEnemies(void) {
    int k = getenv("KILL") ? atoi(getenv("KILL")) : 0, i;
    if (LevelNum != level) { level = LevelNum; pic = 0; last = 0; ended = 0; places(); }
    __real_ProcessEnemies(); pic++;
    if (getenv("EVERYWHERE") && pic > 30 && framelag > 0) everywhere();
    if (getenv("VARS") && pic % 900 == 899) { printf("VARS"); for (i = 0; i < NumOfTrigVars; i++) printf(" %.32s=%d", TrigVars[i].Name, TrigVars[i].State); puts(""); }
    if (getenv("LOOK") && pic >= 40) look(&Enemies[atoi(getenv("LOOK"))]);
    if (getenv("STAND") && pic >= 40) { OBJECT* o = &Ships[WhoIAm].Object; int r; sscanf(getenv("STAND"), "%f,%f,%f,%d", &o->Pos.x, &o->Pos.y, &o->Pos.z, &r); o->Group = r; }
    if (getenv("WATCH") && pic % 60 == 0) { ENEMY* e = &Enemies[atoi(getenv("WATCH"))]; OBJECT* o = &Ships[WhoIAm].Object; float x = e->Object.Pos.x - o->Pos.x, y = e->Object.Pos.y - o->Pos.y, z = e->Object.Pos.z - o->Pos.z; printf("KILL watch %d: status %d mode %d room %d at %.0f %.0f %.0f shield %.0f, %.0f from the player (room %d, shield %.0f), flags %x, shots %d\n", pic, e->Status, e->Object.AI_Mode, e->Object.Group, e->Object.Pos.x, e->Object.Pos.y, e->Object.Pos.z, e->Object.Shield, sqrtf(x * x + y * y + z * z), o->Group, o->Shield, e->AIFlags, e->BulletID); }
    if (pic == 100 && getenv("TRIGS")) { char s[500], *w; strcpy(s, getenv("TRIGS")); for (w = strtok(s, ","); w; w = strtok(NULL, ",")) { char* e = strchr(w, '='); *e = 0; for (i = 0; i < NumOfTrigVars; i++) if (!strcmp(TrigVars[i].Name, w)) { printf("KILL sets %s to %s\n", w, e + 1); ModifyTriggerVar(&TrigVars[i], 0, atoi(e + 1)); } } }
    if (k && pic > 30 && pic % k == 0 && framelag > 0) {
        ENEMY* e = FirstEnemyUsed; while (e && !(e->Alive && (e->Status & 1))) e = e->NextUsed;
        if (e) { i = e->Index; KillUsedEnemy(e); last = pic; if (getenv("KILLLOG")) printf("KILL %d type %d at %d, %d of %d\n", i, e->Type, pic, NumKilledEnemies, NumInitEnemies); }
        else if (pic - last == 1200 / k * k || pic - last == 9000 / k * k) { int a = 0, m = 0; for (i = 0; i < NumInitEnemies; i++) { a += Enemies[i].Alive; m += !!(Enemies[i].Status & 4); } printf("KILL stands still at %d: %d of %d, asleep %d, missing not counted %d:", pic, NumKilledEnemies, NumInitEnemies, a, m); for (i = 0; i < NumInitEnemies; i++) if (Enemies[i].Alive || (Enemies[i].Status & 4)) printf(" %d", i); puts(""); fflush(stdout); if (getenv("STOP") && pic - last > 8000) _exit(0); }
    }
}
bool __wrap_HasLevelEnded(void) { bool r = __real_HasLevelEnded(); if (r && getenv("LATE") && NumKilledEnemies < NumInitEnemies && pic - last < 2400) return false; if (r && !ended++) { printf("KILL mission %s ends at picture %d, last kill %d, %d of %d\n", ShortLevelNames[level], pic, last, NumKilledEnemies, NumInitEnemies); fflush(stdout); if (getenv("STOP")) _exit(0); } return r; }
