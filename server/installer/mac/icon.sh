#!/bin/sh
# Make the icon of the apps in the format of the Mac: icon.sh <file.icns>
set -e
folder="${1%.icns}.iconset"
mkdir -p "$folder"
for size in 16 32 128 256 512; do
    sips -z $size $size "$(dirname "$0")/icon.png" --out "$folder/icon_${size}x$size.png" > /dev/null
    sips -z $((size * 2)) $((size * 2)) "$(dirname "$0")/icon.png" --out "$folder/icon_${size}x$size@2x.png" > /dev/null
done
iconutil --convert icns --output "$1" "$folder"
