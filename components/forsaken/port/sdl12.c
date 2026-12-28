// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The few calls of SDL 1.2 that the engine makes: the clock, and the keys, the mouse and one gamepad as events.
//
// The gamepad is always there for the engine, under PAD_NAME, so that its place in the settings does not depend on when
// somebody plugs it in; without one it is silent. While a menu is open, or anything but the flight is on the screen, its
// buttons come as the keys that the menus know: every menu works with the pad alone.
#include <SDL.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "f_host.h"
#include "f_pad.h"

extern int SetGamePrefs(void);

// ---- The window that is not there ----
static SDL_VideoInfo   info;
static SDL_PixelFormat format = {.BitsPerPixel = 16, .BytesPerPixel = 2};
static SDL_Surface     screen;

int  SDL_Init(Uint32 flags) { return 0; }
void SDL_Quit(void) {}
char* SDL_GetError(void) { return "none"; }
const SDL_version* SDL_Linked_Version(void) {
    static SDL_version v = {1, 2, 15};
    return &v;
}
const SDL_VideoInfo* SDL_GetVideoInfo(void) { return &info; }
SDL_Surface* SDL_SetVideoMode(int w, int h, int bits, Uint32 flags) {
    screen.format = &format, screen.w = w, screen.h = h;
    return &screen;
}
int  SDL_GL_SetAttribute(SDL_GLattr a, int v) { return 0; }
int  SDL_GL_GetAttribute(SDL_GLattr a, int* v) { return *v = 16, 0; }
void SDL_GL_SwapBuffers(void) {}
char* SDL_VideoDriverName(char* b, int n) { return strncpy(b, "tanmatsu", n); }
SDL_RWops* SDL_RWFromFile(const char* f, const char* m) { return NULL; }
SDL_Surface* SDL_LoadBMP_RW(SDL_RWops* r, int f) { return NULL; }
void SDL_FreeSurface(SDL_Surface* s) {}
Uint32 SDL_MapRGB(const SDL_PixelFormat* f, Uint8 r, Uint8 g, Uint8 b) { return 0; }
int  SDL_SetColorKey(SDL_Surface* s, Uint32 f, Uint32 k) { return 0; }
void SDL_WM_SetIcon(SDL_Surface* s, Uint8* m) {}
void SDL_WM_SetCaption(const char* t, const char* i) {}
SDL_GrabMode SDL_WM_GrabInput(SDL_GrabMode m) { return m; }
int  SDL_ShowCursor(int t) { return 0; }
int  SDL_EnableUNICODE(int e) { return 1; }
Uint32 SDL_GetTicks(void) { return f_host_ms(); }
void SDL_Delay(Uint32 ms) { f_host_sleep_ms((int)ms); }

// ---- Events ----
static SDL_Event queue[128];
static int       first, count;
static Uint8     down[SDLK_LAST];

static SDL_Event* put(int type) {
    if (count == 128) {
        return NULL;
    }
    SDL_Event* e = &queue[(first + count++) % 128];
    memset(e, 0, sizeof(*e));
    e->type = type;
    return e;
}

SDLMod SDL_GetModState(void) {
    return (down[SDLK_LSHIFT] ? KMOD_LSHIFT : 0) | (down[SDLK_RSHIFT] ? KMOD_RSHIFT : 0) | (down[SDLK_LCTRL] ? KMOD_LCTRL : 0) |
           (down[SDLK_RCTRL] ? KMOD_RCTRL : 0) | (down[SDLK_LALT] ? KMOD_LALT : 0) | (down[SDLK_RALT] ? KMOD_RALT : 0);
}

static int letter_of(int key) {
    static const char shifted[][2] = {{'1', '!'}, {'2', '@'}, {'3', '#'}, {'4', '$'}, {'5', '%'}, {'6', '^'}, {'7', '&'},
                                      {'8', '*'}, {'9', '('}, {'0', ')'}, {'-', '_'}, {'=', '+'}, {',', '<'}, {'.', '>'},
                                      {'/', '?'}, {';', ':'}, {'\'', '"'}, {'[', '{'}, {']', '}'}, {'\\', '|'}, {'`', '~'}};
    if (key <= 0 || key >= 127) {
        return 0;
    }
    if (!(SDL_GetModState() & KMOD_SHIFT)) {
        return key;
    }
    for (size_t i = 0; i < sizeof(shifted) / sizeof(shifted[0]); i++) {
        if (shifted[i][0] == key) {
            return shifted[i][1];
        }
    }
    return toupper(key);
}

static void put_key(int key, bool is_down) {
    if (key <= 0 || key >= SDLK_LAST) {
        return;
    }
    down[key]    = is_down;
    SDL_Event* e = put(is_down ? SDL_KEYDOWN : SDL_KEYUP);
    if (e != NULL) {
        e->key.state              = is_down;
        e->key.keysym.sym         = key;
        e->key.keysym.mod         = SDL_GetModState();
        e->key.keysym.unicode     = is_down ? letter_of(key) : 0;
    }
}

// For a run that nobody plays: the screens between two missions wait for a key
void f_tap_enter(void) {
    put_key(SDLK_RETURN, !down[SDLK_RETURN]);
}

// PC set 1 scancodes as the BSP has them (bsp/input.h)
static int key_of(uint16_t code) {
    static const uint16_t plain[0x59] = {
        [0x01] = SDLK_ESCAPE, [0x02] = SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_8, SDLK_9, SDLK_0,
        SDLK_MINUS, SDLK_EQUALS, SDLK_BACKSPACE, SDLK_TAB, SDLK_q, SDLK_w, SDLK_e, SDLK_r, SDLK_t, SDLK_y, SDLK_u, SDLK_i,
        SDLK_o, SDLK_p, SDLK_LEFTBRACKET, SDLK_RIGHTBRACKET, SDLK_RETURN, SDLK_LCTRL, SDLK_a, SDLK_s, SDLK_d, SDLK_f,
        SDLK_g, SDLK_h, SDLK_j, SDLK_k, SDLK_l, SDLK_SEMICOLON, SDLK_QUOTE, SDLK_BACKQUOTE, SDLK_LSHIFT, SDLK_BACKSLASH,
        SDLK_z, SDLK_x, SDLK_c, SDLK_v, SDLK_b, SDLK_n, SDLK_m, SDLK_COMMA, SDLK_PERIOD, SDLK_SLASH, SDLK_RSHIFT,
        SDLK_KP_MULTIPLY, SDLK_LALT, SDLK_SPACE, SDLK_CAPSLOCK, SDLK_F1, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6,
        SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_NUMLOCK, SDLK_SCROLLOCK, SDLK_KP7, SDLK_KP8, SDLK_KP9, SDLK_KP_MINUS,
        SDLK_KP4, SDLK_KP5, SDLK_KP6, SDLK_KP_PLUS, SDLK_KP1, SDLK_KP2, SDLK_KP3, SDLK_KP0, SDLK_KP_PERIOD,
        [0x57] = SDLK_F11, SDLK_F12};
    switch (code) {
        case F_KEY_SPACE_L: return SDLK_LCTRL;  // the outer space bars fire (config.c)
        case F_KEY_SPACE_R: return SDLK_LALT;
        case 0xe01c: return SDLK_RETURN;
        case 0xe01d: return SDLK_RCTRL;
        case 0xe035: return SDLK_KP_DIVIDE;
        case 0xe038: return SDLK_RALT;
        case 0xe047: return SDLK_HOME;
        case 0xe048: return SDLK_UP;
        case 0xe049: return SDLK_PAGEUP;
        case 0xe04b: return SDLK_LEFT;
        case 0xe04d: return SDLK_RIGHT;
        case 0xe04f: return SDLK_END;
        case 0xe050: return SDLK_DOWN;
        case 0xe051: return SDLK_PAGEDOWN;
        case 0xe052: return SDLK_INSERT;
        case 0xe053: return SDLK_DELETE;
        default: return code < 0x59 ? plain[code] : 0;
    }
}

// ---- The gamepad ----
static bool pad_as_keys(void) {
    return !f_binding_a_key() && (f_menu_open() || !f_in_flight());
}
static int menu_key(int button) {
    switch (button) {
        case F_PAD_UP: return SDLK_UP;
        case F_PAD_DOWN: return SDLK_DOWN;
        case F_PAD_LEFT: return SDLK_LEFT;
        case F_PAD_RIGHT: return SDLK_RIGHT;
        case F_PAD_A: return SDLK_RETURN;
        case F_PAD_START: return f_in_flight() ? SDLK_ESCAPE : SDLK_RETURN;  // in a level it opened this menu, and closes it
        case F_PAD_B: return SDLK_ESCAPE;
        case F_PAD_SELECT: return SDLK_ESCAPE;
        case F_PAD_Y: return SDLK_SPACE;
        case F_PAD_X: return SDLK_DELETE;
        case F_PAD_L1: return SDLK_PAGEUP;
        case F_PAD_R1: return SDLK_PAGEDOWN;
        default: return 0;
    }
}
static int      sent[F_PAD_BUTTONS];  // what the engine was told that is down: a key, or -1 for the button itself
static uint32_t pad_was;

static void put_button(int button, bool is_down) {
    if (is_down) {
        const int key = pad_as_keys() ? menu_key(button) : button == F_PAD_START ? SDLK_ESCAPE : 0;
        sent[button]  = key ? key : -1;
    }
    if (sent[button] > 0) {
        put_key(sent[button], is_down);
    } else if (sent[button] < 0) {
        SDL_Event* e = put(is_down ? SDL_JOYBUTTONDOWN : SDL_JOYBUTTONUP);
        if (e != NULL) {
            e->jbutton.button = (Uint8)button;
            e->jbutton.state  = is_down;
        }
    }
    if (!is_down) {
        sent[button] = 0;
    }
}
static void put_axis(int axis, int value) {
    static int16_t was[4];
    if (was[axis] != value) {
        was[axis]    = (int16_t)value;
        SDL_Event* e = put(SDL_JOYAXISMOTION);
        if (e != NULL) {
            e->jaxis.axis  = (Uint8)axis;
            e->jaxis.value = (Sint16)value;
        }
    }
}
static void take_pad(void) {
    f_pad_t pad;
    f_host_pad(&pad);
    uint32_t now = pad.now, pressed = pad.pressed;
    if (pad_as_keys()) {  // the left stick goes through a menu too
        now |= (pad.lx < -16000) << F_PAD_LEFT | (pad.lx > 16000) << F_PAD_RIGHT | (pad.ly < -16000) << F_PAD_UP |
               (pad.ly > 16000) << F_PAD_DOWN;
        pad.lx = pad.ly = pad.rx = pad.ry = 0;
    }
    // One change a picture for each button: a tap between two pictures goes down in this one and up in the next
    const uint32_t is = now | (pressed & ~pad_was);
    for (int i = 0; i < F_PAD_BUTTONS; i++) {
        if ((is ^ pad_was) >> i & 1) {
            put_button(i, is >> i & 1);
        }
    }
    pad_was = is;
    put_axis(0, pad.lx), put_axis(1, pad.ly), put_axis(2, pad.rx), put_axis(3, pad.ry);
}

// An arrow that stays down in a menu goes on, for the lists and the sliders
static void repeat_arrows(void) {
    static const uint16_t arrows[] = {SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT};
    static uint32_t       next[4];
    const uint32_t        now = f_host_ms();
    for (int i = 0; i < 4; i++) {
        if (!down[arrows[i]] || !f_menu_open()) {
            next[i] = 0;
        } else if (next[i] == 0) {
            next[i] = now + 450;
        } else if (now >= next[i]) {
            next[i] = now + 90;
            put_key(arrows[i], true);
        }
    }
}

static void take_mouse(void) {
    f_mouse_t m;
    if (!f_host_mouse(&m)) {
        return;
    }
    if (m.dx || m.dy) {
        SDL_Event* e = put(SDL_MOUSEMOTION);
        if (e != NULL) {
            e->motion.xrel = (Sint16)m.dx;
            e->motion.yrel = (Sint16)m.dy;
        }
    }
    static const Uint8 name[3] = {SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE};
    static uint32_t    was;
    const uint32_t     is = m.now | (m.pressed & ~was);
    for (int i = 0; i < 5; i++) {
        const bool wheel = i >= 3, now = wheel ? (i == 3 ? m.wheel > 0 : m.wheel < 0) : is >> i & 1;
        if (wheel ? !now : now == (was >> i & 1)) {
            continue;
        }
        SDL_Event* e = put(now ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP);
        if (e != NULL) {
            e->button.button = wheel ? (i == 3 ? SDL_BUTTON_WHEELUP : SDL_BUTTON_WHEELDOWN) : name[i];
            e->button.state  = now;
        }
    }
    was = is;
}

// The engine asks until there is no more, once a picture
int SDL_PollEvent(SDL_Event* event) {
    static bool taken;
    if (count == 0 && !taken) {
        taken = true;
        if (f_host_leaving()) {
            SetGamePrefs();  // it writes the settings
            f_host_exit(0);
        }
        f_key_t key;
        while (f_host_key(&key)) {
            put_key(key_of(key.code), key.down);
        }
        f_host_key_done();
        take_pad();
        take_mouse();
        repeat_arrows();
    }
    if (count == 0) {
        taken = false;
        return 0;
    }
    *event = queue[first];
    first  = (first + 1) % 128;
    count--;
    return 1;
}

Uint8* SDL_GetKeyState(int* n) {
    if (n != NULL) {
        *n = SDLK_LAST;
    }
    return down;
}
char* SDL_GetKeyName(SDLKey k) {
    static const struct { uint16_t key; char name[12]; } names[] = {
        {SDLK_ESCAPE, "escape"}, {SDLK_RETURN, "return"}, {SDLK_BACKSPACE, "backspace"}, {SDLK_TAB, "tab"}, {SDLK_SPACE, "space"},
        {SDLK_UP, "up"}, {SDLK_DOWN, "down"}, {SDLK_LEFT, "left"}, {SDLK_RIGHT, "right"}, {SDLK_LCTRL, "left space"},
        {SDLK_LALT, "right space"}, {SDLK_RCTRL, "right ctrl"}, {SDLK_RALT, "right alt"}, {SDLK_LSHIFT, "left shift"},
        {SDLK_RSHIFT, "right shift"}, {SDLK_HOME, "home"}, {SDLK_END, "end"}, {SDLK_PAGEUP, "page up"},
        {SDLK_PAGEDOWN, "page down"}, {SDLK_INSERT, "insert"}, {SDLK_DELETE, "delete"}, {SDLK_CAPSLOCK, "caps lock"}};
    static char text[12];
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (names[i].key == k) {
            return (char*)names[i].name;
        }
    }
    if (k >= SDLK_F1 && k <= SDLK_F12) {
        snprintf(text, sizeof(text), "f%d", k - SDLK_F1 + 1);
    } else if (k > 32 && k < 127 && !(k >= 'A' && k <= 'Z')) {
        snprintf(text, sizeof(text), "%c", k);
    } else {
        return "unknown key";  // also for A to Z: a pilot's file finds a key by its name, and would get 87 for "w"
    }
    return text;
}

int           SDL_NumJoysticks(void) { return 1; }
SDL_Joystick* SDL_JoystickOpen(int i) { return (SDL_Joystick*)&pad_was; }
int           SDL_JoystickOpened(int i) { return 1; }
const char*   SDL_JoystickName(int i) { return PAD_NAME; }
int           SDL_JoystickNumAxes(SDL_Joystick* j) { return 4; }
int           SDL_JoystickNumButtons(SDL_Joystick* j) { return F_PAD_BUTTONS; }
int           SDL_JoystickNumHats(SDL_Joystick* j) { return 0; }
void          SDL_JoystickClose(SDL_Joystick* j) {}
Uint8         SDL_GetRelativeMouseState(int* x, int* y) { return 0; }
Uint8         SDL_GetMouseState(int* x, int* y) { return 0; }
