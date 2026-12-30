# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Forsaken: the engine (ForsakenX with patches/engine.patch, from tools/get_engine.sh) and the badge's parts (port/).
set(requires esp_timer esp_app_format esp_mm esp_psram esp_lcd esp_driver_dma esp_hw_support pthread fatfs nvs_flash badge-bsp
    tpk_audio tpk_sdlog tpk_crashlog tpk_display tpk_badge_hid tpk_raster tpk_picolibc_fix)

set(engine ${CMAKE_CURRENT_LIST_DIR}/../../work/engine)
file(READ ${CMAKE_CURRENT_LIST_DIR}/../../host/sources.txt names)
string(REGEX MATCHALL "[^ \n]+" names "${names}")
set(engine_srcs)
foreach(name ${names})
    list(APPEND engine_srcs ${engine}/${name}.c)
endforeach()
file(GLOB app_srcs port/app/*.c)
set(glue_srcs port/parts.c port/render.c port/run.c port/sdl12.c)  # they use the engine's headers

if(NOT CMAKE_BUILD_EARLY_EXPANSION AND NOT EXISTS ${engine}/main.c)
    message(FATAL_ERROR "The engine is not there: run tools/get_engine.sh")
endif()

idf_component_register(
    SRCS ${engine_srcs} ${glue_srcs} ${app_srcs} port/draw.c port/f_pack.c port/f_sound.c port/f_music.c port/f_vorbis.c port/libc.c port/run_at.c
    INCLUDE_DIRS port
    PRIV_REQUIRES ${requires}
    LDFRAGMENTS linker.lf
)

set(engine_options
    -w -std=gnu11 -fcommon -fpermissive -fno-strict-aliasing -fsingle-precision-constant -funsigned-char
    -include${CMAKE_CURRENT_LIST_DIR}/shim/badge_compat.h
    -DFLOAT_MATH -DFORSAKEN_PORT -DRENDER_DISABLED -DBSP -DSOUND_SUPPORT -D_GNU_SOURCE -Dglob=f_glob -Dglobfree=f_globfree
    -I${CMAKE_CURRENT_LIST_DIR}/shim -I${engine})
set_source_files_properties(${engine_srcs} ${glue_srcs} PROPERTIES COMPILE_OPTIONS "${engine_options}")
set_property(SOURCE ${engine}/main.c APPEND PROPERTY COMPILE_OPTIONS -Dmain=forsaken_main)
set_source_files_properties(port/f_vorbis.c PROPERTIES COMPILE_OPTIONS "-w;-fsingle-precision-constant;-fno-strict-aliasing")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -msmall-data-limit=0)
if(FORSAKEN_TEST)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE FORSAKEN_TEST=1 FORSAKEN_NODE_CHECK=1)
endif()

# ESP-IDF can put only data without start values in PSRAM (linker.lf). The engine's 0.5 MB with start values go there by
# tools/data_image_cc.py, which runs in front of the compiler for the files that have -DSW_DATA_IMAGE=1.
idf_build_get_property(python PYTHON)
set_property(SOURCE ${engine_srcs} APPEND PROPERTY COMPILE_OPTIONS -DSW_DATA_IMAGE=1)
set_property(SOURCE ${engine_srcs} APPEND PROPERTY OBJECT_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/data_image_cc.py)
set_target_properties(${COMPONENT_LIB} PROPERTIES C_COMPILER_LAUNCHER "${python};${CMAKE_CURRENT_LIST_DIR}/tools/data_image_cc.py")

# exit() goes back to the launcher, malloc() gives zeroes (port/app/f_app.c), and port/app/f_refresh.c times the panel
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=exit" "-Wl,--undefined=__wrap_exit" "-Wl,--wrap=malloc"
    "-Wl,--wrap=dw_gdma_channel_enable_ctrl")
