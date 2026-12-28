#!/usr/bin/env python3
"""List and extract the files inside bionicle.dat, for data mods (docs/plugins.md 6).

  tools/datfile.py list [--dat DAT] [PATTERN]          every file: its path, size and whether it is packed
  tools/datfile.py extract [--dat DAT] --out DIR PATH...  copies files out, by their paths inside the dat
  tools/datfile.py patch [--dat DAT] --out NEWDAT PATH=FILE...  a copy of the dat in which PATH holds FILE

The paths are the dat's own (backslashes, any case: `GUI\\game_global.guic`); a mod's `data/` folder uses
the same paths (with / or \\), so an extracted file dropped there replaces the game's. PATTERN is a
case-insensitive fnmatch pattern (`gui/*`). DAT defaults to run/game/bionicle.dat. Packed files (NuPP) are
listed but not extracted: the tool doesn't unpack them.

The format is NuDatOpenEx's (src/nu2api/nucore/nufile.c): at the start the header's offset and size; the
header holds the version, the file table (offset, packed length, unpacked length, flags), the name tree
(child, sibling, name offset) and the names. list and extract only read; nothing writes into the game folder.

`patch` is for a data mod on an exe that reads no loose files (the original and the MSVC exe under Wine, or
any build without plugins): NEWDAT is DAT's bytes, then each FILE (at a 0x800 boundary), then a new header
whose entries for those PATHs point at them (unpacked), and the start's offset points at that header. PATH
must be in the dat already. NEWDAT may not be in DAT's folder (the game folder stays as it is). The game
reads it with its `path` switch naming NEWDAT's folder (beside it, links to DAT's Audio and Movies folders):
`-- path Z:\\...\\folder` under Wine, `-- path /.../folder` on Linux, after `--level` (docs/running.md,
"Data mods without plugins"): an absolute path of at most 63 characters (the game copies it into 64 bytes).
"""
import argparse
import fnmatch
import shutil
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read_dat(path):
    with open(path, "rb") as f:
        hoff, hsize = struct.unpack("<ii", f.read(8))
        f.seek(hoff)
        hdr = f.read(hsize)
    ver, nfiles = struct.unpack_from("<ii", hdr, 0)
    pos = 8
    finfo = [struct.unpack_from("<iiii", hdr, pos + 16 * i) for i in range(nfiles)]
    pos += 16 * nfiles
    (treecnt,) = struct.unpack_from("<i", hdr, pos)
    pos += 4
    tree = [struct.unpack_from("<hhi", hdr, pos + 8 * i) for i in range(treecnt)]
    pos += 8 * treecnt
    (namesize,) = struct.unpack_from("<i", hdr, pos)
    pos += 4
    names = hdr[pos : pos + namesize]

    def name(off):
        end = names.index(b"\0", off)
        return names[off:end].decode("latin-1")

    files = []

    def walk(ix, prefix, depth):
        while ix != 0 and depth < 64:
            child, sib, txt = tree[ix]
            n = name(txt)
            if child > 0:
                walk(child, prefix + n + "\\", depth + 1)
            else:
                off, flen, uplen, flags = finfo[-child]
                files.append((prefix + n, off, flen, uplen, flags & 1, -child))
            ix = sib

    walk(tree[0][0], "", 0)
    return ver, files


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for c in ("list", "extract", "patch"):
        p = sub.add_parser(c)
        p.add_argument("--dat", type=Path, default=ROOT / "run" / "game" / "bionicle.dat")
        if c == "list":
            p.add_argument("pattern", nargs="?", default="*")
        else:
            p.add_argument("--out", type=Path, required=True)
            p.add_argument("paths", nargs="+", metavar="PATH=FILE" if c == "patch" else "PATH")
    a = ap.parse_args()
    ver, files = read_dat(a.dat)
    if a.cmd == "patch":
        return patch(a.dat, a.out, files, a.paths)
    if a.cmd == "list":
        pat = a.pattern.replace("/", "\\").lower()
        for path, off, flen, uplen, packed, _ in files:
            if fnmatch.fnmatchcase(path.lower(), pat):
                print(f"{path}\t{uplen}{'\tpacked' if packed else ''}")
        return 0
    by = {f[0].lower(): f for f in files}
    bad = 0
    with open(a.dat, "rb") as dat:
        for want in a.paths:
            f = by.get(want.replace("/", "\\").lower())
            if f is None:
                print(f"datfile: not in the dat: {want}", file=sys.stderr)
                bad = 1
                continue
            path, off, flen, uplen, packed, _ = f
            if packed:
                print(f"datfile: packed, not extracted: {path}", file=sys.stderr)
                bad = 1
                continue
            dat.seek(off)
            out = a.out.joinpath(*path.split("\\"))
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(dat.read(flen))
            print(out)
    return bad


def patch(dat, out, files, specs):
    """A copy of DAT at OUT with each PATH=FILE's FILE appended and its entry pointed at it (the module doc)."""
    if out.resolve().parent == dat.resolve().parent:
        print(f"datfile: {out}: not in the dat's folder (the game folder stays as it is)", file=sys.stderr)
        return 2
    by = {f[0].lower(): f for f in files}
    repl = []
    for spec in specs:
        path, sep, fn = spec.partition("=")
        f = by.get(path.replace("/", "\\").lower())
        if not sep or f is None:
            print(f"datfile: {spec}: not PATH=FILE with PATH in the dat", file=sys.stderr)
            return 2
        repl.append((f, Path(fn).read_bytes()))
    with open(dat, "rb") as fh:
        hoff, hsize = struct.unpack("<ii", fh.read(8))
        fh.seek(hoff)
        hdr = bytearray(fh.read(hsize))
    shutil.copyfile(dat, out)
    with open(out, "r+b") as fh:
        end = fh.seek(0, 2)
        for (path, _, _, _, _, ix), data in repl:
            off = (end + 0x7FF) & ~0x7FF
            fh.seek(off)
            fh.write(data)
            end = off + len(data)
            flags = struct.unpack_from("<i", hdr, 8 + 16 * ix + 12)[0]
            struct.pack_into("<iiii", hdr, 8 + 16 * ix, off, len(data), len(data), flags & ~1)
            print(f"{path}: {len(data)} bytes at {off}")
        hoff = (end + 0x7FF) & ~0x7FF
        fh.seek(hoff)
        fh.write(hdr)
        fh.seek(0)
        fh.write(struct.pack("<ii", hoff, len(hdr)))
    print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
