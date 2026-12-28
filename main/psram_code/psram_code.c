// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The code of a flight runs from PSRAM: a line of code that is not in the L2 cache is waited for five times as long when
// it is in flash (NOTES.md, "What a line of code costs"). The launcher's bootloader loads nothing to PSRAM. So the bytes
// are in f_code_image, in flash (fill_image.py puts them there after the link), and the app's first constructor copies
// them. Nothing in the section may run before that: the engine's files have constructors too (data_image_cc.py).
// After tanmatsu-gta and tanmatsu-halflife.
#include <stdint.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_cache.h"
#include "esp_log.h"
#include "esp_system.h"

extern const uint8_t f_code_image[];
extern uint8_t       _f_code_end[];

EXT_RAM_BSS_ATTR __attribute__((aligned(128))) uint8_t f_code_area[F_CODE_KB * 1024];

void f_code_load(void) {
    const size_t size = ((size_t)(_f_code_end - f_code_area) + 127) & ~(size_t)127;
    memcpy(f_code_area, f_code_image, size);
    // It went in through the data cache: write it out, and drop what the instruction cache has of that range
    if (esp_cache_msync(f_code_area, size, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA) != ESP_OK ||
        esp_cache_msync(f_code_area, size, ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST) != ESP_OK) {
        esp_system_abort("psram_code: cache sync failed");
    }
    ESP_EARLY_LOGI("forsaken", "%u bytes of code to PSRAM", (unsigned)size);
}

// Before the priorities that a program and the C++ library use
static void (*const load_first)(void) __attribute__((section(".init_array.00010"), used)) = f_code_load;
