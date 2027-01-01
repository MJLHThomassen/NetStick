#!/bin/sh
# Open the dashboard in the browser.
file="/Library/Application Support/NetStick/address.txt"
if [ -s "$file" ]; then
    exec open "$(cat "$file")"
fi
osascript -e 'display alert "NetStick is not running" message "Restart your Mac, or install NetStick again. Your files stay."'
