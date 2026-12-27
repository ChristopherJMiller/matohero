#!/usr/bin/env python3
"""Check the display scene's converter (port/loaders/scene.c's bh_disp_convert; docs/64bit.md 5, step 9) on made-up
scenes, without game data: no file in bionicle.dat has a display scene. In the dev shell; writes only under --out.

  tools/dispscene.py [--build DIR] [--build64 DIR] [--out DIR]

tools/dispscene/dispscene.c builds two scenes in memory in cl's i686 layout (one with every record kind
FixDisplayScene reaches, one empty) and is compiled with the game's flags (each file's command from the build
directory's compile_commands.json: --build, default build-linux, the i686 Linux build; --build64, default
build-linux64, the x86_64 one, skipped if it isn't configured) and linked with nugscn.c (FixDisplayScene), nudlist.c,
nudlist_pc.c, nurndrstat.c (NuDisplaySceneAdd), scene.c and ghg.c. Then:

  1. i686, `check`: each scene converted, the original's FixDisplayScene run on it as nugscn.c's DISP case does, and
     scene.c's BH_DAT_CHECK compare (an S line each) against its own in-place fix-up of the file's copy and against
     the original's FixDisplayScene in place on the copy: four S lines, each OK, with every display kind counted.
  2. The same scenes dumped (each record's fields; a pointer as the record it points to or its offset in the file):
     i686 converted (`conv`), i686 in place (`inplace`, the original's fix-up of the file itself) and x86_64
     converted must be the same, line for line.
  3. BH_DISPSCENE_BREAK=1 (one converted field changed): the check must fail and the dumps differ (the test's test).

Exit status: 0 all pass, 1 a check failed, 2 a build or run failed.
"""
import argparse
import difflib
import json
import os
import shlex
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ["src/nu2api/nu3d/pc/nugscn.c", "src/nu2api/nu3d/nudlist.c", "src/nu2api/nu3d/pc/nudlist_pc.c",
           "src/nu2api/nu3d/pc/nurndrstat.c", "port/loaders/scene.c", "port/loaders/ghg.c"]
TEST = "tools/dispscene/dispscene.c"
# nugscn.c's own allocator works on a scene being loaded: the test program's from the heap
RENAME = {"src/nu2api/nu3d/pc/nugscn.c": ["-Dbh_scene_alloc=bh_scene_alloc_nugscn",
                                          "-Dbh_scene_room=bh_scene_room_nugscn"]}
DISP_KINDS = ["ds", "item", "clipobj", "specobj", "sortpri", "dlistp", "dlist", "rstate", "gstate", "gcall",
              "dlset", "dlsetp", "geom", "prim", "faceon"]


class Fail(Exception):
    pass


def commands(build):
    cc = build / "compile_commands.json"
    if not cc.exists():
        return None
    out = {}
    for e in json.loads(cc.read_text()):
        f = Path(e["file"]).resolve()
        out[str(f.relative_to(ROOT)) if f.is_relative_to(ROOT) else str(f)] = e
    return out


def linker_flags(build):
    """the build's CMAKE_EXE_LINKER_FLAGS (the x86_64 toolchain's C runtime and linker)"""
    cache = build / "CMakeCache.txt"
    for l in cache.read_text().splitlines() if cache.exists() else []:
        if l.startswith("CMAKE_EXE_LINKER_FLAGS:"):
            return shlex.split(l.split("=", 1)[1])
    return []


def compile_one(cmds, src, like, obj, log):
    """src compiled with the command of `like` (its own if None), into obj"""
    e = cmds.get(like or src)
    if e is None:
        raise Fail(f"{like or src} not in the build's compile_commands.json")
    argv = shlex.split(e["command"]) if "command" in e else list(e["arguments"])
    out = []
    skip = False
    for a in argv:
        if skip:
            skip = False
            continue
        if a in ("-o", "-c", "-MF", "-MT", "-MQ"):
            skip = True
            continue
        if a in ("-MD", "-MMD"):
            continue
        if a.endswith(Path(like or src).name) and not a.startswith("-"):
            continue
        out.append(a)
    argv = out + RENAME.get(src, []) + ["-c", str(ROOT / src), "-o", str(obj)]
    r = subprocess.run(argv, cwd=e["directory"], stdout=log, stderr=subprocess.STDOUT)
    if r.returncode != 0:
        raise Fail(f"compiling {src} failed (see {log.name})")
    return argv[0]


def build_test(build, out, tag):
    cmds = commands(build)
    if cmds is None:
        return None
    d = out / tag
    d.mkdir(parents=True, exist_ok=True)
    objs = []
    with open(d / "build.log", "w") as log:
        cc = None
        for src in SOURCES:
            obj = d / (Path(src).stem + ".o")
            cc = compile_one(cmds, src, None, obj, log)
            objs.append(obj)
        obj = d / "dispscene.o"
        compile_one(cmds, TEST, "port/loaders/scene.c", obj, log)
        objs.append(obj)
        exe = d / "dispscene"
        # the linked files' other references are never used here: each gets a zeroed stand-in (stubs.c), named by
        # the linker's list of what is undefined
        link = [cc] + linker_flags(build) + ["-no-pie", "-Wl,--no-demangle", "-o", str(exe)] + [str(o) for o in objs]
        # lld stops at 20 errors unless told (GNU ld has no such option, and lists them all)
        r = subprocess.run(link + ["-Wl,--error-limit=0", "-lm"], capture_output=True, text=True)
        if "unrecognized option '--error-limit=0'" in r.stderr:
            r = subprocess.run(link + ["-lm"], capture_output=True, text=True)
        undef = set()
        for l in r.stderr.splitlines():
            if "undefined symbol: " in l:  # lld
                undef.add(l.split("undefined symbol: ", 1)[1].strip())
            elif "undefined reference to `" in l:  # GNU ld
                undef.add(l.split("undefined reference to `", 1)[1].rstrip("'"))
        undef = sorted(undef)
        stubs = d / "stubs.c"
        stubs.write_text("/* never used by the test: zeroed stand-ins */\n" +
                         "".join(f"char {n}[4096] __attribute__((aligned(16)));\n" for n in undef))
        log.write(f"{len(undef)} stand-ins in {stubs}\n")
        log.flush()
        r = subprocess.run([cc, "-c", str(stubs), "-o", str(d / "stubs.o")], stdout=log, stderr=subprocess.STDOUT)
        if r.returncode == 0:
            r = subprocess.run(link + [str(d / "stubs.o"), "-lm"], stdout=log, stderr=subprocess.STDOUT)
        if r.returncode != 0:
            raise Fail(f"linking {tag} failed (see {d / 'build.log'})")
    return exe


def run(exe, mode, env_extra=None, sfile=None):
    env = dict(os.environ)
    env.pop("BH_DAT_CHECK", None)
    env.pop("BH_DISPSCENE_BREAK", None)
    if sfile is not None:
        if sfile.exists():
            sfile.unlink()
        env["BH_DAT_CHECK"] = str(sfile)
    env.update(env_extra or {})
    r = subprocess.run([str(exe), mode], env=env, capture_output=True, text=True, timeout=60)
    if r.returncode != 0:
        raise Fail(f"{exe.parent.name} {mode} exit {r.returncode}: {r.stderr[-2000:]}")
    return r.stdout, r.stderr


def check_lines(sfile):
    lines = sfile.read_text().splitlines() if sfile.exists() else []
    return lines, [l for l in lines if not l.endswith(" OK")]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", type=Path, default=ROOT / "build-linux", help="the i686 Linux build (configured)")
    ap.add_argument("--build64", type=Path, default=ROOT / "build-linux64",
                    help="the x86_64 build (skipped if not configured)")
    ap.add_argument("--out", type=Path, default=ROOT / "build/scratch/dispscene", help="where it writes")
    args = ap.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    bad = 0
    try:
        exe32 = build_test(args.build.resolve(), out, "i686")
        if exe32 is None:
            raise Fail(f"{args.build}: no compile_commands.json (configure the i686 Linux build first)")
        exe64 = build_test(args.build64.resolve(), out, "x86_64")
        # 1. the check, both references
        sfile = out / "check.txt"
        _, err = run(exe32, "check", sfile=sfile)
        lines, failed = check_lines(sfile)
        print(f"check: {len(lines)} S lines, {len(failed)} not OK ({sfile})")
        for l in lines:
            print("  " + l)
        if len(lines) != 4 or failed:
            bad += 1
        full = [l for l in lines if l.startswith("S dispscene-full ")]
        missing = [k for k in DISP_KINDS + ["mtl"] if not any(f" {k} " in l for l in full)]
        if missing:
            print(f"check: kinds missing from the full scene's S lines: {' '.join(missing)}")
            bad += 1
        # 2. the dumps
        dumps = {}
        dumps["i686 converted"], _ = run(exe32, "conv")
        dumps["i686 in place (the original)"], _ = run(exe32, "inplace")
        if exe64 is not None:
            dumps["x86_64 converted"], _ = run(exe64, "conv")
        else:
            print(f"x86_64: {args.build64}: not configured, skipped")
        files = {"i686 converted": "i686-converted.txt", "i686 in place (the original)": "i686-inplace.txt",
                 "x86_64 converted": "x86_64-converted.txt"}
        for name, text in dumps.items():
            (out / files[name]).write_text(text)
        ref_name = "i686 in place (the original)"
        for name, text in dumps.items():
            if name == ref_name:
                continue
            a = dumps[ref_name].replace("(inplace, 4-byte", "(X, N-byte")
            b = text.replace("(conv, 4-byte", "(X, N-byte").replace("(conv, 8-byte", "(X, N-byte")
            diff = list(difflib.unified_diff(a.splitlines(), b.splitlines(), ref_name, name, lineterm="", n=1))
            nrec = sum(1 for l in a.splitlines() if l.endswith(":"))
            print(f"dump: {name} against {ref_name}: {'the same' if not diff else 'DIFFERENT'} ({nrec} records)")
            if diff:
                bad += 1
                for l in diff[:40]:
                    print("  " + l)
        # 3. the test's test
        sbreak = out / "check-break.txt"
        run(exe32, "check", {"BH_DISPSCENE_BREAK": "1"}, sfile=sbreak)
        blines, bfailed = check_lines(sbreak)
        broken, _ = run(exe32, "conv", {"BH_DISPSCENE_BREAK": "1"})
        caught = any(" item " in l and "FAIL" in l for l in bfailed) and broken != dumps["i686 converted"]
        print(f"break: {'caught' if caught else 'NOT CAUGHT'} ({len(bfailed)} of {len(blines)} S lines fail)")
        if not caught:
            bad += 1
    except (Fail, subprocess.TimeoutExpired) as e:
        print(f"dispscene.py: {e}", file=sys.stderr)
        return 2
    print("DISPSCENE PASS" if bad == 0 else f"DISPSCENE FAIL ({bad})")
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
