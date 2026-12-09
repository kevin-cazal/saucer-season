#!/bin/sh
# Verifies the coding style described in README.md:
#   1. every file is formatted exactly as .clang-format dictates;
#   2. no line is longer than 80 columns;
#   3. no function body is longer than 60 lines.
set -eu

cd "$(dirname "$0")/.."
status=0
SOURCES="$(ls src/*.c server/*.c web/*.c 2>/dev/null || true)"
FILES="$SOURCES $(ls src/*.h web/*.h web/SFML/*.h 2>/dev/null || true)"

clang-format --dry-run --Werror $FILES || status=1

if grep -n '.\{81,\}' $FILES; then
    echo "error: lines longer than 80 columns" >&2
    status=1
fi

# With Linux braces a function body starts with "{" and ends with "}" in
# the first column.
awk '
    /^\{/ { start = FNR }
    /^\}/ && start {
        if (FNR - start - 1 > 60) {
            printf "%s:%d: function body of %d lines\n", FILENAME, start,
                   FNR - start - 1
            bad = 1
        }
        start = 0
    }
    END { exit bad }
' $SOURCES || status=1

[ "$status" -eq 0 ] && echo "style: OK"
exit "$status"
