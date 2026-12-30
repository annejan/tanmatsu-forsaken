// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Forsaken on the Tanmatsu: what main/ and port/app share.
#pragma once
#include <stdbool.h>

#define F_SD_MOUNT "/sd"
#define F_FOLDER   "/forsaken"
#define F_GAME_DIR F_SD_MOUNT F_FOLDER
#ifdef FORSAKEN_TEST  // make build TEST=1: all that the app writes, and run.txt
#define F_OWN_DIR  F_GAME_DIR "/test"
#else
#define F_OWN_DIR  F_GAME_DIR
#endif
#define F_CRASH    F_OWN_DIR "/crash.txt"  // what ended the last run, when it was no player
#define F_FOOTER   "Power button: back to the launcher"

void f_tanmatsu_start(void);  // starts the game on a task of its own and returns
void f_start_over(void);      // the start's steps have no limit from here on (tpk_start.h): the first picture, or the way out
void f_tanmatsu_quit(void);   // back to the launcher from any task; does not return

void f_screen_show(const char* message, const char* footer);
void f_screen_end(void);

void f_launcher_volumes(void);  // reads NVS: from app_main only, before the display starts
void f_sound_jack(bool in);     // headphones
void f_sound_volume(int change);

void f_input_start(void);
void f_input_stop(void);
void f_input_log(void);  // for the heartbeat

void f_refresh_picture(void);  // the game shows a picture
void f_refresh_log(void);
