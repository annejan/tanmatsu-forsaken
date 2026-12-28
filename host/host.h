// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>
int env_int(const char* name, int standard);
extern int host_frame;            // pictures shown so far
extern uint32_t host_ms;          // the engine's clock: moves only with the pictures
void host_every_frame(void);      // host/drive.c
extern int snd_voices, snd_voices_most, snd_files;
extern size_t snd_bytes, tex_bytes;
extern size_t mem_now, mem_most;
void render_save(const char* path);
// Marks for the simulator of the badge's processor (tools/rvbuild.sh): 130 and 131 a picture, 132 and 133 what is drawn
#ifdef __riscv
static inline void host_mark(int k) { register long a0 __asm__("a0") = host_frame, a1 __asm__("a1") = 0, a7 __asm__("a7") = k; __asm__ volatile("ecall" : "+r"(a0) : "r"(a1), "r"(a7) : "memory"); }
#else
#define host_mark(k)
#endif
#ifdef __riscv
char* host_getenv(const char* name);  // from the file host.env: the simulator has no environment
#define getenv host_getenv
#endif
