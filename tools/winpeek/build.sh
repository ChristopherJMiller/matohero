# Build tools/winpeek/peek.exe's binary into build/winpeek/peek.exe (in the dev shell: clang, lld-link,
# llvm-dlltool). No CRT, no Windows SDK: kernel32's seven functions come from kernel32.def.
set -e
here=$(cd "$(dirname "$0")" && pwd)
out=$here/../../build/winpeek
mkdir -p "$out"
llvm-dlltool -m i386 -k -d "$here/kernel32.def" -l "$out/kernel32.lib"
clang --target=i686-pc-windows-msvc -O1 -fno-stack-protector -ffreestanding -fno-builtin -c "$here/peek.c" -o "$out/peek.obj"
lld-link /nologo /subsystem:console /entry:start /nodefaultlib "$out/peek.obj" "$out/kernel32.lib" /out:"$out/peek.exe"
echo "$out/peek.exe"
