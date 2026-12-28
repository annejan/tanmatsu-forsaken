// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// What the badge's C library (newlib) does not have, included before every engine file
#pragma once
#include <stdint.h>
#include <sys/types.h>
typedef uint8_t u_int8_t;
typedef uint16_t u_int16_t;
typedef uint32_t u_int32_t;
#define GLOB_ABORTED GLOB_ABEND
#ifdef FLOAT_MATH // the engine keeps floats and calls the functions for double, which are software on this processor
#include <math.h>
#include <stdlib.h>
#define sqrt(x) sqrtf(x)
#define sin(x) sinf(x)
#define cos(x) cosf(x)
#define tan(x) tanf(x)
#define asin(x) asinf(x)
#define acos(x) acosf(x)
#define atan2(y, x) atan2f(y, x)
#define fabs(x) fabsf(x)
#define floor(x) floorf(x)
#define ceil(x) ceilf(x)
#define fmod(x, y) fmodf(x, y)
#define pow(x, y) powf(x, y)
#define exp(x) expf(x)
#endif
