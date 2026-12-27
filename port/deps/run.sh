#!/bin/sh
# Runs the Linux build (build-linux/bionicle) headless: on a private Xvfb, Vulkan through lavapipe, with the
# libraries port/deps/build.sh built (docs/linux.md 7). Never on the desktop.
#
#   port/deps/run.sh OUT SECONDS [SHOT_SECONDS...] [-- GAME_ARGS...]
#
# OUT gets log.txt (the game's and the port's output), bionicle_d3d9.log (DXVK's), shot-T.png (the screen T
# seconds in), user/ (BH_USER_DIR: saves, config), DXVK's shader cache (DXVK_SHADER_CACHE_PATH, default OUT
# rather than ~/.cache/dxvk) and audio.raw, the sound (SDL's disk audio driver: interleaved stereo 32-bit floats
# at 44.1 kHz, in real time; SDL_AUDIO_DRIVER and SDL_AUDIO_DISK_OUTPUT_FILE override it, but headless runs
# never play aloud). The game is stopped after SECONDS. The game folder is
# BH_GAME_DIR (default run/game, read only). BH_WINDOWED (default 1) asks for a window rather than full screen,
# BH_KEEP_ACTIVE (default 1) keeps the game running when the window loses the focus, BH_NUCONFIG (below) seeds
# the user folder's nuconfig.txt. OUT/display names the private display (for xdotool). BH_EXE runs another
# program instead of build-linux/bionicle (a wrapper that starts port/package's exe, for one).
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
D=${BH_DEPS:-$root/build/deps}
out=$1
seconds=$2
shift 2
shots=
while [ $# -gt 0 ] && [ "$1" != "--" ]; do
    shots="$shots $1"
    shift
done
[ "$1" = "--" ] && shift

mkdir -p "$out/user" "$out/cwd"
out=$(cd "$out" && pwd)
unset DISPLAY WAYLAND_DISPLAY
display=:$((90 + $(od -An -N1 -tu1 /dev/urandom) % 100))
echo "$display" > "$out/display"
Xvfb "$display" -screen 0 1024x768x24 -nolisten tcp > "$out/xvfb.log" 2>&1 &
xvfb=$!
trap 'kill $xvfb 2>/dev/null || true' EXIT
sleep 1
export DISPLAY=$display
export BH_GAME_DIR=${BH_GAME_DIR:-$root/run/game} BH_USER_DIR=$out/user
if [ ! -e "$BH_GAME_DIR/bionicle.dat" ]; then
    echo "port/deps/run.sh: no bionicle.dat in BH_GAME_DIR=$BH_GAME_DIR" >&2
    exit 1
fi
export BH_WINDOWED=${BH_WINDOWED:-1} BH_KEEP_ACTIVE=${BH_KEEP_ACTIVE:-1}
# BH_NUCONFIG: a nuconfig.txt for the user folder (the game reads the user's before the game folder's), to
# run with the settings of another install (the Wine prefix's: NU_PCSHADERVER 4, 1024x768).
if [ -n "$BH_NUCONFIG" ]; then
    mkdir -p "$out/user/EIDOS/BIONICLE Heroes"
    cp "$BH_NUCONFIG" "$out/user/EIDOS/BIONICLE Heroes/nuconfig.txt"
fi
# lavapipe only: the i686 driver, or in an x86_64 deps folder (BH_ARCH=x86_64 port/deps/build.sh) the x86_64 one
export VK_DRIVER_FILES=$D/nix/mesa/share/vulkan/icd.d/lvp_icd.i686.json
[ -e "$VK_DRIVER_FILES" ] || VK_DRIVER_FILES=$D/nix/mesa/share/vulkan/icd.d/lvp_icd.x86_64.json
export VK_ICD_FILENAMES=$VK_DRIVER_FILES
export LD_LIBRARY_PATH=$D/nix/vulkan-loader/lib:$D/nix/x11/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export DXVK_WSI_DRIVER=SDL3 DXVK_LOG_PATH=$out DXVK_SHADER_CACHE_PATH=${DXVK_SHADER_CACHE_PATH:-$out}
export SDL_AUDIO_DRIVER=${SDL_AUDIO_DRIVER:-disk} SDL_AUDIO_DISK_OUTPUT_FILE=${SDL_AUDIO_DISK_OUTPUT_FILE:-$out/audio.raw}

cd "$out/cwd"
"${BH_EXE:-$root/build-linux/bionicle}" "$@" > "$out/log.txt" 2>&1 &
game=$!
t=0
while [ "$t" -lt "$seconds" ] && kill -0 $game 2>/dev/null; do
    sleep 1
    t=$((t + 1))
    for s in $shots; do
        if [ "$s" = "$t" ]; then
            timeout 20 xwd -root -silent -display "$display" | magick xwd:- "$out/shot-$t.png" || true
        fi
    done
done
if kill -0 $game 2>/dev/null; then
    kill $game
    echo "killed after ${seconds}s" >> "$out/log.txt"
    # A game stuck in the driver (a lost device) may not stop on SIGTERM.
    for i in 1 2 3 4 5; do
        kill -0 $game 2>/dev/null || break
        sleep 1
    done
    kill -9 $game 2>/dev/null || true
fi
wait $game || echo "exit status $?" >> "$out/log.txt"
