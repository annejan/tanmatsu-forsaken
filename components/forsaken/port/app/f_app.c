// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The game's task on the badge, what it asks for (f_host.h), a heartbeat, and the way back to the launcher. From
// tanmatsu-descent3's d3_app.c.

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/device.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "f_host.h"
#include "f_pack.h"
#include "f_music.h"
#include "f_tanmatsu.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "bsp/audio.h"
#include "bsp/input.h"
#include "nvs.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_sdlog.h"
#include "tpk_start.h"

static const char TAG[] = "forsaken";

#define STACK_PSRAM     (256 * 1024)
#define QUIT_TIMEOUT_US 10000000
#define SHOP            "https://www.gog.com/en/game/forsaken"

static TaskHandle_t game_task;
static char         last_message[200];  // the engine's last word to the player

static void fatal(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_sdlog_flush();
    tpk_start_step_limit("message", 60);  // for the player to read; does nothing after the start
    f_screen_show(message, "Goes back to the launcher in 15 s");
    vTaskDelay(pdMS_TO_TICKS(15000));
    f_tanmatsu_quit();
}

// ---- The engine's data with start values: tools/data_image_cc.py ----
// Each source file has a start-up function that gives its data (in PSRAM) and the start values (in flash) to
// sw_data_image_add(). That runs before the scheduler, so it only makes a list. After tanmatsu-shadowwarrior.
typedef struct {
    void*       data;
    const void* image;
    uint32_t    size;
} sw_data_image_t;
#define DATA_IMAGES_MAX 160
static const sw_data_image_t* data_images[DATA_IMAGES_MAX];
static unsigned               data_image_count;

void sw_data_image_add(const sw_data_image_t* image) {
    if (data_image_count < DATA_IMAGES_MAX) {
        data_images[data_image_count] = image;
    }
    data_image_count++;
}
static bool copy_data_images(void) {
    size_t total = 0;
    for (unsigned i = 0; i < data_image_count && i < DATA_IMAGES_MAX; i++) {
        memcpy(data_images[i]->data, data_images[i]->image, data_images[i]->size);
        total += data_images[i]->size;
    }
    ESP_LOGI(TAG, "%u bytes of start values from %u files", (unsigned)total, data_image_count);
    return data_image_count > 0 && data_image_count <= DATA_IMAGES_MAX;
}

// ---- What the engine asks for ----
const char* f_host_dir(void) {
    return F_OWN_DIR;
}
const char* f_host_music_dir(void) {
    return F_GAME_DIR;
}
int64_t f_host_us(void) {
    return esp_timer_get_time();
}
uint32_t f_host_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}
void f_host_sleep_ms(int ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}
void f_host_log(const char* line) {
    // The log on the card cuts a line at 256 characters
    size_t n = strcspn(line, "\r\n");
    while (n > 200) {
        size_t k = 200;
        while (k > 100 && line[k] != ' ') {
            k--;
        }
        ESP_LOGI(TAG, "%.*s", (int)k, line);
        line += k;
        n -= k;
    }
    ESP_LOGI(TAG, "%.*s", (int)n, line);
}
void f_host_message(const char* text) {
    snprintf(last_message, sizeof(last_message), "%s", text);
    ESP_LOGW(TAG, "%s", text);
}
// Free sizes only, never the largest free block: that walks the whole heap with interrupts off, the panel's next refresh
// starts late, and the screen blinks light blue (Descent 3).
void f_host_memory(f_memory_t* m) {
    m->psram           = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    m->psram_lowest    = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
    m->internal        = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    m->internal_lowest = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
}
void f_host_exit(int code) {
    ESP_LOGI(TAG, "The engine ended with %d", code);
    if (code != 0) {
        fatal(last_message[0] ? last_message : "The game ended with an error.");
    }
    f_tanmatsu_quit();
    for (;;) {
    }
}

// ---- Drawing ----
void* f_host_fast_memory(size_t n) {
    // At a cache line: the vector instructions load and store at multiples of 16 only
    return heap_caps_aligned_calloc(64, 1, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static TaskHandle_t      other_task;
static SemaphoreHandle_t other_done;
static void (*other_work)(void*);
static void* other_arg;
static void other_main(void* arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        other_work(other_arg);
        xSemaphoreGive(other_done);
    }
}
void f_host_other_core_start(void (*work)(void*), void* arg) {
    if (other_task == NULL) {
        other_done = xSemaphoreCreateBinary();
        if (other_done == NULL || xTaskCreatePinnedToCore(other_main, "f-draw", 8192, NULL, 4, &other_task, 1) != pdPASS) {
            fatal("No memory for the drawing task.");
        }
    }
    other_work = work;
    other_arg  = arg;
    xTaskNotifyGive(other_task);
}
void f_host_other_core_wait(void) {
    xSemaphoreTake(other_done, portMAX_DELAY);
}
static bool panel_on;
bool f_host_panel(uint16_t** buffers, int n, int w, int h) {
    for (int i = 0; i < n; i++) {
        if ((buffers[i] = tpk_display_alloc_buffer(w, h)) == NULL) {
            return false;
        }
    }
    tpk_start_step("panel");
    const esp_err_t e = tpk_display_init(w, h);
    ESP_LOGI(TAG, "Pictures of %d x %d on the panel: %s", w, h, esp_err_to_name(e));
    panel_on = e == ESP_OK;
    return panel_on;
}
void f_start_over(void) {
    static atomic_flag over = ATOMIC_FLAG_INIT;
    if (!atomic_flag_test_and_set(&over)) {
        tpk_start_done();
        ESP_LOGI(TAG, "The start is over");
    }
}
// The stall detector restarts the badge after CONFIG_TPK_CRASHLOG_STALL_SECONDS without this. The engine shows pictures in
// flight, in every menu and between two missions, and waits for the player nowhere without them. A load shows none: it
// reads files, or computes, which takes at most some seconds.
static atomic_uint progress_ms, longest_ms;
void f_host_progress(void) {
    tpk_crashlog_progress();
    const uint32_t now = f_host_ms(), gap = now - atomic_exchange(&progress_ms, now);
    if (gap < 0x80000000u && gap > atomic_load(&longest_ms)) {
        atomic_store(&longest_ms, gap);
    }
}
uint32_t f_host_longest_ms(void) {
    return atomic_exchange(&longest_ms, 0);
}
void f_host_show(const uint16_t* rgb565) {
    f_start_over();
    f_refresh_picture();
    f_host_progress();
    tpk_display_present_async(rgb565);
}
bool f_host_picture_busy(const uint16_t* rgb565) {
    return tpk_display_picture_busy(rgb565);
}

// ---- Sound ----
static SemaphoreHandle_t sound_lock;
static TaskHandle_t      files_task;
static _Atomic(void (*)(void)) files_work;
static bool sound_on;
static atomic_bool phones;
static void (*sound_fill)(int16_t* stereo, int frames);
static void fill(int16_t* stereo, int frames) {
    sound_fill(stereo, frames);
    if (tpk_audio_get_volume() == 0) {  // the codec's lowest step is not promised to be silent
        memset(stereo, 0, (size_t)frames * 4);
    } else if (!atomic_load(&phones)) {  // one speaker: both sides, or a sound from one side could be missing
        for (int i = 0; i < frames * 2; i += 2) {
            stereo[i] = stereo[i + 1] = (int16_t)((stereo[i] + stereo[i + 1]) >> 1);
        }
    }
}

// The launcher keeps a volume for the speaker and one for headphones: the game starts with them and does not change them.
// NVS reads the flash chip, and the cache is off in that time: a task with its stack in PSRAM, as the game's, must not
// call it. tools/check-flash-calls.py looks for such calls after every link.
static int volumes[2] = {75, 75};
void f_launcher_volumes(void) {
    nvs_handle_t h;
    uint8_t      v;
    if (nvs_open("system", NVS_READONLY, &h) != ESP_OK) {
        return;
    }
    for (int i = 0; i < 2; i++) {
        if (nvs_get_u8(h, i ? "hp.volume" : "speaker.volume", &v) == ESP_OK) {
            volumes[i] = v > 100 ? 100 : v;
        }
    }
    nvs_close(h);
}
static void sound_way(void) {
    const bool p = atomic_load(&phones);
    bsp_audio_set_amplifier(!p);
    tpk_audio_set_volume(volumes[p]);
    ESP_LOGI(TAG, "Volume %d, %s", tpk_audio_get_volume(), p ? "headphones" : "speaker");
}
void f_sound_jack(bool in) {
    atomic_store(&phones, in);
    if (sound_on) {
        sound_way();
    }
}
void f_sound_volume(int change) {
    const bool p = atomic_load(&phones);
    if (sound_on) {
        const int v = volumes[p] + change;
        volumes[p]  = v < 0 ? 0 : v > 100 ? 100 : v;
        sound_way();
    }
}
static void files_main(void* arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        atomic_load(&files_work)();
    }
}
static void music_main(void* arg) {
    (void)arg;
    for (;;) {
        if (!f_music_step()) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
}
bool f_host_sound(void (*mix)(int16_t* stereo, int frames)) {
    tpk_start_step("sound");
    sound_fill = mix;
    sound_lock = xSemaphoreCreateMutex();
    // Above the drawing (4), which can fill core 1; it mostly waits for the card
    if (sound_lock == NULL || xTaskCreatePinnedToCore(files_main, "f-sounds", 6144, NULL, 5, &files_task, 1) != pdPASS) {
        ESP_LOGE(TAG, "No memory: no sound");
        return false;
    }
    // Above the drawing as well: a packet takes about 1 ms, and the music is at most 0.7 s ahead
    if (xTaskCreatePinnedToCore(music_main, "f-music", 8192, NULL, 5, NULL, 1) != pdPASS) {
        ESP_LOGE(TAG, "No memory: no music");
    }
    bool in = false;
    bsp_input_read_action(BSP_INPUT_ACTION_TYPE_AUDIO_JACK, &in);
    atomic_store(&phones, in);
    tpk_audio_set_volume(volumes[in]);
    const esp_err_t e = tpk_audio_start(fill);
    ESP_LOGI(TAG, "Sound: %s", esp_err_to_name(e));
    sound_on = e == ESP_OK;
    if (sound_on) {
        sound_way();
    }
    tpk_start_step_limit("title", 60);  // to the first picture: 1.2 s from data.fpk; the folder data has 5000 files and is slower
    return sound_on;
}
void f_host_sound_lock(bool on) {
    if (sound_lock == NULL) {
        return;
    }
    if (on) {
        xSemaphoreTake(sound_lock, portMAX_DELAY);
    } else {
        xSemaphoreGive(sound_lock);
    }
}
void f_host_sound_work(void (*work)(void)) {
    atomic_store(&files_work, work);
    xTaskNotifyGive(files_task);
}

// Blocks that are zero, as a fresh one mostly is on a PC: the engine may count on it.
void* __real_malloc(size_t size);
void* __wrap_malloc(size_t size) {
    return calloc(1, size ? size : 1);
}

static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    ESP_LOGE(TAG, "No memory for %u bytes (caps 0x%x, %s): PSRAM %u free, internal %u", (unsigned)size,
             (unsigned)caps, function, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}

// The BSP's task that reads the badge's keys and the short press of the power button has priority 0: it runs only while
// a core has nothing to do, and with the engine on one core and the drawing on both that is never. It asks which keys are
// down now, so a press that is over is lost. Volume down comes by way of the timer task, priority 1. Both go above the
// game (5) and the drawing (4), under the panel's task (8). They wait almost all the time. After tanmatsu-jazz2's
// j2_input.c, where no key came in until this was done.
static void raise_key_tasks(void) {
    char name[configMAX_TASK_NAME_LEN];  // FreeRTOS keeps the first configMAX_TASK_NAME_LEN - 1 characters of a name
    strlcpy(name, "Tanmatsu coprocessor interrupt task", sizeof(name));
    const TaskHandle_t key_task = xTaskGetHandle(name);
    if (key_task != NULL) {
        vTaskPrioritySet(key_task, 7);
    } else {
        ESP_LOGE(TAG, "No task \"%s\": keys can get lost", name);
    }
    vTaskPrioritySet(xTimerGetTimerDaemonTaskHandle(), 7);
}

// Every 10 s, also while a level loads or when the engine hangs.
static void heartbeat_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        f_memory_t m;
        f_host_memory(&m);
        ESP_LOGI(TAG, "alive: PSRAM %u free (lowest %u), internal %u free (lowest %u), stack left %u", m.psram, m.psram_lowest,
                 m.internal, m.internal_lowest, game_task != NULL ? (unsigned)uxTaskGetStackHighWaterMark(game_task) : 0u);
        f_input_log();
        f_refresh_log();
        tpk_sdlog_sync();
    }
}

// ---- The game's files ----
// One file of each folder that a player copies; a message that says what to copy and from where.
static bool files_there(char* error, size_t size) {
    static const char* const files[] = {"data/levels/mission.dat", "data/levels/vol2/vol2.mxv", "data/levels/vol2/vol2.bsp",
                                        "data/offsets/font512.off", "data/textures/font512.png"};
    char                     path[96];
    if (f_pack_start(F_GAME_DIR) && f_pack_size(files[0]) >= 0) {
        return true;
    }
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        snprintf(path, sizeof(path), F_GAME_DIR "/%s", files[i]);
        if (access(path, R_OK) != 0) {
            snprintf(error, size,
                     "The files of the game are not on the card.\n\nMissing: %s\n\nPut your own copy of Forsaken in the folder "
                     "%s, prepared as the app's page says. The game is on sale at\n%s",
                     path, F_FOLDER, SHOP);
            return false;
        }
    }
    return true;
}

static void game_main(void* arg) {
    (void)arg;
    game_task = xTaskGetCurrentTaskHandle();
    static char error[400];
    tpk_start_step("files");
    if (!files_there(error, sizeof(error))) {
        fatal(error);
    }
    // The engine asks for these (main.c, missing_folders()), and git and archives lose empty folders
    static const char* const folders[] = {"configs", "pilots", "savegame", "scripts", "logs"};
    for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++) {
        char path[64];
        snprintf(path, sizeof(path), F_OWN_DIR "/%s", folders[i]);
        mkdir(path, 0777);
    }
    tpk_start_step("engine");
    if (!copy_data_images()) {
        fatal("This build of the app is not complete.");
    }
    f_screen_show("Forsaken is starting...", F_FOOTER);
    f_screen_end();
    f_memory_t m;
    f_host_memory(&m);
    ESP_LOGI(TAG, "Starting the engine: PSRAM %u free, internal %u free", m.psram, m.internal);
    tpk_sdlog_flush();
    static char* argv[] = {"forsaken", NULL};
    f_host_exit(forsaken_main(1, argv));
}

void f_tanmatsu_start(void) {
    heap_caps_register_failed_alloc_callback(alloc_failed);
    tpk_start_step("input");
    raise_key_tasks();
    f_input_start();
    // Above the drawing (4), which can fill core 1
    xTaskCreatePinnedToCore(heartbeat_task, "f-heartbeat", 5120, NULL, 5, NULL, 1);
    tpk_crashlog_watch();
    if (xTaskCreatePinnedToCoreWithCaps(game_main, "f-game", STACK_PSRAM, NULL, 5, NULL, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) !=
        pdPASS) {
        fatal("No memory for the game's task.");
    }
}

// ---- The end ----
static void restart_now(void* arg) {
    (void)arg;
    bsp_device_restart_to_launcher();
}

void f_tanmatsu_quit(void) {
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    f_start_over();
    ESP_LOGI(TAG, "Quitting to the launcher");
    // When a step below hangs, the badge still goes back.
    const esp_timer_create_args_t args  = {.callback = restart_now, .name = "f-quit"};
    esp_timer_handle_t            timer = NULL;
    if (esp_timer_create(&args, &timer) == ESP_OK) {
        esp_timer_start_once(timer, QUIT_TIMEOUT_US);
    }
    tpk_sdlog_flush();
    if (sound_on) {  // a restart while the codec plays can leave a light blue screen
        tpk_audio_stop();
    }
    if (panel_on) {
        tpk_display_stats_t t;
        tpk_display_get_stats(&t);
        ESP_LOGI(TAG, "The panel showed %u pictures, %u were replaced by a newer one, %u waits without a signal",
                 (unsigned)t.presented, (unsigned)t.replaced, (unsigned)t.signal_timeouts);
        tpk_display_present_wait_ms(500);
    }
    f_refresh_log();
    f_input_stop();
    if (game_task != NULL && game_task != xTaskGetCurrentTaskHandle()) {
        vTaskSuspend(game_task);
    }
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void __wrap_exit(int status) {
    ESP_LOGI(TAG, "exit(%d)", status);
    f_tanmatsu_quit();
    for (;;) {
    }
}

