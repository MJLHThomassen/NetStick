#!/bin/sh
# Build the firmware for one board, for example: tools/build.sh t_dongle_s3
# Creates build-<board>/netstick-<board>.bin, which can be written to address 0x0.
set -e
board=$1
cd "$(dirname "$0")/.."
if [ ! -f "boards/$board.defaults" ]; then
    echo "Usage: tools/build.sh t_dongle_s3|s3_zero|generic|qemu" >&2
    exit 2
fi
idf.py -B "build-$board" -D SDKCONFIG="build-$board/sdkconfig" \
    -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/$board.defaults" build
cd "build-$board"
python -m esptool --chip esp32s3 merge_bin -o "netstick-$board.bin" @flash_args
