// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Once a picture: how fast the game is, every second in the log, and runs that nobody plays. run.txt in the game's folder
// asks for such a run; without it the game starts with its title, as for a player.
//
//   level vol2    start this mission by itself; by name, because the engine leaves out missions that are not on the card
//   still 20      seconds at the start place; then the views of every room of the mission in turn
//   view_ms 250   how long each of the four views of a room stands
//   next biolab   then this mission; more lines give more of them; "all" for all that there are
//   fly           the player flies: no views, nothing is unhurt
//   end           back to the launcher after the last one
//   seconds 240   at most
//   menus         every menu and every line where the cursor comes, in the log
//   music 5       the volume of the music, 0 to 10
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "draw.h"
#include "f_host.h"
#include "main.h"
#include "mload.h"
#include "new3d.h"
#include "quat.h"
#include "bsp.h"
#include "f_pack.h"
#include "f_sound.h"
#include "f_music.h"
#include "compobjects.h"
#include "bgobjects.h"
#include "object.h"
#include "networking.h"
#include "ships.h"
#include "title.h"
#include "file.h"

extern MLOADHEADER Mloadheader;
extern GLOBALSHIP  Ships[];
extern BYTE        WhoIAm;
extern u_int8_t    MyGameStatus;
extern int16_t     NewLevelNum, LevelNum, NumLevels;
extern char        ShortLevelNames[][32];
extern bool        QuitRequested, GodMode, GodModeOnceOnly;
extern int64_t     render_us;
extern size_t      tex_bytes;
extern MENUSTATE   MenuState;
bool StartASinglePlayerGame(void*);
bool InitLevels(char*);
extern int  outside_map;
extern SLIDER MusicSlider;
extern char MusicLabel[], MusicLabelInGame[];

bool f_menu_open(void) {
    return CurrentMenu != NULL;
}
bool f_in_flight(void) {
    return MyGameStatus == STATUS_SinglePlayer;
}
bool f_binding_a_key(void) {
    return CurrentMenu != NULL && (MenuState == MENUSTATE_Keydef || MenuState == MENUSTATE_Keydef2);
}

// ---- run.txt ----
#define MISSIONS_MAX 40
static char wanted[MISSIONS_MAX][32];
static int  missions[MISSIONS_MAX], mission_count, still_s = 20, view_ms = 250, limit_s, music = -1;
static bool fly, end, log_menus;
static void read_run(void) {
    FILE* f = file_open("run.txt", "r");
    char  line[80], word[20], name[32];
    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        name[0] = 0;
        if (sscanf(line, "%19s %31s", word, name) < 1) {
            continue;
        }
        const int n = atoi(name);
        if ((!strcasecmp(word, "level") || !strcasecmp(word, "next")) && mission_count < MISSIONS_MAX) {
            snprintf(wanted[mission_count++], sizeof(wanted[0]), "%s", name);
        }
        still_s = !strcasecmp(word, "still") ? n : still_s;
        view_ms = !strcasecmp(word, "view_ms") && n > 0 ? n : view_ms;
        limit_s = !strcasecmp(word, "seconds") ? n : limit_s;
        music   = !strcasecmp(word, "music") ? n : music;
        fly |= !strcasecmp(word, "fly");
        end |= !strcasecmp(word, "end");
        log_menus |= !strcasecmp(word, "menus");
    }
    if (f != NULL) {
        fclose(f);
    }
}

// The engine's numbers of the missions, once it has its list
static void find_missions(void) {
    int count = 0;
    for (int i = 0; i < mission_count; i++) {
        bool found = false;
        for (int k = 0; k < NumLevels; k++) {
            if (count < MISSIONS_MAX && (!strcasecmp(wanted[i], ShortLevelNames[k]) || !strcasecmp(wanted[i], "all"))) {
                missions[count++] = k;
                found             = true;
            }
        }
        if (!found) {
            f_log("RUN no mission %s here", wanted[i]);
        }
    }
    mission_count = count;
}

// ---- How fast ----
static void sound_log(void) {
    static f_sound_stats_t old;
    f_sound_stats_t        a;
    f_sound_stats(&a);
    const unsigned frames = (unsigned)(a.frames - old.frames);
    f_log("sound: codec %u Hz | mixing %.2f ms of each 10, longest block %.2f ms | most %u playing, %u heard | %u kB, at most %u | %u plays, %u files read, "
          "%.0f ms each, longest %u ms, %u thrown out | %u blocks limited, by %.0f%% on average, at most %.0f%%",
          a.rate, frames ? (a.mix_us - old.mix_us) * .441f / frames : 0, a.longest_mix_us / 1000.0f, a.most_playing, a.most_heard, a.bytes / 1000,
          a.most_bytes / 1000, a.plays, a.loads, a.loads ? a.load_us / 1000.0f / a.loads : 0, a.longest_load_us / 1000, a.thrown_out, (unsigned)a.limited,
          a.limited ? 100 * a.limited_sum / a.limited : 0, 100 * a.lowest_level);
    old = a;
    static f_music_stats_t was;
    f_music_stats_t        b;
    f_music_stats(&b);
    if (b.steps != was.steps) {
        const float seconds = frames / 44100.0f;
        f_log("music: track %d | decoding and reading %.2f%% of a core, longest %.2f ms, of it reading %.2f%% | %.1f kB a second | %u gaps", b.track,
              (b.step_us - was.step_us) / 1e4f / seconds, b.longest_step_us / 1000.0f, (b.read_us - was.read_us) / 1e4f / seconds,
              (b.bytes - was.bytes) / 1000.0f / seconds, (unsigned)b.gaps);
    }
    was = b;
}

#define STEPS 400  // of half a millisecond
static uint16_t steps[STEPS + 1];
static uint32_t of_mission, worst_us, most, lost_pictures;
static void     mission_done(const char* what) {
    if (of_mission == 0) {
        return;
    }
    uint32_t seen = 0;
    float    half = 0, tenth = 0;
    for (int i = 0; i <= STEPS; i++) {
        seen += steps[i];
        if (half == 0 && seen * 2 >= of_mission) {
            half = i * .5f + .25f;
        }
        if (tenth == 0 && seen * 10 >= of_mission * 9) {
            tenth = i * .5f + .25f;
        }
    }
    f_log("SPEED %s: %u pictures; %.1f a second in the middle one (%.1f ms), %.1f in the slowest tenth (%.1f ms), longest %.1f ms; most triangles %u, %u pictures lost some",
          what, (unsigned)of_mission, 1000 / half, half, 1000 / tenth, tenth, worst_us / 1000.0f, (unsigned)most, (unsigned)lost_pictures);
    sound_log();
    memset(steps, 0, sizeof(steps));
    of_mission = worst_us = most = lost_pictures = 0;
}

static void each_second(int64_t now, int64_t from, unsigned pictures, unsigned triangles, unsigned lost) {
    static draw_stats_t was;
    static int64_t      render_was;
    draw_stats_t        s;
    draw_get_stats(&s);
    const float each = 1 / (1000.0f * pictures), all = (now - from) * each;
    const float own = (s.own_us - was.own_us) * each, wait = (s.wait_us - was.wait_us) * each;
    const float panel = (s.panel_us - was.panel_us) * each, render = (render_us - render_was) * each;
    f_memory_t  m;
    f_host_memory(&m);
    f_log("fps %.1f | ms: game %.1f, triangles %.1f, bands %.1f and %.1f, wait %.1f, panel %.1f | %u triangles%s | PSRAM %u lowest %u, internal %u",
          1000 / all, all - own - wait - panel - render, render, own, (s.other_us - was.other_us) * each, wait, panel,
          triangles / pictures, lost ? ", SOME LOST" : "", m.psram / 1000, m.psram_lowest / 1000, m.internal / 1000);
    was        = s;
    render_was = render_us;
    static int seconds;
    if (++seconds % 5 == 0) {
        sound_log();
    }
}

static void measure(void) {
    static int64_t  before, from;
    static unsigned pictures, triangles, lost;
    const int64_t   now = f_host_us();
    const bool      count = f_in_flight();
    draw_stats_t    s;
    draw_get_stats(&s);
    if (before != 0 && count) {
        const uint32_t us = (uint32_t)(now - before);
        steps[us / 500 < STEPS ? us / 500 : STEPS]++;
        of_mission++;
        worst_us = us > worst_us ? us : worst_us;
        most     = s.triangles + s.lost > most ? s.triangles + s.lost : most;
        lost_pictures += s.lost != 0;
    }
    before = now;
    pictures++, triangles += s.triangles, lost += s.lost;
    if (from == 0) {
        from = now, pictures = triangles = lost = 0;
    } else if (now - from >= 1000000) {
        each_second(now, from, pictures, triangles, lost);
        from = now, pictures = triangles = lost = 0;
    }
}

// ---- Views of each room, for a run that nobody plays ----
// True when all rooms were seen. A bike outside the walls sees every room, and the engine puts it back at the start: that
// is no picture of the game, so rooms whose middle is not inside them are left out.
static int  room_now, rooms_left_out;
static bool views(uint32_t ms) {
    static const float turn[4][2] = {{0, 1}, {0.70711f, 0.70711f}, {1, 0}, {0.70711f, -0.70711f}};
    const int          view = (int)(ms / view_ms), room = view / 4 + rooms_left_out;
    room_now = room;
    if (room >= Mloadheader.num_groups) {
        return true;
    }
    OBJECT* o = &Ships[WhoIAm].Object;
    VECTOR  c = *(const VECTOR*)&Mloadheader.Group[room].center;
    if (!PointInsideSkin(&c, room)) {
        rooms_left_out++;
        return views(ms);
    }
    o->Pos = c;
    o->Group = room;
    o->Quat.x = o->Quat.z = 0;
    o->Quat.y = turn[view % 4][0], o->Quat.w = turn[view % 4][1];
    return false;
}

static void menus_log(void) {
    static const MENU*     menu;
    static const MENUITEM* item;
    static int             status = -1, level = -2;
    const MENU*            m = CurrentMenu;
    const MENUITEM*        i = m != NULL ? CurrentMenuItem : NULL;
    if (m != menu || i != item || status != MyGameStatus || level != LevelNum) {
        f_log("MENU %s | %s | status %d, mission %d | %p %d", m == NULL ? "-" : m->Name, i == NULL ? "-" : i->StrPnt, MyGameStatus, LevelNum, (void*)m,
              m == NULL ? -1 : (int)(i - m->Item));
        menu = m, item = i, status = MyGameStatus, level = LevelNum;
    }
}

void run_frame(void) {
    static int      frame, step = -1, level_was = -1;
    static uint32_t start_ms, since_ms, there_ms;
    static bool     looking, over, began;
    const uint32_t  now = f_host_ms();
    if (frame++ == 0) {
        read_run();
        start_ms = now;
        if (!f_music_there()) {
            strcpy(MusicLabel, "music (no files)");
            strcpy(MusicLabelInGame, "music no files");
        }
    }
    if (log_menus) {
        menus_log();
    }
    MusicSlider.value = music >= 0 ? music : MusicSlider.value;
    f_music_volume(MusicSlider.value);
    f_music_level(f_in_flight() && LevelNum >= 0 ? ShortLevelNames[LevelNum] : NULL);
    if (over) {
        return;
    }
    if (f_in_flight() && LevelNum != level_was && LevelNum >= 0) {
        level_was = LevelNum;
        since_ms  = now;
        looking   = false;
        f_memory_t m;
        f_host_memory(&m);
        f_pack_stats_t p;
        f_pack_stats(&p);
        f_log("files so far: %u asked for, %u not there, %u reads of %u kB in %u ms", (unsigned)p.opens, (unsigned)p.missing, (unsigned)p.reads,
              (unsigned)(p.bytes / 1000), (unsigned)(p.read_us / 1000));
        f_log("MISSION %d %s: %d rooms, textures %u kB, PSRAM %u free, lowest %u, internal %u free, lowest %u", LevelNum,
              ShortLevelNames[LevelNum], Mloadheader.num_groups, (unsigned)(tex_bytes / 1000), m.psram, m.psram_lowest, m.internal,
              m.internal_lowest);
    }
    measure();
    if (limit_s > 0 && now - start_ms > (uint32_t)limit_s * 1000) {
        mission_done("at the time limit");
        QuitRequested = over = true;
        return;
    }
    bool go = mission_count > 0 && step < 0 && frame > 3;
    if (step >= 0 && f_in_flight() && LevelNum == missions[step]) {
        there_ms = now, began = true;
    } else if (began && !fly && now - there_ms > 5000) {  // the last mission ends by itself when a view stands at its exit
        mission_done("until the mission ended");
        go = true;
    }
    if (step > 0 && !fly && LevelNum != missions[step] && frame % 8 == 0) {
        f_tap_enter();
    }
    if (step >= 0 && !fly && f_in_flight() && LevelNum == missions[step]) {
        GodModeOnceOnly = false;  // without the gift of all weapons, whose orbs would stand before the picture
        GodMode         = true;
        if (now - since_ms > (uint32_t)still_s * 1000) {
            if (!looking) {
                mission_done("at the start place");
                rooms_left_out = 0;
            }
            looking = true;
            go      = views(now - since_ms - still_s * 1000);
            if (outside_map) {
                f_log("room %d: the bike is outside", room_now);
            }
            if (go) {
                f_log("%d of %d rooms left out", rooms_left_out, Mloadheader.num_groups);
                mission_done("in the rooms");
            }
        }
    }
    if (go) {
        began = false;
        if (step < 0) {
            InitLevels("mission.dat");
            find_missions();
        }
        if (++step >= mission_count) {
            step = mission_count - 1;
            over = true;
            if (end) {
                QuitRequested = true;
            }
            return;
        }
        f_log("RUN mission %d %s", missions[step], ShortLevelNames[missions[step]]);
        level_was   = -1;
        NewLevelNum = missions[step];
        if (step > 0) {
            LevelNum = -1;  // as after the exit of a mission; a new start on top of a running game leaves the old rooms
        } else {
            StartASinglePlayerGame(NULL);
        }
    }
}
