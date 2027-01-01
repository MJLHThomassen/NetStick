#!/bin/sh
# Remove NetStick, and its files if the person wants that.
# Delete the data in the folder that somebody chose in the dashboard. Other files in it stay.
delete_chosen_folder() {
    [ -f "/Library/Application Support/NetStick/data-folder.txt" ] || return 0
    chosen=$(cat "/Library/Application Support/NetStick/data-folder.txt")
    [ -f "$chosen/netstick.db" ] || return 0
    rm -f "$chosen/netstick.db" "$chosen/netstick.db-wal" "$chosen/netstick.db-shm" "$chosen/https.pem"
    rm -rf "$chosen/files" "$chosen/incoming"
    rmdir "$chosen" || true
}

if [ "$1" = "--as-root" ]; then
    launchctl bootout system/netstick.server 2> /dev/null
    /usr/libexec/ApplicationFirewall/socketfilterfw --remove /Library/NetStick/node > /dev/null
    rm -rf /Library/NetStick /Library/LaunchDaemons/netstick.server.plist /Applications/NetStick.app
    rm -f "/Library/Application Support/NetStick/address.txt"
    if [ "$2" = "--delete-files" ]; then
        delete_chosen_folder
        rm -rf "/Library/Application Support/NetStick"
    fi
    pkgutil --forget netstick.server > /dev/null
    rm -rf "/Applications/Remove NetStick.app"
    exit 0
fi

answer=$(osascript -e 'button returned of (display alert "Do you want to keep your files?" message "If you keep them, they are back when you install NetStick again. The files on your sticks stay in both cases." buttons {"Cancel", "Delete my files", "Keep my files"} default button "Keep my files" cancel button "Cancel")') || exit 0
option=""
if [ "$answer" = "Delete my files" ]; then option=" --delete-files"; fi
osascript - "$0" "$option" <<'SCRIPT' || exit 0
on run {script, option}
    do shell script quoted form of script & " --as-root" & option with administrator privileges
    display alert "NetStick is removed"
end run
SCRIPT
