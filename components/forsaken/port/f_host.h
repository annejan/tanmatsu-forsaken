// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What the engine and the renderer ask of the program around them: the app on the badge (port/app), host/port/ on a PC.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

const char* f_host_dir(void);  // the game's folder, absolute, without a slash at the end; "" for the current one
const char* f_host_music_dir(void);  // where the folder music is: the same, but in a build for tests
int64_t     f_host_us(void);
void        f_host_progress(void);  // the game goes on: at each picture and each piece of a file. The badge restarts after 60 s without one
uint32_t    f_host_longest_ms(void);  // between two of them, since the last call of this
uint32_t    f_host_ms(void);  // the engine's clock
void        f_host_sleep_ms(int ms);
void        f_host_log(const char* line);
void        f_log(const char* format, ...) __attribute__((format(printf, 1, 2)));
void        f_host_message(const char* text);  // for the player, if the engine ends now
void        f_host_exit(int code) __attribute__((noreturn));

// Drawing
void* f_host_fast_memory(size_t n);  // internal memory, zeroes, at a multiple of 64
void  f_host_other_core_start(void (*work)(void*), void* arg);  // one piece of work at a time
void  f_host_other_core_wait(void);
bool  f_host_panel(uint16_t** buffers, int n, int w, int h);
void  f_host_show(const uint16_t* rgb565);        // returns at once
bool  f_host_picture_busy(const uint16_t* rgb565);  // the panel may still read it

void  f_host_refreshes(uint32_t* all, uint32_t* late);  // of the panel, since the start

// Sound
bool f_host_sound(void (*fill)(int16_t* stereo, int frames));  // starts to ask for 44100 Hz; false: no speaker
void f_host_sound_lock(bool on);                                // between the task that calls fill() and the others
void f_host_sound_work(void (*work)(void));                     // to be called soon, on a task that may wait for the card

// Input
typedef struct {
    uint16_t code;  // PC set 1 scancode, as the BSP has them; the outer space bars have codes of their own
    bool     down;
} f_key_t;
#define F_KEY_SPACE_L 0xf01d
#define F_KEY_SPACE_R 0xf038
typedef struct {
    int      dx, dy, wheel;           // since the last call; wheel up is positive
    uint32_t now, pressed, released;  // bit 0 left, 1 right, 2 middle; the last two since the last call
} f_mouse_t;
enum {  // buttons of the pad by their place, as on an Xbox pad
    F_PAD_A, F_PAD_B, F_PAD_X, F_PAD_Y, F_PAD_L1, F_PAD_R1, F_PAD_L2, F_PAD_R2, F_PAD_SELECT, F_PAD_START,
    F_PAD_L3, F_PAD_R3, F_PAD_UP, F_PAD_DOWN, F_PAD_LEFT, F_PAD_RIGHT, F_PAD_BUTTONS
};
typedef struct {
    bool     there;
    int16_t  lx, ly, rx, ry;  // positive is right and down
    uint32_t now, pressed;    // 1 << F_PAD_*; pressed: since the last call, also when it is up again
} f_pad_t;
bool f_host_key(f_key_t* key);  // the next key that changed; each key at most once a picture
void f_host_key_done(void);     // the keys of one picture are taken
bool f_host_mouse(f_mouse_t* mouse);
void f_host_pad(f_pad_t* pad);
bool f_host_leaving(void);      // the power button

int  forsaken_main(int argc, char** argv);  // the engine's main()

// Free memory in bytes; the lowest since the start; 0 on a PC. Must not walk the heap: that holds up the panel
typedef struct { unsigned psram, psram_lowest, internal, internal_lowest; } f_memory_t;
void f_host_memory(f_memory_t* memory);

// port/run.c
void run_frame(void);           // once a picture, before the engine asks for keys
bool f_in_flight(void);         // a level is played, and no menu is over it
bool f_binding_a_key(void);     // the menus wait for a key or a button to put an action on
bool f_menu_open(void);
void f_tap_enter(void);         // port/sdl12.c: Enter goes down, at the next call up
#ifdef __cplusplus
}
#endif
