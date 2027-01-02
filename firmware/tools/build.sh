#!/bin/sh
# Build the firmware for one board, for example: tools/build.sh t_dongle_s3
# Creates two files in build-<board>/:
#   netstick-<board>.bin         for the cable, to write to address 0x0
#   netstick-<board>-update.bin  for updates over Wi-Fi
# Also shows how much flash and RAM the firmware uses.
set -e
board=$1
cd "$(dirname "$0")/.."
if [ ! -f "boards/$board.defaults" ]; then
    echo "Usage: tools/build.sh t_dongle_s3|s3_zero|generic|generic_8mb" >&2
    exit 2
fi
idf.py -B "build-$board" -D SDKCONFIG="build-$board/sdkconfig" \
    -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/$board.defaults" build
idf.py -B "build-$board" size
cd "build-$board"
python -m esptool --chip esp32s3 merge-bin -o "netstick-$board.bin" @flash_args
cp netstick.bin "netstick-$board-update.bin"
