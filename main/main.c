// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Forsaken for the Tanmatsu: brings up the badge, reports a crash of the
// previous run and starts the game (components/forsaken/port/app). From
// tanmatsu-descent3's main.c.
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash, a stall or a start that hung only reports it, in crash.txt, and
// goes back to the launcher. Each step of the start has a name and a time
// limit (tpk_start.h) until the game shows its first picture.

#include <stdio.h>
#include <sys/stat.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "f_tanmatsu.h"
#include "run_at.h"
#include "tpk_crashlog.h"
#include "tpk_sdlog.h"
#include "tpk_start.h"

static const char TAG[] = "main";

#define MAX_FILES 20

extern const uint8_t f_code_area[], _f_code_text_end[];  // the engine's code in PSRAM (psram_code/)

static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_start_step_limit("message", 60);
    f_screen_show(message, "Goes back to the launcher in 10 s");
    vTaskDelay(pdMS_TO_TICKS(10000));
    bsp_device_restart_to_launcher();
}

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        tpk_start_step("card");
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, F_SD_MOUNT, MAX_FILES, false);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

void app_main(void) {
    // A watchdog reset can come without a record: that run is over too.
    const bool crashed = tpk_start_begin() || tpk_crashlog_previous_reset_crashed();

    tpk_start_step("settings");
    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    nvs_flash_init();
    f_launcher_volumes();  // here: this stack is in internal memory, and no interrupt of the panel comes while the cache is off

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    tpk_start_step("badge");
    esp_err_t res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    if (mount_sd_card() != ESP_OK) {
        if (crashed) {
            bsp_device_restart_to_launcher();
        }
        fatal_message("No SD card found.\n\n"
                      "The game needs a card with its files in the folder " F_FOLDER ".");
        return;
    }

    tpk_start_step("report");
    mkdir(F_GAME_DIR, 0777);
    mkdir(F_OWN_DIR, 0777);
#ifndef FORSAKEN_RELEASE
    // No serial console on the Tanmatsu: the log goes to the card. Two older ones stay.
    remove(F_OWN_DIR "/forsaken-log.old2.txt");
    rename(F_OWN_DIR "/forsaken-log.old.txt", F_OWN_DIR "/forsaken-log.old2.txt");
    tpk_sdlog_start(F_OWN_DIR "/forsaken-log.txt", F_OWN_DIR "/forsaken-log.old.txt");
#endif

    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "Forsaken %s, ELF %s", app->version, elf);

    // A crash early in start-up must not take its own report with it.
    tpk_crashlog_report_file(F_CRASH);  // in every build; a start after a good run leaves the file alone
    tpk_sdlog_flush();
    if (crashed) {
        ESP_LOGW(TAG, "The previous run crashed (reset reason %d)", (int)esp_reset_reason());
    }
    if (crashed && f_run_goes_on()) {
        ESP_LOGW(TAG, "A run that nobody plays goes on with its next mission");
    } else if (crashed) {
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

    tpk_start_step("screen");
    f_screen_show("Forsaken is starting...", F_FOOTER);
    tpk_sdlog_flush();
    tpk_crashlog_code_range(f_code_area, _f_code_text_end);
    f_tanmatsu_start();
}
