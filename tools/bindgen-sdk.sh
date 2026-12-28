#!/usr/bin/env bash
# Regenerates the plugin SDK's raw Rust bindings (sdk/rust/bh-sys/src/bindings_*.rs) from the ABI header
# (sdk/include/bh_plugin.h), or with --check verifies that the committed copies are current and that the
# header obeys docs/plugins.md 3.3. Needs the dev shell (bindgen, rustfmt, python3).
#
# bindgen runs once per target, because its layout tests (const asserts of every struct's size, alignment
# and field offsets) are target-specific:
# - bindings_x86.rs serves every i686 target. bindgen must produce it byte for byte for
#   i686-unknown-linux-gnu, i686-w64-windows-gnu (mingw, the plugins' Windows ABI) and
#   i686-pc-windows-msvc (clang-cl, the game's ABI), or the header has a target-dependent layout;
# - bindings_x86_64.rs serves x86_64-unknown-linux-gnu: the x86_64 Linux build's plugins
#   (docs/64bit.md 3.8) and the mock-host tests, which run natively on the x86_64 dev machine;
# - without layout tests the two must be identical, so no type depends on the pointer size.
# --check also compares sdk/tests/abi_layout.c's hand-written numbers with bindgen's layout, its i686
# table with bindings_x86.rs and its x86_64 table with bindings_x86_64.rs.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
hdr=$root/sdk/include/bh_plugin.h
out=$root/sdk/rust/bh-sys/src
check=0
case "${1:-}" in
  --check) check=1 ;;
  "") ;;
  *) echo "usage: $0 [--check]" >&2; exit 2 ;;
esac

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

gen() { # gen <clang target> <output> [bindgen options]
  local target=$1 file=$2
  shift 2
  bindgen "$hdr" \
    --use-core --default-macro-constant-type unsigned \
    --allowlist-item '(bh|BH)_.*' --blocklist-function bh_plugin_entry \
    --rust-target 1.85.0 --rust-edition 2024 --rustfmt-configuration-file "$root/sdk/rustfmt.toml" \
    --raw-line '// Generated from sdk/include/bh_plugin.h by tools/bindgen-sdk.sh. Do not edit.' \
    "$@" -- -ffreestanding -std=c99 --target="$target" -Wno-unused-command-line-argument >"$file"
}

gen i686-unknown-linux-gnu "$tmp/x86-linux.rs"
gen i686-w64-windows-gnu "$tmp/x86-mingw.rs"
gen i686-pc-windows-msvc "$tmp/x86-msvc.rs"
gen x86_64-unknown-linux-gnu "$tmp/x86_64.rs"
gen i686-unknown-linux-gnu "$tmp/x86-nolayout.rs" --no-layout-tests
gen x86_64-unknown-linux-gnu "$tmp/x86_64-nolayout.rs" --no-layout-tests

fail=0
same() { # same <a> <b> <what>
  if ! cmp -s "$1" "$2"; then
    echo "bindgen-sdk: $3" >&2
    diff -u "$1" "$2" | head -40 >&2
    fail=1
  fi
}
same "$tmp/x86-linux.rs" "$tmp/x86-mingw.rs" "i686 Linux and mingw layouts differ"
same "$tmp/x86-linux.rs" "$tmp/x86-msvc.rs" "i686 Linux and MSVC layouts differ"
same "$tmp/x86-nolayout.rs" "$tmp/x86_64-nolayout.rs" "a type depends on the target (x86 and x86_64 differ without layout tests)"

if [ "$check" = 1 ]; then
  same "$tmp/x86-linux.rs" "$out/bindings_x86.rs" "sdk/rust/bh-sys/src/bindings_x86.rs is stale: run tools/bindgen-sdk.sh"
  same "$tmp/x86_64.rs" "$out/bindings_x86_64.rs" "sdk/rust/bh-sys/src/bindings_x86_64.rs is stale: run tools/bindgen-sdk.sh"
  # The C asserts and bindgen's must state the same layout.
  python3 - "$root/sdk/tests/abi_layout.c" "$out/bindings_x86.rs" "$out/bindings_x86_64.rs" <<'EOF' || fail=1
import re, sys
c = open(sys.argv[1]).read()
# The two tables: from `#if defined(__i386__)` to `#elif defined(__x86_64__)`, and from there to `#else`.
m = re.search(r'^#if defined\(__i386__\).*?\n(.*?)^#elif defined\(__x86_64__\)\n(.*?)^#else\n', c, re.M | re.S)
if not m:
    sys.exit('bindgen-sdk: abi_layout.c has no i686 and x86_64 tables')
bad = 0
for arch, table, path in (('i686', m.group(1), sys.argv[2]), ('x86_64', m.group(2), sys.argv[3])):
    rs = open(path).read()
    want = set()
    for t, size, align in re.findall(r'^BH_CHECK_SIZE\((\w+), (\d+), (\d+)\);', table, re.M):
        want.add(('size', t, '', int(size)))
        want.add(('align', t, '', int(align)))
    for t, f, off in re.findall(r'^BH_CHECK_FIELD\((\w+), (\w+), (\d+)\);', table, re.M):
        want.add(('offset', t, f, int(off)))
    got = set()
    for t, n in re.findall(r'\["Size of (\w+)"\]\[::core::mem::size_of::<\w+>\(\) - (\d+)usize\]', rs):
        got.add(('size', t, '', int(n)))
    for t, n in re.findall(r'\["Alignment of (\w+)"\]\[::core::mem::align_of::<\w+>\(\) - (\d+)usize\]', rs):
        got.add(('align', t, '', int(n)))
    for t, f, n in re.findall(r'\["Offset of field: (\w+)::(\w+)"\]\s*\[::core::mem::offset_of!\(\w+, \w+\) - (\d+)usize\]', rs):
        got.add(('offset', t, f.rstrip('_'), int(n)))
    if want != got:
        for x in sorted(want - got):
            print(f'bindgen-sdk: abi_layout.c ({arch}) has', x, 'but bindgen does not', file=sys.stderr)
        for x in sorted(got - want):
            print(f'bindgen-sdk: bindgen ({arch}) has', x, 'but abi_layout.c does not', file=sys.stderr)
        bad = 1
        continue
    print(f'bindgen-sdk: abi_layout.c and bindgen agree on {len(want)} {arch} sizes, alignments and offsets')
sys.exit(bad)
EOF
  if [ "$fail" = 0 ]; then echo "bindgen-sdk: bindings are current"; fi
  exit "$fail"
fi

[ "$fail" = 0 ] || exit 1
cp "$tmp/x86-linux.rs" "$out/bindings_x86.rs"
cp "$tmp/x86_64.rs" "$out/bindings_x86_64.rs"
echo "bindgen-sdk: wrote $out/bindings_x86.rs and bindings_x86_64.rs"
