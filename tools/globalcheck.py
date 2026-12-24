#!/usr/bin/env python3
"""Find annotated globals that sit inside another annotated global.

A `// GLOBAL:` marker at an address inside an existing global (a field of a struct, an entry
of a table) makes reccmp name that address after the new symbol in the original, so every
function that reads the field stops matching ("identical apart from unnamed addresses").
It happened five times in one day: 0x36074b4 in global_camera, 0x36074a0, 0x64cdd0 in
GameDebug, 0x6c7710 in theLevelEditor, 0x3612a1c in NuTrigTable.

Each matched global's size is its type's size in our build (reccmp reads it from our PDB). An
annotated global whose original address is inside another one's [address, address + size) is
reported, with the field offset to use instead.

  tools/globalcheck.py        after tools/build.py; exits 1 if it finds any
"""
import argparse
import bisect
import logging
import os
import sys
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent


def sized_globals():
    """[(orig address, size in our build, name)] for every global reccmp matched."""
    os.environ["WINEPREFIX"] = str(ROOT / "toolchain" / "wineprefix")
    os.environ.setdefault("WINEDEBUG", "-all")
    os.chdir(ROOT)
    from reccmp.compare import Compare
    sys.path.insert(0, str(ROOT / "tools"))
    import reccmp_fixes
    reccmp_fixes.install()
    from reccmp.compare.db import ImageId
    from reccmp.project.detect import argparse_parse_project_target
    logging.disable(logging.CRITICAL)
    target = argparse_parse_project_target(argparse.Namespace(target="BIONICLE", paths_target=None))
    compare = Compare.from_target(target)
    out = []
    for m in compare.get_variables():
        size = m.size(ImageId.RECOMP) or 0
        out.append((m.orig_addr, size, m.name))
    return sorted(out)


def main():
    sized = sized_globals()
    starts = [o for o, _, _ in sized]
    found = 0
    for orig, size, name in sized:
        if size <= 0:
            continue
        lo = bisect.bisect_right(starts, orig)
        hi = bisect.bisect_left(starts, orig + size)
        for inner, _, inner_name in sized[lo:hi]:
            print(f"{inner:#x} {inner_name} is inside {name} ({orig:#x}, {size:#x} bytes): "
                  f"offset {inner - orig:#x}")
            found += 1
    print(f"{found} globals inside other globals")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
