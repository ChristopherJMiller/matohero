#!/usr/bin/env python3
"""Make an import library whose import names keep their C decoration.

  tools/implib.py tools/lib/binkw32.def build/binkw32.lib
  tools/implib.py --llvm-lib LLVM-LIB tools/lib/binkw32.def build-clang/binkw32.lib

lib.exe /DEF turns `BinkOpen@8` into the symbol `_BinkOpen@8` but imports it by the
name `BinkOpen@8` ("no prefix"). binkw32.dll exports `_BinkOpen@8`, so after lib.exe
runs, each short import member's name type is switched to IMPORT_NAME, which imports
by the symbol name itself. A .def file with a `; NAMETYPE: UNDECORATE` line gets
IMPORT_NAME_UNDECORATE instead, which imports `_D3DXMatrixOrthoLH@20` as
`D3DXMatrixOrthoLH` (d3dx9_30.dll's exports). Nothing else in the archive changes.
"""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build  # noqa: E402

IMPORT_NAME = 1
IMPORT_NAME_NOPREFIX = 2
IMPORT_NAME_UNDECORATE = 3
NAMETYPES = {"NAME": IMPORT_NAME, "UNDECORATE": IMPORT_NAME_UNDECORATE}


def nametype(deffile):
    for line in deffile.read_text().splitlines():
        if line.startswith("; NAMETYPE:"):
            return NAMETYPES[line.split(":", 1)[1].strip()]
    return IMPORT_NAME


def patch(lib, nametype=IMPORT_NAME, patch_types=(IMPORT_NAME_NOPREFIX,)):
    data = bytearray(lib.read_bytes())
    assert data[:8] == b"!<arch>\n"
    pos = 8
    patched = 0
    while pos + 60 <= len(data):
        size = int(data[pos + 48:pos + 58].decode().strip())
        body = pos + 60
        # Short import header: Sig1 = 0, Sig2 = 0xffff, then the Type word at offset 18.
        if data[body:body + 4] == b"\0\0\xff\xff":
            ty = int.from_bytes(data[body + 18:body + 20], "little")
            if (ty >> 2) & 7 in patch_types:
                ty = (ty & ~(7 << 2)) | (nametype << 2)
                data[body + 18:body + 20] = ty.to_bytes(2, "little")
                patched += 1
        pos = body + size + (size & 1)
    lib.write_bytes(bytes(data))
    return patched


def make(deffile, out):
    out.parent.mkdir(parents=True, exist_ok=True)
    res = subprocess.run([str(build.MSVC), "lib", "/nologo", "/machine:x86",
                          f"/def:{build.winpath(deffile)}", f"/out:{build.winpath(out)}"],
                         capture_output=True, text=True)
    if not out.exists():
        sys.exit(res.stdout + res.stderr)
    for extra in (out.with_suffix(".exp"),):
        extra.unlink(missing_ok=True)
    return patch(out, nametype(deffile))


def make_llvm(deffile, out, llvm_lib):
    """The same library with llvm-lib, for the clang build (CMakeLists.txt). llvm-lib takes a
    name with @N as already decorated and adds no underscore, so the .def's names get it
    here; it then imports every name as IMPORT_NAME, which is patched to the .def's type."""
    out.parent.mkdir(parents=True, exist_ok=True)
    tmp = out.with_suffix(".def")
    lines = []
    exports = False
    for line in deffile.read_text().splitlines():
        if exports and line[:1].isspace() and line.strip() and not line.strip().startswith(";"):
            line = line[:len(line) - len(line.lstrip())] + "_" + line.lstrip()
        exports = exports or line.strip() == "EXPORTS"
        lines.append(line)
    tmp.write_text("\n".join(lines) + "\n")
    res = subprocess.run([str(llvm_lib), "/nologo", "/machine:x86", f"/def:{tmp}", f"/out:{out}"],
                         capture_output=True, text=True)
    if res.returncode or not out.exists():
        sys.exit(res.stdout + res.stderr)
    return patch(out, nametype(deffile), (IMPORT_NAME, IMPORT_NAME_NOPREFIX))


if __name__ == "__main__":
    args = sys.argv[1:]
    if args[:1] == ["--llvm-lib"]:
        n = make_llvm(Path(args[2]).resolve(), Path(args[3]).resolve(), args[1])
    else:
        n = make(Path(args[0]).resolve(), Path(args[1]).resolve())
    print(f"{n} imports patched")
