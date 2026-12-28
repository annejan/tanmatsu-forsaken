// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge's keyboard, a USB keyboard, mouse and gamepad: tanmatsu-descent3's d3_input.c, after tanmatsu-jazz2's
// j2_input.c. port/sdl12.c gives the engine what comes out of here.
//
// The power button: the engine ends itself when it next asks for keys, so that a saved game is never half written. In a
// load it does not ask; then this ends the game after LEAVE_MS, or at the second press.
#include <stdatomic.h>
#include <string.h>

#include "badge_hid_host.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "f_host.h"
#include "f_tanmatsu.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char TAG[] = "input";

#define TRIGGER  100  // of 255: pulled
#define LEAVE_MS 3000

static QueueHandle_t bsp_queue, key_queue;
static TaskHandle_t  input_handle;
static atomic_bool   hid_started, leaving, lost;
static atomic_uint   keys_in, keys_out;
static unsigned      raw[8], enters;  // all that the BSP sent, by type, before anything is left out; and Enter's presses

static void send_key(uint16_t code, bool down) {
    const f_key_t key = {.code = code, .down = down};
    atomic_fetch_add(&keys_in, 1);
    if (xQueueSend(key_queue, &key, 0) != pdTRUE) {
        atomic_store(&lost, true);  // a release may be among them: f_host_key() lets go of all keys
    }
}

// ---- What the engine asks for ----
// It looks which keys are down once a picture, so a key that goes down and up within one would do nothing. Each key
// changes once a picture, the rest waits in the queue.
static uint16_t changed[16];
static int      changed_count;
static uint16_t held[24];  // what the engine was told is down
static int      held_count;

static void held_set(uint16_t code, bool down) {
    int i = 0;
    while (i < held_count && held[i] != code) {
        i++;
    }
    if (down && i == held_count && held_count < (int)(sizeof(held) / sizeof(held[0]))) {
        held[held_count++] = code;
    } else if (!down && i < held_count) {
        held[i] = held[--held_count];
    }
}

bool f_host_key(f_key_t* key) {
    if (key_queue == NULL) {
        return false;
    }
    if (atomic_load(&lost)) {
        xQueueReset(key_queue);  // a press in it may have lost its release
        if (held_count > 0) {
            key->code = held[held_count - 1];
            key->down = false;
            held_count--;
            return true;
        }
        atomic_store(&lost, false);
        ESP_LOGW(TAG, "Keys were lost while the game did not take them: all are up");
    }
    if (xQueuePeek(key_queue, key, 0) != pdTRUE) {
        return false;
    }
    for (int i = 0; i < changed_count; i++) {
        if (changed[i] == key->code) {
            return false;
        }
    }
    if (changed_count == sizeof(changed) / sizeof(changed[0])) {
        return false;
    }
    changed[changed_count++] = key->code;
    xQueueReceive(key_queue, key, 0);
    held_set(key->code, key->down);
    atomic_fetch_add(&keys_out, 1);
    ESP_LOGI(TAG, "key %04x %s", key->code, key->down ? "down" : "up");
    return true;
}

void f_host_key_done(void) {
    changed_count = 0;
}

bool f_host_leaving(void) {
    return atomic_load(&leaving);
}

bool f_host_mouse(f_mouse_t* m) {
    static int  x, y, wheel;
    static bool seen;
    memset(m, 0, sizeof(*m));
    if (!atomic_load(&hid_started)) {
        return false;
    }
    badge_hid_state_t st;
    badge_hid_take_state(&st, true, false);
    if (!st.mouse_seen) {
        return false;
    }
    static uint32_t device;  // the kit keeps mouse_seen when the mouse has gone: another one has other numbers
    const uint32_t  now = (uint32_t)st.vid << 16 | st.pid;
    if (st.device_connected && now != device) {
        ESP_LOGI(TAG, "USB device %04X:%04X \"%s\", mouse seen", st.vid, st.pid, st.product);
        device = now;
    }
    if (!seen) {
        ESP_LOGI(TAG, "Mouse: %s %s", st.manufacturer, st.product);
        x = st.mouse_x, y = st.mouse_y, wheel = st.mouse_scroll;
        seen = true;
    }
    m->dx       = st.mouse_x - x;
    m->dy       = st.mouse_y - y;
    m->wheel    = st.mouse_scroll - wheel;
    m->now      = st.mouse.buttons.val & 7;
    m->pressed  = st.mouse_pressed & 7;
    m->released = st.mouse_released & 7;
    x = st.mouse_x, y = st.mouse_y, wheel = st.mouse_scroll;
    return true;
}

// The pad: a task samples it every 10 ms, so that a quick tap between two pictures is not lost.
static atomic_bool pad_there;
static atomic_uint pad_now, pad_seen;
static atomic_int  pad_axis[4];


static void sample_pad(void) {
    if (!atomic_load(&hid_started)) {
        return;
    }
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    if (st.gamepad_seen != atomic_load(&pad_there)) {
        ESP_LOGI(TAG, "Gamepad %04X:%04X \"%s\" %s", st.vid, st.pid, st.product, st.gamepad_seen ? "is there" : "is gone");
    }
    if (!st.gamepad_seen) {
        atomic_store(&pad_there, false);
        atomic_store(&pad_now, 0);
        return;
    }
    const gamepad_report_t* g = &st.gamepad;
    if (!g->valid) {
        return;
    }
    const bool down[] = {
        [F_PAD_A]      = g->buttons.a,      [F_PAD_B]     = g->buttons.b,
        [F_PAD_X]      = g->buttons.x,      [F_PAD_Y]     = g->buttons.y,
        [F_PAD_L1]     = g->buttons.l1,     [F_PAD_R1]    = g->buttons.r1,
        [F_PAD_L2]     = g->buttons.l2 || g->lt > TRIGGER,
        [F_PAD_R2]     = g->buttons.r2 || g->rt > TRIGGER,
        [F_PAD_SELECT] = g->buttons.select, [F_PAD_START] = g->buttons.start,
        [F_PAD_L3]     = g->buttons.l3,     [F_PAD_R3]    = g->buttons.r3,
        [F_PAD_UP]     = g->dpad_up,        [F_PAD_DOWN]  = g->dpad_down,
        [F_PAD_LEFT]   = g->dpad_left,      [F_PAD_RIGHT] = g->dpad_right,
    };
    unsigned b = 0;
    for (unsigned i = 0; i < sizeof(down) / sizeof(down[0]); i++) {
        b |= down[i] ? 1u << i : 0;
    }
    const int axis[4] = {g->lx, g->ly, g->rx, g->ry};
    for (int i = 0; i < 4; i++) {
        const int v = (axis[i] - 128) * 258;
        atomic_store(&pad_axis[i], v < -32767 ? -32767 : v);
    }
    atomic_store(&pad_now, b);
    atomic_fetch_or(&pad_seen, b);
    atomic_store(&pad_there, true);
}

void f_host_pad(f_pad_t* pad) {
    memset(pad, 0, sizeof(*pad));
    const unsigned seen = atomic_exchange(&pad_seen, 0);
    pad->there          = atomic_load(&pad_there);
    if (pad->there) {
        pad->lx      = (int16_t)atomic_load(&pad_axis[0]);
        pad->ly      = (int16_t)atomic_load(&pad_axis[1]);
        pad->rx      = (int16_t)atomic_load(&pad_axis[2]);
        pad->ry      = (int16_t)atomic_load(&pad_axis[3]);
        pad->now     = atomic_load(&pad_now);
        pad->pressed = seen;
    }
}

// ---- The badge's events ----
static void on_scancode(uint32_t code) {
    const bool down = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
    code &= ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
    if (code != BSP_INPUT_SCANCODE_SPACE) {  // the space bars come as navigation events, each with its own name
        send_key((uint16_t)code, down);
    }
}

static void on_navigation(const bsp_input_event_args_navigation_t* nav) {
    switch (nav->key) {
        case BSP_INPUT_NAVIGATION_KEY_SPACE_L: send_key(F_KEY_SPACE_L, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_M: send_key(BSP_INPUT_SCANCODE_SPACE, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_R: send_key(F_KEY_SPACE_R, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN:
            if (nav->state) {
                f_sound_volume(nav->key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP ? 5 : -5);
            }
            break;
        default: break;  // all others come as scancodes too
    }
}

static void input_task(void* arg) {
    (void)arg;
    int64_t leave_at = 0;
    for (;;) {
        bsp_input_event_t event;
        // The BSP's queue has 32 places and loses what does not fit: this empties it at once
        if (xQueueReceive(bsp_queue, &event, pdMS_TO_TICKS(10)) == pdTRUE) {
            raw[(unsigned)event.type % 8]++;
            enters += event.type == INPUT_EVENT_TYPE_SCANCODE && event.args_scancode.scancode == BSP_INPUT_SCANCODE_ENTER;
            if (event.type == INPUT_EVENT_TYPE_SCANCODE) {
                on_scancode(event.args_scancode.scancode);
            } else if (event.type == INPUT_EVENT_TYPE_NAVIGATION) {
                on_navigation(&event.args_navigation);
            } else if (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.type == BSP_INPUT_ACTION_TYPE_AUDIO_JACK) {
                f_sound_jack(event.args_action.state);
            } else if (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON &&
                       event.args_action.state) {
                ESP_LOGI(TAG, "Power button");
                if (leave_at != 0) {
                    f_tanmatsu_quit();
                }
                leave_at = esp_timer_get_time() + LEAVE_MS * 1000;
                atomic_store(&leaving, true);
            }
        }
        if (leave_at != 0 && esp_timer_get_time() > leave_at) {
            ESP_LOGW(TAG, "The game does not answer the power button");
            f_tanmatsu_quit();
        }
        sample_pad();
    }
}

static void usb_task(void* arg) {
    (void)arg;
    // The game gets through its start before the USB host claims its share.
    vTaskDelay(pdMS_TO_TICKS(3000));
    esp_err_t err = bsp_power_set_usb_host_boost_enabled(true);
    if (err == ESP_OK) {
        err = badge_hid_init(bsp_queue);
        if (err != ESP_OK) {
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
    // The port kit gives its two USB tasks priority 2 on core 1, which the drawing (4) can fill
    const char* const names[] = {"usb_events", "hid_events"};
    for (int i = 0; i < 2 && err == ESP_OK; i++) {
        const TaskHandle_t task = xTaskGetHandle(names[i]);
        if (task != NULL) {
            vTaskPrioritySet(task, 6);
        } else {
            ESP_LOGW(TAG, "No task \"%s\": the pad and the mouse can be late", names[i]);
        }
    }
    ESP_LOGI(TAG, "USB host: %s", esp_err_to_name(err));
    atomic_store(&hid_started, err == ESP_OK);
    vTaskDelete(NULL);
}

void f_input_start(void) {
    if (bsp_input_get_queue(&bsp_queue) != ESP_OK || bsp_queue == NULL) {
        ESP_LOGE(TAG, "No input queue");
        return;
    }
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);  // it logs every report
    esp_log_level_set("BADGE_HID_DRIVER", ESP_LOG_ERROR);
    key_queue = xQueueCreate(128, sizeof(f_key_t));
    // Above the game (5) and the drawing (4), as the BSP's own task that reads the keys (f_app.c, raise_key_tasks())
    if (key_queue == NULL || xTaskCreatePinnedToCore(input_task, "f-input", 6144, NULL, 7, &input_handle, 1) != pdPASS) {
        ESP_LOGE(TAG, "The input task did not start");
        return;
    }
    xTaskCreatePinnedToCore(usb_task, "f-usb", 6144, NULL, 4, NULL, 1);
}

void f_input_stop(void) {
    if (input_handle != NULL && input_handle != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(input_handle);
        input_handle = NULL;
    }
    // With a device in, badge_hid_deinit() refuses and the power must stay on: cutting it crashes the host driver
    if (atomic_exchange(&hid_started, false) && badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
}

void f_input_log(void) {
    ESP_LOGI(TAG, "%u keys came in, the game took %u; from the BSP %u scancodes (Enter pressed %u times), %u navigation, %u text, %u other",
             atomic_load(&keys_in), atomic_load(&keys_out), raw[INPUT_EVENT_TYPE_SCANCODE], enters, raw[INPUT_EVENT_TYPE_NAVIGATION],
             raw[INPUT_EVENT_TYPE_KEYBOARD],
             raw[INPUT_EVENT_TYPE_NONE] + raw[INPUT_EVENT_TYPE_ACTION] + raw[INPUT_EVENT_TYPE_LAST]);
}
