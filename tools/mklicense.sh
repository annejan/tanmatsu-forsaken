#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Writes metadata/LICENSE, the licence file that goes into the app
# repository package with the binary: the overview (LICENSE), then the full
# text of every licence in LICENSES/. The GPL asks that its
# text travels with the program.
#   tools/mklicense.sh [-]   (-: to the screen)

set -euo pipefail
cd "$(dirname "$0")/.."

export LC_ALL=C  # the same order of the texts everywhere
text() {
    cat LICENSE
    for f in LICENSES/*.txt; do
        id=$(basename "$f" .txt)
        printf '\n\n==============================================================================\n%s\n==============================================================================\n\n' "$id"
        cat "$f"
    done
}
if [ "${1:-}" = - ]; then
    text
else
    text > metadata/LICENSE
    echo "metadata/LICENSE: $(wc -c < metadata/LICENSE) bytes"
fi
