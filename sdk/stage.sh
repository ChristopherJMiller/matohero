#!/usr/bin/env bash
# Lays the example plugins out as the game loads them (docs/plugins.md 4.5): OUT/<id>/plugin.toml (the
# example's), its config.toml if it has one (4.11), and its library, built for TARGET (release). Run it
# in the dev shell.
#   sdk/stage.sh i686-pc-windows-gnu OUT [EXAMPLE...]     # OUT/hello/hello.dll, for the clang-cl exe
#   sdk/stage.sh i686-unknown-linux-gnu OUT [EXAMPLE...]  # OUT/hello/libhello.so, for the Linux exe
# EXAMPLE: a folder under sdk/examples with a plugin.toml (default: hello hello-panic).
# Then point the game at OUT with BH_PLUGIN_DIR, or copy the folders into a plugins/ folder it searches
# (src/plugin/loader.c).
set -euo pipefail
sdk=$(cd "$(dirname "$0")" && pwd)
[ $# -ge 2 ] || { sed -n '2,9p' "$0" >&2; exit 2; }
target=$1
out=$2
shift 2
examples=${*:-hello hello-panic}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$sdk"
export CARGO_BUILD_JOBS=${CARGO_BUILD_JOBS:-4}
for ex in $examples; do
  toml=examples/$ex/plugin.toml
  [ -f "$toml" ] || { echo "stage.sh: $toml: no such file" >&2; exit 1; }
  id=$(sed -n 's/^id *= *"\([^"]*\)".*/\1/p' "$toml")
  lib=$(sed -n 's/^library *= *"\([^"]*\)".*/\1/p' "$toml")
  cargo build --quiet --release --target "$target" -p "$ex"
  case $target in
    *windows*) file=$lib.dll ;;
    *) file=lib$lib.so ;;
  esac
  rm -rf "${out:?}/$id"
  mkdir -p "$out/$id"
  cp "$toml" "$out/$id/plugin.toml"
  cp "target/$target/release/$file" "$out/$id/$file"
  extra=
  if [ -f "examples/$ex/config.toml" ]; then
    cp "examples/$ex/config.toml" "$out/$id/config.toml"
    extra=" config.toml"
  fi
  echo "$out/$id: plugin.toml$extra $file"
done
