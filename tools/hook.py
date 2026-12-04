#!/usr/bin/env python3
"""Build the hook DLL: matched decompiled code that runs inside the original game.

The DLL is named xinput1_1.dll (the game imports it; the real API is forwarded to
xinput1_3). On load it patches each hooked function in the exe with a jump to its
recompiled copy, so decompiled code gets exercised in-game long before the whole game
is decompiled.

What goes in:
  * every object from the matching build (tools/build.py) with at least one matched
    function (exact or effective per reccmp, or identical per tools/offsetmatch.py), as a patched copy (tools/coffpatch.py):
    its stubs, still-mismatching functions and annotated globals are unbound from the
    local definitions so they resolve to the exe's; static matched functions are made
    external so the hook table can name them;
  * glue.asm (generated): everything those objects reference that still lives in the
    exe, at its original address. Data via absolute symbols (link resolves DIR32 to
    them as-is); functions via `jmp [slot]` thunks, because link treats an absolute
    symbol as an RVA for REL32 calls;
  * tools/hook/hookmain.c: DllMain applies the bh_hooks table from glue.asm, and the
    XInput entry points the game imports pass through to xinput1_3.

The DLL is linked /FIXED at 0x10000000 so those absolute references never need
relocating.

  tools/hook.py              build build/hook/xinput1_1.dll
  tools/hook.py --install    also copy it into run/game (see tools/rungame); takes the game
                             lock (tools/gamelock) and only works from the main tree
  tools/hook.py --trace      count calls to each hooked function; the DLL rewrites
                             bhhook-trace.txt next to the exe every 5 s
  tools/hook.py --skip A,B   leave functions A and B (names or name prefixes) to the exe,
                             e.g. to bisect a hook that breaks the game
  tools/hook.py --also A,B   hook functions A and B (name prefixes or original addresses such
                             as 0x4a4510, for overloads) although they don't match yet: the
                             default smoke test only runs matched code, so this is how a
                             written-but-mismatching function gets run in the game
"""
import argparse
import collections
import csv
import fcntl
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

import coffpatch

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
OUT = BUILD / "hook"
MSVC = ROOT / "tools" / "msvc"
HOOK_SRC = ROOT / "tools" / "hook"
FUNCS = ROOT / "ghidra" / "export" / "functions.csv"
DLL_BASE = 0x10000000
MIN_PATCH = 5  # a jmp rel32; shorter functions are left alone

MAP_LINE = re.compile(r"^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(f\s+)?(?:i\s+)?(\S+)\s*$")
MARKER = re.compile(r"^\s*// (FUNCTION|STUB|GLOBAL|LIBRARY|TEMPLATE|SYNTHETIC): BIONICLE (0x[0-9a-fA-F]+)")


def winpath(p):
    return "Z:" + str(p).replace("/", "\\")


def msvc(*args, cwd=None):
    return subprocess.run([str(MSVC), *args], cwd=cwd, capture_output=True, text=True)


def called_by(addrs, starts, by_recomp):
    """Names of the functions our code at addrs calls directly (call rel32 targets)."""
    import bisect
    names = set()
    for a in addrs:
        i = bisect.bisect_right(starts, a)
        end = starts[i] if i < len(starts) else a + 0x4000
        out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", f"--start-address={a:#x}",
                              f"--stop-address={end:#x}", str(BUILD / "Bionicle.exe")],
                             capture_output=True, text=True).stdout
        for m in re.finditer(r"\bcall\s+0x([0-9a-f]+)", out):
            target = by_recomp.get(int(m.group(1), 16))
            if target:
                names.add(target[0])
    return names


def parse_map(path):
    """Publics from a link /MAP: mangled name -> (address, is_function, object)."""
    out = {}
    for line in open(path, encoding="latin-1"):
        m = MAP_LINE.match(line)
        if m and m.group(1) != "0000":
            out[m.group(3)] = (int(m.group(4), 16), bool(m.group(5)), m.group(6))
    return out


# The first line of a function definition (one-line signatures, as reccmp needs).
FUNC_START = re.compile(r"^[A-Za-z_][^;=(]*?\b(\w+)\s*\([^;]*\)\s*\{\s*$")


def enclosing_function(lines, i):
    """Name of the function whose body line i is in, or None at file scope."""
    for line in reversed(lines[:i]):
        if line.startswith("}"):
            return None
        m = FUNC_START.match(line)
        if m:
            return m.group(1)
    return None


def annotations():
    """(kind, address, source file, following code line, enclosing function or None) for
    every marker in src/. Comment lines between a marker and its code (another marker, a
    `// STRING:` one) are skipped."""
    out = []
    for src in sorted((ROOT / "src").rglob("*")):
        if src.suffix.lower() not in (".c", ".cpp"):
            continue
        lines = src.read_text(errors="replace").splitlines()
        for i, line in enumerate(lines):
            m = MARKER.match(line)
            if m:
                nxt = next((l for l in lines[i + 1:] if l.strip() and not l.lstrip().startswith("//")), "")
                out.append((m.group(1), int(m.group(2), 16), src, nxt, enclosing_function(lines, i)))
    return out


# CRT functions with state shared with the exe (stdio streams, the heap). The DLL links its
# own CRT, so our code's calls must go to the exe's copies (src/library.h has their
# addresses): a FILE* from the exe's fopen used with the DLL's fseek hangs the game, and a
# block from the exe's malloc must go back to the exe's free. Only our objects are
# redirected; overriding the symbols DLL-wide crashed at load (the DLL's CRT startup
# mallocs before the exe's heap exists). Pure helpers (_ftol2, __security_check_cookie
# with the DLL's own cookie) stay local.
EXE_CRT = {"fopen", "fclose", "fread", "fwrite", "fseek", "ftell", "malloc", "free"}


def library_functions():
    """C name -> original address, from the LIBRARY markers in src/library.h."""
    out = {}
    lines = (ROOT / "src" / "library.h").read_text().splitlines()
    for i, line in enumerate(lines):
        m = re.match(r"// LIBRARY: BIONICLE (0x[0-9a-fA-F]+)", line)
        if m and i + 1 < len(lines):
            n = re.match(r"//\s*(\w+)", lines[i + 1])
            if n:
                out[n.group(1)] = int(m.group(1), 16)
    return out


def global_name(code_line):
    """'unsigned int nu_current_thread_id;' -> 'nu_current_thread_id'. Also arrays of any
    rank ('t[16][257];'), function pointers ('void (*fn)();') and static data members,
    which keep their class ('char *GUIMaker::guiTypeName[22] = {' -> 'GUIMaker::guiTypeName')."""
    m = re.search(r"\(\s*\*\s*((?:\w+::)*\w+)\s*\)\s*\(", code_line)
    if m:
        return m.group(1)
    m = re.search(r"((?:\w+::)*\w+)\s*(?:\[[^\]]*\]\s*)*(=|;)", code_line)
    return m.group(1) if m else None


def global_symbol_matches(sym, name):
    """Whether sym is the decorated name of the global name: '_name' (C), '?name@@3...'
    (C++), or for a static data member Class::name '?name@Class@@' and its access ('0'
    private, '1' protected, '2' public)."""
    parts = name.split("::")
    if len(parts) == 1:
        return sym == "_" + name or sym.startswith(f"?{name}@@3")
    prefix = "?" + "@".join(reversed(parts)) + "@@"
    return sym.startswith(prefix) and sym[len(prefix):len(prefix) + 1] in ("0", "1", "2")


def game_lock():
    """Hold the game lock (tools/gamelock) until exit, or exit if another run has it:
    replacing the DLL under a running game would crash it."""
    locks = Path(os.environ.get("BH_LOCK_DIR") or Path(os.environ.get("XDG_RUNTIME_DIR", "/tmp")) / "biheroes-locks")
    locks.mkdir(parents=True, exist_ok=True)
    path = locks / "game"
    inherited = os.environ.get("BH_GAME_LOCK_FD", "")
    if inherited.isdigit():
        try:
            if os.path.samestat(os.fstat(int(inherited)), os.stat(path)):
                fcntl.flock(int(inherited), fcntl.LOCK_EX | fcntl.LOCK_NB)
                return
        except OSError:
            pass
    game_lock.file = open(path, "a")
    try:
        fcntl.flock(game_lock.file, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        sys.exit(f"the game is busy: {path.read_text().strip()} (tools/gamelock --wait queues)")
    path.write_text(f"pid {os.getpid()} since {time.strftime('%F %T')} in {os.getcwd()}: "
                    f"tools/hook.py {' '.join(sys.argv[1:])}\n")


def reordered_pushes(entry):
    """True when a differing block of a report entry pushes the same operands in a
    different order (a call's arguments swapped, which reccmp can still call effective)."""
    for _, blocks in entry.get("diff", []):
        for block in blocks:
            if "both" in block:
                continue
            ours = [t.split("\t")[0].strip() for _, t in block.get("recomp", [])]
            theirs = [t.split("\t")[0].strip() for _, t in block.get("orig", [])]
            ours = [x for x in ours if x.startswith("push")]
            theirs = [x for x in theirs if x.startswith("push")]
            if len(theirs) > 1 and sorted(ours) == sorted(theirs) and ours != theirs:
                return True
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--install", action="store_true", help="copy the DLL into run/game")
    ap.add_argument("--trace", action="store_true", help="count calls per hooked function")
    ap.add_argument("--skip", default="", help="comma-separated function names/prefixes to leave to the exe")
    ap.add_argument("--also", default="", help="comma-separated names/prefixes of still-mismatching functions "
                    "to hook anyway, to test that they work in the game")
    args = ap.parse_args()
    skip = [p for p in args.skip.split(",") if p]
    also = [p for p in args.also.split(",") if p]
    if args.install:
        import workspace
        if workspace.info(ROOT):
            sys.exit("--install: not from a workspace (tools/workspace.py); the game runs from the main tree")
        game_lock()

    subprocess.run([str(ROOT / "tools" / "build.py")], check=True)
    report = BUILD / "report.json"
    subprocess.run([str(ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE", "--silent",
                    "--json", str(report)], check=True, capture_output=True)
    entries = json.load(open(report))["data"]
    # Also hook functions identical apart from addresses reccmp can't name.
    import offsetmatch
    identical = offsetmatch.find(report)
    publics = parse_map(BUILD / "Bionicle.map")
    by_recomp = {addr: (name, is_func, obj) for name, (addr, is_func, obj) in publics.items()}
    sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(FUNCS))}

    # Every function the matching build knows: mangled -> (original address, status, object).
    funcs = {}
    display = {}
    also_recomp = []  # our addresses of the --also functions
    for e in entries:
        recomp = int(e["recomp"], 16) if e.get("recomp") else None
        if recomp not in by_recomp:
            continue
        name, is_func, obj = by_recomp[recomp]
        if not is_func:
            # Vtables (reccmp compares them too) are data: never patch a jmp into one.
            # Annotated ones are bound to the exe's below.
            continue
        if e.get("stub"):
            status = "stub"
        elif e["matching"] == 1.0 or e.get("effective") or e["address"] in identical:
            status = "matched"
        else:
            status = "partial"
        if status == "matched" and e["matching"] != 1.0 and reordered_pushes(e):
            # "Effective" means the same instructions in another order, and a permuted push
            # sequence passes a callee's arguments in another order: ShaderCompilerBase::
            # LoadFile crashed the game that way against the original ParseFile (2026-11-26).
            print(f"not hooked: {e['name']} ({e['address']}): effective, but pushes reordered")
            status = "partial"
        if status == "partial" and any(e["name"].startswith(p) or e["address"] == p.lower() for p in also):
            status = "matched"
            also_recomp.append(recomp)
        if status == "matched" and any(e["name"].startswith(p) or e["address"] == p.lower() for p in skip):
            status = "partial"
        funcs[name] = (int(e["address"], 16), status, obj)
        display[name] = e["name"]
    orig_of = {n: f[0] for n, f in funcs.items()}
    also_callees = called_by(also_recomp, sorted(by_recomp), by_recomp)
    # A function can have more than one public name: an /alternatename alias (C code calling
    # a C++ function, vfx_ed.c's cbEdLevelDestroyOnSelect) sits next to the decorated name.
    # by_recomp keeps one of them; callers of the other need its original address too.
    names_at = collections.defaultdict(list)
    for pname, (addr, _, _) in publics.items():
        names_at[addr].append(pname)
    for n in list(funcs):
        for alias in names_at[publics[n][0]]:
            orig_of.setdefault(alias, funcs[n][0])
    # A stub file (src/stubs/0xADDR.*) is one original address: an unannotated function next
    # to the STUB is an alias the original folded into it (creaturedata's empty Creature
    # members in 0x49ef90.cpp beside GUIMaker::ResetBuffer).
    for pname, (_, is_func, obj) in publics.items():
        m = re.fullmatch(r"(0x[0-9a-f]+)\.obj", obj or "")
        if is_func and m:
            orig_of.setdefault(pname, int(m.group(1), 16))
    obj_paths = {p.name: p for p in (BUILD / "obj").rglob("*.obj")}

    # Annotated globals -> the symbol their object defines (static or not).
    # A function's static is `?name@?1??function@@9@9`. An annotation that doesn't resolve
    # would leave the DLL using a private copy of the data, so it stops the build below.
    globals_by_obj = collections.defaultdict(dict)  # object -> {symbol: (address, static)}
    unresolved = collections.defaultdict(list)  # object -> [(address, source, code)]
    for kind, addr, src, code, func in annotations():
        if kind != "GLOBAL":
            continue
        name = global_name(code)
        path = obj_paths.get(src.with_suffix(".obj").name)
        if not path:
            continue
        for _, sym, value, section, storage in coffpatch.symbols(path.read_bytes()) if name else []:
            defined = section > 0 or (section == 0 and value > 0)  # value>0: communal
            if func:
                found = sym.startswith(f"?{name}@?") and f"??{func}@" in sym
            else:
                found = global_symbol_matches(sym, name)
            if defined and found:
                globals_by_obj[path.name][sym] = (addr, storage == 3)
                break
        else:
            # A static nothing in its object uses is dropped by the compiler: no copy to
            # rebind, and nothing in the DLL can reach it. Anything else is an error.
            if not (name and (func or code.lstrip().startswith("static"))):
                unresolved[path.name].append((addr, src.relative_to(ROOT), code.strip()))
    # Annotated vtables (// VTABLE:, headers included) bind to the exe's too. Our code
    # constructs objects (inline constructors store the vtable), and those must dispatch
    # through the real table: ours can hold placeholders for virtuals not decompiled yet
    # (EdFileInputStream's stream functions crashed LevelEditor::ReadStream this way).
    vtables = {}  # ??_7Class@@6B@ -> address
    for src in sorted((ROOT / "src").rglob("*")):
        if src.suffix.lower() not in (".c", ".cpp", ".h"):
            continue
        lines = src.read_text(errors="replace").splitlines()
        for i, line in enumerate(lines):
            m = re.match(r"\s*// VTABLE: BIONICLE (0x[0-9a-fA-F]+)", line)
            if not m:
                continue
            nxt = next((l for l in lines[i + 1:] if l.strip() and not l.lstrip().startswith("//")), "")
            c = re.match(r"\s*(?:class|struct)\s+(\w+)", nxt)
            if c:
                vtables[f"??_7{c.group(1)}@@6B@"] = int(m.group(1), 16)
    data_names = set()
    for syms in globals_by_obj.values():
        for sym, (addr, static) in syms.items():
            if not static:
                orig_of[sym] = addr
                data_names.add(sym)

    # Any object with a matched function goes in. Within it, matched functions get hooked;
    # stubs, partial matches and annotated globals are unbound from their local copies and
    # bound to the exe's (statics get a per-object name).
    # (Only our own objects: not library members such as LIBCMT's or import thunks.)
    include = sorted({obj for _, status, obj in funcs.values()
                      if status == "matched" and obj in obj_paths})
    missing = [(objname, *u) for objname in include for u in unresolved.get(objname, [])]
    if missing:
        for objname, addr, src, code in missing:
            print(f"{src}: GLOBAL {addr:#x} not found in {objname}: {code}", file=sys.stderr)
        sys.exit(f"{len(missing)} annotated globals can't be bound to the exe; the DLL would use its own copies")
    hooks, objs, unbound = [], [], 0
    lib = library_functions()
    (OUT / "obj").mkdir(parents=True, exist_ok=True)
    for k, objname in enumerate(include):
        path = obj_paths[objname]
        symbols = list(coffpatch.symbols(path.read_bytes()))
        storage = {sym: stor for _, sym, _, _, stor in symbols}
        changes = {}
        # Stateful CRT functions our code calls go to the exe's CRT under a private name
        # (glue.asm), so the DLL's own CRT (whose startup mallocs before the exe's heap
        # exists) keeps its copies.
        referenced = {sym for _, sym, value, section, stor in symbols
                      if section == 0 and value == 0 and stor == 2}
        for cname in EXE_CRT:
            if "_" + cname in referenced and cname in lib:
                changes["_" + cname] = ("unbind", "_bh_crt_" + cname)
                orig_of["_bh_crt_" + cname] = lib[cname]
        # The map can name a function by its weak alias (??_E for ??_G, both at one
        # address); hook and unbind the symbol the alias stands for.
        weak = coffpatch.weak_externals(path.read_bytes())
        for name, (orig, status, obj) in funcs.items():
            if obj != objname:
                continue
            name = weak.get(name, name)
            static = storage.get(name) == 3
            local = f"{name}$h{k}" if static else name
            if status == "matched":
                if sizes.get(orig, MIN_PATCH) >= MIN_PATCH:
                    if static:
                        changes[name] = ("export", local)
                        display[local] = display[name]
                    hooks.append((orig, local))
            elif static and name in also_callees:
                # MSVC may give a static its own register convention (frontend.cpp's
                # FindCutLocator takes icut in ebx), chosen with its callers in the same
                # object. An exactly matching caller calls it the original's way, but an
                # --also caller may not: bound to the exe's copy, the call passes garbage
                # (CShopRoom::Initialise crashed that way, 2026-11-27). Keep ours for the
                # statics an --also function calls, and only those: keeping every static
                # of the object ran unverified ones under matched callers too (GuiParser.cpp's
                # recursed forever, 2026-11-27).
                print(f"kept ours: {display[name]} (a static in an --also object)")
            else:
                changes[name] = ("unbind", local)
                orig_of[local] = orig
                unbound += 1
        for _, sym, value, section, stor in symbols:
            if sym in vtables and section > 0:
                changes[sym] = ("unbind", sym)
                orig_of[sym] = vtables[sym]
                data_names.add(sym)
        for sym, (addr, static) in globals_by_obj.get(objname, {}).items():
            local = f"{sym}$h{k}" if static else sym
            changes[sym] = ("unbind", local)
            orig_of[local] = addr
            data_names.add(local)
        # A weak alias of an unbound function (a vector deleting destructor ??_E aliasing
        # the scalar ??_G) loses its target to the rename, so it gets the same address.
        for weak, target in coffpatch.weak_externals(path.read_bytes()).items():
            if changes.get(target, ("",))[0] == "unbind" and changes[target][1] in orig_of:
                orig_of[weak] = orig_of[changes[target][1]]
        dst = OUT / "obj" / objname
        coffpatch.patch(path, dst, changes)
        objs.append(dst)

    OUT.mkdir(parents=True, exist_ok=True)
    r = msvc("cl", "/nologo", "/c", "/O2", "/MT", "/W3", f"/Fo{winpath(OUT / 'hookmain.obj')}",
             winpath(HOOK_SRC / "hookmain.c"))
    if r.returncode:
        sys.exit(r.stdout)

    def link(extra):
        rsp = OUT / "link.rsp"
        rsp.write_text("\n".join(
            ["/nologo", "/DLL", "/FIXED", f"/BASE:{DLL_BASE:#x}", "/OPT:NOREF", "/OPT:NOICF",
             f"/DEF:{winpath(HOOK_SRC / 'xinput1_1.def')}", f"/OUT:{winpath(OUT / 'xinput1_1.dll')}",
             f"/MAP:{winpath(OUT / 'xinput1_1.map')}", f'"{winpath(OUT / "hookmain.obj")}"']
            + [f'"{winpath(o)}"' for o in objs + extra]
            + ["libcmt.lib", "kernel32.lib", "user32.lib", "gdi32.lib", "advapi32.lib", "ole32.lib", "oleaut32.lib", "shell32.lib"]
            # Import libraries build.py made from tools/lib/*.def (binkw32.dll), but not
            # xinput1_1's: this DLL is xinput1_1.dll, and its XInput calls go to the exe's
            # import thunks instead (LIBRARY annotations).
            + [f'"{winpath(BUILD / (d.stem + ".lib"))}"' for d in sorted((ROOT / "tools" / "lib").glob("*.def"))
               if d.stem != "xinput1_1"]) + "\n")
        return msvc("link", f"@{winpath(rsp)}")

    # Pass 1 finds what the objects need from the exe; pass 2 links it in via glue.asm.
    glue = OUT / "glue.asm"
    unresolved = set()
    first = link([])
    for line in first.stdout.splitlines():
        # C++ symbols print as "int __cdecl f(void)" (?f@@YAHXZ); keep the decorated name.
        m = re.search(r'unresolved external symbol (?:"[^"]*" \((\S+)\)|(\S+))', line)
        if m:
            unresolved.add(m.group(1) or m.group(2))
    unresolved.add("_bh_hooks")
    # A function annotated in the source but not emitted in our build (e.g. an __inline whose
    # only out-of-line caller isn't written yet) still has a known original address.
    for kind, addr, src, code, func in annotations():
        m = re.search(r"(\w+)\s*\(", code) if kind in ("FUNCTION", "STUB") and not func else None
        if m:
            for sym in ("_" + m.group(1),):
                if sym in unresolved and sym not in orig_of:
                    orig_of[sym] = addr
    # An /alternatename alias of a global (C code reading a C++ int: nurndr.c's
    # `_cpu_sse=?cpu_sse@@3HA`) is the name the object asks for; it is the symbol it stands for.
    for path in (ROOT / "src").rglob("*"):
        if path.suffix not in (".c", ".cpp", ".h"):
            continue
        for alias, target in re.findall(r'/alternatename:([^=\s"]+)=([^\s"]+)', path.read_text(errors="replace")):
            if alias in unresolved and alias not in orig_of and target in orig_of:
                orig_of[alias] = orig_of[target]
                if target in data_names:
                    data_names.add(alias)
    unknown = sorted(u for u in unresolved if u not in orig_of and not u.startswith("_bh_"))  # glue defines _bh_*
    if unknown:
        sys.exit("no original address for: " + ", ".join(unknown))

    lines = [".386", ".model flat", ""]
    data_syms = sorted(u for u in unresolved if u in orig_of and u in data_names)
    func_syms = sorted(u for u in unresolved if u in orig_of and u not in data_names)
    for s in data_syms:
        lines += [f"PUBLIC {s}", f"{s} EQU 0{orig_of[s]:X}h"]
    lines += ["", "_DATA SEGMENT"]
    for s in func_syms:
        lines += [f"slot{i} DD 0{orig_of[s]:X}h" for i in [func_syms.index(s)]]
    hooks.sort()
    lines += ["PUBLIC _bh_hooks", "_bh_hooks LABEL DWORD"]
    for i, (addr, name) in enumerate(hooks):
        lines.append(f"    DD 0{addr:X}h, OFFSET {f'trace{i}' if args.trace else name}")
    lines += ["    DD 0, 0"]
    n_trace = len(hooks) if args.trace else 0
    lines += ["PUBLIC _bh_trace_n", f"_bh_trace_n DD {n_trace}",
              "PUBLIC _bh_counts", f"_bh_counts DD {max(n_trace, 1)} DUP (0)",
              "PUBLIC _bh_names", "_bh_names LABEL DWORD"]
    lines += [f"    DD OFFSET tname{i}" for i in range(n_trace)]
    for i in range(n_trace):
        text = display.get(hooks[i][1], hooks[i][1]).replace('"', "'")
        lines.append(f'tname{i} DB "{text}", 0')
    lines += ["_DATA ENDS", "", "_TEXT SEGMENT"]
    for i, s in enumerate(func_syms):
        lines += [f"PUBLIC {s}", f"{s} PROC", f"    jmp DWORD PTR slot{i}", f"{s} ENDP"]
    for i in range(n_trace):  # lock inc touches only flags, which no call relies on
        lines += [f"trace{i} PROC", f"    lock inc DWORD PTR _bh_counts+{4 * i}",
                  f"    jmp {hooks[i][1]}", f"trace{i} ENDP"]
    for _, name in hooks:
        lines.append(f"EXTERN {name}:PROC")
    lines += ["_TEXT ENDS", "END", ""]
    glue.write_text("\n".join(lines))
    r = msvc("ml", "/nologo", "/c", "/coff", "/Cp", f"/Fo{winpath(OUT / 'glue.obj')}", winpath(glue))
    if r.returncode:
        sys.exit(r.stdout)
    second = link([OUT / "glue.obj"])
    if second.returncode:
        sys.exit(second.stdout)

    dll = OUT / "xinput1_1.dll"
    print(f"built {dll.relative_to(ROOT)}{' (trace)' if args.trace else ''}: {len(hooks)} hooked functions from "
          f"{len(include)} objects ({unbound} unmatched functions left to the exe); "
          f"{len(data_syms)} globals and {len(func_syms)} functions bound to the exe")
    if args.install:
        game = ROOT / "run" / "game"
        if not game.exists():
            sys.exit("run/game missing; run tools/rungame setup")
        shutil.copy2(dll, game / "xinput1_1.dll")
        print(f"installed to {(game / 'xinput1_1.dll').relative_to(ROOT)}")


if __name__ == "__main__":
    sys.exit(main())
