#!/usr/bin/env python3
"""The stack-slot order MSVC 7.1 gives local variables in unoptimised (/Od) code, by name.

Under /Od each local gets its own slot, and the slots don't follow declaration order: they
follow a fixed ranking of the names (the compiler's symbol table order), the same in every
function. So matching a /Od function's locals means choosing names that rank in the order
its slots show (docs/matching.md).

  tools/odrank.py i active record which axisIndex   the names' order, lowest slot first
  tools/odrank.py --c ...                           as C instead of C++ (same so far)

It compiles one test function with an int local per name (one cl run) and reads each
local's slot off its store.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build  # noqa: E402

BASE = 1000  # the value each local is set to is BASE + its index


def ranks(names, ext="cpp"):
    """{name: slot offset below ebp} for one function declaring all the names."""
    with tempfile.TemporaryDirectory(dir=build.ROOT / "build") as tmp:
        tmp = Path(tmp)
        decl = "".join(f"    int {n};\n" for n in names)
        use = "".join(f"    {n} = {BASE + i};\n" for i, n in enumerate(names))
        src = tmp / f"odrank.{ext}"
        src.write_text(f"int odrank(void) {{\n{decl}{use}    return {' + '.join(names)};\n}}\n")
        obj = tmp / "odrank.obj"
        res = subprocess.run([str(build.MSVC), "cl", *build.COMMON_FLAGS, "/Od", "/GF",
                              f"/Fo{build.winpath(obj)}", build.winpath(src)],
                             cwd=tmp, capture_output=True, text=True)
        if not obj.exists():
            sys.exit(res.stdout)
        data = obj.read_bytes()
    slot = {}
    # mov dword ptr [ebp - disp8], imm32 / [ebp - disp32], imm32
    for m in re.finditer(rb"\xc7\x45(.)(....)", data, re.S):
        v = int.from_bytes(m[2], "little") - BASE
        if 0 <= v < len(names):
            slot[names[v]] = 256 - m[1][0]
    for m in re.finditer(rb"\xc7\x85(....)(....)", data, re.S):
        v = int.from_bytes(m[2], "little") - BASE
        if 0 <= v < len(names):
            slot[names[v]] = -int.from_bytes(m[1], "little", signed=True)
    return slot


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="+")
    ap.add_argument("--c", action="store_true", help="compile as C")
    args = ap.parse_args()
    names = list(dict.fromkeys(args.names))
    slot = ranks(names, "c" if args.c else "cpp")
    missing = [n for n in names if n not in slot]
    print(" < ".join(f"{n} ({slot[n]:#x})" for n in sorted(slot, key=slot.get)))
    if missing:
        print("not found:", " ".join(missing))


if __name__ == "__main__":
    main()
