#!/bin/sh
# Open the dashboard, or show its address on a computer without a screen.
file=/var/lib/netstick/address.txt
tries=0
while [ ! -s "$file" ]; do
    tries=$((tries + 1))
    if [ "$tries" -gt 30 ]; then
        echo "NetStick is not running. Start it with: sudo systemctl start netstick" >&2
        exit 1
    fi
    sleep 1
done
address=$(cat "$file")
if [ -n "$DISPLAY$WAYLAND_DISPLAY" ] && command -v xdg-open > /dev/null; then
    exec xdg-open "$address"
fi
ip=$(hostname -I | cut -d ' ' -f 1)
echo "Open this address in your browser:"
echo "$address" | sed "s/localhost/${ip:-localhost}/"
