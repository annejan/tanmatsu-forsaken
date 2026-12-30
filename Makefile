# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
#
# From tanmatsu-descent3: the Makefile of tanmatsu-port-kit's examples/minimal,
# for the Tanmatsu only, with the badge targets from port-kit.mk.
# There are no flash, flashmonitor, erase or monitor targets of its own: a
# Tanmatsu app goes on the badge over badgelink, never over a serial port.

# Device parameters
DEVICE ?= tanmatsu

# Application metadata
APP_SLUG ?= com.annejan.forsaken
APP_TITLE ?= Forsaken
APP_REVISION ?= 3
APP_DIR ?= /int/apps/$(APP_SLUG)

# Build parameters
# RELEASE=1: no log or console (sdkconfigs/release, which keeps the way back to the launcher after a crash), in a build
# folder of its own, with FORSAKEN_RELEASE defined. run.txt works in both.
RELEASE ?= 0
ifeq ($(RELEASE), 1)
VARIANT := -release
VARIANT_SDKCONFIG := ;sdkconfigs/release
endif
# TEST=1: a build for scripts, with a log and in a build folder of its own. All that it writes goes to /sd/forsaken/test, where
# its run.txt is too; a player's saves and settings stay as they are. The game's data and music are the player's. It also compares the
# enemies' table of ways with the one of the old engine (FORSAKEN_NODE_CHECK).
TEST ?= 0
ifeq ($(TEST), 1)
ifeq ($(RELEASE), 1)
$(error "RELEASE=1 or TEST=1, not both")
endif
VARIANT := -test
endif
IDF_VERSION ?= v6.0.2
BUILD ?= build/$(DEVICE)$(VARIANT)
SDKCONFIG_DEFAULTS ?= sdkconfigs/general;sdkconfigs/$(DEVICE)$(VARIANT_SDKCONFIG)
SDKCONFIG ?= sdkconfig_$(DEVICE)$(VARIANT)

# SDK: a .IDF_PATH file, then ./esp-idf, then an EIM install
IDF_PATH ?= $(shell if [ -f .IDF_PATH ]; then cat .IDF_PATH; elif [ -d "`pwd`/esp-idf" ]; then echo "`pwd`/esp-idf"; else echo '$(HOME)/.espressif/$(IDF_VERSION)/esp-idf'; fi)
IDF_TOOLS_PATH ?= $(shell if [ -f .IDF_TOOLS_PATH ]; then cat .IDF_TOOLS_PATH; elif [ -d "`pwd`/esp-idf-tools" ]; then echo "`pwd`/esp-idf-tools"; else echo '$(HOME)/.espressif/tools'; fi)
IDF_SOURCE ?= $(shell if [ -f .IDF_PATH ] || [ -d "`pwd`/esp-idf" ]; then echo '$(IDF_PATH)/export.sh'; else echo '$(HOME)/.espressif/tools/activate_idf_$(IDF_VERSION).sh'; fi)
IDF_EXPORT_QUIET ?= 1
# Compiler jobs at a time
NINJA_FLAGS ?= -j2
IDF_GITHUB_ASSETS ?= dl.espressif.com/github_assets

MAKEFLAGS += --silent
SHELL := /usr/bin/env bash

ifeq ($(DEVICE), tanmatsu)
IDF_TARGET ?= esp32p4
else
$(error "This port runs on the Tanmatsu only: DEVICE=tanmatsu")
endif

IDF_PARAMS := -B $(BUILD) -DFORSAKEN_RELEASE=$(RELEASE) -DFORSAKEN_TEST=$(TEST) -DDEVICE=$(DEVICE) -DSDKCONFIG_DEFAULTS="$(SDKCONFIG_DEFAULTS)" -DSDKCONFIG=$(SDKCONFIG) -DIDF_TARGET=$(IDF_TARGET)

export IDF_PATH
export IDF_TOOLS_PATH
export IDF_GITHUB_ASSETS
export IDF_EXPORT_QUIET

.PHONY: all
all: build

.PHONY: check-sdk
check-sdk:
	@if test -d $(IDF_PATH); then \
		printf '%s\n' "ESP-IDF $(IDF_VERSION) found!"; \
	else \
		printf 'ESP-IDF SDK not found. %s\n' "Install ESP-IDF $(IDF_VERSION) and put its path in .IDF_PATH." >&2; \
		exit 1; \
	fi

.PHONY: build
build: check-sdk
ifeq ($(NINJA_FLAGS),)
	source "$(IDF_SOURCE)" >/dev/null && idf.py $(IDF_PARAMS) build
else
	source "$(IDF_SOURCE)" >/dev/null && idf.py $(IDF_PARAMS) reconfigure && nice ninja -C $(BUILD) $(NINJA_FLAGS) all
endif

.PHONY: reconfigure
reconfigure: check-sdk
	source "$(IDF_SOURCE)" >/dev/null && idf.py $(IDF_PARAMS) reconfigure

.PHONY: menuconfig
menuconfig:
	source "$(IDF_SOURCE)" && idf.py $(IDF_PARAMS) menuconfig

.PHONY: size
size:
	source "$(IDF_SOURCE)" && idf.py $(IDF_PARAMS) size

# An existing sdkconfig_<device> wins over the fragments: delete it with the
# build folder.
.PHONY: clean
clean:
	rm -rf $(BUILD)
	rm -f sdkconfig_*

.PHONY: fullclean
fullclean: clean
	rm -rf build managed_components

APP_EXECUTABLE ?= forsaken.bin

include port-kit/port-kit.mk
