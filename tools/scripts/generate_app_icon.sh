#!/usr/bin/env bash
# Run after editing platinum.svg. Normal builds use the checked-in exports.
set -euo pipefail
cd "$(dirname "$0")/../.."
icon=res/pc_port/icon
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

for size in 16 24 32 48 64 256; do
    rsvg-convert -w "$size" "$icon/platinum.svg" > "$tmp/$size.png"
done
magick "$tmp"/{16,24,32,48,64,256}.png -strip "$icon/platinum.ico"
cp "$tmp/256.png" tools/linuxdeploy/app.png
magick "$tmp/32.png" -depth 8 rgba:- | xxd -i > "$icon/platinum.inc"
