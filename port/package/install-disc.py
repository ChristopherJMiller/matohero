#!/usr/bin/env python3
"""Installs BIONICLE Heroes' data from a PC disc image into a folder: the Linux launcher's
`bionicle-heroes /path/to/disc.iso` (port/package/bionicle-heroes). Python 3's standard library only.

    install-disc.py IMAGE DEST

IMAGE is the PC disc as an .iso (2048-byte sectors, the "No DRM" one too), a raw .bin (MODE1/2352, or the .cue
beside it), or a .zip holding either. This reads the disc's ISO 9660 file system, the installer's database (the
.msi: its File, Component, Directory, Media and MsiFileHash tables) and its cabinet (Main.cab, MSZIP), and writes into
DEST what the port reads at run time, where an install puts it: bionicle.dat, Audio/ (the music and the cutscenes'
speech as .ogg: the port decodes them itself, so the installer's conversion to .wgt isn't needed), Movies/ (.bik)
and nuconfig.txt (the installer's, the same file for every language). Nothing else: no program, no DLL, nothing of
the disc's copy protection. Each file is checked against the installer's size and MD5. DEST is written as
DEST.partial and renamed when complete, so a failed or interrupted install leaves no DEST behind.
"""
import hashlib
import os
import re
import shutil
import struct
import sys
import zipfile
import zlib

SYNC = b"\x00" + b"\xff" * 10 + b"\x00"


def die(msg):
    sys.exit(f"install-disc: {msg}")


class Image:
    """The disc's 2048-byte sectors, from a plain .iso or a raw 2352-byte-sector image (MODE1, or MODE2 form 1)."""

    def __init__(self, f):
        self.f = f
        f.seek(0)
        head = f.read(16)
        self.raw = len(head) == 16 and head[:12] == SYNC
        self.data = (16 if head[15] == 1 else 24) if self.raw else 0

    def read(self, pos, n):
        """n bytes at byte position pos of the 2048-byte-sector data."""
        if not self.raw:
            self.f.seek(pos)
            return self.f.read(n)
        out = bytearray()
        while n > 0:
            lba, off = divmod(pos, 2048)
            take = min(n, 2048 - off)
            self.f.seek(lba * 2352 + self.data + off)
            chunk = self.f.read(take)
            if len(chunk) != take:
                die("the image ends early")
            out += chunk
            pos += take
            n -= take
        return bytes(out)


def iso_tree(img):
    """{folder path tuple: {lowercase name: (name, lba, size, is_dir)}} of the ISO 9660 file system, from the Joliet
    tree if there is one (long names), else the primary one."""
    root = None
    for lba in range(16, 64):
        vd = img.read(lba * 2048, 2048)
        if vd[1:6] != b"CD001" or vd[0] == 255:
            break
        if vd[0] == 1 and root is None:
            root, joliet = vd[156:190], False
        elif vd[0] == 2 and vd[88:91] in (b"%/@", b"%/C", b"%/E"):
            root, joliet = vd[156:190], True
    if root is None:
        die("no ISO 9660 file system on the image (is it the PC disc?)")
    tree = {}

    def walk(path, lba, size):
        data = img.read(lba * 2048, size)
        entries = tree.setdefault(path, {})
        i = 0
        while i < len(data):
            n = data[i]
            if n == 0:  # records don't cross sectors: the rest of this one is padding
                i = (i // 2048 + 1) * 2048
                continue
            rec = data[i:i + n]
            i += n
            raw = rec[33:33 + rec[32]]
            if raw in (b"\x00", b"\x01"):
                continue
            name = raw.decode("utf-16-be" if joliet else "latin-1").split(";")[0].rstrip(".")
            elba, esize = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0]
            is_dir = bool(rec[25] & 2)
            entries[name.lower()] = (name, elba, esize, is_dir)
            if is_dir:
                walk(path + (name.lower(),), elba, esize)

    walk((), struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0])
    return tree


def disc_names(long, short=None):
    """The names a file or folder called LONG (8.3 name SHORT) may have on the disc: its own, the 8.3 one, and ISO
    9660 level 1's (upper case, other characters as _, 8.3 truncated)."""
    names = [long.lower()]
    if short:
        names.append(short.lower())
    m = re.sub(r"[^a-z0-9_.]", "_", long.lower())
    base, dot, ext = m.rpartition(".") if "." in m else (m, "", "")
    names.append(base[:8] + ("." + ext[:3] if dot else ""))
    return names


def iso_find(tree, parts):
    """parts: [(long, short)] from the disc's root; (lba, size) of the file, or None."""
    path = ()
    for k, (long, short) in enumerate(parts):
        entries = tree.get(path, {})
        hit = next((entries[n] for n in disc_names(long, short) if n in entries), None)
        if hit is None:
            return None
        if k == len(parts) - 1:
            return None if hit[3] else (hit[1], hit[2])
        path = path + (hit[0].lower(),)
    return None


# --- The installer's database: a compound file (OLE) with the MSI tables as streams.

MSI_CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._"


def msi_stream_name(name):
    out = []
    for ch in name:
        c = ord(ch)
        if 0x3800 <= c < 0x4800:
            c -= 0x3800
            out += [MSI_CHARS[c & 0x3F], MSI_CHARS[(c >> 6) & 0x3F]]
        elif 0x4800 <= c < 0x4840:
            out.append(MSI_CHARS[c - 0x4800])
        elif c == 0x4840:
            out.append("!")
        else:
            out.append(ch)
    return "".join(out)


def cfb_streams(data):
    """{stream name: bytes} of a compound file's streams, names decoded as an MSI's."""
    if data[:8] != bytes.fromhex("d0cf11e0a1b11ae1"):
        die("the installer's database is not a compound file")
    ssz = 1 << struct.unpack_from("<H", data, 0x1E)[0]
    msz = 1 << struct.unpack_from("<H", data, 0x20)[0]
    first_dir, = struct.unpack_from("<I", data, 0x30)
    cutoff, first_mini, _, first_difat, n_difat = struct.unpack_from("<IIIII", data, 0x38)

    def sector(i):
        return data[(i + 1) * ssz:(i + 2) * ssz]

    difat = list(struct.unpack_from("<109I", data, 0x4C))
    nxt = first_difat
    for _ in range(n_difat):
        s = sector(nxt)
        difat += struct.unpack_from(f"<{ssz // 4 - 1}I", s)
        nxt, = struct.unpack_from("<I", s, ssz - 4)
    fat = []
    for s in difat:
        if s < 0xFFFFFFFA:
            fat += struct.unpack(f"<{ssz // 4}I", sector(s))

    def chain(start, table):
        out = []
        while start < 0xFFFFFFFA and len(out) <= len(table):
            out.append(start)
            start = table[start]
        return out

    dirdata = b"".join(sector(s) for s in chain(first_dir, fat))
    entries = []
    for i in range(0, len(dirdata), 128):
        e = dirdata[i:i + 128]
        n, = struct.unpack_from("<H", e, 0x40)
        entries.append((e[:max(n - 2, 0)].decode("utf-16-le"), e[0x42], struct.unpack_from("<I", e, 0x74)[0],
                        struct.unpack_from("<I", e, 0x78)[0]))
    root = next(e for e in entries if e[1] == 5)
    ministream = b"".join(sector(s) for s in chain(root[2], fat))
    minifat = []
    for s in chain(first_mini, fat):
        minifat += struct.unpack(f"<{ssz // 4}I", sector(s))
    streams = {}
    for name, kind, start, size in entries:
        if kind != 2:
            continue
        if size < cutoff:
            body = b"".join(ministream[s * msz:(s + 1) * msz] for s in chain(start, minifat))
        else:
            body = b"".join(sector(s) for s in chain(start, fat))
        streams[msi_stream_name(name)] = body[:size]
    return streams


def msi_tables(data, wanted):
    """{table: [row dict]} of the tables in WANTED, from an .msi's bytes."""
    st = cfb_streams(data)
    pool, sdata = st["!_StringPool"], st["!_StringData"]
    cp, flags = struct.unpack_from("<HH", pool, 0)
    ref = 3 if flags & 0x8000 else 2
    try:
        codec = f"cp{cp}" if cp else "latin-1"
        "".encode(codec)
    except LookupError:
        codec = "latin-1"
    strings = [None]
    i, off = 4, 0
    while i + 4 <= len(pool):
        n, refs = struct.unpack_from("<HH", pool, i)
        i += 4
        if n == 0 and refs:  # a string of 64 KB or more: this entry has the length's high word
            lo, _ = struct.unpack_from("<HH", pool, i)
            i += 4
            n = (refs << 16) | lo
        strings.append(sdata[off:off + n].decode(codec, "replace"))
        off += n

    def column(buf, rows, at, width):
        return [int.from_bytes(buf[at + r * width:at + (r + 1) * width], "little") for r in range(rows)]

    cols = st["!_Columns"]
    rows = len(cols) // (2 * ref + 4)
    at = 0
    tab = column(cols, rows, at, ref)
    at += rows * ref
    num = column(cols, rows, at, 2)
    at += rows * 2
    name = column(cols, rows, at, ref)
    at += rows * ref
    typ = column(cols, rows, at, 2)
    schema = {}
    for t, n, c, ty in zip(tab, num, name, typ):
        schema.setdefault(strings[t], []).append((n ^ 0x8000, strings[c], ty ^ 0x8000))
    out = {}
    for t in wanted:
        cols = sorted(schema[t])
        widths = []
        for _, _, ty in cols:
            if ty & 0x0800 and (ty & ~0x1000) != 0x0900:
                widths.append(ref)
            elif (ty & ~0x1000) == 0x0900 or (ty & 0xFF) <= 2:
                widths.append(2)
            else:
                widths.append(4)
        buf = st.get("!" + t, b"")
        rows = len(buf) // sum(widths)
        values, at = [], 0
        for (_, c, ty), w in zip(cols, widths):
            raw = column(buf, rows, at, w)
            at += rows * w
            if ty & 0x0800 and w == ref:
                values.append([strings[v] if v < len(strings) else None for v in raw])
            else:
                values.append([(v ^ (1 << (8 * w - 1))) if v else None for v in raw])
        out[t] = [{c: values[k][r] for k, (_, c, _) in enumerate(cols)} for r in range(rows)]
    return out


def long_short(field):
    """An MSI name field `short|long` (or one name): (long, short)."""
    short, _, long = field.rpartition("|")
    return long, (short or None)


def install_paths(tables):
    """{File key: (target path under INSTALLDIR or None, [(long, short)] of its source path on the disc)}. A
    Directory row's DefaultDir is `target[:source]`, each `short|long` or ".", the parent folder itself."""
    dirs = {r["Directory"]: r for r in tables["Directory"]}

    def chain(ident):  # [(ident, target name, source name)] from the root (SourceDir, no name) down to IDENT
        out = []
        while ident in dirs and len(out) <= len(dirs):
            r = dirs[ident]
            target, _, source = r["DefaultDir"].partition(":")
            if r["Directory_Parent"]:
                out.append((ident, target, source or target))
            ident = r["Directory_Parent"]
        return list(reversed(out))

    comps = {r["Component"]: r for r in tables["Component"]}
    out = {}
    for f in tables["File"]:
        c = chain(comps[f["Component_"]]["Directory_"])
        name = long_short(f["FileName"])
        source = [long_short(s) for _, _, s in c if s != "."] + [name]
        idents = [i for i, _, _ in c]
        target = None
        if "INSTALLDIR" in idents:
            below = c[idents.index("INSTALLDIR") + 1:]
            target = "/".join([long_short(t)[0] for _, t, _ in below if t != "."] + [name[0]])
        out[f["File"]] = (target, source)
    return out


def wanted(target):
    """The files the port reads at run time (docs/linux.md 4.6)."""
    t = target.lower()
    return t in ("bionicle.dat", "nuconfig.txt") or (t.startswith("audio/") and t.endswith(".ogg")) or \
        (t.startswith("movies/") and t.endswith(".bik"))


class Reader:
    """Sequential reads of a file on the image."""

    def __init__(self, img, pos):
        self.img, self.pos = img, pos

    def read(self, n):
        b = self.img.read(self.pos, n)
        self.pos += n
        return b


def extract_cab(img, lba, size, jobs, out):
    """Writes the cabinet's files in JOBS ({file key: target}) under OUT, MSZIP decompressed."""
    base = lba * 2048
    h = img.read(base, 36)
    sig, _, cb, _, coff_files, _, _, _, n_folders, n_files, flags = struct.unpack_from("<4sIIIIIBBHHH", h)
    if sig != b"MSCF":
        die("the cabinet is not a Microsoft cabinet")
    at = 36
    res_folder = res_data = 0
    if flags & 4:
        res_hdr, res_folder, res_data = struct.unpack_from("<HBB", img.read(base + at, 4))
        at += 4 + res_hdr
    folders = []
    for i in range(n_folders):
        start, n_data, kind = struct.unpack_from("<IHH", img.read(base + at, 8))
        folders.append((start, n_data, kind))
        at += 8 + res_folder
    r = Reader(img, base + coff_files)
    files = []
    for i in range(n_files):
        fsize, foff, ifolder, _, _, _ = struct.unpack("<IIHHHH", r.read(16))
        name = bytearray()
        while (c := r.read(1)) != b"\x00":
            name += c
        files.append((ifolder, foff, fsize, name.decode("latin-1")))
    written = {}
    for k, (start, n_data, kind) in enumerate(folders):
        mine = sorted((f for f in files if f[0] == k and f[3] in jobs), key=lambda f: f[1])
        if not mine:
            continue
        if kind & 0x0F not in (0, 1):
            die(f"the cabinet's folder {k} is compressed with type {kind & 0x0F} (only MSZIP is supported)")
        r = Reader(img, base + start)
        pos = 0  # in the folder's uncompressed data
        history = b""
        fi = 0
        handle = None
        for _ in range(n_data):
            _, cb_data, cb_uncomp = struct.unpack("<IHH", r.read(8))
            r.read(res_data)
            block = r.read(cb_data)
            if kind & 0x0F == 1:
                if block[:2] != b"CK":
                    die("a cabinet block without its MSZIP signature")
                d = zlib.decompressobj(-15, zdict=history) if history else zlib.decompressobj(-15)
                data = d.decompress(block[2:]) + d.flush()
                history = (history + data)[-32768:]
            else:
                data = block
            if len(data) != cb_uncomp:
                die("a cabinet block decompressed to the wrong size")
            # The parts of this block that belong to the wanted files.
            end = pos + len(data)
            while fi < len(mine) and mine[fi][1] < end:
                _, foff, fsize, key = mine[fi]
                if handle is None:
                    dest = os.path.join(out, jobs[key])
                    os.makedirs(os.path.dirname(dest), exist_ok=True)
                    handle = (open(dest, "wb"), hashlib.md5(), key)
                lo, hi = max(foff, pos), min(foff + fsize, end)
                if hi > lo:
                    chunk = data[lo - pos:hi - pos]
                    handle[0].write(chunk)
                    handle[1].update(chunk)
                if foff + fsize <= end:
                    handle[0].close()
                    written[key] = handle[1].digest()
                    handle = None
                    fi += 1
                else:
                    break
            pos = end
            if fi >= len(mine):
                break
        if fi < len(mine):
            die("the cabinet ended before its files")
        print(f"install-disc: cabinet folder {k + 1} of {len(folders)}: {len(mine)} files", flush=True)
    return written


def open_image(path):
    """A seekable file of the disc's sectors from PATH (.iso, .bin, .cue or a .zip of one)."""
    low = path.lower()
    if low.endswith(".cue"):
        with open(path, errors="replace") as f:
            m = re.search(r'^\s*FILE\s+"?([^"\n]+?)"?\s+BINARY', f.read(), re.M | re.I)
        if not m:
            die(f"{path}: no BINARY file in the .cue")
        return open(os.path.join(os.path.dirname(path), m.group(1)), "rb")
    if zipfile.is_zipfile(path):
        z = zipfile.ZipFile(path)
        members = [m for m in z.infolist() if m.filename.lower().endswith((".iso", ".bin", ".img"))]
        if not members:
            die(f"{path}: no .iso or .bin inside")
        return z.open(max(members, key=lambda m: m.file_size))
    return open(path, "rb")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__.split("\n\n")[1])
    image, dest = sys.argv[1], os.path.abspath(sys.argv[2])
    if os.path.exists(dest):
        die(f"{dest} is there already")
    img = Image(open_image(image))
    tree = iso_tree(img)
    root = tree[()]
    msi = next((e for n, e in root.items() if n.endswith(".msi") and not e[3]), None)
    if msi is None:
        die(f"{image}: no installer database (.msi) at the disc's root: is it the BIONICLE Heroes PC disc?")
    tables = msi_tables(img.read(msi[1] * 2048, msi[2]), ["File", "Component", "Directory", "Media", "MsiFileHash"])
    paths = install_paths(tables)
    files = {f["File"]: f for f in tables["File"]}
    hashes = {}
    for h in tables["MsiFileHash"]:
        hashes[h["File_"]] = b"".join(struct.pack("<I", (h[f"HashPart{i}"] or 0) & 0xFFFFFFFF) for i in range(1, 5))
    media = sorted(tables["Media"], key=lambda m: m["LastSequence"])
    # One file per target (the per-language folders each install a nuconfig.txt): UK's, else the first.
    chosen = {}
    for key, (target, _) in sorted(paths.items(), key=lambda kv: (files[kv[0]]["Component_"] != "files_UK", kv[0])):
        if target and wanted(target) and target.lower() not in {t.lower() for t in chosen.values()}:
            chosen[key] = target
    if not any(t.lower() == "bionicle.dat" for t in chosen.values()):
        die(f"{image}: the installer installs no bionicle.dat: is it the BIONICLE Heroes PC disc?")
    need = sum(files[k]["FileSize"] for k in chosen)
    parent = os.path.dirname(dest)
    os.makedirs(parent, exist_ok=True)
    free = shutil.disk_usage(parent).free
    if free < need + (64 << 20):
        die(f"{parent} has {free >> 20} MB free; the game's data need {need >> 20} MB")
    part = dest + ".partial"
    shutil.rmtree(part, ignore_errors=True)
    os.makedirs(part)
    print(f"install-disc: {len(chosen)} files, {need >> 20} MB, from {image} into {dest}", flush=True)
    digests = {}
    by_cab = {}
    for key, target in chosen.items():
        seq = files[key]["Sequence"]
        disk = next((m for m in media if seq <= m["LastSequence"]), None)
        if disk is not None and disk["Cabinet"]:
            by_cab.setdefault(disk["Cabinet"], {})[key] = target
            continue
        # Not compressed: on the disc under its source folders.
        hit = iso_find(tree, paths[key][1])
        if hit is None:
            die(f"{image}: {'/'.join(p[0] for p in paths[key][1])} is not on the disc")
        data = img.read(hit[0] * 2048, hit[1])
        os.makedirs(os.path.dirname(os.path.join(part, target)), exist_ok=True)
        with open(os.path.join(part, target), "wb") as f:
            f.write(data)
        digests[key] = hashlib.md5(data).digest()
    for cab, jobs in by_cab.items():
        if cab.startswith("#"):
            die(f"the cabinet {cab[1:]} is inside the database (not supported)")
        hit = next((e for n, e in root.items() if n in disc_names(cab)), None)
        if hit is None:
            die(f"{image}: no {cab} at the disc's root")
        digests.update(extract_cab(img, hit[1], hit[2], jobs, part))
    for key, target in chosen.items():
        size = os.path.getsize(os.path.join(part, target))
        if size != files[key]["FileSize"]:
            die(f"{target}: {size} bytes, the installer says {files[key]['FileSize']}")
        if key in hashes and digests.get(key) != hashes[key]:
            die(f"{target}: its MD5 is not the installer's")
    with open(os.path.join(part, "installed-from-disc.txt"), "w") as f:
        f.write(f"BIONICLE Heroes' data, installed by install-disc.py from {os.path.basename(image)}\n")
        for key, target in sorted(chosen.items(), key=lambda kv: kv[1].lower()):
            f.write(f"{target} {files[key]['FileSize']}{' md5 ' + hashes[key].hex() if key in hashes else ''}\n")
    os.rename(part, dest)
    print(f"install-disc: done: {dest} ({len(chosen)} files, {need >> 20} MB; checked against the installer's sizes"
          f" and MD5s)", flush=True)


if __name__ == "__main__":
    main()
