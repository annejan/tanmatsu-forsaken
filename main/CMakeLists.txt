# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
idf_component_register(
	SRCS
		"main.c"
		"psram_code/psram_code.c"
		"psram_code/psram_image.c"
	PRIV_REQUIRES
		esp_app_format
		esp_timer
		fatfs
		nvs_flash
		badge-bsp
		esp_mm
		forsaken
		tpk_sdlog
		tpk_crashlog
	INCLUDE_DIRS
		"."
)

if(FORSAKEN_RELEASE)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE FORSAKEN_RELEASE=1)
endif()
if(FORSAKEN_TEST)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE FORSAKEN_TEST=1)
endif()

# The code of a flight runs from PSRAM (psram_code/). The project's CMakeLists.txt adds the linker script to the link and
# runs fill_image.py after it. The room for it, in flash and in PSRAM; fill_image.py prints what is not used:
set(F_CODE_KB 656)
target_compile_definitions(${COMPONENT_LIB} PRIVATE F_CODE_KB=${F_CODE_KB})
configure_file(psram_code/psram_code.ld.in ${CMAKE_CURRENT_BINARY_DIR}/psram_code.ld @ONLY)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,f_code_load" "-Wl,-u,f_code_image")
set_property(GLOBAL PROPERTY F_CODE_SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/psram_code.ld)
set_property(GLOBAL PROPERTY F_CODE_FILL ${CMAKE_CURRENT_LIST_DIR}/psram_code/fill_image.py)
