#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The engine of ForsakenX at the commit that patches/engine.patch is for, to work/engine. It stops when that is there.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); to=$root/work/engine
[ -e "$to" ] && { echo "$to is there already" >&2; exit 1; }
mkdir -p "$root/work"
git clone -q https://github.com/ForsakenX/forsaken "$to"
git -C "$to" checkout -q 5b24870
git -C "$to" apply "$root/patches/engine.patch"
