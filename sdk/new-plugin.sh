#!/usr/bin/env bash
# Makes a new game plugin from sdk/template (sdk/README.md, "A new plugin"): a Rust crate of its own in DIR,
# with plugin.toml, config.toml, src/lib.rs (a line drawn on screen, the level logged) and a mock-host test.
#   sdk/new-plugin.sh ID DIR
# ID: the plugin's id, lower case letters, digits and hyphens (my-plugin); the library is its name with
# underscores (libmy_plugin.so, my_plugin.dll). DIR must not exist yet. Then, in the dev shell:
#   cd DIR && cargo test                                   # the plugin in the mock host
#   sdk/stage.sh i686-unknown-linux-gnu OUT DIR            # OUT/ID/: plugin.toml, config.toml, libID.so
set -euo pipefail
sdk=$(cd "$(dirname "$0")" && pwd)
[ $# -eq 2 ] || { sed -n '2,9p' "$0" >&2; exit 2; }
id=$1
dir=$2
[[ $id =~ ^[a-z][a-z0-9-]*$ ]] || { echo "new-plugin.sh: ID must be lower case letters, digits and hyphens" >&2; exit 2; }
[ -e "$dir" ] && { echo "new-plugin.sh: $dir exists" >&2; exit 1; }
lib=${id//-/_}
mkdir -p "$dir"
dir=$(cd "$dir" && pwd)
rel=$(realpath --relative-to="$dir" "$sdk")
cp -r "$sdk/template/." "$dir/"
mkdir -p "$dir/.cargo"
cp "$sdk/.cargo/config.toml" "$dir/.cargo/config.toml"
# The SDK's lock file pins the same dependency versions the SDK is tested with (and builds offline).
cp "$sdk/Cargo.lock" "$dir/Cargo.lock"
for f in Cargo.toml plugin.toml config.toml src/lib.rs tests/load.rs; do
  sed -i -e "s|@ID@|$id|g" -e "s|@LIB@|$lib|g" -e "s|@CRATE@|$id|g" -e "s|@SDK@|$rel|g" "$dir/$f"
done
printf '/target\n' > "$dir/.gitignore"
echo "made $dir: plugin $id (library $lib); next: cd $dir && cargo test"
