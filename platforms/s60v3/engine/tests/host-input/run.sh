#!/usr/bin/env bash
set -euo pipefail
if (( $# != 2 )); then
    printf 'Usage: %s SDL1_INCLUDE_DIR NEW_OUTPUT_PARENT\n' "$0" >&2
    exit 2
fi
sdl_include=$(realpath "$1")
output_parent=$(realpath "$2")
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
out=$(mktemp -d "$output_parent/cpymo-s60-input.XXXXXXXX")
mkdir -p "$out/fonts" "$out/save"
cp "$root"/assets/fonts/{default.otf,story-pixel.ttf,story-fusion-12.ttf} "$out/fonts/"
python3 - "$root/assets/startup.png" "$out" <<'PY'
import pathlib, sys
image = pathlib.Path(sys.argv[1]).read_bytes()
(pathlib.Path(sys.argv[2]) / 'cpymo_s60_startup_image.h').write_text(
    'static const unsigned char cpymo_s60_startup_png[] = {' +
    ','.join(map(str, image)) + '};\n')
PY
flags=(-std=gnu99 -O1 -g -DS60V3 -DSCREEN_BPP=16 -DDISABLE_FFMPEG_AUDIO
    -DDISABLE_AUDIO -DDISABLE_MOVIE -DEXIT_TO_GAME_SELECTOR -DSTBI_NO_THREAD_LOCALS
    "-DCPYMO_S60_DATA_DIR=\"$out\"" -I"$sdl_include" -I"$root/source" -I"$out")
if [[ ${CPYMO_TEST_SANITIZERS:-0} == 1 ]]; then
    flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
cc "${flags[@]}" -Dmain=cpymo_unused_application_main \
    -c "$root/source/cpymo-backends/sdl1/main.c" -o "$out/main.o"
files=()
for file in "$root"/source/cpymo-backends/sdl1/*.c; do
    if [[ "$file" != */main.c ]]; then files+=("$file"); fi
done
cc "${flags[@]}" "$out/main.o" "$root"/source/cpymo/*.c "${files[@]}" \
    "$root/tests/host-ui/native_stub.c" "$root/tests/host-input/check_input.c" \
    -Wl,--wrap=SDL_GetKeyState,--wrap=cpymo_s60_movie_start,--wrap=cpymo_s60_movie_result \
    -l:libSDL-1.2.so.0 -lm -o "$out/check-input"
(
    cd "$out"
    SDL_VIDEODRIVER=dummy ./check-input | tee input.log
)
printf '%s\n' "$out"
