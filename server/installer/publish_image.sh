#!/bin/sh
# Push the Docker images in a folder as one image, for both kinds of computers.
#   installer/publish_image.sh <image> <version> <folder>
set -e
image=$1
version=$2
folder=$3
for architecture in amd64 arm64; do
    docker load -i "$folder/netstick-docker-$architecture.tar.gz"
    docker tag "netstick:$architecture" "$image:$version-$architecture"
    docker push "$image:$version-$architecture"
done
# Docker picks the right one of the two when somebody downloads this image.
docker buildx imagetools create -t "$image:$version" -t "$image:latest" \
    --annotation "index:org.opencontainers.image.source=https://github.com/MJLHThomassen/NetStick" \
    --annotation "index:org.opencontainers.image.description=The server of NetStick, with the dashboard" \
    --annotation "index:org.opencontainers.image.version=$version" \
    "$image:$version-amd64" "$image:$version-arm64"
