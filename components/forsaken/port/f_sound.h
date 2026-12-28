// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the rest of the port asks of f_sound.c; the engine's side of it is its own sound.h.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    unsigned rate;                                   // of the codec, as counted
    unsigned bytes, most_bytes;                      // samples in memory; the most since the last call
    unsigned plays, loads, thrown_out;               // since the start
    uint64_t load_us, mix_us, frames, limited;       // sums; blocks that were too loud
    float    limited_sum, lowest_level;              // by how much: sum over these blocks, and the most (0 to 1)
    unsigned most_playing, most_heard, longest_mix_us, longest_load_us;  // since the last call
} f_sound_stats_t;
void f_sound_stats(f_sound_stats_t* stats);
int  f_sound_there(const char* path);  // 1 or 0 for a file of sound, -1 for all others
