// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The missions' music, from the folder music/ of the game (tools/mkmusic.py). The engine has none.
#pragma once
#include <stdbool.h>
#include <stdint.h>

bool f_music_there(void);              // the folder is there; the first call looks
void f_music_level(const char* name);  // a mission's name, or NULL for silence. May be called at every picture
void f_music_volume(int volume);       // 0 to 10; at 0 nothing is read or decoded and no memory is held
bool f_music_step(void);               // on a task of its own: a little work. False: nothing to do for 20 ms
void f_music_mix(int32_t* sum, int frames, unsigned rate);  // on the speaker's task: adds itself

typedef struct {
    uint32_t steps, step_us, longest_step_us, read_us, bytes;  // sums, but for the longest
    uint32_t gaps;                                             // blocks that found too little music
    int      track;
} f_music_stats_t;
void f_music_stats(f_music_stats_t* to);
