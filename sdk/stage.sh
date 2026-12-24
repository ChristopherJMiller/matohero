#!/usr/bin/env bash
# Lays the example plugins out as the game loads them (docs/plugins.md 4.5): OUT/<id>/plugin.toml (the
# example's), its config.toml if it has one (4.11), and its library, built for TARGET (release). Run it
# in the dev shell.
#   sdk/stage.sh i686-pc-windows-gnu OUT [EXAMPLE...]     # OUT/hello/hello.dll, for the clang-cl exe
#   sdk/stage.sh i686-unknown-linux-gnu OUT [EXAMPLE...]  # OUT/hello/libhello.so, for the Linux exe
# EXAMPLE: a folder under sdk/examples with a plugin.toml (default: hello hello-panic), or the path of a
# plugin's own crate (a folder with Cargo.toml and plugin.toml, as sdk/new-plugin.sh makes; a name with a /).
# A data mod (a plugin.toml without library, docs/plugins.md 6) is copied with its data/ folder; if it has a
# make-data.py, that writes OUT/<id>/data/ from the game's files (BH_DAT: your bionicle.dat).
# Then point the game at OUT with BH_PLUGIN_DIR, or copy the folders into a plugins/ folder it searches
# (src/plugin/loader.c).
set -euo pipefail
sdk=$(cd "$(dirname "$0")" && pwd)
[ $# -ge 2 ] || { sed -n '2,13p' "$0" >&2; exit 2; }
target=$1
out=$2
shift 2
examples=${*:-hello hello-panic}
mkdir -p "$out"
out=$(cd "$out" && pwd)
paths=()
for ex in $examples; do
  case $ex in */*) paths+=("$(cd "$ex" && pwd)") ;; *) paths+=("$sdk/examples/$ex") ;; esac
done
cd "$sdk"
export CARGO_BUILD_JOBS=${CARGO_BUILD_JOBS:-4}
for src in "${paths[@]}"; do
  toml=$src/plugin.toml
  [ -f "$toml" ] || { echo "stage.sh: $toml: no such file" >&2; exit 1; }
  id=$(sed -n 's/^id *= *"\([^"]*\)".*/\1/p' "$toml")
  lib=$(sed -n 's/^library *= *"\([^"]*\)".*/\1/p' "$toml")
  if [ -z "$lib" ]; then
    rm -rf "${out:?}/$id"
    mkdir -p "$out/$id"
    cp "$toml" "$out/$id/plugin.toml"
    [ -d "$src/data" ] && cp -r "$src/data" "$out/$id/data"
    [ -f "$src/make-data.py" ] && python3 "$src/make-data.py" "$out/$id" >/dev/null
    echo "$out/$id: plugin.toml data/ (a data mod: $(find "$out/$id/data" -type f 2>/dev/null | wc -l) files)"
    continue
  fi
  case $src in
    "$sdk"/examples/*)
      cargo build --quiet --release --target "$target" -p "$(basename "$src")"
      built=target ;;
    *)
      (cd "$src" && cargo build --quiet --release --target "$target")
      built=$src/target ;;
  esac
  case $target in
    *windows*) file=$lib.dll ;;
    *) file=lib$lib.so ;;
  esac
  rm -rf "${out:?}/$id"
  mkdir -p "$out/$id"
  cp "$toml" "$out/$id/plugin.toml"
  cp "$built/$target/release/$file" "$out/$id/$file"
  extra=
  if [ -f "$src/config.toml" ]; then
    cp "$src/config.toml" "$out/$id/config.toml"
    extra=" config.toml"
  fi
  echo "$out/$id: plugin.toml$extra $file"
done
