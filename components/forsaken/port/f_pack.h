// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The game's data folder in one file, data.fpk, from tools/mkpack.py: a card needs some milliseconds to open a file and
// is slow with small reads, and a level is made of hundreds of files. Without that file the folder itself is read.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

bool  f_pack_start(const char* folder);           // of the game; false: no data.fpk there
int   f_pack_size(const char* path);              // -1 not in it, -2 not its business: no data.fpk, or outside data/
FILE* f_pack_open(const char* path, const char* mode);  // as fopen(), from the pack if it is its business
typedef struct { uint32_t opens, reads, bytes, read_us, missing; } f_pack_stats_t;
void f_pack_stats(f_pack_stats_t* to);            // sums
