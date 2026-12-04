#!/bin/bash
set -euo pipefail
if [ "$#" -ne 2 ]; then
  echo "Usage: bash build-dmg.sh path/to/unpacked-macos-release path/to/output.dmg" >&2
  exit 2
fi
script_dir="$(cd "$(dirname "$0")" && pwd)"
release="$(cd "$1" && pwd)"
output="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
if [ -e "$output" ]; then
  echo "Refusing to overwrite $output" >&2
  exit 2
fi
app="$release/CPyMO.app"
resources="$app/Contents/Resources"
test -f "$resources/CPyMO-Wordmark.svg"
test -f "$resources/CPyMO.icns"
codesign --verify --deep --strict "$app"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/.release-notes"
for item in Licenses BuildInfo.txt 使用说明.txt; do
  ditto "$release/$item" "$work/.release-notes/$item"
done
for scale in 1 2; do
  swift "$script_dir/background.swift" "$resources/CPyMO-Wordmark.svg" "$work/background-$scale.png" "$scale"
done
tiffutil -cathidpicheck "$work/background-1.png" "$work/background-2.png" -out "$work/background.tiff"
swift "$script_dir/volume-icon.swift" "$resources/CPyMO.icns" "$work/volume.png"
iconset="$work/CPyMO-Installer-Final.iconset"
mkdir "$iconset"
for n in 16 32 128 256 512; do
  sips -z "$n" "$n" "$work/volume.png" --out "$iconset/icon_${n}x${n}.png" >/dev/null
  sips -z "$((n*2))" "$((n*2))" "$work/volume.png" --out "$iconset/icon_${n}x${n}@2x.png" >/dev/null
done
iconutil -c icns "$iconset"
export CPYMO_PREVIEW_WORK="$work" CPYMO_RELEASE_DIR="$release"
python3 -m dmgbuild -s "$script_dir/settings.py" CPyMO "$output"
hdiutil verify "$output"
(cd "$(dirname "$output")" && shasum -a 256 "$(basename "$output")")
