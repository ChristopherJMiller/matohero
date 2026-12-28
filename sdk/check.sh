#!/usr/bin/env bash
# The plugin SDK's whole check, without the game. Run it in the dev shell:
#   nix develop --command sdk/check.sh
# 1. the bindings are current and agree with sdk/tests/abi_layout.c (tools/bindgen-sdk.sh --check);
# 2. the header compiles as C99 and C++ on its own, and abi_layout.c's asserts hold for clang on
#    i686-unknown-linux-gnu, i686-w64-windows-gnu and i686-pc-windows-msvc, and for mingw-w64 gcc (its
#    i686 table), and on x86_64-unknown-linux-gnu (its x86_64 table); the game host's plugin.toml parser
#    and load order (src/plugin/manifest_test.c), built for i686 and for x86_64;
# 3. cargo test on the host (x86_64) and on i686-unknown-linux-gnu (run natively, 32-bit glibc);
# 4. the plugins built for x86_64-unknown-linux-gnu as the x86_64 game loads them (sdk/stage.sh: the Rust
#    examples and a plugin made from sdk/template by new-plugin.sh, whose mock-host test runs first): each
#    library is a 64-bit x86-64 ELF that exports only bh_plugin_entry;
# 5. the plugins cross-built as i686-pc-windows-gnu DLLs: each exports only bh_plugin_entry and imports
#    only system DLLs (rustc's layout asserts in bh-sys compile for that target on the way);
# 6. under Wine (if it is on PATH), tests/wine/loader.exe loads each DLL and drives it (for ABI 0.2: a
#    level, the player and hits through the damage filter).
# Wine's prefix is $BH_WINEPREFIX, or sdk/target/wine/prefix (made on first use, about 0.5 GB).
set -euo pipefail

sdk=$(cd "$(dirname "$0")" && pwd)
cd "$sdk"
export CARGO_BUILD_JOBS=${CARGO_BUILD_JOBS:-4}
clang=${BH_CLANG:-clang}
step() { printf '\n== %s\n' "$*"; }

step "bindings and layout numbers"
../tools/bindgen-sdk.sh --check

step "header and layout asserts in C"
mkdir -p target
printf '#include "bh_plugin.h"\ntypedef int bh_header_alone;\n' >target/header-alone.c
for std in c99 c11; do
  "$clang" --target=i686-unknown-linux-gnu -ffreestanding -std=$std -Wall -Wextra -Werror -pedantic \
    -fsyntax-only -I include target/header-alone.c
done
"$clang" -x c++ --target=i686-unknown-linux-gnu -ffreestanding -std=c++11 -Wall -Wextra -Werror -pedantic \
  -fsyntax-only -I include target/header-alone.c
"$clang" --target=x86_64-unknown-linux-gnu -ffreestanding -std=c99 -Wall -Wextra -Werror -pedantic \
  -fsyntax-only -I include target/header-alone.c
for target in i686-unknown-linux-gnu i686-w64-windows-gnu i686-pc-windows-msvc x86_64-unknown-linux-gnu; do
  "$clang" --target=$target -ffreestanding -std=c11 -Wall -Wextra -Werror -pedantic -fsyntax-only \
    -I include tests/abi_layout.c
  echo "clang $target: ok"
done
i686-windows-gnu-cc -std=c11 -Wall -Wextra -Werror -pedantic -fsyntax-only -I include tests/abi_layout.c
echo "mingw-w64 gcc: ok"

step "the game host's manifest parser and load order (src/plugin/manifest_test.c)"
i686-linux-gnu-clang -std=c99 -Wall -Wextra -Werror -I ../src/plugin ../src/plugin/manifest_test.c \
  ../src/plugin/manifest.c -o target/manifest_test
target/manifest_test
# The same for x86_64 with the native compiler (the dev shell's clang has no x86_64 C library of its own).
cc -std=c99 -Wall -Wextra -Werror -I ../src/plugin ../src/plugin/manifest_test.c ../src/plugin/manifest.c \
  -o target/manifest_test64
target/manifest_test64

step "cargo test (host)"
cargo test --workspace --quiet

step "cargo test (i686-unknown-linux-gnu)"
cargo test --workspace --quiet --target i686-unknown-linux-gnu

step "Linux libraries (x86_64-unknown-linux-gnu), staged as the x86_64 game loads them"
rm -rf target/check-template target/stage-x86_64
./new-plugin.sh check-template target/check-template/check-template >/dev/null
(cd target/check-template/check-template && cargo test --quiet)
./stage.sh x86_64-unknown-linux-gnu target/stage-x86_64 hello hello-panic halve-damage event-logger gui-demo \
  test-api target/check-template/check-template >/dev/null
for so in target/stage-x86_64/*/*.so; do
  header=$(llvm-readelf -h "$so")
  grep -q 'Class: *ELF64' <<<"$header" && grep -q 'Machine: *Advanced Micro Devices X86-64' <<<"$header" ||
    { echo "$so: not an x86-64 ELF64 library" >&2; exit 1; }
  exports=$(llvm-nm -D --defined-only "$so" | awk '{print $3}')
  [ "$exports" = bh_plugin_entry ] || { echo "$so exports: $exports" >&2; exit 1; }
  echo "${so#target/stage-x86_64/}: ELF64 x86-64, exports bh_plugin_entry"
done

step "Windows DLLs (i686-pc-windows-gnu)"
cargo build --quiet --target i686-pc-windows-gnu -p bh-sys -p hello -p hello-panic -p hello-c -p halve-damage \
  -p event-logger
win=target/i686-pc-windows-gnu/debug
mkdir -p target/wine
cp "$win/hello.dll" "$win/hello_panic.dll" "$win/halve_damage.dll" "$win/event_logger.dll" target/wine/
cp "$(ls -t "$win"/build/hello-c/*/out/hello_c.dll | head -1)" target/wine/
system_dlls='^(kernel32|msvcrt|ntdll|userenv|ws2_32|bcryptprimitives|api-ms-win-core-synch-l1-2-0)\.dll$'
for dll in hello hello_panic hello_c halve_damage event_logger; do
  f=target/wine/$dll.dll
  exports=$(llvm-objdump -p "$f" | sed -n '/^Export Table:/,/^$/p' | awk '/^ +[0-9]+ +0x/ {print $3}')
  [ "$exports" = bh_plugin_entry ] || { echo "$f exports: $exports" >&2; exit 1; }
  imports=$(llvm-objdump -p "$f" | awk '/DLL Name:/ {print tolower($3)}')
  if echo "$imports" | grep -Evq "$system_dlls"; then
    echo "$f imports a non-system DLL: $(echo "$imports" | grep -Ev "$system_dlls")" >&2
    exit 1
  fi
  echo "$dll.dll: exports bh_plugin_entry; imports $(echo "$imports" | tr '\n' ' ')"
done

step "Wine"
if ! command -v wine >/dev/null; then
  echo "wine is not on PATH: skipped"
  exit 0
fi
i686-windows-gnu-cc -std=c99 -O2 -Wall -Wextra -Werror -msse -I include tests/wine/loader.c -o target/wine/loader.exe
# Every tool that starts Wine renders in software and opens no display (AGENTS.md), though the loader
# draws nothing.
. ../tools/softgpu.sh
unset DISPLAY WAYLAND_DISPLAY
export WINEPREFIX=${BH_WINEPREFIX:-$sdk/target/wine/prefix} WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
run() { # run <dll> <id> <frames> <expected line>...
  local dll=$1 id=$2 frames=$3 out
  shift 3
  out=$(cd target/wine && timeout 300 wine loader.exe "$dll" "$id" "$frames" 2>/dev/null | tr -d '\r')
  for want in "$@"; do
    grep -qxF "$want" <<<"$out" || { printf 'wine %s: missing "%s" in:\n%s\n' "$dll" "$want" "$out" >&2; exit 1; }
  done
  echo "wine $dll: ok"
}
run hello.dll hello 3 \
  "text 3 (16,16) ffffffff: Hello from Rust: frame 3 in FrontEnd" \
  "[hello] 3: shut down after 3 frames" \
  "host: done after 3 frames, plugin enabled, FPU state changed 0 times"
run hello_c.dll hello-c 2 \
  "text 2 (16,64) 80ff80ff: Hello from C: frame 2 in FrontEnd" \
  "host: done after 2 frames, plugin enabled, FPU state changed 0 times"
run hello_panic.dll hello-panic 102 \
  "text 99 (16,48) ff0000ff: hello-panic: frame 99" \
  "[hello-panic] 1: panic in frame: frame 100 is one too many (at examples/hello-panic/src/lib.rs:14:17)" \
  "host: disabled hello-panic: its frame callback returned -1" \
  "host: done after 102 frames, plugin disabled, FPU state changed 0 times"
run halve_damage.dll halve-damage 4 \
  "[halve-damage] 3: level FrontEnd" \
  "[halve-damage] 3: player hit 1: damage 10 -> 5 (type 0x20040, frame 2)" \
  "damage 4: 10 -> 5" \
  "text 4 (16,356) 00ff00ff: halve-damage: 2 hits on the player, damage 20 -> 10" \
  "host: done after 4 frames, plugin enabled, FPU state changed 0 times"
run event_logger.dll event-logger 3 \
  "[event-logger] 3: frame 0: level_start FrontEnd" \
  "[event-logger] 3: frame 2: damage_applied the player: 10 (type 0x20040), health 100 -> 90" \
  "[event-logger] 3: frame 3: level_exit FrontEnd: 0 spawned, 0 removed, 1 hits" \
  "host: done after 3 frames, plugin enabled, FPU state changed 0 times"
wineserver -k 2>/dev/null || true
echo
echo "sdk/check.sh: all passed"
