# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.10)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/port-kit/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(application)

# The code that runs from PSRAM (main/psram_code): linked for there, and its bytes moved to flash before the image is made
get_property(f_code_script GLOBAL PROPERTY F_CODE_SCRIPT)
get_property(f_code_fill GLOBAL PROPERTY F_CODE_FILL)
idf_build_get_property(exe EXECUTABLE)
idf_build_get_property(python PYTHON)
target_link_options(${exe} PRIVATE "-T" "${f_code_script}")
set_property(TARGET ${exe} APPEND PROPERTY LINK_DEPENDS ${f_code_script} ${f_code_fill})
add_custom_command(TARGET ${exe} POST_BUILD COMMAND ${python} ${f_code_fill} $<TARGET_FILE:${exe}> VERBATIM)

# A task with its stack in PSRAM must not read the flash chip: the build ends here when the game's task can come to such a call
set(f_calls ${CMAKE_CURRENT_LIST_DIR}/tools/check-flash-calls.py)
set_property(TARGET ${exe} APPEND PROPERTY LINK_DEPENDS ${f_calls})
add_custom_command(TARGET ${exe} POST_BUILD COMMAND ${python} ${f_calls} ${CMAKE_OBJDUMP} $<TARGET_FILE:${exe}> game_main VERBATIM)
