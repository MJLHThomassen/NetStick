#!/bin/sh
# Format all C files. Install clang-format first: pip install clang-format==23.1.8
# With --check, nothing is changed. It fails if a file is not formatted.
set -e
cd "$(dirname "$0")/.."
if [ "$1" = "--check" ]; then
    options="--dry-run --Werror"
else
    options="-i"
fi
find main components -name '*.[ch]' -exec clang-format $options {} +
