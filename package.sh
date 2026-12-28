#!/bin/bash
# Builds the release and packs dist/mars-first-qol-<version>.zip
set -e
cd "$(dirname "$0")"
./build.sh
NAME="mars-first-qol-$(cat VERSION)"
rm -rf "dist/$NAME" "dist/$NAME.zip"
mkdir -p "dist/$NAME"
cp build/version.dll install.sh LICENSE "dist/$NAME/"
cp docs/install.txt "dist/$NAME/README.txt"
(cd dist && zip -qr -X "$NAME.zip" "$NAME")
rm -r "dist/$NAME"
(cd dist && sha256sum "$NAME.zip")
