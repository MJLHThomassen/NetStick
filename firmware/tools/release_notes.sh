#!/bin/sh
# Print what is new in this version, from CHANGELOG.md. Add --version to print only the version.
set -e
cd "$(dirname "$0")/.."
version=$(sed -n 's/^set(PROJECT_VER "\(.*\)")$/\1/p' CMakeLists.txt)
if [ "$1" = "--version" ]; then
    echo "$version"
    exit
fi
notes=$(awk -v title="## $version" '$0 == title { found = 1; next } /^## / { found = 0 } found && NF' CHANGELOG.md)
if [ -z "$notes" ]; then
    echo "Add what is new in $version to CHANGELOG.md." >&2
    exit 1
fi
echo "$notes"
