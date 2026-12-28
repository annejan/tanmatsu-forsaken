// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Room in flash for the code of psram_code.c. Filled after the link, so in a file of its own: no code may see that it
// is empty here.
#include <stdint.h>

extern const uint8_t f_code_image[];
const uint8_t __attribute__((aligned(16))) f_code_image[F_CODE_KB * 1024] = {0};
