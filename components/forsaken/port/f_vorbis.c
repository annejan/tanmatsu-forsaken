// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The Ogg Vorbis decoder of f_music.c: stb_vorbis by Sean Barrett (stb/, public domain or MIT), given its file piece by piece.
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PULLDATA_API
#define STB_VORBIS_NO_INTEGER_CONVERSION
#pragma GCC diagnostic ignored "-Wall"
#include "../stb/stb_vorbis.c"
