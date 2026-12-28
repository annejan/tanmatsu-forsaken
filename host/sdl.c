// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
// SDL 1.2 without a window, a joystick or a clock of its own. HOST_KEYS names a file with lines "<picture> <down|up> <SDL key number> [character]".
#include <SDL.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "host.h"

int host_frame;
uint32_t host_ms = 1000;
int env_int(const char* n, int d) { const char* s = getenv(n); return s ? atoi(s) : d; }

static Uint8 keys[SDLK_LAST];
static struct { int frame, down, key, ch; } line[4096];
static int lines, next_line = -1;
static SDL_VideoInfo info;
static SDL_PixelFormat format = {.BitsPerPixel = 16, .BytesPerPixel = 2};
static SDL_Surface screen;

int SDL_Init(Uint32 f) { return 0; }
void SDL_Quit(void) {}
char* SDL_GetError(void) { return "none"; }
const SDL_version* SDL_Linked_Version(void) { static SDL_version v = {1, 2, 15}; return &v; }
const SDL_VideoInfo* SDL_GetVideoInfo(void) { return &info; }
SDL_Surface* SDL_SetVideoMode(int w, int h, int b, Uint32 f) { screen.format = &format; screen.w = w; screen.h = h; return &screen; }
int SDL_GL_SetAttribute(SDL_GLattr a, int v) { return 0; }
int SDL_GL_GetAttribute(SDL_GLattr a, int* v) { *v = 16; return 0; }
void SDL_GL_SwapBuffers(void) {}
char* SDL_VideoDriverName(char* b, int n) { return strncpy(b, "host", n); }
Uint32 SDL_GetTicks(void) { return host_ms; }
void SDL_Delay(Uint32 ms) { host_ms += ms; }
SDL_RWops* SDL_RWFromFile(const char* f, const char* m) { return NULL; }
SDL_Surface* SDL_LoadBMP_RW(SDL_RWops* r, int f) { return NULL; }
void SDL_FreeSurface(SDL_Surface* s) {}
Uint32 SDL_MapRGB(const SDL_PixelFormat* f, Uint8 r, Uint8 g, Uint8 b) { return 0; }
int SDL_SetColorKey(SDL_Surface* s, Uint32 f, Uint32 k) { return 0; }
void SDL_WM_SetIcon(SDL_Surface* s, Uint8* m) {}
void SDL_WM_SetCaption(const char* t, const char* i) {}
SDL_GrabMode SDL_WM_GrabInput(SDL_GrabMode m) { return m; }
int SDL_ShowCursor(int t) { return 0; }
int SDL_EnableUNICODE(int e) { return 0; }
SDLMod SDL_GetModState(void) { return 0; }
Uint8* SDL_GetKeyState(int* n) { if (n) *n = SDLK_LAST; return keys; }
char* SDL_GetKeyName(SDLKey k) { static char s[8]; snprintf(s, 8, "%d", k); return s; }
int SDL_NumJoysticks(void) { return 0; }
SDL_Joystick* SDL_JoystickOpen(int i) { return NULL; }
int SDL_JoystickOpened(int i) { return 0; }
const char* SDL_JoystickName(int i) { return ""; }
int SDL_JoystickNumAxes(SDL_Joystick* j) { return 0; }
int SDL_JoystickNumButtons(SDL_Joystick* j) { return 0; }
int SDL_JoystickNumHats(SDL_Joystick* j) { return 0; }
void SDL_JoystickClose(SDL_Joystick* j) {}
Uint8 SDL_GetRelativeMouseState(int* x, int* y) { if (x) *x = 0; if (y) *y = 0; return 0; }
Uint8 SDL_GetMouseState(int* x, int* y) { if (x) *x = 0; if (y) *y = 0; return 0; }

int SDL_PollEvent(SDL_Event* e) {
    if (next_line < 0) {
        next_line = 0;
        const char* n = getenv("HOST_KEYS");
        FILE* f = n ? fopen(n, "r") : NULL;
        char s[128], w[8];
        while (f && fgets(s, sizeof s, f)) {
            int ch = 0, k = sscanf(s, "%d %7s %d %d", &line[lines].frame, w, &line[lines].key, &ch);
            if (k < 3) continue;
            line[lines].down = !strcmp(w, "down");
            line[lines++].ch = ch;
        }
        if (f) fclose(f);
    }
    if (next_line >= lines || line[next_line].frame > host_frame) return 0;
    memset(e, 0, sizeof *e);
    if (line[next_line].key >= 1000) {  // 1001: the left button of the mouse, 1003: the right one
        e->type = line[next_line].down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
        e->button.button = line[next_line].key - 1000; e->button.state = line[next_line].down;
        ++next_line;
        return 1;
    }
    e->type = line[next_line].down ? SDL_KEYDOWN : SDL_KEYUP;
    e->key.state = line[next_line].down;
    e->key.keysym.sym = line[next_line].key;
    e->key.keysym.unicode = line[next_line].ch;
    keys[line[next_line].key] = line[next_line].down;
    ++next_line;
    return 1;
}
