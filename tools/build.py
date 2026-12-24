#!/usr/bin/env python3
"""Build the recompiled Bionicle.exe (and its PDB) with MSVC 7.1 under Wine.

Every .c/.cpp under src/ is compiled with the flags of the library it belongs to, then
everything is linked into build/Bionicle.exe. Unresolved externals are expected while
the decomp is partial, so the link uses /FORCE:UNRESOLVED; the result is for comparing
against the original with reccmp, not for running.

  tools/build.py            incremental build
  tools/build.py --clean    rebuild everything

An object is rebuilt when it is missing or older than its source or any header it
included last time, or when its compile flags, include path or the compiler changed. cl 7.1
has /showIncludes; its output is saved next to each object as <obj>.d.json.

The clang build (CMakeLists.txt, docs/clang.md) takes its sources, PROJECTS, include paths,
flags, FILE_FLAGS and link line from here through tools/cmakegen.py, whose table translates
each cl flag: a new flag needs an entry there.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
BUILD = ROOT / "build"
MSVC = ROOT / "tools" / "msvc"

# Settings recovered so far (see docs/binary-notes.md): optimized, frame pointers
# omitted, static multithreaded CRT, buffer security checks (/GS: cookies in functions
# with local char arrays, e.g. NuSPrintfW), and inlining only of functions marked
# __inline (/Ob1, overriding /O2's /Ob2; see docs/matching.md). /Z7 keeps debug info in
# each .obj, so parallel compiles never contend for a shared PDB.
COMMON_FLAGS = ["/nologo", "/c", "/O2", "/Ob1", "/MT", "/W3", "/Z7", "/GS"]
CXX_FLAGS = ["/EHsc"]

# Original PC projects: each was compiled from its own directory, which is what the
# __FILE__ strings in asserts are relative to (".\\listman.c" from nu2api/gamelib,
# ".\\pc\\nurndr.c" from nu2api/nu3d, ".\\charsys\\charbase.cpp" from gameapi). A source
# belongs to the deepest project root containing it. Layout follows the PS2 prototype's
# tree (docs/ps2-prototype.md), with pc/ where PS2 has ps2/.
PROJECTS = {
    "nu2api/nucore": {"flags": []},
    "nu2api/numath": {"flags": []},
    "nu2api/nu3d": {"flags": []},
    "nu2api/nusound3": {"flags": []},
    "nu2api/nufmv": {"flags": []},
    "nu2api/gamelib": {"flags": []},
    # The PC platform layer's root files (`.\pcapi.cpp`, `.\d3dCalls.cpp` in the exe's
    # strings); directory name as saga-pc's. Built without optimisation (/Od overrides
    # /O2): frame pointers everywhere and every call through the globals.
    "nu2api/nuwin32": {"flags": ["/Od", "/Ob0", "/GF"]},
    # /Op: the game's code rounds int->float conversions through a float temp
    # (fild; fstp [t]; fld [t]) and keeps divisions by constants (docs/matching.md).
    "gameapi": {"flags": ["/Op"]},
    "gameapi/DynoSDK": {"flags": []},
    "game": {"flags": []},
    # Not an original project: placeholders for callees not decompiled yet, one per file
    # named by address (docs/parallel.md). Not on the other projects' include paths.
    "stubs": {"flags": []},
}

# Per-file overrides (a file's path under src/), added after its project's flags. The original
# compiled edui.c /Ob2 (r83c, round 83; Chris applied it 2026-12-21): it expands the plain function
# eduiMenuDetach into six edui.c callers and keeps ecx live across its one remaining call, in
# eduiMenuProcess (0x4fb1a9-0x4fb1be), which MSVC does only for a callee it compiled itself in that
# file. Every other project calls functions /Ob2 would inline, so they stay /Ob1 (docs/matching.md).
# Geom.cpp also fits /Ob2 (Geom's scalar deleting destructor, 0x5af0a0), on thinner evidence: held.
FILE_FLAGS = {
    "gameapi/edtools/edui.c": ["/Ob2"],
}

# /OPT:ICF, as the original was linked (Chris's decision, 2026-12-22): identical COMDATs fold into
# one body, as the original's NuMtxCopy at 0x414140 stands for every object's copy. The fold changes
# no object code, only which names share an address; the counting tools pair through it
# (tools/reccmp_fixes.py, tools/offsetmatch.py; docs/matching.md, "ICF in the scored exe").
LINK_FLAGS = [
    "/nologo", "/DEBUG", "/OPT:NOREF", "/OPT:ICF", "/FORCE:UNRESOLVED",
    "/SUBSYSTEM:WINDOWS", "/BASE:0x400000", "/FIXED",
    # The pools' reserved rest and the ordered feature block (tools/pools.py) go into .bss.
    "/MERGE:.bhp=.bss", "/MERGE:.bhf=.bss",
]
SYSTEM_LIBS = ["kernel32.lib", "user32.lib", "gdi32.lib", "advapi32.lib", "ole32.lib", "oleaut32.lib", "shell32.lib"]


def winpath(p):
    return "Z:" + str(p).replace("/", "\\")


def project_of(src):
    rel = src.relative_to(SRC).as_posix()
    roots = [p for p in PROJECTS if rel.startswith(p + "/")]
    if not roots:
        sys.exit(f"{src.relative_to(ROOT)} is not under any project root in tools/build.py")
    return max(roots, key=len)


def include_dirs(lib):
    """Every project root, lib's first, as the original builds pointed at the engine's
    directories."""
    roots = [lib] + [p for p in PROJECTS if p not in (lib, "stubs")]
    return [SRC / p for p in roots if (SRC / p).exists()]


# Folders under src/ that only the port builds compile (CMake): the plugin host, src/plugin/, is
# added by CMakeLists.txt when BH_PLUGINS=ON (docs/plugins.md 2.6). The matching build never sees it.
PORT_ONLY = ("plugin",)


def sources():
    for src in sorted(SRC.rglob("*")):
        # Hidden directories hold scratch files (tools/permute.py variants).
        if any(part.startswith(".") for part in src.relative_to(SRC).parts):
            continue
        if src.relative_to(SRC).parts[0] in PORT_ONLY:
            continue
        if src.suffix.lower() in (".c", ".cpp"):
            proj = project_of(src)
            yield proj, PROJECTS[proj], src


def headers_mtime():
    return max((h.stat().st_mtime for h in SRC.rglob("*.h")), default=0)


def rel(p):
    return Path(p).relative_to(ROOT).as_posix()


def compiler_id():
    """Size and mtime of the compiler's binaries, so a toolchain change rebuilds."""
    bindir = (ROOT / "toolchain" / "msvc71" / "bin").resolve()
    parts = []
    for name in ("cl.exe", "c1.dll", "c1xx.dll", "c2.dll"):
        f = bindir / name
        if f.exists():
            st = f.stat()
            parts.append(f"{name}:{st.st_size}:{st.st_mtime_ns}")
    return ";".join(parts)


def flags_key(cmd_args):
    """Digest of everything that shapes an object besides its source text: the cl
    arguments (paths relative to the tree, so a copied build/ stays valid) and the
    compiler."""
    text = "\n".join(cmd_args).replace(str(ROOT), "<root>").replace(str(ROOT).replace("/", "\\"), "<root>")
    return hashlib.sha1((text + "\n" + compiler_id()).encode()).hexdigest()


def sidecar(obj):
    return obj.with_name(obj.name + ".d.json")


def under_src(path):
    """path (any case: cl lowercases the directory of a file included from the current
    one) as a real path under src/, or None."""
    text, base = path.as_posix(), SRC.as_posix()
    if not text.lower().startswith(base.lower() + "/"):
        return None
    cur = SRC
    for part in text[len(base) + 1:].split("/"):
        names = {n.lower(): n for n in os.listdir(cur)} if cur.is_dir() else {}
        if part.lower() not in names:
            return False
        cur = cur / names[part.lower()]
    return cur


def parse_includes(lines):
    """Headers under src/ from /showIncludes notes. Returns (paths, complete): complete
    is False when a note names a file under src/ that can't be found, in which case the
    object is recorded as depending on every header."""
    deps, complete = set(), True
    for l in lines:
        path = Path(l.split("including file:", 1)[1].strip().replace("\\", "/")[2:])
        found = under_src(path)
        if found:
            deps.add(rel(found))
        elif found is False:
            complete = False
    return deps, complete


def save_deps(obj, key, deps, complete):
    sidecar(obj).write_text(json.dumps({"key": key, "all": not complete, "deps": sorted(deps)}) + "\n")


_mtimes = {}


def mtime(path):
    """mtime of a file, 0 if missing (memoised for the run: a build doesn't edit sources)."""
    if path not in _mtimes:
        try:
            _mtimes[path] = path.stat().st_mtime
        except OSError:
            _mtimes[path] = 0
    return _mtimes[path]


def up_to_date(obj, src, key):
    if not obj.exists():
        return False
    try:
        info = json.loads(sidecar(obj).read_text())
    except (OSError, ValueError):
        return False
    if info.get("key") != key:
        return False
    t = obj.stat().st_mtime
    if mtime(src) > t:
        return False
    if info["all"]:
        return headers_mtime() <= t
    return all(0 < mtime(ROOT / d) <= t for d in info["deps"])


def source_flags(src):
    lib = project_of(src)
    flags = COMMON_FLAGS + PROJECTS[lib]["flags"] + (CXX_FLAGS if src.suffix.lower() == ".cpp" else [])
    flags = flags + FILE_FLAGS.get(src.relative_to(SRC).as_posix(), [])
    # Compile from the library root with a relative path, as the original build did
    # (asserts embed __FILE__ as e.g. ".\\listman.c").
    path = ".\\" + str(src.relative_to(SRC / lib)).replace("/", "\\")
    includes = [f"/I{winpath(d)}" for d in include_dirs(lib)]
    return lib, flags, includes, path


def compile_source(src, obj):
    """Compile one source to obj as the original build would, and record what it
    included. Returns (ok, compiler output)."""
    lib, flags, includes, path = source_flags(src)
    obj.parent.mkdir(parents=True, exist_ok=True)
    sidecar(obj).unlink(missing_ok=True)
    cmd = [str(MSVC), "cl", *flags, "/showIncludes", *includes, f"/Fo{winpath(obj)}", path]
    res = subprocess.run(cmd, cwd=SRC / lib, capture_output=True, text=True)
    lines = res.stdout.splitlines()
    notes = [l for l in lines if l.startswith("Note: including file:")]
    out = "\n".join(l for l in lines if l.strip() and l.strip() != src.name and l not in notes)
    if res.returncode == 0:
        save_deps(obj, flags_key([*flags, *includes, path]), *parse_includes(notes))
    return res.returncode == 0, out


def compile_many(srcs, outdir, extra_includes=(), project=None, show_includes=False, extra_flags=()):
    """Compile several sources of one project in a single cl run (Wine startup dominates
    a compile, so batching matters). Objects land in outdir as <stem>.obj. Returns the
    compiler output."""
    lib = project or project_of(srcs[0])
    cfg = PROJECTS[lib]
    outdir.mkdir(parents=True, exist_ok=True)
    flags = COMMON_FLAGS + cfg["flags"] + (CXX_FLAGS if srcs[0].suffix.lower() == ".cpp" else [])
    # Sources outside the project (scratch variants) compile by absolute path.
    rels = [".\\" + str(s.relative_to(SRC / lib)).replace("/", "\\") if s.is_relative_to(SRC / lib)
            else winpath(s) for s in srcs]
    if show_includes:
        flags = flags + ["/showIncludes"]
    flags = flags + list(extra_flags)
    includes = [f"/I{winpath(d)}" for d in extra_includes]
    includes += [f"/I{winpath(d)}" for d in include_dirs(lib)]
    # Arguments go in a response file: Wine crashes at startup (exit -11, no output) on
    # long command lines.
    rsp = outdir / "cl.rsp"
    rsp.write_text("\n".join([*flags, *includes, f"/Fo{winpath(outdir)}\\"] + [f'"{r}"' for r in rels]) + "\n")
    cmd = [str(MSVC), "cl", f"@{winpath(rsp)}"]
    return subprocess.run(cmd, cwd=SRC / lib, capture_output=True, text=True).stdout


def compile_one(lib, cfg, src, force):
    obj = BUILD / "obj" / src.relative_to(SRC).with_suffix(".obj")
    _, flags, includes, path = source_flags(src)
    if not force and up_to_date(obj, src, flags_key([*flags, *includes, path])):
        return obj, None
    ok, out = compile_source(src, obj)
    if not ok:
        return None, f"{src.relative_to(ROOT)}:\n{out}"
    return obj, (out or None)


def compile_stubs(srcs, force):
    """Compile the stubs in src/stubs/ in one cl run per language: each is one small
    function, so compiled one by one they'd mostly pay Wine's startup. Returns
    {source: (object or None, message)}."""
    outdir = BUILD / "obj" / "stubs"
    results, stale, keys = {}, [], {}
    for src in srcs:
        obj = outdir / (src.stem + ".obj")
        _, flags, includes, path = source_flags(src)
        # The batch's response file differs from a single compile's arguments, but the
        # flags and include path are what matter.
        keys[src] = flags_key([*flags, *includes, path])
        if not force and up_to_date(obj, src, keys[src]):
            results[src] = (obj, None)
        else:
            obj.unlink(missing_ok=True)
            sidecar(obj).unlink(missing_ok=True)
            stale.append(src)
    for suffix in (".c", ".cpp"):
        batch = [s for s in stale if s.suffix.lower() == suffix]
        if not batch:
            continue
        out = compile_many(batch, outdir, project="stubs", show_includes=True).splitlines()
        noise = {s.name for s in batch} | {"Compiling...", "Generating Code..."}
        msg = "\n".join(l for l in out if l.strip() and l.strip() not in noise and not l.startswith("Note: including file:"))
        # Each source's notes follow its name line.
        notes, cur = {}, None
        for l in out:
            if l.strip() in {s.name for s in batch}:
                cur = l.strip()
                notes[cur] = []
            elif l.startswith("Note: including file:") and cur:
                notes[cur].append(l)
        for s in batch:
            obj = outdir / (s.stem + ".obj")
            results[s] = (obj if obj.exists() else None, None)
            if obj.exists():
                save_deps(obj, keys[s], *parse_includes(notes.get(s.name, [])))
        if msg:
            first = next((s for s in batch if results[s][0] is None), batch[0])
            results[first] = (results[first][0], f"src/stubs/*{suffix}:\n{msg}")
    return results


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--clean", action="store_true", help="remove build/ first")
    ap.add_argument("-j", type=int, default=os.cpu_count(), help="parallel compiles")
    args = ap.parse_args()

    if args.clean and BUILD.exists():
        shutil.rmtree(BUILD)
    BUILD.mkdir(exist_ok=True)
    # The original's data blobs (build/gen/*.inc) that some sources include.
    import blobs
    blobs.generate()

    jobs = list(sources())
    batched = {src for lib, _, src in jobs if src.parent == SRC / "stubs"}
    single = [j for j in jobs if j[2] not in batched]
    with ThreadPoolExecutor(args.j) as pool:
        stubs = pool.submit(compile_stubs, sorted(batched), args.clean)
        done = dict(zip([src for _, _, src in single], pool.map(lambda j: compile_one(*j, args.clean), single)))
        done.update(stubs.result())
    results = [done[src] for _, _, src in jobs]
    failed = False
    for obj, msg in results:
        if msg:
            print(msg)
        failed |= obj is None
    if failed:
        sys.exit("compile failed")

    objs = [obj for obj, _ in results]
    # The reserved rest of the pools whose heads the sources declare (tools/pools.py).
    import pools
    objs.append(pools.generate())
    # Import libraries for DLLs the toolchain has none for (tools/lib/*.def).
    import implib
    implibs = []
    for deffile in sorted((ROOT / "tools" / "lib").glob("*.def")):
        lib = BUILD / (deffile.stem + ".lib")
        if not lib.exists() or lib.stat().st_mtime < deffile.stat().st_mtime:
            implib.make(deffile, lib)
        implibs.append(lib)
    exe = BUILD / "Bionicle.exe"
    rsp = BUILD / "link.rsp"
    rsp.write_text("\n".join(
        LINK_FLAGS
        + [f"/OUT:{winpath(exe)}", f"/PDB:{winpath(BUILD / 'Bionicle.pdb')}", f"/MAP:{winpath(BUILD / 'Bionicle.map')}"]
        + [f'"{winpath(o)}"' for o in objs]
        + SYSTEM_LIBS
        + [f'"{winpath(lib)}"' for lib in implibs]
    ) + "\n")
    res = subprocess.run([str(MSVC), "link", f"@{winpath(rsp)}"], capture_output=True, text=True)
    # Unresolved externals are expected (LNK4088/LNK2001/LNK2019 under /FORCE).
    noise = ("LNK2001", "LNK2019", "LNK4088")
    lines = [l for l in res.stdout.splitlines() if l.strip() and not any(n in l for n in noise)]
    unresolved = sum(1 for l in res.stdout.splitlines() if "LNK2001" in l or "LNK2019" in l)
    if lines:
        print("\n".join(lines))
    if not exe.exists() or res.returncode not in (0, 1):
        sys.exit("link failed")
    print(f"built {exe.relative_to(ROOT)} from {len(objs)} objects ({unresolved} unresolved externals)")
    # Float constants in the original, for reccmp (see tools/floatconsts.py).
    subprocess.run([sys.executable, str(ROOT / "tools" / "floatconsts.py")], check=True)


if __name__ == "__main__":
    main()
