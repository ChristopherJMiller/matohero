#!/usr/bin/env python3
"""Differential-execution tester: run the original's machine code and ours on the same random inputs
and compare what each does. Report-only: it decides nothing that counts (progress.py, dfequiv.py and
the verdict files decide that); its lines are evidence for a behaviour verdict, nothing more.

  tools/difftest.py 0xADDR [0xADDR ...]        original addresses (report.json "address")
  tools/difftest.py --list FILE                comma- or whitespace-separated addresses
  options: -n N (inputs per precision mode, default 500)  --pc single,extended
           --fill random|biased|sparse|mixed  --exec  --seed S  --steps N  --pages N  --no-outfill
           --all-diffs (every differing site, by the original's addresses, with a count)
           -v  -j JOBS  --ours EXE --map MAP.json --report REPORT.json  --out FILE

Run it with a Python that has unicorn (a venv, such as the main tree's build/scratch/equiv-venv), inside
the dev shell. The reccmp load that gives the variable map and our PDB's signatures runs once per build in a
subprocess under the project's .venv python (it needs reccmp) and is cached in
build/scratch/difftest/map.json (map.<exe stem>.json for --ours).

Output, one line per function:
  0xADDR name: same over N inputs, C compared[, thin] (K faulted alike, P paths seen, ...)
  0xADDR name: DIFFERS: <first difference> [pc mode, seed, fill]
  0xADDR name: DIFFERS in D of N runs (C compared[, thin]), at S original site(s): ...   (--all-diffs)
  0xADDR name: pointee differs in D of N runs (C compared[, thin]), ...
  0xADDR name: relies on caller-saved reg across call (<side> only: <reg> after <callee> called at
               orig X / ours Y, read at Z ...; R differing runs counted here); otherwise <verdict>
  0xADDR name: untestable: <why>
N counts every run (inputs x precision modes); C the runs actually compared (faulted alike
included); the rest are listed by class: capped, layout-dependent, unmapped-global, unset-stack.
"thin": fewer than 50 compared runs that did not fault alike, or fewer than a tenth of N: the
result rests on little (UpdatePartEmits: 'same over 1000' on 22 compared runs).
"pointee differs": the calls, stores and return agreed in every run; only the bytes of a local
handed to a stubbed callee by pointer differed (often a field the source never sets, or an
out-parameter's dead bytes the callee overwrites before it reads them: HingeJoint::AddConstraints'
PlaneSpace). Softer than DIFFERS, but it can be real (RenderCapsule's dropped zero adds showed so):
read the site. With --exec such a run is probed (see Comparison) and counted same when only bytes
the original's callee writes before it reads differ.
"relies on caller-saved reg across call": a stub leaves eax, ecx and edx random, as any callee may
(a plugin's hook); after each stubbed call of the function under test the harness walks the blocks
that run next and notes a read of one of them before a write (eax only after a callee our PDB types
void or float, edx unless the callee returns 8 bytes), and a stale ecx/edx handed to the next
call as `this` or a fastcall argument (`push ecx` that only makes an argument slot, as before an
`fstp dword ptr [esp]`, is not a read). Such a read on one side only, at a call both sides reached
(matched by its place among the recorded calls; a pure leaf's by callee and occurrence), is
this class (a01's ClosestPointsLineLine: ours keeps its destination pointer in ecx across Clamp01,
which works only because MSVC knew that Clamp01, compiled earlier in the file, leaves ecx alone; the
original keeps it in esi). Both sides reading it at one call is not a difference. A run that differs
and shows such a read (and is not layout-dependent first) is run again with every stub leaving
ecx/edx (and a void or float callee's eax) as it found them: if the sides then agree it is counted
here ("R differing runs counted here"), not as DIFFERS; if not, that rerun's difference is judged as
any other. The verdict after "otherwise" covers the rest. With --exec an exact or counted callee runs for real, so the class shows only for stubbed ones.
P counts the distinct branch edges (block -> block inside the function) of the original's runs.
untestable: no match in our build; an unmapped global in more than half the runs; every run hit
the step or page cap; no run could be compared; every compared run faulted alike (on both sides,
the same way: nothing but the fault was compared); repeated harness errors.

Design as built
---------------
Engine: unicorn 2 (QEMU), one Uc per side (both images want base 0x400000). capstone decodes the
blocks unicorn hands to the block hook. x87 is QEMU's softfloat 80-bit model; the precision-control
bits of the control word are honoured (checked: 1/3 stored as a double is 0x1.5555560000000p-2 under
0x007f and 0x1.5555555555555p-2 under 0x027f/0x037f, and (1 + 2^-60) - 1 is 0 under 0x027f and 2^-60
under 0x037f; see selfcheck()).

Precision: --pc takes single (0x007f: the game's main thread, D3D9 created without
D3DCREATE_FPU_PRESERVE), double (0x027f, the MSVC CRT / Win32 thread default, 53 bits) and extended
(0x037f, 64 bits); default "single,extended". A function with no x87 instruction on either side
runs only the first mode.

Memory, each run:
  - .text, .rdata (and orig's .rsrc) of each side hold the image's own bytes; IAT slots are replaced
    by fake addresses, one per imported name, so an import call is seen as the callee "DLL!Name".
  - Every other page is mapped when first touched and filled from a deterministic stream keyed by
    (seed, fill mode, page address): the arena, heap pointers, random pointers, and the original's
    .data/.bss. Our .data/.bss pages are filled byte range by byte range from the stream at the
    ORIGINAL's address of the variable there (reccmp's matched entities, our PDB sizes). A read of
    one of our writable bytes that no matched variable covers is an "unmapped global" and makes the
    function untestable (the line names the variable).
  - The null page (< 0x10000) faults. .rdata/.text writes fault.
  - Fill modes: random (uniform bytes), biased (per aligned dword: small ints, small finite floats
    including -0.0, pointers into a 1 MB arena at 0x10000000, random) or sparse (75% zero dwords, the
    rest biased: flag-guarded early returns get past); mixed (the default) cycles the three per input.
    Stub return values follow the same mode. Generated
    dwords never fall in either image (0x400000-0x3700000) or the harness band (0x0e000000-0x0e400000).
  - Reccmp's entity sizes overrun file statics, and some statics have no entity: the variable map is
    completed by pairing the image-address operands of every matched function pair's instructions
    (difflib over the two streams with addresses blanked, majority vote per address; ~10850 pairs,
    cached in map.json.pairs.json). A later start truncates the segment before it. An inferred pair
    loses to reccmp's: one at a variable's start that pairs it with another variable, or one inside
    a PDB-sized variable at another offset, is dropped (reordered loads pair the wrong two), unless
    a function reccmp scores 100% votes for it (reccmp's name match of two file statics can be wrong:
    superscale).
  - Stack: the harness band holds the stack, TEB (fs:[0] = -1), GDT and the stub code. The function's
    frame and everything below its entry esp starts as 0xcd bytes ("unset"); 0x100 bytes of
    arguments above the return address come from the stream. Registers come from the stream; `this`
    (ecx) is an arena pointer under biased/sparse fill. A run that differs is run again on both
    sides with 0x5a stack bytes: if the original's own result changes, it read stack nothing wrote
    (an uninitialised local, or a stubbed callee's output its PDB signature does not show), and the
    run is counted "unset-stack", not compared; if only ours changes, the DIFFERS line says so.
  - The harness code (entry trampoline, sentinels, stubs) never changes after setup: unicorn does
    not drop translated blocks on mem_write, so the function address is read from memory by a fixed
    `jmp [VALS+0x20]`.
  - Values that leave the function (call arguments, ecx/edx, stored dwords, eax) are normalised: an
    address in our image becomes the original's address of the same entity (functions by report.json /
    reccmp, variables, strings, vtables, floats); a stack address becomes "S" (frame layouts differ).

Calls: the block hook sees each block start. A block reached by a call instruction, a known function
entry (orig: reccmp/report.json; ours: PDB), or a fake import is a callee:
  - the callee key: the original's address (ours mapped by reccmp), "DLL!Name" for imports, or the
    raw target for an indirect call through random memory; a function the other side has no match
    for gets a key from its instructions (addresses blanked), so an inline function emitted once
    per object file under different names (the original's unnamed 0x414140, our NuMtxCopy(6)) is
    one callee; an ours-only function whose code equals exactly one matched original function (the
    original's linker folded identical functions) takes that function's key and signature; two
    unmatched functions of one name (each side's CRT operator new) are one callee; a
    function pointer or .rdata pointer argument counts as equal when it points at the same code or
    the same bytes (a string literal pooled elsewhere); a pointer one past the end of a PDB-sized
    variable (a pool's end) is that variable's end on the other side, not the variable after it;
  - recorded: callee, ecx (thiscall/fastcall by our PDB's call type), edx (fastcall), and the stack
    arguments: their count from our PDB's signature of the matched callee; else ret N / 4; else, for
    a raw target, what the caller's own code says (Side.raw_pops: the straight line after the call,
    through unconditional jumps, adding up esp changes: a `ret` there fixes the pop count, since esp
    must then be back at the function's entry esp; an `add esp, K` taking more than was pushed since
    the call, short of the epilogue's frame release, is a deferred or merged cdecl cleanup: the stub
    pops nothing and the call's arguments are the pushes in its block); else the caller's cleanup
    right after the call; else the pushes in the call's block (callee pops);
  - a char/short/bool argument (our PDB's parameter type) is compared in its own width: MSVC pushes
    it as a dword whose upper bytes are whatever the register or slot held (NuFParGetWord's
    NuStrChr char);
  - a pure leaf callee (both sides' code reads and writes no memory but its own frame and stack
    arguments, and .rdata constants; it calls nothing but _ftol2) is recorded apart: its calls are
    compared as a multiset over the run (runs that complete; per callee called equally often on both
    sides: a call one side makes and the other skips has no effect but its result, which shows where
    it is used), they close no store segment, and its stub results are keyed by its arguments, not
    its place in the run: MSVC moves such a call past other calls and stores (BinkRoundSize past
    malloc and memset);
  - identical-function folding (/OPT:ICF in our link): the original's functions that report.json or
    reccmp map to one of our addresses share one callee key (the lowest original address of the
    group); a function pointer to any of them equals one to another; two original functions with the
    same instructions and absolute operands are one callee;
  - stubbed: eax/edx/ecx get deterministic values keyed by (seed, callee key, occurrence), a float
    is pushed for callees whose PDB return type is float/double (raw targets: when the caller's next
    x87 instruction reads st0), the callee-pop bytes are popped (ret N of that side's callee, the
    PDB's stack bytes, or the push count for raw targets); non-const pointer arguments into the stack
    (and a non-const `this` on the stack) get sizeof(pointee) bytes of keyed data (out-parameters,
    the first argument's fill written last); a callee returning a struct through a hidden pointer
    returns that pointer in eax. Stack-pointer arguments are compared by aliasing (S0, S1...: which
    arguments point at the same local), and the bytes each one points at (sizeof(pointee) from our
    PDB, const pointers included) are compared where both sides have set them (not 0xcd, and not a
    byte an earlier stub's out-fill left at that address), dword by dword with image addresses
    translated; two stack addresses, or two code addresses (a stale return address), count as equal
    (so do two values, stored, passed or returned, that both point into code at no function entry: a
    return address left in a slot the function copies out unset, Creature::RoodakaMove's matrix w
    column, FrontEnd::Process's third InsideBox argument);
  - always executed, each side its own copy, not recorded: CRT helpers (_ftol2, _chkstk, _allmul and
    friends, _CIpow etc., memset/memcpy/memmove/strlen/strcpy/strcat, __security_check_cookie,
    __EH_prolog), so an inlined intrinsic and a helper call agree;
  - --exec also executes callees that are exact (report.json 1.0) or counted
    (build/scratch/counted.equivbase.txt), to depth 2, and, at any depth, either side's functions
    that have no match on the other (a helper only one side has, or the same inline function
    emitted under different names, e.g. the original's unnamed 0x414140 vs our NuMtxCopy(N)).
  Noreturn callees (_CxxThrowException, exit, abort...) end the run after being recorded.

Pointee probe (--exec): a run that differs only in the bytes a stubbed callee is handed in a local
is run again on the original's side with that callee executed for real, a hook on the stack band
recording the first access to each byte of each pointee; the run is compared again with the bytes
the callee writes before it reads them (or never touches) left out. If the probed callee does not
return (fault, cap), the difference stands as "pointee differs".

Comparison: two runs agree when they make the same calls (callee + ecx/edx + arguments, in order),
the same set of final bytes written outside the stack band between consecutive calls (by original
address, width-agnostic: a byte map per segment), and the same return: eax masked to the PDB's return
width (none for void), the 80-bit st(0) for float returns (stored by the sentinel), esp after return
(callee-pop amount), x87 stack depth, and whether ebx/esi/edi/ebp were preserved. Both sides faulting
with the same fault class after the same calls = "faulted alike"; one side only = DIFFERS. Runs that
hit the step cap (--steps, default 100000 instructions, callees included) or map more than --pages
(default 300) lazily filled pages on either side are counted apart ("capped") and are not compared
(unicorn's mem_map costs grow with the number of regions). The first difference is reported with
both sides' instruction addresses. An image address ours passes or stores counts as equal to the
original's value when its translation or its raw value matches (random unaligned reads can form an
image address; only ours would translate it).

Runs whose inputs mean different things in the two layouts are counted "layout-dependent" and not
compared, when they differ and:
  - one side read code as data outside the function (a computed pointer into .text, where the two
    images hold different bytes), called into the middle of code, or wrote a read-only section
    ("tainted"); or ours indexed off a global ([reg*4 + global]) onto another variable, or read a
    raw pointer that lies past its image but inside the original's;
  - the first differing value pair (stored, passed or returned) is ours - orig = the offset between
    some matched variable's two addresses (&global[i] with i out of bounds);
  - a callee run for real (--exec) returned with ebx, esi, edi or ebp changed: it wrote over its own
    saved copy, at a stack address whose meaning differs between the two frame layouts
    (NuFileExtRemove's NUL before a random string, under xAnimEntry);
  - ours wrote, or read byte after byte, across the end of a variable our PDB sizes (a copy of
    random input running past a static buffer into whatever each side lays out next: fullcodename;
    a random-filled char array with no NUL read as a string: eduicbProcessTextPick's clipboard);
  - each side touched an image address (or a lazily mapped page, the arena included, or faulted on
    the null page or the harness band) the other did not, a layout delta apart (ours - orig = a
    variable's offset, or 0 for a raw pointer each side reads in its own layout): an index from
    random input ran off a global into different bytes on each side.
  - both sides read one raw image address through a register-held pointer (not an image constant in
    the instruction) and ours holds another entity there than the original: a pointer from random
    input (an unaligned read of random bytes can form one) landed in both images, and each side read
    its own image's bytes (PCRndrDrawItemSkin's item->0x20, 2 runs in 1000).
  - a function with a /GS cookie (a local char array) whose only difference is a callee-saved
    register left changed on one side: a string from random input ran past the array into a saved
    register in one frame and elsewhere in the other (NuFileExtRemove run for real past xAnimEntry's
    buffer under --exec).
A differing run after a raw indirect call whose pop count only the push-count guess gave and which
the two sides guessed differently (so the stubs popped different amounts) is counted with these too.
A run where ours reads one of its writable bytes that no variable covers is "unmapped-global" and
not compared; the function is untestable when that is more than half of its runs.

Limits: raw indirect targets (pointers read from random memory) take their pop count from the
caller's straight-line code; where it says nothing (a branch or another indirect call comes first, a
frame-pointer epilogue) the push-count guess stands, which is wrong for a cdecl pointer whose
cleanup comes after a branch; ecx is recorded for them only when it is set in the call's block, is not
the call's base register and is not pushed; their calls are compared on the registers both sides
recorded and the arguments both counted; so are varargs calls (each side's count comes from its own
cleanup, which MSVC may defer or merge). Stores into the stack band are compared only through what a callee is
handed (pointed-at locals) and later behaviour. Random inputs rarely satisfy deep preconditions
(valid object graphs, several flags at once), so a path behind such checks may stay unseen; P and C
say how much was covered. Stubbed callees return random values, so a function whose interesting work
depends on a callee's real result (a list walk through a getter, a search) is only partly
exercised; --exec runs exact/counted callees for real. The layout-dependent and unset-stack classes
can hide a real difference that happens in the same run as an out-of-bounds index; the counts are
reported so a function that is mostly such runs reads as weak evidence. Narrow arguments are masked
only where our PDB types the callee (not for raw targets or imports). A pure leaf's calls are
compared as a multiset, so a pure call moved to another place is never reported (by definition it
cannot be observed, but its arguments still are compared). The pointee probe trusts the original's
callee under the run's own memory; without --exec a "pointee differs" line is not resolved.
"""
import argparse
import bisect
import hashlib
import json
import os
import random
import re
import struct
import subprocess
import sys
import time
from array import array
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent
CACHE = ROOT / "build" / "scratch" / "difftest"


def _main_tree():
    """The main tree, whose build/scratch holds the shared lists (this tree itself unless it is a workspace)."""
    try:
        r = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                           capture_output=True, text=True)
    except OSError:
        return ROOT
    return Path(r.stdout.strip()).parent if r.returncode == 0 else ROOT


MAIN = _main_tree()
COUNTED = MAIN / "build" / "scratch" / "counted.equivbase.txt"
M32 = 0xFFFFFFFF
PAGE = 0x1000

# ---------------------------------------------------------------------------- reccmp map dump
def dump_map(out):
    """Runs under the reccmp python: every reccmp entity, our PDB's function signatures, import pops."""
    sys.argv = ["reccmp-reccmp", "--target", "BIONICLE"]
    sys.path.insert(0, str(ROOT / "tools"))
    import reccmp_fixes
    reccmp_fixes.install()
    from reccmp.compare import Compare
    from reccmp.tools import asmcmp
    compare = Compare.from_target(asmcmp.argparse_parse_project_target(asmcmp.parse_args()))
    ents = []
    for e in compare._db.get_all():  # noqa: SLF001
        kv = e._kvstore  # noqa: SLF001
        ty = kv.get("type")
        ents.append([e.orig_addr, e.recomp_addr, int(ty) if ty is not None else None, e.best_name(),
                     _int(kv.get("orig_size")), _int(kv.get("recomp_size")), kv.get("symbol"),
                     _int(kv.get("orig_max_size"))])
    T = compare.types

    def tinfo(k):
        """(kind, size) of a type key: kind void/float/int/ptr/struct."""
        if k.is_scalar():
            if k == 3:
                return "void", 0
            if k in (0x40, 0x41, 0x42, 0x43):
                return "float", {0x40: 4, 0x41: 8, 0x42: 10, 0x43: 16}[k]
            if k >= 0x400:
                return "ptr", 4
            try:
                return "int", T.get(k).size or 4
            except Exception:  # noqa: BLE001
                return "int", 4
        o = T.from_key(k)
        t = o.get("type")
        if t == "LF_POINTER":
            return "ptr", 4
        if t == "LF_MODIFIER":
            return tinfo(o["modifies"])
        if t == "LF_ENUM":
            return tinfo(o["underlying_type"])
        try:
            return "struct", T.get(k).size or 0
        except Exception:  # noqa: BLE001
            return "struct", 0

    def pointee(k, const_too=False):
        """sizeof(*p) for a non-const pointer type (any pointer with const_too), else 0."""
        try:
            if k.is_scalar():
                return 0
            o = T.from_key(k)
            if o.get("type") != "LF_POINTER":
                return 0
            from reccmp.cvdump.cvinfo import CvdumpTypeKey
            if o.get("element_type") is None:
                return 0
            ek = CvdumpTypeKey(o["element_type"])
            if not ek.is_scalar():
                eo = T.from_key(ek)
                if eo.get("type") == "LF_MODIFIER":
                    rm = T._raw.get(ek)  # noqa: SLF001  (text, leaf name)
                    if rm and "const" in rm[0] and not const_too:
                        return 0
            kind, size = tinfo(ek)
            return size if kind != "void" else 0
        except Exception:  # noqa: BLE001
            return 0

    sigs = {}
    for node in compare.cvdump_analysis.nodes:
        se = node.symbol_entry
        if se is None or node.addr is None:
            continue
        try:
            ft = T.from_key(se.func_type)
            rk, rs = tinfo(ft["return_type"])
            al = T.from_key(ft["arg_list_type"]).get("args", [])
            args, outs, ins, varargs, narrow = [], [], [], False, []
            for a in al:
                if a == 0:
                    varargs = True
                    continue
                k, s = tinfo(a)
                args.append(max(4, (s + 3) & ~3))
                narrow.append(s if k == "int" and s in (1, 2) else 0)  # char/short/bool: pushed as a dword
                outs.append(pointee(a) if k == "ptr" else 0)
                ins.append(pointee(a, True) if k == "ptr" else 0)
            this_out = this_in = 0
            if ft.get("type") == "LF_MFUNCTION" and ft.get("this_type"):
                this_out = pointee(ft["this_type"])
                this_in = pointee(ft["this_type"], True)
            sigs[node.addr] = [ft.get("call_type"), rk, rs, args, outs, varargs, this_out,
                               ft.get("type") == "LF_MFUNCTION" and ft.get("call_type") == "ThisCall",
                               ins, this_in, narrow]
        except Exception:  # noqa: BLE001
            continue
    Path(out).write_text(json.dumps({"ents": ents, "sigs": sigs}))


def _int(v):
    try:
        return int(v)
    except (TypeError, ValueError):
        return None


def load_map(exe, mapfile=None):
    CACHE.mkdir(parents=True, exist_ok=True)
    if mapfile is None:
        mapfile = CACHE / ("map.json" if Path(exe).resolve() == (ROOT / "build" / "Bionicle.exe").resolve()
                           else f"map.{Path(exe).stem}.json")
        stale = not mapfile.exists() or mapfile.stat().st_mtime < Path(exe).stat().st_mtime
        if stale:
            if Path(exe).resolve() != (ROOT / "build" / "Bionicle.exe").resolve():
                raise SystemExit(f"difftest: no map for {exe}; dump it (--dump-map) while that exe is "
                                 "build/Bionicle.exe, then pass --map")
            env = dict(os.environ, WINEPREFIX=str(ROOT / "toolchain" / "wineprefix"),
                       WINEDEBUG=os.environ.get("WINEDEBUG", "-all"))
            r = subprocess.run([str(ROOT / "tools" / "jobslot"), str(ROOT / ".venv" / "bin" / "python3"),
                                str(Path(__file__).resolve()), "--dump-map", str(mapfile)],
                               capture_output=True, text=True, cwd=ROOT, env=env, stdin=subprocess.DEVNULL)
            if r.returncode or not mapfile.exists():
                sys.stderr.write(r.stderr[-3000:])
                raise SystemExit("difftest: the reccmp map dump failed")
    d = json.loads(Path(mapfile).read_text())
    d["sigs"] = {int(k): v for k, v in d["sigs"].items()}
    d["_file"] = str(mapfile)
    return d


ADDR_RE = re.compile(r"0x[0-9a-f]+")


def infer_pairs(w, mapfile):
    """{our address: original address} for data/rdata addresses that the code of matched function
    pairs uses at the same place (difflib over the instructions with image addresses blanked; a
    majority vote over all functions; a vote from a function reccmp scores 100%, where the two
    streams are the same instructions, outranks the others). Returns {ours: (orig, from an exact
    function)}. Cached next to the map."""
    import collections
    import difflib
    cache = Path(str(mapfile) + ".pairs2.json") if mapfile else None
    if cache and cache.exists() and cache.stat().st_mtime >= Path(mapfile).stat().st_mtime:
        return {int(k): tuple(v) for k, v in json.loads(cache.read_text()).items()}
    votes = collections.defaultdict(collections.Counter)
    exact = collections.defaultdict(collections.Counter)
    text_r = [(s[0], s[0] + s[1]) for s in w.ours.secs if s[3] & 0x20000020]

    def stream(img, a, n):
        try:
            code = img.raw(a, n)
        except KeyError:
            return [], []
        toks, nums = [], []
        for _a, _sz, mn, op in cs().disasm_lite(code, a):
            found = []

            def sub(m):
                v = int(m.group(0), 16)
                if IMG_LO <= v < IMG_HI:
                    found.append(v)
                    return "A"
                return m.group(0)
            toks.append(mn + " " + ADDR_RE.sub(sub, op))
            nums.append(found)
            if mn == "ret" and _a + _sz >= a + n - 16:
                break
        return toks, nums
    for o, r in w.f_o2r.items():
        so, sr = w.size_o.get(o), w.size_r.get(r)
        if not so or not sr or so > 0x8000 or sr > 0x8000:
            continue
        to, no = stream(w.orig, o, so)
        tr, nr = stream(w.ours, r, sr)
        if not to or not tr:
            continue
        ex = (w.report.get(o) or {}).get("matching") == 1.0
        sm = difflib.SequenceMatcher(None, to, tr, autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag != "equal":
                continue
            for k in range(i2 - i1):
                for vo, vr in zip(no[i1 + k], nr[j1 + k]):
                    if any(lo <= vr < hi for lo, hi in text_r):
                        continue
                    votes[vr][vo] += 1
                    if ex:
                        exact[vr][vo] += 1
    out = {r: ((exact[r].most_common(1)[0][0], True) if r in exact else (c.most_common(1)[0][0], False))
           for r, c in votes.items()}
    if cache:
        cache.write_text(json.dumps(out))
    return out


# ---------------------------------------------------------------------------- PE images
class Image:
    def __init__(self, path):
        self.path = str(path)
        d = Path(path).read_bytes()
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        nsec = struct.unpack_from("<H", d, pe + 6)[0]
        osz = struct.unpack_from("<H", d, pe + 20)[0]
        opt = pe + 24
        self.base = struct.unpack_from("<I", d, opt + 28)[0]
        self.size = struct.unpack_from("<I", d, opt + 56)[0]
        self.secs = []  # (va, vsize, data, chars, name)
        for i in range(nsec):
            n, vs, va, rs, rp = struct.unpack_from("<8sIIII", d, opt + osz + 40 * i)
            ch = struct.unpack_from("<I", d, opt + osz + 40 * i + 36)[0]
            self.secs.append((self.base + va, max(vs, rs), d[rp:rp + min(rs, max(vs, rs))], ch,
                              n.rstrip(b"\0").decode()))
        self.lo, self.hi = self.base, self.base + self.size
        self.imports = {}  # IAT slot va -> "dll!name"
        imp_rva = struct.unpack_from("<I", d, opt + 96 + 8)[0]
        if imp_rva:
            k = 0
            while True:
                oft, _, _, name_rva, ft = struct.unpack_from("<IIIII", self.raw(imp_rva + self.base, 20))
                if not name_rva:
                    break
                dll = self.cstr(self.base + name_rva).lower()
                j = 0
                while True:
                    th = struct.unpack_from("<I", self.raw(self.base + (oft or ft) + 4 * j, 4))[0]
                    if not th:
                        break
                    nm = f"#{th & 0xFFFF}" if th & 0x80000000 else self.cstr(self.base + th + 2)
                    self.imports[self.base + ft + 4 * j] = f"{dll}!{nm}"
                    j += 1
                k += 1
                imp_rva += 20
        self._code = {}

    def raw(self, va, n):
        for a, s, data, _, _ in self.secs:
            if a <= va < a + s:
                off = va - a
                b = data[off:off + n]
                return b + b"\0" * (n - len(b))
        raise KeyError(hex(va))

    def cstr(self, va):
        out = b""
        while True:
            c = self.raw(va + len(out), 64)
            i = c.find(b"\0")
            if i >= 0:
                return (out + c[:i]).decode("latin1")
            out += c

    def section(self, va):
        for s in self.secs:
            if s[0] <= va < s[0] + s[1]:
                return s
        return None

    def writable(self, va):
        s = self.section(va)
        return s is not None and bool(s[3] & 0x80000000)


# ---------------------------------------------------------------------------- static helpers
_CS = None


def cs():
    global _CS
    if _CS is None:
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        _CS = Cs(CS_ARCH_X86, CS_MODE_32)
        _CS.detail = True
    return _CS


def insns(img, va, n=0x40):
    try:
        code = img.raw(va, n)
    except KeyError:
        return []
    return list(cs().disasm(code, va))


def ret_pops(img, va, memo):
    """N of the first `ret N` of the function at va (through jmp thunks); None if not found."""
    if va in memo:
        return memo[va]
    memo[va] = None
    out, tgt = None, va
    for _ in range(4):
        try:
            code = img.raw(tgt, 0x3000)
        except KeyError:
            break
        nxt = None
        for k, (_a, _sz, mn, op) in enumerate(cs().disasm_lite(code, tgt)):
            if mn == "ret":
                out = int(op, 0) if op else 0
                break
            if k == 0 and mn == "jmp" and re.fullmatch(r"0x[0-9a-f]+", op):
                nxt = int(op, 16)
                break
            if mn in ("int3", "hlt"):
                break
        if nxt is None:
            break
        tgt = nxt
    memo[va] = out
    return out


ESPDELTA_RE = re.compile(r"^esp, (0x[0-9a-f]+|\d+)$")


def esp_delta(i):
    """Change of esp by instruction i, or None if it isn't a plain push/pop/add/sub esp."""
    mn, op = i.mnemonic, i.op_str
    if mn == "push":
        return -2 if op.startswith("word") else -4
    if mn == "pop":
        return 4
    if mn in ("add", "sub"):
        m = ESPDELTA_RE.match(op)
        if m:
            v = int(m.group(1), 0)
            return v if mn == "add" else -v
    return None


FLOAT_USES_ST0 = {"fstp", "fst", "fcom", "fcomp", "fucom", "fucomp", "fucompp", "fcompp", "fxch", "fchs",
                  "fabs", "fadd", "faddp", "fsub", "fsubp", "fsubr", "fsubrp", "fmul", "fmulp", "fdiv",
                  "fdivp", "fdivr", "fdivrp", "fistp", "fist", "fsqrt", "ftst", "fxam", "fsin", "fcos",
                  "fptan", "fpatan", "frndint", "fscale", "fprem", "fyl2x", "fcomi", "fcomip", "fucomi",
                  "fucomip", "fisttp"}

HELPERS = {"_ftol", "_ftol2", "_ftol2_sse", "_chkstk", "_alloca_probe", "_allmul", "_alldiv", "_allrem",
           "_aulldiv", "_aullrem", "_allshl", "_allshr", "_aullshr", "_alldvrm", "_aulldvrm",
           "__security_check_cookie", "_CIpow", "_CIsqrt", "_CIfmod", "_CIsin", "_CIcos", "_CItan",
           "_CIatan", "_CIatan2", "_CIasin", "_CIacos", "_CIexp", "_CIlog", "_CIlog10", "_CIsinh",
           "_CIcosh", "_CItanh", "memset", "memcpy", "memmove", "memcmp", "strlen", "strcpy", "strcat",
           "strcmp", "__EH_prolog", "_EH_prolog", "floor", "ceil", "fabs", "sqrt", "_ftol2_pentium4",
           "_CIpow_pentium4", "_ftoui", "__ftoui"}
NORETURN = {"_CxxThrowException", "exit", "_exit", "abort", "_amsg_exit", "__amsg_exit", "_purecall",
            "__purecall", "ExitProcess"}

REG_FAMILY = {r_: f for f in ("eax", "ecx", "edx") for r_ in (f, f[1:], f[1] + "l", f[1] + "h")}
_PURE = {}
PURE_CALLS_OK = {"_ftol", "_ftol2", "_ftol2_sse", "_ftol2_pentium4"}


def pure_fn(img, va, size, names):
    """The function at va (size bytes) touches no memory but its own frame and its stack arguments
    (and constants in read-only sections), and calls nothing but _ftol2: a leaf whose result depends
    on its arguments alone, so its calls may be compared as a multiset (MSVC moves such a call past
    others: BinkRoundSize past malloc in BinkTexturesCreateTiled)."""
    k = (img.path, va)
    if k in _PURE:
        return _PURE[k]
    _PURE[k] = False
    if not size or size > 0x400:
        return False
    try:
        code = img.raw(va, size)
    except KeyError:
        return False
    ok, ebp_frame, n = True, False, 0
    for i in cs().disasm(code, va):
        n += 1
        mn = i.mnemonic
        if n <= 3 and mn == "mov" and i.op_str == "ebp, esp":
            ebp_frame = True
        if mn == "call":
            m = re.fullmatch(r"0x[0-9a-f]+", i.op_str)
            if not m or names.get(int(i.op_str, 16)) not in PURE_CALLS_OK:
                ok = False
                break
            continue
        if mn.startswith("j") and not re.fullmatch(r"0x[0-9a-f]+", i.op_str):
            ok = False  # a jump table or an indirect jump
            break
        if mn.startswith("j") and not va <= int(i.op_str, 16) < va + size:
            ok = False  # a tail call
            break
        if mn in ("int", "int3", "hlt", "sysenter", "cpuid", "rdtsc", "in", "out") or mn.startswith("rep") \
                or mn.startswith(("movs", "stos", "lods", "cmps", "scas")):
            if mn == "int3":
                continue  # padding after the last ret
            ok = False
            break
        for o_ in i.operands:
            if o_.type != 3:
                continue
            if o_.mem.segment:
                ok = False
                break
            base = i.reg_name(o_.mem.base) if o_.mem.base else None
            if base == "esp" or (base == "ebp" and ebp_frame):
                continue
            if base is None and not o_.mem.index and mn != "lea":
                sec = img.section(o_.mem.disp & M32)
                if sec and not sec[3] & 0x80000000 and not sec[3] & 0x20000020:
                    continue  # a constant in .rdata
            if mn == "lea":
                continue
            ok = False
            break
        if not ok:
            break
    _PURE[k] = ok and n > 0
    return _PURE[k]


# ---------------------------------------------------------------------------- layout
NULL_LIMIT = 0x10000
BAND_LO, BAND_HI = 0x0E000000, 0x0E400000
STUBS = 0x0E000000      # stub trampolines, sentinel
IMPS = 0x0E008000       # fake import addresses (8 bytes each)
VALS = 0x0E00F000       # stub float value, return st0 slot, fpu cw slot
GDT = 0x0E010000
TEB = 0x0E011000
STACK_LO, STACK_HI = 0x0E100000, 0x0E200000
ENTRY_ESP = 0x0E1F0000
ARENA, ARENA_SIZE = 0x10000000, 0x100000
IMG_LO, IMG_HI = 0x400000, 0x3700000
MAXPOP = 0x80
PRE = STUBS + 0x800     # fninit; fldcw [VALS+8]; ldmxcsr [VALS+12]; jmp [VALS+0x20]
SENT = STUBS + 0x900    # return address of an int/void function: hlt
SENTF = STUBS + 0x910   # of a float function: fstp tword [VALS+0x10]; hlt
# The harness code never changes after setup: unicorn does not drop translated blocks on mem_write.
CW = {"single": 0x007F, "double": 0x027F, "extended": 0x037F}


STACK_INIT = b"\xcd" * (0x0E200000 - 0x0E100000)  # "unset": a byte still 0xcd is not compared
STACK_ALT = b"\x5a" * (0x0E200000 - 0x0E100000)   # the rerun that finds uninitialised stack reads


def avoid(v):
    if IMG_LO <= v < IMG_HI or BAND_LO <= v < BAND_HI:
        return v ^ 0x40000000
    return v


_FLOATS = []


def small_floats():
    if not _FLOATS:
        r = random.Random(1234)
        exact = [0.0, 1.0, -1.0, 0.5, 2.0, -0.5, 0.25, 10.0, 100.0, -2.0, 3.0, 0.1, -0.0, 1e-3, -100.0, -0.0]
        for i in range(1024):  # 3/8 exact values (-0.0 one in eight of those: x + 0.0 is not x for it)
            v = exact[i % len(exact)] if i < 384 else r.uniform(-100.0, 100.0) * (1 if i % 3 else 0.01)
            _FLOATS.append(struct.unpack("<I", struct.pack("<f", v))[0])
    return _FLOATS


SMALL = [0, 0, 0, 1, 1, 2, 3, 4, 5, 8, 16, 0xFFFFFFFF, 0x10, 0x20, 0x7F, 0x100]


def biased_dword(v):
    t = v >> 24
    if t < 64:
        return SMALL[v & 15]
    if t < 140:
        return small_floats()[v & 1023]
    if t < 204:
        return ARENA + ((v & 0xFFFF) << 4)
    return avoid((v * 2654435761) & M32)


def sparse_dword(v):
    """Mostly zero (flags, counts and pointers that guard early returns), else biased."""
    if (v >> 24) < 192:
        return 0
    return biased_dword((v * 0x9E3779B1) & M32)


class Fill:
    """Deterministic page contents keyed by (seed, mode, page address); shared by both sides."""

    def __init__(self, seed, mode):
        self.seed, self.mode = seed, mode
        self.cache = {}

    def _rand(self, key, n):
        h = hashlib.blake2b(repr((self.seed, self.mode, key)).encode(), digest_size=16).digest()
        return random.Random(int.from_bytes(h, "little")).randbytes(n)

    def page(self, pa, salt=""):
        k = (pa, salt)
        b = self.cache.get(k)
        if b is None:
            b = self.block(("p", pa, salt), PAGE)
            self.cache[k] = b
        return b

    def block(self, key, n):
        raw = self._rand(key, (n + 3) & ~3)
        a = array("I")
        a.frombytes(raw)
        if self.mode == "biased":
            a = array("I", [biased_dword(v) for v in a])
        elif self.mode == "sparse":
            a = array("I", [sparse_dword(v) for v in a])
        else:
            a = array("I", [avoid(v) for v in a])
        return a.tobytes()[:n]

    def dword(self, key, kind="any"):
        v = int.from_bytes(self._rand(key, 4), "little")
        if kind == "ptr" and self.mode in ("biased", "sparse"):
            return ARENA + ((v & 0xFFFF) << 4)
        if kind == "float":
            if self.mode in ("biased", "sparse"):
                return small_floats()[v & 1023]
            f = struct.unpack("<f", struct.pack("<I", v))[0]
            if f != f or abs(f) == float("inf"):
                v &= 0xBF7FFFFF
            return v
        if self.mode == "sparse":
            return sparse_dword(v)
        return biased_dword(v) if self.mode == "biased" else avoid(v)

    def orig_bytes(self, oa, n):
        out = b""
        while n > 0:
            pa = oa & ~(PAGE - 1)
            off = oa - pa
            take = min(n, PAGE - off)
            out += self.page(pa)[off:off + take]
            oa += take
            n -= take
        return out


# ---------------------------------------------------------------------------- shared tables
class World:
    """Both images and everything that maps ours onto the original."""

    def __init__(self, ours_exe, mapfile=None, report=None):
        self.orig = Image(ROOT / "orig" / "Bionicle.exe")
        self.ours = Image(ours_exe)
        mp = load_map(ours_exe, mapfile)
        self.sigs = mp["sigs"]
        rep = {}
        rp = Path(report) if report else ROOT / "build" / "report.json"
        if rp.exists() and (report or Path(ours_exe).resolve() == (ROOT / "build" / "Bionicle.exe").resolve()):
            for e in json.loads(rp.read_text())["data"]:
                rep[int(e["address"], 16)] = e
        self.report = rep
        self.names_o, self.names_r = {}, {}
        self.f_o2r, self.f_r2o = {}, {}
        self.size_o, self.size_r = {}, {}
        vals = []      # (recomp lo, recomp hi, orig lo) for every matched entity: value translation
        trusted = []   # entities sized by our PDB: an inferred pair inside one must agree with it
        dsegs = []     # same, only in our writable sections
        self.imp_pops = {}
        self.entries_o, self.entries_r = set(), set()
        for o, r, ty, name, osz, rsz, sym, omax in mp["ents"]:
            if ty in (1, 9, 10):
                if o is not None:
                    self.entries_o.add(o)
                    self.names_o[o] = name
                    self.size_o[o] = osz or omax
                if r is not None:
                    self.entries_r.add(r)
                    self.names_r[r] = name
                    self.size_r[r] = rsz
                if o is not None and r is not None:
                    self.f_o2r[o] = r
                    self.f_r2o[r] = o
            if ty == 7 and sym:
                m = re.search(r"__imp__(\w+?)(?:@(\d+))?$", sym)
                if m:
                    self.imp_pops[m.group(1)] = int(m.group(2) or 0)
            if o is not None and r is not None:
                size = rsz or osz or (4 if ty in (2, 3) else 0)
                if ty in (1, 9, 10):
                    size = rsz or 1
                if size:
                    vals.append((r, r + size, o))
                    if rsz and ty not in (1, 9, 10):
                        trusted.append((r, r + rsz, o))
                    if self.ours.writable(r) and ty not in (1, 9, 10):
                        dsegs.append((r, r + size, o))
            if r is not None and name and ty not in (1, 9, 10) and o is None:
                self.names_r.setdefault(r, name)
        for a, e in rep.items():
            self.names_o.setdefault(a, e["name"])
            self.entries_o.add(a)
            if "recomp" in e:
                r = int(e["recomp"], 16)
                self.f_o2r.setdefault(a, r)
                self.f_r2o.setdefault(r, a)
                self.entries_r.add(r)
        for r in self.sigs:
            self.entries_r.add(r)
        self.unmatched_both = ({self.names_o.get(a) for a in self.entries_o if a not in self.f_o2r}
                               & {self.names_r.get(r) for r in self.entries_r if r not in self.f_r2o}) - {None, "?"}
        # addresses paired by the code of matched functions (file statics have no public symbol)
        inferred = infer_pairs(self, mp.get("_file"))
        sure = {r for r, (_, ex) in inferred.items() if ex}
        inferred = {r: o for r, (o, _) in inferred.items()}
        trusted.sort()
        t_lo = [t[0] for t in trusted]
        # one past the end of a PDB-sized variable (a pool's end pointer): ours -> the original's
        self.ends = {hi: o + (hi - lo) for lo, hi, o in trusted}
        bad = []
        ent_at = {}
        for lo, _, o in vals:
            ent_at.setdefault(lo, set()).add(o)
        for r, o in inferred.items():
            if r in sure:
                continue  # read off a 100% function's identical code: outranks reccmp's name match
            if r in ent_at and o not in ent_at[r]:
                bad.append(r)  # reccmp pairs this variable with another (loads scheduled in another order)
                continue
            k = bisect.bisect_right(t_lo, r) - 1
            if k >= 0 and trusted[k][0] < r < trusted[k][1] and o - trusted[k][2] != r - trusted[k][0]:
                bad.append(r)  # a pairing of two different fields of one array (stores reordered)
        for r in bad:
            del inferred[r]
        self.n_inferred_dropped = len(bad)
        starts = sorted({lo for lo, _, _ in vals} | set(inferred))
        ext = []
        for r, o in inferred.items():
            k = bisect.bisect_right(starts, r)
            nxt = starts[k] if k < len(starts) else r + 4
            ext.append((r, min(nxt, r + 0x10000), o))
        vals = [v for v in vals if v[0] not in inferred] + ext
        dsegs = [v for v in dsegs if v[0] not in inferred] + [e for e in ext if self.ours.writable(e[0])]
        self.n_inferred = len(inferred)
        self.vals, self.v_lo = self._cut(vals)
        # ours - orig of every matched variable: a value pair differing by one of these is
        # &global[i] with i out of bounds (a layout-dependent number), not a behaviour difference
        global DELTAS
        DELTAS = {(lo - o) & M32 for lo, hi, o in self.vals if not self.ours.section(lo) or
                  not self.ours.section(lo)[3] & 0x20000020}
        DELTA_LIST.clear()
        self.dsegs, self.d_lo = self._cut(dsegs)
        self.counted = set()
        if COUNTED.exists():
            for ln in COUNTED.read_text().split("\n"):
                if ln.strip():
                    self.counted.add(int(ln.split()[0], 16))
        # identical-function folding (/OPT:ICF): one of our addresses can stand for several original
        # functions; they share one callee key (the lowest original address of the group)
        fold = {}
        for o, r, ty, *_ in mp["ents"]:
            if ty in (1, 9, 10) and o is not None and r is not None:
                fold.setdefault(r, set()).add(o)
        for a, e in rep.items():
            if "recomp" in e:
                fold.setdefault(int(e["recomp"], 16), set()).add(a)
        self.fold = {}
        for r, os_ in fold.items():
            if len(os_) > 1:
                c = min(os_)
                for o in os_:
                    self.fold[o] = c
        self.n_folded = sum(1 for o, c in self.fold.items() if o != c)
        self.exact = {a for a, e in rep.items() if e.get("matching") == 1.0}
        self.exact |= {self.canon(a) for a in self.exact}
        self.counted |= {self.canon(a) for a in self.counted}
        self.helpers_o = {a for a, n in self.names_o.items() if n in HELPERS}
        self.helpers_r = {r for r, n in self.names_r.items() if n in HELPERS} | \
            {self.f_o2r[a] for a in self.helpers_o if a in self.f_o2r}
        self.noret_o = {a for a, n in self.names_o.items() if n in NORETURN}
        self.noret_r = {r for r, n in self.names_r.items() if n in NORETURN} | \
            {self.f_o2r[a] for a in self.noret_o if a in self.f_o2r}
        self.pops_memo = ({}, {})

    @staticmethod
    def _cut(segs):
        """Sorted, non-overlapping (lo, hi, orig lo): a later start cuts the segment before it (an
        entity's size can run over a static variable that follows it)."""
        out = []
        for lo, hi, o in sorted(segs, key=lambda x: (x[0], -x[1])):
            if out and lo == out[-1][0]:
                continue
            if out and lo < out[-1][1]:
                out[-1] = (out[-1][0], lo, out[-1][2])
            out.append((lo, hi, o))
        return out, [x[0] for x in out]

    def r2o_value(self, v):
        """Our image address -> the original's address of the same entity, or None."""
        i = bisect.bisect_right(self.v_lo, v) - 1
        if i >= 0:
            lo, hi, o = self.vals[i]
            if lo <= v < hi:
                return o + (v - lo)
        return None

    def r2o_data(self, a):
        """Our writable address -> (orig address or None, segment hi)."""
        i = bisect.bisect_right(self.d_lo, a) - 1
        if i >= 0:
            lo, hi, o = self.dsegs[i]
            if a < hi:
                return o + (a - lo), hi
        nxt = self.d_lo[i + 1] if i + 1 < len(self.d_lo) else a + PAGE
        return None, nxt

    def canon(self, o):
        """The callee key of the original's function o: the group's when our link folded it."""
        return self.fold.get(o, o)

    def pure(self, o):
        """The original's callee o and our match are both pure leaves (pure_fn)."""
        r = self.f_o2r.get(o)
        if not isinstance(o, int) or r is None:
            return False
        return pure_fn(self.orig, o, self.size_o.get(o), self.names_o) and \
            pure_fn(self.ours, r, self.size_r.get(r), self.names_r)

    def name_r(self, a):
        if a in self.names_r:
            return self.names_r[a]
        i = bisect.bisect_right(self.v_lo, a) - 1
        if i >= 0 and self.vals[i][0] <= a < self.vals[i][1]:
            return f"{self.names_o.get(self.vals[i][2], '?')}+{a - self.vals[i][0]:#x}"
        return "?"


# ---------------------------------------------------------------------------- one side
class Stop(Exception):
    pass


class Side:
    def __init__(self, world, which, opts):
        from unicorn import UC_ARCH_X86, UC_MODE_32, Uc
        from unicorn import UC_HOOK_BLOCK, UC_HOOK_INTR, UC_HOOK_MEM_READ, UC_HOOK_MEM_UNMAPPED, \
            UC_HOOK_MEM_WRITE, UC_PROT_READ, UC_PROT_WRITE, UC_PROT_EXEC
        from unicorn import x86_const as X
        self.X = X
        self.w, self.which, self.opts = world, which, opts
        self.ours = which == "ours"
        self.img = world.ours if self.ours else world.orig
        self.entries = world.entries_r if self.ours else world.entries_o
        self.helpers = world.helpers_r if self.ours else world.helpers_o
        self.noret = world.noret_r if self.ours else world.noret_o
        self.uc = uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.fixed = []  # permanent regions
        for va, vs, data, ch, name in self.img.secs:
            if ch & 0x80000000:
                continue  # writable: lazily per run
            lo, hi = va & ~(PAGE - 1), (va + vs + PAGE - 1) & ~(PAGE - 1)
            uc.mem_map(lo, hi - lo, UC_PROT_READ | (UC_PROT_EXEC if ch & 0x20000020 else 0))
            uc.mem_write(va, data)
            self.fixed.append((lo, hi))
        # imports: fake addresses
        self.imp_by_addr = {}
        names = sorted(set(world.orig.imports.values()) | set(world.ours.imports.values()))
        imp_index = {n: k for k, n in enumerate(names)}
        for slot, n in self.img.imports.items():
            fa = IMPS + 8 * imp_index[n]
            self.imp_by_addr[fa] = n
            sec = self.img.section(slot)
            if sec and not sec[3] & 0x80000000:
                uc.mem_write(slot, struct.pack("<I", fa))
        self.imp_slots = {slot: IMPS + 8 * imp_index[n] for slot, n in self.img.imports.items()}
        uc.mem_map(STUBS, VALS - STUBS, UC_PROT_READ | UC_PROT_EXEC)
        uc.mem_map(VALS, PAGE, UC_PROT_READ | UC_PROT_WRITE)
        uc.mem_map(GDT, PAGE, UC_PROT_READ)
        uc.mem_map(TEB, PAGE, UC_PROT_READ | UC_PROT_WRITE)
        uc.mem_map(STACK_LO, STACK_HI - STACK_LO, UC_PROT_READ | UC_PROT_WRITE)
        uc.mem_write(PRE, b"\xdb\xe3" + b"\xd9\x2d" + struct.pack("<I", VALS + 8) + b"\x0f\xae\x15" +
                     struct.pack("<I", VALS + 12) + b"\xff\x25" + struct.pack("<I", VALS + 0x20))
        uc.mem_write(SENT, b"\xf4")
        uc.mem_write(SENTF, b"\xdb\x3d" + struct.pack("<I", VALS + 0x10) + b"\xf4")
        # stubs, one per pop count p: `ret p` 8 apart from STUBS, `fld dword [VALS]; ret p` 16 apart
        # from STUBS + 0x400
        self.stub_flt = {}
        for k, p in enumerate(range(0, MAXPOP + 4, 4)):
            a = STUBS + 0x400 + 16 * k
            ret = b"\xc2" + struct.pack("<H", p) if p else b"\xc3"
            uc.mem_write(a, b"\xd9\x05" + struct.pack("<I", VALS) + ret)
            self.stub_flt[p] = a
        self.stub_int = {}
        for k, p in enumerate(range(0, MAXPOP + 4, 4)):
            a = STUBS + 8 * k
            uc.mem_write(a, (b"\xc2" + struct.pack("<H", p) if p else b"\xc3"))
            self.stub_int[p] = a
        for fa in set(self.imp_by_addr) | {IMPS + 8 * k for k in range(len(names))}:
            uc.mem_write(fa, b"\xc3")
        # GDT with fs -> TEB
        # flat code/data (ring 3), fs -> TEB, flat ring-0 stack segment (unicorn's sample layout)
        gdt = (b"\0" * 8 + self._desc(0, 0xFFFFF, 0xFE, 0xC) + self._desc(0, 0xFFFFF, 0xF6, 0xC) +
               self._desc(TEB, 0xFFF, 0xF6, 0x4) + self._desc(0, 0xFFFFF, 0x96, 0xC))
        uc.mem_write(GDT, gdt)
        uc.reg_write(X.UC_X86_REG_GDTR, (0, GDT, len(gdt) - 1, 0))
        self.segments()
        tx = [s_ for s_ in self.img.secs if s_[3] & 0x20000020]
        self.text_lo, self.text_hi = tx[0][0], tx[0][0] + tx[0][1]
        self.sent_float = False
        # hooks
        uc.hook_add(UC_HOOK_MEM_UNMAPPED, self._unmapped)
        uc.hook_add(UC_HOOK_MEM_WRITE, self._write, begin=NULL_LIMIT, end=BAND_LO - 1)
        uc.hook_add(UC_HOOK_MEM_WRITE, self._write, begin=BAND_HI, end=M32)
        uc.hook_add(UC_HOOK_BLOCK, self._block)
        uc.hook_add(UC_HOOK_INTR, self._intr)
        tx = [s_ for s_ in self.img.secs if s_[3] & 0x20000020]
        if tx:
            uc.hook_add(UC_HOOK_MEM_READ, self._read_text, begin=tx[0][0], end=tx[0][0] + tx[0][1] - 1)
        lo = min(s[0] for s in self.img.secs if s[3] & 0x80000000)
        hi = max(s[0] + s[1] for s in self.img.secs if s[3] & 0x80000000)
        uc.hook_add(UC_HOOK_MEM_READ, self._read_data if self.ours else self._read_data_o,
                    begin=lo, end=hi - 1)
        for va, vs, _d, ch, _n in self.img.secs:
            if not ch & 0x80000000 and not ch & 0x20000020:
                uc.hook_add(UC_HOOK_MEM_READ, self._read_ro, begin=va, end=va + vs - 1)  # .rdata, .rsrc
        self.ptr_memo = {}
        self.tb_cache, self.key_memo, self.disp_memo = {}, {}, {}
        self.lazy, self.lazy_set, self.pages = [], set(), {}
        self.probe, self.probe_watch, self.probe_done = None, None, False
        self.exec_stack, self.raw_how, self.keep_regs, self.exec_regs = [], None, False, {}
        self.pend, self.reliance, self.rocc, self.sites = {}, [], {}, {}

    def segments(self):
        """Selectors (each run: a stray far return or segment load must not outlive its run)."""
        uc, X = self.uc, self.X
        uc.reg_write(X.UC_X86_REG_CS, (1 << 3) | 3)
        for r in ("DS", "ES", "GS"):
            uc.reg_write(getattr(X, "UC_X86_REG_" + r), (2 << 3) | 3)
        uc.reg_write(X.UC_X86_REG_FS, (3 << 3) | 3)
        uc.reg_write(X.UC_X86_REG_SS, 4 << 3)

    @staticmethod
    def _desc(base, limit, access, flags):
        d = limit & 0xFFFF
        d |= (base & 0xFFFFFF) << 16
        d |= access << 40
        d |= ((limit >> 16) & 0xF) << 48
        d |= flags << 52
        d |= ((base >> 24) & 0xFF) << 56
        return struct.pack("<Q", d)

    # ------------------------------------------------------------------ memory
    def _page_bytes(self, pa):
        f = self.fill
        if self.ours and self.img.lo <= pa < self.img.hi and self.img.writable(pa):
            out = bytearray()
            a = pa
            while a < pa + PAGE:
                o, hi = self.w.r2o_data(a)
                n = min(hi, pa + PAGE) - a
                if o is not None:
                    out += f.orig_bytes(o, n)
                else:
                    out += f.page(pa, "unmapped")[a - pa:a - pa + n]
                a += n
            return bytes(out)
        return f.page(pa)

    def _unmapped(self, uc, access, addr, size, value, ud):
        from unicorn import UC_PROT_ALL
        try:
            if addr < NULL_LIMIT or BAND_LO <= addr < BAND_HI:
                # kept for the layout test: an index off a global can land in the harness band or
                # the null page on one side only
                self.pages.setdefault(("fault", addr), addr)
                return False
            if self.img.lo <= addr < self.img.hi:
                s = self.img.section(addr)
                if s is None or not s[3] & 0x80000000:
                    # a fault inside the image (headers, a gap, a section not mapped): kept for the
                    # layout test, an index off a global faults on one side only
                    self.touched.setdefault(("fault", addr) if self.ours else addr, addr)
                if s is not None and not s[3] & 0x80000000:
                    return False
            pa = addr & ~(PAGE - 1)
            if pa not in self.lazy_set:
                if len(self.lazy) >= self.opts.pages:
                    self.pagecap = True
                    return False
                uc.mem_map(pa, PAGE, UC_PROT_ALL)
                uc.mem_write(pa, self._page_bytes(pa))
                self.lazy.append(pa)
                self.lazy_set.add(pa)
                self.note_page(addr)
            end = addr + size - 1
            if end & ~(PAGE - 1) != pa:
                pe = end & ~(PAGE - 1)
                if pe not in self.lazy_set and not self._is_fixed(pe):
                    return self._unmapped(uc, access, end, 1, value, ud)
            return True
        except Exception as e:  # noqa: BLE001
            self.err = f"harness: {type(e).__name__}: {e}"
            return False

    def _is_fixed(self, pa):
        return any(lo <= pa < hi for lo, hi in self.fixed) or BAND_LO <= pa < BAND_HI

    def note_page(self, a):
        """Pages touched outside our image (ours: by the original's address): two
        runs that touch different ones followed layout-dependent addresses (a random index off a
        global, which lands on different bytes in each image). A run that reads code as data outside the
        function (or writes a read-only section) is "tainted" the same way."""
        if self.ours and self.img.lo <= a < self.img.hi:
            return
        if self.ours and IMG_LO <= a < IMG_HI:
            # past our image but inside the original's: a raw pointer the original reads in its own
            # image (.rsrc, .bss) where ours reads stream bytes
            self.tainted = True
        self.pages.setdefault(a & ~(PAGE - 1), a)

    def _read_text(self, uc, access, addr, size, value, ud):
        # code read as data: a switch table of the function itself, or a computed pointer that
        # landed in the image, where the two sides hold different bytes
        if not (self.top <= addr < self.top_end + 0x800):
            self.tainted = True
        self.note_ptr_read(addr)

    def _read_data_o(self, uc, access, addr, size, value, ud):
        self.touched.setdefault(addr, addr)
        self.note_ptr_read(addr)

    def _read_ro(self, uc, access, addr, size, value, ud):
        self.note_ptr_read(addr)

    def note_ptr_read(self, addr):
        """An image read through a register-held pointer (no image constant in the operand): kept
        by raw address. When both sides read the same raw address and ours holds another entity
        there, a pointer from random input landed inside both images and each side read its own
        bytes (layout-dependent; see same_raw_reads)."""
        pc = self.uc.reg_read(self.X.UC_X86_REG_EIP)
        r = self.ptr_memo.get(pc)
        if r is None:
            r = False
            for i in insns(self.img, pc, 16)[:1]:
                for o_ in i.operands:
                    if o_.type == 3 and (o_.mem.base or o_.mem.index) and \
                            not IMG_LO <= (o_.mem.disp & M32) < IMG_HI and \
                            i.reg_name(o_.mem.base) not in ("esp", "ebp"):
                        r = True
            self.ptr_memo[pc] = r
        if r:
            self.ptr_reads.add(addr)

    def off_entity(self, addr, o):
        """Ours: the instruction indexes off a global ([reg*4 + global]) into another variable (one
        whose ours - orig offset differs): an index from random input ran past the end of an array,
        onto bytes each side lays out differently."""
        pc = self.uc.reg_read(self.X.UC_X86_REG_EIP)
        d = self.disp_memo.get(pc, -1)
        if d == -1:
            d = None
            for i in insns(self.img, pc, 16)[:1]:
                m = re.search(r"\[([^\]]*)\]", i.op_str)
                if m and re.search(r"\be[a-ds][xip]\b|\bebp\b", m.group(1)):
                    nums = [int(x, 16) for x in _IMG_NUM.findall(m.group(1))]
                    nums = [x for x in nums if self.img.lo <= x < self.img.hi]
                    d = nums[0] if nums else None
            self.disp_memo[pc] = d
        if d is not None and o is not None:
            od, _ = self.w.r2o_data(d)
            if od is not None and d - od != addr - o:
                self.tainted = True

    def _read_data(self, uc, access, addr, size, value, ud):
        o, _ = self.w.r2o_data(addr)
        self.off_entity(addr, o)
        # a string read running byte after byte past the end of a variable into the next one (a
        # random-filled char array with no NUL inside it: eduicbProcessTextPick's paste of the
        # clipboard through NuStrNCpy)
        if size == 1 and addr in self.w.ends and self.last_r == addr:
            self.tainted = True
        self.last_r = addr + size
        self.note_ptr_read(addr)
        if o is not None:
            self.touched.setdefault(o, addr)
        a = addr
        while a < addr + size:
            o, hi = self.w.r2o_data(a)
            if o is None:
                self.unmapped_reads.add(a)
                return
            self.pages.setdefault(o & ~(PAGE - 1), a)
            a = hi

    def _write(self, uc, access, addr, size, value, ud):
        if BAND_LO <= addr < BAND_HI:
            return
        if self.img.lo <= addr < self.img.hi:
            if not self.img.writable(addr):
                self.tainted = True
            elif self.ours:
                self.off_entity(addr, self.w.r2o_data(addr)[0])
                # a copy running past the end of a variable our PDB sizes, into the next one (each
                # side's next variable is another): fullcodename's strcpy of random bytes into a
                # 0x100-byte static buffer
                ends = self.w.ends
                if (addr in ends and self.last_w == addr) or any(e in ends for e in range(addr + 1, addr + size)):
                    self.tainted = True
                self.last_w = addr + size
        pc = uc.reg_read(self.X.UC_X86_REG_EIP)
        ev = len(self.events)
        self.events.append(("w", pc, addr, size))
        seg = self.seg
        for i in range(size):
            seg[addr + i] = ev

    def _intr(self, uc, intno, ud):
        self.fault = ("intr%d" % intno, uc.reg_read(self.X.UC_X86_REG_EIP), None)
        uc.emu_stop()

    # ------------------------------------------------------------------ values
    def norm(self, v):
        if STACK_LO - 0x10000 <= v < STACK_HI:
            return "S"
        if BAND_LO <= v < BAND_HI:
            return ("band", v)
        if self.ours and self.img.lo <= v < self.img.hi:
            # ("img", raw, the original's address of that entity or None); see eqv()
            return ("img", v, self.w.r2o_value(v))
        return v

    def rd32(self, a):
        return struct.unpack("<I", self.uc.mem_read(a, 4))[0]

    def close_segment(self):
        """The bytes written since the last call: {orig addr: value token}, plus last writer pcs."""
        seg, out = self.seg, {}
        if not seg:
            return out
        addrs = sorted(seg)
        # contiguous runs
        runs, start, prev = [], addrs[0], addrs[0]
        for a in addrs[1:]:
            if a != prev + 1:
                runs.append((start, prev + 1))
                start = a
            prev = a
        runs.append((start, prev + 1))
        mem = {}
        for lo, hi in runs:
            try:
                b = self.uc.mem_read(lo, hi - lo)
            except Exception:  # noqa: BLE001
                b = b"\0" * (hi - lo)
            for i, x in enumerate(b):
                mem[lo + i] = x
        done = set()
        for a in addrs:
            if a in done:
                continue
            ev = seg[a]
            _, pc, wa, wsz = self.events[ev]
            if wsz == 4 and wa == a and all(seg.get(a + i) == ev for i in range(4)):
                v = mem[a] | mem[a + 1] << 8 | mem[a + 2] << 16 | mem[a + 3] << 24
                nv = self.norm(v)
                if isinstance(nv, int) or nv is None:
                    for i in range(4):
                        out[self.addr_o(a + i)] = ((nv >> (8 * i)) & 0xFF, pc)
                else:
                    out[self.addr_o(a)] = (("v", nv), pc)
                    for i in range(1, 4):
                        out[self.addr_o(a + i)] = (("v+", i), pc)
                done.update(range(a, a + 4))
                continue
            out[self.addr_o(a)] = (mem[a], pc)
            done.add(a)
        self.seg = {}
        return out

    def addr_o(self, a):
        if self.ours and self.img.lo <= a < self.img.hi:
            if not self.img.writable(a):
                return ("ro", a)  # faults (read-only section); the fault is what is compared
            o, _ = self.w.r2o_data(a)
            if o is None:
                self.unmapped_writes.add(a)
                return ("ours", a)
            self.pages.setdefault(o & ~(PAGE - 1), a)
            self.touched.setdefault(o, a)
            return o
        if self.img.lo <= a < self.img.hi:
            self.touched.setdefault(a, a)
        return a

    # ------------------------------------------------------------------ calls
    def tb_last(self, addr, size):
        k = (addr, size)
        r = self.tb_cache.get(k)
        if r is None:
            try:
                ins = list(cs().disasm(bytes(self.uc.mem_read(addr, size)), addr))
            except Exception:  # noqa: BLE001
                ins = []
            r = (ins[-1] if ins else None, ins)
            self.tb_cache[k] = r
        return r

    def callee_key(self, A):
        r = self.key_memo.get(A)
        if r is None:
            r = self.key_memo[A] = self._callee_key(A)
        if A not in self.entries and self.img.lo <= A < self.img.hi and not isinstance(r[0], tuple) \
                or isinstance(r[0], tuple) and r[0][0] == "ours" and A not in self.entries:
            # a call into the middle of code: a raw pointer from random input that each side
            # follows into its own, different, code
            self.tainted = True
        return r

    def _callee_key(self, A):
        if A in self.imp_by_addr:
            return ("imp", self.imp_by_addr[A]), None
        # jmp [IAT] thunk
        ins = insns(self.img, A, 8) if self.img.lo <= A < self.img.hi else []
        if ins and ins[0].mnemonic == "jmp":
            m = re.fullmatch(r"dword ptr \[(0x[0-9a-f]+)\]", ins[0].op_str)
            if m and int(m.group(1), 16) in self.imp_slots:
                return ("imp", self.img.imports[int(m.group(1), 16)]), None
        sec = self.img.section(A) if self.img.lo <= A < self.img.hi else None
        if sec is not None and sec[3] & 0x20000020:
            if self.ours:
                o = self.w.f_r2o.get(A)
                if o is None:
                    if A in self.w.entries_r:
                        ck = code_key(self.img, A, self.w.names_r.get(A))
                        cands = orig_code_index(self.w).get(ck[1], [])
                        if len(cands) == 1 and cands[0] in self.w.f_o2r:
                            return cands[0], self.w.f_o2r[cands[0]]  # folded by the original's linker; its signature
                        # the same code as one of our matched functions, absolute operands included
                        # (what /OPT:ICF would fold: our VuMtxRotateX and DebrisMtxRotateX, which the
                        # original's linker folded into 0x4e35d0)
                        twins = ours_icf_index(self.w).get(icf_hash(self.img, A, self.w.size_r.get(A)), [])
                        keys = {self.w.canon(self.w.f_r2o[t]) for t in twins}
                        if len(keys) == 1:
                            return keys.pop(), twins[0]
                        return ck, None
                    return ("ours", A, self.w.names_r.get(A, "?")), A
                return self.w.canon(o), A
            if A not in self.w.f_o2r and A in self.w.entries_o:
                return code_key(self.img, A, self.w.names_o.get(A)), None
            return self.w.canon(A), self.w.f_o2r.get(A)
        return ("raw", A), None

    def callee_info(self, key, recomp, A, call_ins, tb_ins, esp=None):
        """(nargs, pops, regs, float_ret, outs, this_out, ins, this_in); self.sret is set when
        the callee returns a struct through a hidden pointer (stack argument 0)."""
        w = self.w
        own_pops = None
        self.sret = False
        self.argmask = {}  # stack argument index (or "ecx"/"edx") -> mask: a char/short pushed as a dword
        if self.img.lo <= A < self.img.hi:
            own_pops = ret_pops(self.img, A, w.pops_memo[1 if self.ours else 0])
        sig = w.sigs.get(recomp) if recomp is not None else None
        if isinstance(key, tuple) and key[0] == "imp":
            n = key[1].split("!")[1]
            p = w.imp_pops.get(n, 0)
            return p // 4, p, (), False, {}, 0, {}, 0
        if sig is not None:
            cc, rk, rs, args, outs, varargs, this_out, thiscall = sig[:8]
            ins_, this_in = (sig[8], sig[9]) if len(sig) > 9 else ([0] * len(args), 0)
            narrow = list(sig[10]) if len(sig) > 10 else [0] * len(args)
            stack = sum(args)
            regs = ()
            souts, sins = list(outs), list(ins_)
            if cc == "ThisCall":
                regs = ("ecx",)
            elif cc == "Fast Near":
                regs = ("ecx", "edx")[:len(args)]
                stack = sum(args[2:])
                souts, sins = souts[2:], sins[2:]
                for r_, nw in zip(regs, narrow):
                    if nw:
                        self.argmask[r_] = (1 << (8 * nw)) - 1
                narrow = narrow[2:]
            if rk == "struct" and not (rs in (1, 2, 4, 8)):
                stack += 4
                souts, sins = [rs] + souts, [0] + sins
                self.sret = True
            # stack offsets of the arguments (a double takes two slots)
            offs, o_ = [], 0
            for sz in (args[2:] if cc == "Fast Near" else args):
                offs.append(o_)
                o_ += sz
            if rk == "struct" and not (rs in (1, 2, 4, 8)):
                offs = [0] + [x + 4 for x in offs]
            nargs = stack // 4
            if varargs:
                nargs = max(nargs, self.caller_cleanup(call_ins) // 4)
            pops = own_pops if own_pops is not None else (stack if cc in ("ThisCall", "STD Near", "Fast Near")
                                                          else 0)
            for i, nw in enumerate(narrow):
                if nw and i < len(offs) - (1 if self.sret else 0):
                    self.argmask[offs[i + (1 if self.sret else 0)] // 4] = (1 << (8 * nw)) - 1
            outd = {offs[i] // 4: sz for i, sz in enumerate(souts) if i < len(offs)}
            ind = {offs[i] // 4: sz for i, sz in enumerate(sins) if i < len(offs) and sz}
            return (nargs, pops, regs, rk == "float", outd, this_out if "ecx" in regs else 0, ind,
                    this_in if "ecx" in regs else 0)
        # no signature
        fl = self.caller_reads_st0(call_ins)
        if own_pops is not None:
            if own_pops:
                return own_pops // 4, own_pops, (), fl, {}, 0, {}, 0
            c = self.caller_cleanup(call_ins)
            return c // 4, 0, (), fl, {}, 0, {}, 0
        # a raw target (a pointer from random memory): the caller's own code says who pops
        self.raw_how = "walk"
        p = self.raw_pops(call_ins, esp)
        if p is not None:
            n = p if p else self.pushes(call_ins, tb_ins)
            return n // 4, p, self.raw_regs(call_ins, tb_ins), fl, {}, 0, {}, 0
        self.raw_how = "guess"
        c = self.caller_cleanup(call_ins)
        if c:
            return c // 4, 0, self.raw_regs(call_ins, tb_ins), fl, {}, 0, {}, 0
        p = self.pushes(call_ins, tb_ins)
        return p // 4, p, self.raw_regs(call_ins, tb_ins), fl, {}, 0, {}, 0

    def frame_entry(self):
        """esp at the entry of the function now running (pointing at its return address): the
        function under test, or the innermost callee --exec runs for real."""
        return self.exec_stack[-1] if self.exec_stack else ENTRY_ESP

    def raw_pops(self, call_ins, esp):
        """Bytes an indirect call through a raw pointer pops, read off the caller's code after the
        call (MSVC flushes a deferred cdecl cleanup before the block ends): follow the straight line
        from the return address, through unconditional jumps, adding up esp changes (pushes, pops,
        add/sub esp, direct calls with their own ret N). Evidence, first found:
          - `ret`: the caller's esp must then be back at its entry esp: p = what makes it so;
          - `add esp, K` (or `pop ecx` with nothing pushed since) taking more than was pushed since
            the call, and not the epilogue's frame release: arguments were still pending, the
            caller cleans (cdecl): p = 0.
        None (no evidence) at a branch, an indirect call, a frame-pointer epilogue (mov esp, ebp)
        or any esp write the walk does not model; the push-count heuristic then applies."""
        if call_ins is None or esp is None:
            return None
        memo = self.w.pops_memo[1 if self.ours else 0]
        a = call_ins.address + call_ins.size
        d = pend = extra = 0
        for _ in range(400):
            ins = insns(self.img, a, 16)[:1] if self.img.lo <= a < self.img.hi else []
            if not ins:
                return None
            i = ins[0]
            mn, op = i.mnemonic, i.op_str
            if mn == "ret":
                p = self.frame_entry() - (esp + 4) - d
                return p if 0 <= p <= MAXPOP and p % 4 == 0 else None
            if mn == "push":
                k = 2 if op.startswith("word") else 4
                d -= k
                pend += k
            elif mn == "pop":
                if op == "esp":
                    return None
                d += 4
                if pend:
                    pend -= 4
                else:
                    extra += 4
            elif mn in ("add", "sub") and op.startswith("esp,"):
                m = ESPDELTA_RE.match(op)
                if not m:
                    return None
                k = int(m.group(1), 0)
                if mn == "sub":
                    d -= k
                    pend += k
                else:
                    d += k
                    if k > pend and not self._epilogue_after(i):
                        return 0
                    pend = max(0, pend - k)
            elif mn == "call":
                t = None
                if re.fullmatch(r"0x[0-9a-f]+", op):
                    tg = int(op, 16)
                    nm = self.w.names_r.get(tg) if self.ours else self.w.names_o.get(tg)
                    if nm in ("_chkstk", "_alloca_probe") or tg in self.noret:
                        return None
                    t = ret_pops(self.img, tg, memo)
                else:
                    m = re.fullmatch(r"dword ptr \[(0x[0-9a-f]+)\]", op)
                    if m and int(m.group(1), 16) in self.img.imports:
                        nm = self.img.imports[int(m.group(1), 16)].split("!")[1]
                        if nm in NORETURN:
                            return None
                        t = self.w.imp_pops.get(nm, 0)
                if t is None:
                    return 0 if extra else None
                d += t
                pend = max(0, pend - t)
            elif mn == "jmp" and re.fullmatch(r"0x[0-9a-f]+", op):
                a = int(op, 16)
                continue
            elif mn.startswith("j") or mn in ("int3", "hlt", "jmp", "loop"):
                return 0 if extra else None
            else:
                try:
                    _, wr = i.regs_access()
                    if any(i.reg_name(r) == "esp" for r in wr):
                        return None  # mov esp, ebp; lea esp, [...]; and esp, -8
                except Exception:  # noqa: BLE001
                    return None
            a = i.address + i.size
        return None

    def _epilogue_after(self, i):
        """Only pops follow i up to a ret: `add esp, K` is the frame release, not a cleanup."""
        for j in insns(self.img, i.address + i.size, 0x20)[:8]:
            if j.mnemonic == "ret":
                return True
            if j.mnemonic != "pop":
                return False
        return False

    def next_insns(self, call_ins, n=3):
        if call_ins is None:
            return []
        return insns(self.img, call_ins.address + call_ins.size, 0x20)[:n]

    def caller_cleanup(self, call_ins):
        nx = self.next_insns(call_ins, 3)
        if nx and nx[0].mnemonic == "add":
            m = ESPDELTA_RE.match(nx[0].op_str)
            if m:
                return int(m.group(1), 0)
        k = 0
        for i in nx:
            if i.mnemonic == "pop" and i.op_str == "ecx":
                k += 4
            else:
                break
        return k

    def caller_reads_st0(self, call_ins):
        for i in self.next_insns(call_ins, 6):
            if i.mnemonic.startswith("f"):
                return i.mnemonic in FLOAT_USES_ST0
        return False

    def raw_regs(self, call_ins, tb_ins):
        if call_ins is None or "ecx" in call_ins.op_str:
            return ()
        for i in reversed(tb_ins[:-1]):
            if i.mnemonic == "push" and i.op_str == "ecx":
                return ()  # ecx was a temporary for an argument, not `this`
            if i.mnemonic in ("mov", "lea") and i.op_str.startswith("ecx,"):
                return ("ecx",)
        return ()

    def pushes(self, call_ins, tb_ins):
        """Bytes pushed in the call's block since the last esp increase (prologue skipped)."""
        if call_ins is None:
            return 0
        body = tb_ins[:-1]
        start = 0
        if body and body[0].address == self.entry_of_block(body[0].address):
            # entry block: skip the prologue (saves of not-yet-written registers, frame allocation)
            written = set()
            for k, i in enumerate(body):
                mn, op = i.mnemonic, i.op_str
                if mn == "push" and op in ("ebp", "ebx", "esi", "edi", "ecx", "eax", "edx") and op not in written:
                    start = k + 1
                    continue
                if mn == "sub" and op.startswith("esp,") and start == k:
                    start = k + 1
                    continue
                if mn == "mov" and op == "ebp, esp":
                    start = k + 1
                    continue
                try:
                    _, wr = i.regs_access()
                    for r in wr:
                        written.add(i.reg_name(r))
                except Exception:  # noqa: BLE001
                    pass
        total = 0
        for i in body[start:]:
            d = esp_delta(i)
            if d is None:
                continue
            if d > 0:
                total = 0
            else:
                total -= d
        return total

    def entry_of_block(self, a):
        return self.top if a == self.top else -1

    def _block(self, uc, A, size, ud):
        try:
            self.blocks += 1
            prev = self.prev
            self.prev = (A, size)
            if STUBS <= A < IMPS:
                return
            if self.exec_stack:
                esp0 = uc.reg_read(self.X.UC_X86_REG_ESP)
                while self.exec_stack and esp0 > self.exec_stack[-1]:
                    e_ = self.exec_stack.pop()
                    if self.exec_regs.pop(e_, None) not in (None, self.saved_regs()):
                        # a callee run for real came back with a callee-saved register changed: it
                        # wrote over its own saved copy (NuFileExtRemove's NUL before the start of
                        # a random string lands in a different saved register on each side's
                        # stack: xAnimEntry under --exec)
                        self.tainted = True
                if self.probe_watch is not None and esp0 > self.probe_watch[0]:
                    self.probe_done = True  # the probed callee returned
            if not self.started:
                if A == self.top:
                    self.started = True
                    self.seen.add((A, size))
                    self.last_top = A
                    self.depth_edges_prev = A
                return
            if self.top <= A < self.top_end:
                self.seen.add((A, size))
                if self.last_top is not None:
                    self.edges.add((self.last_top, A))
                self.last_top = A
            last, tb_ins = (None, [])
            if prev:
                last, tb_ins = self.tb_last(*prev)
            via_call = last is not None and last.mnemonic == "call"
            esp = uc.reg_read(self.X.UC_X86_REG_ESP)
            if via_call and self.rd32(esp) != last.address + last.size:
                via_call = False
            if self.pend and not via_call:
                self.clobber_walk(A, size)
            if not via_call and not (self.text_lo <= A < self.text_hi or STUBS <= A < BAND_HI):
                # a jump or return into data (a code pointer from random input): stop here rather
                # than execute random bytes; compared as a fault class
                self.fault = ("EXEC_DATA", A, None)
                raise Stop
            if not via_call and not (A in self.entries or A in self.imp_by_addr):
                return
            if not via_call and last is not None and last.mnemonic.startswith("j") and \
                    self.top <= A < self.top_end:
                return  # a jump inside the function under test
            if A == self.top and not via_call:
                return
            self.call(A, esp, last if via_call else None, tb_ins if via_call else [])
        except Stop:
            uc.emu_stop()
        except Exception as e:  # noqa: BLE001
            import traceback
            self.err = f"harness: {type(e).__name__}: {e} {traceback.format_exc()[-300:]}"
            uc.emu_stop()

    def call(self, A, esp, call_ins, tb_ins):
        uc, X = self.uc, self.X
        key, recomp = self.callee_key(A)
        stale, self.pend = self.pend, {}
        if stale and A not in self.helpers:
            # a caller-saved register a stubbed callee clobbered, handed to this one unwritten
            sig = self.w.sigs.get(recomp) if recomp is not None else None
            takes = ("ecx",) if sig and sig[0] == "ThisCall" else \
                ("ecx", "edx")[:len(sig[3])] if sig and sig[0] == "Fast Near" else ()
            for r_ in takes:
                if r_ in stale:
                    self.reliance.append(stale[r_] + (r_, call_ins.address if call_ins is not None else A))
        # executed transparently?
        if A in self.helpers:
            return
        if self.opts.exec_mode:
            o = key if isinstance(key, int) else None
            # each side's functions the other has no match for (a helper only one side has, or
            # one emitted under different names), at any depth; exact/counted callees to depth 2
            one_side = isinstance(key, tuple) and key[0] in ("ours", "code") and A in self.entries
            if one_side or (o is not None and (o in self.w.exact or o in self.w.counted)
                            and self.exec_depth_ok(esp)):
                self.exec_stack.append(esp)
                self.exec_regs[esp] = self.saved_regs()
                return
        self.raw_how = None
        nargs, pops, regs, fl, outs, this_out, ins_, this_in = self.callee_info(key, recomp, A, call_ins, tb_ins,
                                                                                esp)
        if self.probe is not None and self.probe_watch is None and len(self.calls) == self.probe:
            # pointee probe (see Tester.pointee_live): run this callee for real, watching its locals
            ptrs = {}
            for i, sz in ins_.items():
                p_ = self.rd32(esp + 4 + 4 * i) if i < nargs else 0
                if STACK_LO <= p_ < STACK_HI:
                    ptrs[i] = (p_, min(sz, 0x100, STACK_HI - p_))
            ecx = uc.reg_read(X.UC_X86_REG_ECX)
            if this_in and "ecx" in regs and STACK_LO <= ecx < STACK_HI:
                ptrs["ecx"] = (ecx, min(this_in, 0x100, STACK_HI - ecx))
            self.probe_watch = (esp, ptrs)
            self.exec_stack.append(esp)
            self.exec_regs[esp] = self.saved_regs()
            return
        nargs = min(nargs, 32)
        args = [self.rd32(esp + 4 + 4 * i) for i in range(nargs)]
        rv = {r: uc.reg_read(getattr(X, "UC_X86_REG_" + r.upper())) for r in regs}
        # a char/short/bool argument is pushed (or passed in cl/dl) as a whole register whose upper
        # bytes are whatever the caller left there: compare only the parameter's own width (our PDB)
        for k_, m_ in self.argmask.items():
            if isinstance(k_, int) and k_ < nargs:
                args[k_] &= m_
            elif k_ in rv:
                rv[k_] &= m_
        # stack pointers by first occurrence (S0, S1...): which arguments alias is compared
        alias = {}

        def nv(v):
            x = self.norm(v)
            if x == "S":
                x = "S%d" % alias.setdefault(v, len(alias))
            return x
        regs_n = tuple((r, nv(v)) for r, v in rv.items())
        if isinstance(key, int) and self.w.pure(key):
            # a pure leaf: recorded apart (compared as a multiset: MSVC may move it past other calls
            # and stores), its results keyed by its arguments, not by its place in the run
            args_n = tuple(self.norm(v) for v in args)
            self.pure_calls.append((key, tuple((r_, self.norm(v)) for r_, v in rv.items()), args_n,
                                    call_ins.address if call_ins is not None else A))
            def canon(x):
                return (x[2] if x[2] is not None else x[1]) if isinstance(x, tuple) and x[0] == "img" else x
            kk = repr((key, tuple(canon(v) for v in args_n), tuple(canon(self.norm(v)) for v in rv.values())))
            f = self.fill
            kept = self.kept_regs(recomp)
            uc.reg_write(X.UC_X86_REG_EAX, f.dword(("eax", kk)))
            uc.reg_write(X.UC_X86_REG_EDX, f.dword(("edx", kk)))
            uc.reg_write(X.UC_X86_REG_ECX, f.dword(("ecx", kk)))
            for r_, v_ in kept.items():
                uc.reg_write(getattr(X, "UC_X86_REG_" + r_.upper()), v_)
            pops = max(0, min(MAXPOP, pops)) & ~3
            self.arm_clobber(key, recomp, call_ins, A)
            if fl:
                uc.mem_write(VALS, struct.pack("<I", f.dword(("st0", kk), "float")))
                uc.reg_write(X.UC_X86_REG_EIP, self.stub_flt[pops])
            else:
                uc.reg_write(X.UC_X86_REG_EIP, self.stub_int[pops])
            return
        seg = self.close_segment()
        # what stack pointers point at (sizeof(*p) from our PDB): locals handed to the callee
        blobs = []
        fm = self.fillmap

        def blob(p, sz):
            b = bytes(uc.mem_read(p, min(sz, 0x100, STACK_HI - p)))
            # stale: still 0xcd, or still the byte an earlier stub's out-fill left there
            return b, bytes(1 if (x == 0xCD or fm.get(p + j) == x) else 0 for j, x in enumerate(b))
        for i, sz in sorted(ins_.items()):
            if i < nargs and STACK_LO <= args[i] < STACK_HI:
                blobs.append((i,) + blob(args[i], sz))
        if this_in and "ecx" in rv and STACK_LO <= rv["ecx"] < STACK_HI:
            blobs.append(("ecx",) + blob(rv["ecx"], this_in))
        self.calls.append((key, regs_n, tuple(nv(v) for v in args), seg,
                           call_ins.address if call_ins is not None else A, tuple(blobs), (pops, self.raw_how)))
        occ = self.occ.get(key, 0)
        self.occ[key] = occ + 1
        f = self.fill
        # out-parameters into the stack
        if getattr(self.opts, "no_outfill", False):
            outs, this_out = {}, 0
        for i, sz in sorted(outs.items(), reverse=True):  # the first (usually the result) wins
            if i < nargs and sz and STACK_LO <= args[i] < STACK_HI:
                blk = f.block(("out", repr(key), occ, i), min(sz, 0x400, STACK_HI - args[i]))
                uc.mem_write(args[i], blk)
                fm.update(zip(range(args[i], args[i] + len(blk)), blk))
        if this_out and "ecx" in rv and STACK_LO <= rv["ecx"] < STACK_HI:
            blk = f.block(("this", repr(key), occ), min(this_out, 0x400, STACK_HI - rv["ecx"]))
            uc.mem_write(rv["ecx"], blk)
            fm.update(zip(range(rv["ecx"], rv["ecx"] + len(blk)), blk))
        if A in self.noret or (isinstance(key, tuple) and key[0] == "imp" and
                                                           key[1].split("!")[1] in NORETURN):
            self.noreturn = key
            raise Stop
        kk = repr(key)
        kept = self.kept_regs(recomp)
        self.arm_clobber(key, recomp, call_ins, A)
        uc.reg_write(X.UC_X86_REG_EAX, args[0] if self.sret and nargs else f.dword(("eax", kk, occ)))
        uc.reg_write(X.UC_X86_REG_EDX, f.dword(("edx", kk, occ)))
        uc.reg_write(X.UC_X86_REG_ECX, f.dword(("ecx", kk, occ)))
        for r_, v_ in kept.items():
            uc.reg_write(getattr(X, "UC_X86_REG_" + r_.upper()), v_)
        pops = max(0, min(MAXPOP, pops)) & ~3
        if fl:
            uc.mem_write(VALS, struct.pack("<I", f.dword(("st0", kk, occ), "float")))
            uc.reg_write(X.UC_X86_REG_EIP, self.stub_flt[pops])
        else:
            uc.reg_write(X.UC_X86_REG_EIP, self.stub_int[pops])

    def clobbered(self, recomp):
        """The caller-saved registers a stub's result does not use: ecx; edx unless the callee returns
        8 bytes in edx:eax; eax for a callee our PDB types void or float."""
        sig = self.w.sigs.get(recomp) if recomp is not None else None
        regs = ["ecx"]
        if not (sig and sig[1] == "int" and sig[2] == 8):
            regs.append("edx")
        if sig and sig[1] in ("void", "float"):
            regs.append("eax")
        return regs

    def kept_regs(self, recomp):
        """With keep_regs (a reliance rerun): those registers' values at the call, for the stub to leave."""
        if not self.keep_regs or self.exec_stack:
            return {}
        return {r_: self.uc.reg_read(getattr(self.X, "UC_X86_REG_" + r_.upper())) for r_ in self.clobbered(recomp)}

    def arm_clobber(self, key, recomp, call_ins, A):
        """After a stub (which leaves eax, ecx and edx random, as a callee may): watch the function's
        own code for a read of one of them before it writes it (Side.clobber_walk). eax only for a
        callee our PDB types void or float, edx unless it returns 8 bytes in edx:eax."""
        if self.exec_stack:
            return  # inside a callee run for real: not the function under test's own code
        sig = self.w.sigs.get(recomp) if recomp is not None else None
        # which call: its place among the recorded calls (compared in order), or a pure leaf's callee
        # and occurrence (pure calls may move)
        if isinstance(key, int) and self.pure_calls and self.pure_calls[-1][3] == (
                call_ins.address if call_ins is not None else A) and self.w.pure(key):
            n = self.rocc.get(repr(key), 0)
            self.rocc[repr(key)] = n + 1
            k_ = ("pure", repr(key), n)
        else:
            k_ = ("call", len(self.calls) - 1)
        site = call_ins.address if call_ins is not None else A
        self.sites[k_] = (site, repr(key))
        self.pend = {r_: (k_, site) for r_ in self.clobbered(recomp)}

    @staticmethod
    def push_slot(nxt):
        """After a `push reg`: the next instructions overwrite [esp] before anything reads it or moves
        esp (MSVC's `push ecx` that only makes room for a float argument, with other work scheduled
        between it and the fstp)."""
        for i in nxt:
            t = i.mnemonic + " " + i.op_str
            if re.match(r"(fstp|fst|fistp|fist|mov) (dword|qword) ptr \[esp\],?", t):
                return True
            if "[esp]" in t or i.mnemonic in ("push", "pop", "call", "ret", "leave") or \
                    i.mnemonic.startswith("j") or re.match(r"\w+ esp,", t):
                return False
        return False

    def clobber_walk(self, A, size):
        """The block about to run, while a stub's clobbered registers are watched: a read before a
        write of one of them is a reliance on a caller-saved register across the call (the
        original's or ours' code expects the callee to leave it alone)."""
        _, ins = self.tb_last(A, size)
        for j, i in enumerate(ins):
            mn = i.mnemonic
            if mn == "push" and i.op_str in ("ecx", "eax", "edx") and self.push_slot(ins[j + 1:j + 17]):
                continue  # push ecx; ...; fstp dword ptr [esp]: a slot made for an argument, not a read
            if re.fullmatch(r"(lea (\w+), (dword ptr )?\[\2( \+ 0)?\]|mov (\w+), \5|nop.*|xchg (\w+), \6)",
                            mn + " " + i.op_str):
                continue  # lea ecx, [ecx]: alignment padding, neither a read nor a write (LoadCutScenes)
            try:
                rd, wr = i.regs_access()
            except Exception:  # noqa: BLE001
                rd, wr = [], []
            rd = {REG_FAMILY.get(i.reg_name(r_)) for r_ in rd}
            wr = {REG_FAMILY.get(i.reg_name(r_)) for r_ in wr}
            if mn in ("xor", "sub", "sbb") and len(i.operands) == 2 and i.operands[0].type == 1 and \
                    i.operands[1].type == 1 and i.operands[0].reg == i.operands[1].reg:
                rd = set()  # xor ecx, ecx: a write
            for fam in list(self.pend):
                if fam in rd:
                    self.reliance.append(self.pend.pop(fam) + (fam, i.address))
                elif fam in wr:
                    del self.pend[fam]
            if not self.pend or mn == "ret":
                self.pend = {}
                return
            if mn == "call":
                return  # call() checks what the next callee is handed

    def probe_run(self, top, fill, cw, fsig, i):
        """Run again, executing the callee of recorded call #i (0-based) for real: {argument key:
        {offset: "r" or "w"}}, the first access to each byte of the locals it is handed, or None if
        the callee did not return."""
        from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
        self.probe, self.probe_watch, self.probe_first, self.probe_done = i, None, {}, False
        h = self.uc.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, self._watch, begin=STACK_LO, end=STACK_HI - 1)
        try:
            self.run(top, fill, cw, fsig)
        finally:
            self.uc.hook_del(h)
            self.probe = None
        if self.probe_watch is None or not self.probe_done:
            return None
        return self.probe_first

    def _watch(self, uc, access, addr, size, value, ud):
        pw = self.probe_watch
        if pw is None or self.probe_done:
            return
        if uc.reg_read(self.X.UC_X86_REG_ESP) > pw[0]:
            self.probe_done = True
            return
        for k, (p_, n_) in pw[1].items():
            for b in range(max(addr, p_), min(addr + size, p_ + n_)):
                self.probe_first.setdefault(k, {}).setdefault(b - p_, "w" if access == 17 else "r")

    def saved_regs(self):
        X = self.X
        return tuple(self.uc.reg_read(r) for r in (X.UC_X86_REG_EBX, X.UC_X86_REG_ESI, X.UC_X86_REG_EDI,
                                                   X.UC_X86_REG_EBP))

    def exec_depth_ok(self, esp):
        while self.exec_stack and esp > self.exec_stack[-1]:
            self.exec_stack.pop()
        return len(self.exec_stack) < 2

    # ------------------------------------------------------------------ run
    def run(self, top, fill, cw, fsig, stack_init=None):
        from unicorn import UcError
        uc, X = self.uc, self.X
        for pa in self.lazy:
            uc.mem_unmap(pa, PAGE)
        self.lazy, self.lazy_set, self.pages, self.touched = [], set(), {}, {}
        self.fillmap = {}
        self.fill = fill
        self.top = top
        self.top_end = top + ((self.w.size_r.get(top) if self.ours else self.w.size_o.get(top)) or 0x40)
        self.events, self.seg, self.calls, self.occ = [], {}, [], {}
        self.pure_calls = []
        self.pend, self.reliance, self.rocc, self.sites = {}, [], {}, {}
        self.edges, self.unmapped_reads, self.unmapped_writes = set(), set(), set()
        self.ptr_reads = set()
        if not getattr(self, "keep_seen", False):
            self.seen = set()
        self.fault, self.err, self.noreturn, self.started = None, None, None, False
        self.pagecap, self.last_top, self.tainted = False, None, False
        self.last_w = self.last_r = None
        self.prev, self.blocks, self.exec_stack, self.exec_regs = None, 0, [], {}
        # stack, TEB
        uc.mem_write(STACK_LO, stack_init or STACK_INIT)
        uc.mem_write(ENTRY_ESP + 4, fill.block(("args",), 0x100))
        sent = SENTF if fsig["float"] else SENT
        uc.mem_write(ENTRY_ESP, struct.pack("<I", sent))
        uc.mem_write(TEB, struct.pack("<IIII", M32, STACK_HI, STACK_LO, 0) + b"\0" * 8 +
                     struct.pack("<I", TEB))
        uc.mem_write(VALS, b"\0" * 0x40)
        uc.mem_write(VALS + 8, struct.pack("<HHI", cw, 0, 0x1F80))
        uc.mem_write(VALS + 0x20, struct.pack("<I", top))
        end = SENTF + 6 if fsig["float"] else SENT
        regs = {}
        for r in ("eax", "ebx", "edx", "esi", "edi", "ebp"):
            regs[r] = fill.dword(("reg", r))
        regs["ecx"] = fill.dword(("reg", "ecx"), "ptr")
        for r, v in regs.items():
            uc.reg_write(getattr(X, "UC_X86_REG_" + r.upper()), v)
        uc.reg_write(X.UC_X86_REG_ESP, ENTRY_ESP)
        uc.reg_write(X.UC_X86_REG_EFLAGS, 0x202)
        self.segments()
        status = "ok"
        try:
            uc.emu_start(PRE, end, count=self.opts.steps)
        except UcError as e:
            if self.fault is None:
                self.fault = (str(e).split("(")[-1].rstrip(")"), uc.reg_read(X.UC_X86_REG_EIP), None)
        pc = uc.reg_read(X.UC_X86_REG_EIP)
        if self.err:
            status = "error"
        elif self.pagecap:
            status = "capped"
        elif self.noreturn is not None:
            status = "noreturn"
        elif self.fault is not None:
            status = "fault"
        elif pc != end:
            status = "capped"
        ret = None
        if status in ("ok", "noreturn"):
            esp = uc.reg_read(X.UC_X86_REG_ESP)
            eax = uc.reg_read(X.UC_X86_REG_EAX)
            edx = uc.reg_read(X.UC_X86_REG_EDX)
            kind, size = fsig["ret"]
            if status == "noreturn":
                rv = None
            elif kind in ("void", "unknown"):
                rv = None
            elif kind == "float":
                rv = bytes(uc.mem_read(VALS + 0x10, 10)).hex()
            elif size == 8 and kind == "int":
                rv = (self.norm(eax), edx)
            else:
                mask = {1: 0xFF, 2: 0xFFFF}.get(size, M32)
                rv = self.norm(eax & mask) if mask == M32 else eax & mask
            top_ = (uc.reg_read(X.UC_X86_REG_FPSW) >> 11) & 7
            kept = tuple(uc.reg_read(getattr(X, "UC_X86_REG_" + r.upper())) == regs[r]
                         for r in ("ebx", "esi", "edi", "ebp"))
            ret = (rv, (esp - ENTRY_ESP) if status == "ok" else None, top_ if status == "ok" else None,
                   kept if status == "ok" else None)
        final = self.close_segment()
        return dict(status=status, calls=self.calls, pure=self.pure_calls, final=final, ret=ret, fault=self.fault,
                    err=self.err, edges=self.edges, unmapped=self.unmapped_reads | self.unmapped_writes,
                    noreturn=self.noreturn, pc=pc, pages=self.pages, tainted=self.tainted,
                    touched=self.touched, ptr_reads=self.ptr_reads, reliance=self.reliance, sites=self.sites)


# ---------------------------------------------------------------------------- compare
def fmt_key(w, k):
    if isinstance(k, int):
        return f"{k:#x} {w.names_o.get(k, '')}".rstrip()
    if k[0] == "imp":
        return k[1]
    if k[0] == "raw":
        return f"[raw {k[1]:#x}]"
    if k[0] == "code":
        return f"[one-side function {CODE_NAMES.get(k[1], '?')}]"
    return f"ours-only {k[1]:#x} {k[2]}"


def fmt_val(v):
    if isinstance(v, int):
        return f"{v:#x}"
    if isinstance(v, tuple) and v and v[0] == "img":
        return f"{v[1]:#x}" + (f"(={v[2]:#x})" if v[2] is not None else "(ours-only)")
    if isinstance(v, tuple) and v and v[0] == "v":
        return fmt_val(v[1])
    return repr(v)


DELTAS = set()


def layout_pair(o, r):
    if isinstance(r, tuple) and r and r[0] == "img":
        r = r[1]
    if isinstance(o, tuple) and o and o[0] == "v":
        o = o[1]
    if isinstance(r, tuple) and r and r[0] == "v":
        r = r[1]
        if isinstance(r, tuple) and r and r[0] == "img":
            r = r[1]
    return isinstance(o, int) and isinstance(r, int) and o != r and ((r - o) & M32) in DELTAS


LAYOUT = []  # set by compare(): the first difference was a layout pair
DELTA_LIST = []


def layout_touched(to, tr):
    """The same test on the exact image addresses read or written (keyed by the original's address;
    ours keeps its own raw address): ours touched one the original did not, at a layout delta from one
    the original touched and ours did not."""
    oo = [o for o in to.keys() - tr.keys() if isinstance(o, int)][:200]
    if not oo:
        return False
    rr = [tr[o] for o in tr.keys() - to.keys()][:200]
    return any(near_delta(r - o) for r in rr for o in oo)


def layout_pages(po, pr):
    """The two runs first touched a page only one side touched at addresses a layout delta apart
    (ours - orig is the offset of some matched variable, or 0: a raw image pointer each side reads
    from its own layout): an index or pointer from random input ran off a global into different
    bytes on each side. Pages that differ for other reasons (a real difference sends one side down
    another path) do not count."""
    if po.keys() == pr.keys():
        return False
    oo = [po[p] for p in po.keys() - pr.keys()][:200]
    rr = [pr[p] for p in pr.keys() - po.keys()][:200]
    return any(near_delta(r - o) for o in oo for r in rr)


def same_raw_reads(w, po, pr):
    """Both sides read one raw image address through a pointer, and ours holds another entity there
    than the original (or none it maps): a pointer from random input (an unaligned read of random
    bytes can form one) landed inside both images, and each side read its own image's bytes."""
    for a in po & pr:
        if w.r2o_value(a) != a:
            return True
    return False


def near_delta(x, slack=0x40):
    """x (ours - orig) is within `slack` of a layout delta: the first bytes each side touched in a
    struct can differ (stores scheduled in another order)."""
    if not DELTA_LIST:
        DELTA_LIST.extend(sorted(DELTAS | {0}))
    x &= M32
    k = bisect.bisect_left(DELTA_LIST, (x - slack) & M32)
    if k < len(DELTA_LIST) and DELTA_LIST[k] <= x + slack and DELTA_LIST[k] >= x - slack:
        return True
    return (x - slack) & M32 > x and (DELTA_LIST[0] <= x + slack or DELTA_LIST[-1] >= (x - slack) & M32)


W = None  # the World, for the code and constant equivalences below
_SAME_CODE = {}
_IMG_NUM = re.compile(r"0x[0-9a-f]+")


def code_sig(img, va):
    """A function's instructions up to its first ret, addresses in the image blanked."""
    out = []
    for i in insns(img, va, 0x400):
        op = _IMG_NUM.sub(lambda m: "IMG" if IMG_LO <= int(m.group(0), 16) < IMG_HI else m.group(0), i.op_str)
        out.append((i.mnemonic, op))
        if i.mnemonic in ("ret", "jmp") or len(out) > 300:
            break
    return tuple(out)


CODE_NAMES = {}


def code_key(img, va, name):
    """("code", hash of the instructions) for a function the other side has no match for: an inline
    function emitted once per object file (our NuMtxCopy(6), the original's unnamed 0x414140) gets
    one key on both sides, so its calls, stub values and out-fills agree."""
    if W is not None and name and name in W.unmatched_both:
        h = "name:" + name  # an unmatched function of this name on both sides (each CRT's operator new)
    else:
        h = hashlib.blake2b(repr(code_sig(img, va)).encode(), digest_size=8).hexdigest()
    CODE_NAMES.setdefault(h, f"{name or '?'}@{va:#x}")
    return ("code", h)


def same_name_code(ko, kr):
    """Two functions neither side matches, with one name (each side's CRT operator new)."""
    if not (isinstance(ko, tuple) and isinstance(kr, tuple) and ko[0] == kr[0] == "code"):
        return False
    no, nr = CODE_NAMES.get(ko[1], "?@").rsplit("@", 1)[0], CODE_NAMES.get(kr[1], "?@").rsplit("@", 1)[0]
    return no == nr and no not in ("?", "None")


def same_callee(w, ko, kr):
    """The original's callee key ko and ours kr name one function: equal keys; the same code where
    one side has no match (an inline function emitted once per object file, or a function either
    linker folded: the original's 0x414140 stands for every NuMtxCopy); two original functions with
    the same instructions, absolute addresses included (what /OPT:ICF folds); one name on both sides
    for two unmatched functions."""
    if ko == kr:
        return True
    if isinstance(ko, int) and isinstance(kr, tuple) and kr[0] == "code":
        return code_key(w.orig, ko, w.names_o.get(ko)) == kr
    if isinstance(kr, int) and isinstance(ko, tuple) and ko[0] == "code":
        return code_key(w.orig, kr, w.names_o.get(kr)) == ko
    if isinstance(ko, int) and isinstance(kr, int):
        k = (ko, kr)
        if k not in _ICF:
            sa, sb = icf_sig(w.orig, ko, w.size_o.get(ko)), icf_sig(w.orig, kr, w.size_o.get(kr))
            _ICF[k] = bool(sa) and sa == sb
        return _ICF[k]
    return same_name_code(ko, kr)


_ICF = {}
_OURS_ICF = {}


def icf_hash(img, va, size):
    sig = icf_sig(img, va, size)
    return hashlib.blake2b(repr(sig).encode(), digest_size=8).hexdigest() if sig else None


def ours_icf_index(w):
    """icf_sig hash -> our matched functions with that code (built once)."""
    if not _OURS_ICF:
        _OURS_ICF[None] = []
        for r in w.f_r2o:
            if w.ours.section(r) and w.ours.section(r)[3] & 0x20000020:
                _OURS_ICF.setdefault(icf_hash(w.ours, r, w.size_r.get(r)), []).append(r)
        _OURS_ICF.pop(None, None)
        _OURS_ICF[None] = []
    return _OURS_ICF


def icf_sig(img, va, size):
    """The instructions of the function at va with absolute operands (what /OPT:ICF compares: the
    same code and the same relocation targets); jumps inside the function as offsets."""
    size = size or 0x400
    out = []
    for i in insns(img, va, min(size, 0x2000)):
        op = i.op_str
        if (i.mnemonic.startswith("j") or i.mnemonic.startswith("loop")) and re.fullmatch(r"0x[0-9a-f]+", op):
            t = int(op, 16)
            if va <= t < va + size:
                op = f"+{t - va:#x}"
        out.append((i.mnemonic, op))
    while out and out[-1][0] in ("int3", "nop"):
        out.pop()  # alignment padding
    return tuple(out)
_CODE_INDEX = {}


def orig_code_index(w):
    """hash of the instructions -> the original's functions with that code (built once)."""
    if not _CODE_INDEX:
        _CODE_INDEX[None] = []
        tx = [s_ for s_ in w.orig.secs if s_[3] & 0x20000020][0]
        for a in w.entries_o:
            if tx[0] <= a < tx[0] + tx[1]:
                h = hashlib.blake2b(repr(code_sig(w.orig, a)).encode(), digest_size=8).hexdigest()
                _CODE_INDEX.setdefault(h, []).append(a)
    return _CODE_INDEX


def same_code(o, r):
    """The original's function at o and ours at r have the same instructions (an inline function
    emitted once per object file under different names, or folded by the original's linker)."""
    k = (o, r)
    if k not in _SAME_CODE:
        so, sr = code_sig(W.orig, o), code_sig(W.ours, r)
        _SAME_CODE[k] = bool(so) and so == sr
    return _SAME_CODE[k]


def same_rdata(o, r):
    """Pointers into each side's .rdata at the same bytes (a string literal pooled elsewhere)."""
    try:
        so, sr = W.orig.section(o), W.ours.section(r)
        if not so or not sr or so[3] & 0x80000000 or sr[3] & 0x80000000 or so[3] & 0x20000020:
            return False
        a, b = W.orig.raw(o, 32), W.ours.raw(r, 32)
    except Exception:  # noqa: BLE001
        return False
    if b"\0" in a:
        n = a.index(b"\0") + 1
        return n > 1 and a[:n] == b[:n]
    return a == b


def eqv(o, r):
    """The original's value o equals ours r. An address in our image equals the original's address of
    the same entity; it also equals its own raw value, because random bytes read unaligned can form
    a number in the image range on both sides alike (a genuine reference to a different entity at
    the very same address on both sides is the one case this misses)."""
    if o == r:
        return True
    if isinstance(r, tuple) and r and r[0] == "img":
        if o == r[1] or (r[2] is not None and o == r[2]):
            return True
        if W is not None and r[2] is not None and isinstance(o, int) and W.fold and W.canon(o) == W.canon(r[2]):
            return True  # one function of a group our link folded (/OPT:ICF)
        if W is not None and W.ends.get(r[1]) == o:
            return True  # &array[n]: one past the end, where another variable starts
        if isinstance(o, int) and stale_ret(o, r[1]):
            return True  # code addresses at no function entry on both sides: stale return addresses
        if W is not None and isinstance(o, int) and IMG_LO <= o < IMG_HI:
            if r[1] in W.entries_r and o in W.entries_o and (r[1] not in W.f_r2o or o not in W.f_o2r):
                return same_code(o, r[1])
            return same_rdata(o, r[1])
        return False
    if isinstance(r, tuple) and r and r[0] == "v" and isinstance(o, tuple) and o and o[0] == "v":
        return eqv(o[1], r[1])
    return o == r


def seq_eq(a, b):
    if len(a) != len(b):
        return False
    for x, y in zip(a, b):
        if isinstance(x, tuple) and isinstance(y, tuple) and len(x) == 2 and isinstance(x[0], str) \
                and x[0] == y[0] and x[0] in ("eax", "ecx", "edx"):
            if not eqv(x[1], y[1]):
                return False
        elif not eqv(x, y):
            return False
    return True


def seg_diff(a, b):
    """First differing byte of two segment maps (orig a, ours b) -> text or None."""
    keys = sorted(set(a) | set(b), key=lambda k: (isinstance(k, tuple), k if isinstance(k, int) else 0))
    skip = set()
    for k in keys:
        if k in skip:
            continue
        va, vb = a.get(k), b.get(k)
        tb = vb[0] if vb else None
        if isinstance(tb, tuple) and tb[0] == "v":
            tb = tb[1]
        if isinstance(tb, tuple) and tb[0] == "img" and isinstance(k, int):
            ob = [a.get(k + i) for i in range(4)]
            if all(x is not None and isinstance(x[0], int) for x in ob):
                od = ob[0][0] | ob[1][0] << 8 | ob[2][0] << 16 | ob[3][0] << 24
                if eqv(od, tb) or stale_ret(od, tb[1]):
                    skip.update(k + i for i in range(1, 4))
                    continue
                if layout_pair(od, tb[1]):
                    LAYOUT.append(1)
        if not eqv(va[0] if va else None, vb[0] if vb else None):
            if isinstance(k, int):
                for st in range(k - 3, k + 1):
                    oa = [a.get(st + i) for i in range(4)]
                    ra = [b.get(st + i) for i in range(4)]
                    if all(x is not None and isinstance(x[0], int) for x in oa + ra):
                        od = sum(x[0] << (8 * i) for i, x in enumerate(oa))
                        rd = sum(x[0] << (8 * i) for i, x in enumerate(ra))
                        if layout_pair(od, rd):
                            LAYOUT.append(1)
                if va and vb and layout_pair(va[0], vb[0]):
                    LAYOUT.append(1)
            ka = f"{k:#x}" if isinstance(k, int) else repr(k)
            sa = f"{fmt_val(va[0])} (at {va[1]:#x})" if va else "not written"
            sb = f"{fmt_val(vb[0])} (at {vb[1]:#x})" if vb else "not written"
            return f"[{ka}]: orig {sa}, ours {sb}"
    return None


def stale_ret(o, r):
    """o (the original's dword) and r (ours) both point into code but at no function entry: return
    addresses a call left in a stack slot that the function then copies out uninitialised (a matrix's
    unset w column copied by NuMtxCopy: Creature::RoodakaMove under --exec). Garbage on both sides."""
    if W is None or not (IMG_LO <= o < IMG_HI and IMG_LO <= r < IMG_HI):
        return False
    so, sr = W.orig.section(o), W.ours.section(r)
    return bool(so and sr and so[3] & 0x20000020 and sr[3] & 0x20000020 and o not in W.entries_o
                and r not in W.entries_r)


def blob_diff(a, b, w=None):
    """First byte where two sides' pointed-at locals differ, both set by the function (not 0xcd, not
    left over from a stub's out-fill)."""
    da = {k: (x, m) for k, x, m in a}
    db = {k: (x, m) for k, x, m in b}
    for k in sorted(set(da) & set(db), key=str):
        (x, mx), (y, my) = da[k], db[k]
        for off in range(min(len(x), len(y))):
            if x[off] != y[off] and not mx[off] and not my[off]:
                lo = off & ~3
                if w is not None and lo + 4 <= min(len(x), len(y)):
                    # an address in our image equals the original's address of the same entity
                    xv = int.from_bytes(x[lo:lo + 4], "little")
                    yv = int.from_bytes(y[lo:lo + 4], "little")
                    if IMG_LO <= yv < IMG_HI and eqv(xv, ("img", yv, w.r2o_value(yv))) or \
                            STACK_LO - 0x10000 <= xv < STACK_HI and STACK_LO - 0x10000 <= yv < STACK_HI:
                        continue
                    if w.orig.section(xv) and w.orig.section(xv)[3] & 0x20000020 and \
                            w.ours.section(yv) and w.ours.section(yv)[3] & 0x20000020:
                        continue  # code addresses on both sides: a stale return address in the slot
                lo = off & ~3
                return (f"{k} points at differs at +{off:#x}: orig {x[lo:lo + 4].hex()}, "
                        f"ours {y[lo:lo + 4].hex()}")
    return None


BLOB_AT = []  # set by compare(): the call index of a pointee difference it returned


def compare(w, o, r, dead=None):
    """None if the runs agree, else the first difference as text. dead: {call index: {argument
    key: offsets}} pointee bytes not to compare (the callee writes them before it reads them)."""
    BLOB_AT.clear()
    n = min(len(o["calls"]), len(r["calls"]))
    for i in range(n):
        co, cr = o["calls"][i], r["calls"][i]
        d = seg_diff(co[3], cr[3])
        if d:
            return f"store before call #{i + 1} {d}"
        if not same_callee(w, co[0], cr[0]):
            # (a linker folded identical functions: a matched one stands for ours-only code)
            return (f"call #{i + 1}: orig calls {fmt_key(w, co[0])} at {co[4]:#x}, "
                    f"ours {fmt_key(w, cr[0])} at {cr[4]:#x}")
        vsig = w.sigs.get(w.f_o2r.get(co[0])) if isinstance(co[0], int) else None
        if vsig is not None and vsig[5] or isinstance(co[0], tuple) and co[0][0] == "code":
            # varargs: each side's count comes from its own cleanup, which MSVC may defer or merge
            k = min(len(co[2]), len(cr[2]))
            co = co[:2] + (co[2][:k],) + co[3:]
            cr = cr[:2] + (cr[2][:k],) + cr[3:]
        if co[0] != cr[0]:
            # folded-identical callee (one side's sig, the other's heuristics): what both recorded
            names = {x[0] for x in co[1]} & {x[0] for x in cr[1]}
            k = min(len(co[2]), len(cr[2]))
            co = (co[0], tuple(x for x in co[1] if x[0] in names), co[2][:k]) + co[3:]
            cr = (cr[0], tuple(x for x in cr[1] if x[0] in names), cr[2][:k]) + cr[3:]
        if isinstance(co[0], tuple) and co[0][0] == "raw":
            # a raw target's register and argument counts are heuristics read off each side's own
            # code: compare the registers both recorded and the arguments both counted
            names = {x[0] for x in co[1]} & {x[0] for x in cr[1]}
            k = min(len(co[2]), len(cr[2]))
            if co[6][0] != cr[6][0] and "guess" in (co[6][1], cr[6][1]):
                LAYOUT.append(1)  # the stubs popped different amounts by the push-count guess: moot
            co = (co[0], tuple(x for x in co[1] if x[0] in names), co[2][:k]) + co[3:]
            cr = (cr[0], tuple(x for x in cr[1] if x[0] in names), cr[2][:k]) + cr[3:]
        bo, br = co[5], cr[5]
        if dead and i in dead:
            def unmask(bl):
                return tuple((k, x, bytes(1 if j in dead[i].get(k, ()) else mk for j, mk in enumerate(m)))
                             for k, x, m in bl)
            bo, br = unmask(bo), unmask(br)
        bd = blob_diff(bo, br, w)
        if bd and seq_eq(co[1], cr[1]) and seq_eq(co[2], cr[2]):
            BLOB_AT.append(i)
            return (f"call #{i + 1} {fmt_key(w, co[0])}: the local its argument {bd} "
                    f"(orig at {co[4]:#x}, ours at {cr[4]:#x})")
        if not seq_eq(co[1], cr[1]) or not seq_eq(co[2], cr[2]):
            xs = [(x[1] if isinstance(x, tuple) and len(x) == 2 and isinstance(x[0], str) else x)
                  for x in co[1] + co[2]]
            ys = [(y[1] if isinstance(y, tuple) and len(y) == 2 and isinstance(y[0], str) else y)
                  for y in cr[1] + cr[2]]
            if len(xs) == len(ys) and all(eqv(x, y) or layout_pair(x, y) for x, y in zip(xs, ys)):
                LAYOUT.append(1)
            def show(c):
                return ", ".join([f"{r_}={fmt_val(v)}" for r_, v in c[1]] + [fmt_val(v) for v in c[2]])
            return (f"call #{i + 1} {fmt_key(w, co[0])} arguments: orig ({show(co)}) at {co[4]:#x}, "
                    f"ours ({show(cr)}) at {cr[4]:#x}")
    if o["status"] == r["status"] == "ok" and len(o["calls"]) == len(r["calls"]):
        # (a run that faulted alike may have faulted before a pure call the other side made earlier)
        d = pure_diff(w, o["pure"], r["pure"])
        if d:
            return d
    if o["status"] in ("fault",) or r["status"] in ("fault",):
        if o["status"] == r["status"]:
            if len(o["calls"]) != len(r["calls"]):
                return (f"both faulted, after {len(o['calls'])} vs {len(r['calls'])} calls "
                        f"(orig {o['fault'][0]} at {o['fault'][1]:#x}, ours {r['fault'][0]} at {r['fault'][1]:#x})")
            if o["fault"][0] != r["fault"][0]:
                return f"orig faulted {o['fault'][0]} at {o['fault'][1]:#x}, ours {r['fault'][0]} at {r['fault'][1]:#x}"
            return None
        side, other = (o, r) if o["status"] == "fault" else (r, o)
        nm = "orig" if side is o else "ours"
        return (f"only {nm} faulted ({side['fault'][0]} at {side['fault'][1]:#x}); "
                f"the other {other['status']} (pc {other['pc']:#x})")
    if len(o["calls"]) != len(r["calls"]):
        longer, nm = (o, "orig") if len(o["calls"]) > len(r["calls"]) else (r, "ours")
        c = longer["calls"][n]
        d = seg_diff(o["calls"][n][3] if nm == "orig" else o["final"], r["calls"][n][3] if nm == "ours" else r["final"])
        if d:
            return f"store before call #{n + 1} {d}"
        return f"only {nm} makes call #{n + 1}: {fmt_key(w, c[0])} at {c[4]:#x}"
    if o["status"] != r["status"]:
        return f"orig {o['status']}, ours {r['status']}"
    d = seg_diff(o["final"], r["final"])
    if d:
        return f"store after the last call {d}" if n else f"store {d}"
    ro, rr = o["ret"], r["ret"]
    if ro is not None and rr is not None:
        what = ["return value", "esp after return", "x87 stack top", "ebx/esi/edi/ebp preserved"]
        for k in range(4):
            same = seq_eq(ro[k], rr[k]) if k == 0 and isinstance(ro[k], tuple) and isinstance(rr[k], tuple) \
                and not (rr[k] and rr[k][0] == "img") else eqv(ro[k], rr[k])
            if not same:
                if k == 0 and layout_pair(ro[k], rr[k]):
                    LAYOUT.append(1)
                vo, vr = ro[k], rr[k]
                if k == 0 and isinstance(vo, str) and isinstance(vr, str):
                    vo, vr = f"st0 {f80(vo)}", f"st0 {f80(vr)}"
                return f"{what[k]}: orig {fmt_val(vo)}, ours {fmt_val(vr)}"
    return None


def pure_diff(w, po, pr):
    """The two runs' calls to pure leaves as multisets: for each pure callee both sides call equally
    often, each of the original's calls matched by an equal one of ours (registers and arguments), in
    any order. A pure call one side makes and the other does not is not itself a difference: its
    result is its only effect, and the stub keys that result by the arguments, so any use of it shows
    in later calls, stores or the return (BinkTexturesCreateTiled calls BinkRoundSize before malloc;
    ours after it, and not at all when malloc returns NULL)."""
    keys = {c[0] for c in po} | {c[0] for c in pr}
    for k in keys:
        a = [c for c in po if c[0] == k]
        left = [c for c in pr if c[0] == k]
        if len(a) != len(left):
            continue
        for c in a:
            for j, d in enumerate(left):
                if seq_eq(c[1], d[1]) and seq_eq(c[2], d[2]):
                    del left[j]
                    break
            else:
                return (f"pure call {fmt_key(w, c[0])}({', '.join(fmt_val(v) for v in c[2])}) at {c[3]:#x}: "
                        f"ours makes no such call ({len(a)} calls on each side, other arguments)")
    return None


def f80(h):
    b = bytes.fromhex(h)
    mant = int.from_bytes(b[:8], "little")
    se = int.from_bytes(b[8:10], "little")
    e = se & 0x7FFF
    s = -1 if se & 0x8000 else 1
    if e == 0x7FFF:
        return f"nan/inf({h})"
    if e == 0 and mant == 0:
        return "0.0" if s > 0 else "-0.0"
    return f"{s * mant * 2.0 ** (e - 16383 - 63)!r}({h})"


# ---------------------------------------------------------------------------- per function
def uses_x87(img, va, size):
    try:
        for i in cs().disasm(img.raw(va, size or 0x40), va):
            if i.mnemonic.startswith("f") and i.bytes[0] in range(0xD8, 0xE0):
                return True
    except KeyError:
        pass
    return False


def fsig_of(w, r):
    sig = w.sigs.get(r)
    if sig is None:
        return {"ret": ("unknown", 4), "float": False, "this": True}
    cc, rk, rs = sig[0], sig[1], sig[2]
    if rk == "struct":
        rk, rs = ("int", 4) if not (rs in (1, 2, 4, 8)) else ("int", min(rs, 8))
    if rk == "ptr":
        rk = "int"
    return {"ret": (rk, rs), "float": rk == "float", "this": cc == "ThisCall"}


class Tester:
    def __init__(self, opts):
        self.opts = opts
        self.w = World(opts.ours, opts.map, getattr(opts, "report", None))
        global W
        W = self.w
        self.so = Side(self.w, "orig", opts)
        self.sr = Side(self.w, "ours", opts)

    def test(self, addr, log=None):
        w, opts = self.w, self.opts
        name = w.names_o.get(addr, "?")
        r = w.f_o2r.get(addr)
        head = f"{addr:#x} {name}"
        if r is None:
            return f"{head}: untestable: no match in our build", {}
        fsig = fsig_of(w, r)
        modes = opts.pc.split(",")
        if not (uses_x87(w.orig, addr, w.size_o.get(addr)) or uses_x87(w.ours, r, w.size_r.get(r))):
            modes = modes[:1]
        stats = dict(n=0, alike=0, capped=0, noreturn=0, edges=set(), unmapped=set(), errors=0, modes=modes,
                     layout=0, unmapped_runs=0, uninit=0, diffs={}, dead_pointee=0, reliance={},
                     reliance_runs=0)
        for mode in modes:
            cw = CW[mode]
            for i in range(opts.n):
                seed = opts.seed + i
                fm = opts.fill if opts.fill != "mixed" else ("random", "biased", "sparse")[i % 3]
                fill = Fill(seed, fm)
                ro = self.so.run(addr, fill, cw, fsig)
                rr = self.sr.run(r, fill, cw, fsig)
                stats["n"] += 1
                stats["edges"] |= ro["edges"]
                if ro["err"] or rr["err"]:
                    stats["errors"] += 1
                    if log:
                        log(f"  seed {seed}: harness error {ro['err'] or rr['err']}")
                    if stats["errors"] > 5:
                        return f"{head}: untestable: harness error {ro['err'] or rr['err']}"[:400], stats
                    continue
                if rr["unmapped"]:
                    # not compared: our read/write of bytes no matched variable covers (often an
                    # index or count from random input running off the end of an array)
                    stats["unmapped"] |= rr["unmapped"]
                    stats["unmapped_runs"] += 1
                    continue
                if ro["status"] == "capped" or rr["status"] == "capped":
                    stats["capped"] += 1
                    continue
                LAYOUT.clear()
                d = compare(w, ro, rr)
                blob_at = list(BLOB_AT)
                if d and (layout_pages(ro["pages"], rr["pages"]) or ro["tainted"] or rr["tainted"] or LAYOUT
                          or layout_touched(ro["touched"], rr["touched"])
                          or same_raw_reads(w, ro["ptr_reads"], rr["ptr_reads"])
                          or d.startswith("ebx/esi/edi/ebp preserved") and self.has_gs(addr)):
                    stats["layout"] += 1
                    if log:
                        log(f"  {mode} seed {seed} {fm}: layout-dependent addresses "
                            f"({len(set(ro['pages']) ^ set(rr['pages']))} pages differ): {d}")
                    if stats["layout"] == 1:
                        stats["layout_first"] = f"{d} [{mode}, seed {seed} {fm}]"
                    continue
                # a caller-saved register read after a stubbed call before it is written, on one side
                # only (the stub leaves eax/ecx/edx random, as a hooked callee may)
                rel = self.reliance_diff(ro, rr)
                for k_, v_ in rel.items():
                    e_ = stats["reliance"].setdefault(k_, [0, v_])
                    e_[0] += 1
                if d and rel:
                    # the same run again with every stub leaving those registers as it found them: if the
                    # sides then agree, the difference is the reliance's; if not, it stands on its own
                    self.so.keep_regs = self.sr.keep_regs = True
                    try:
                        ro2 = self.so.run(addr, fill, cw, fsig)
                        rr2 = self.sr.run(r, fill, cw, fsig)
                    finally:
                        self.so.keep_regs = self.sr.keep_regs = False
                    if not (ro2["err"] or rr2["err"]):
                        LAYOUT.clear()
                        d2 = compare(w, ro2, rr2)
                        if not d2:
                            stats["reliance_runs"] += 1
                            if log:
                                log(f"  {mode} seed {seed} {fm}: relies on a caller-saved register: {d}")
                            continue
                        ro, rr, d, blob_at = ro2, rr2, d2, list(BLOB_AT)
                if log:
                    log(f"  {mode} seed {seed} {fm}: orig {ro['status']} {len(ro['calls'])} calls, ours "
                        f"{rr['status']} {len(rr['calls'])} calls: {d or 'same'}")
                if d:
                    # does either side read stack it never wrote? rerun both with other stack bytes
                    ro2 = self.so.run(addr, fill, cw, fsig, STACK_ALT)
                    rr2 = self.sr.run(r, fill, cw, fsig, STACK_ALT)
                    uo, ur = compare(w, ro, ro2), compare(w, rr, rr2)
                    if uo:
                        stats["uninit"] += 1
                        if stats["uninit"] == 1:
                            stats["uninit_first"] = (f"{d} [{mode}, seed {seed} {fm}]; the original's "
                                                     f"own result changes with the unset stack bytes: {uo}"
                                                     f"{'' if ur else '; ours does not'}")
                        continue
                    note = (f"; ours reads unset stack (its own result changes with the unset stack "
                            f"bytes, the original's does not: {ur})") if ur else ""
                    soft = "the local its argument" in d
                    if soft and getattr(self.opts, "exec_mode", False):
                        d, live = self.pointee_live(addr, fill, cw, fsig, ro, rr, d, blob_at)
                        if d is None:
                            stats["dead_pointee"] += 1
                            continue
                        if live:
                            # the original's callee reads those bytes first: a real difference
                            d = d.replace("the local its argument", "(bytes the original's callee reads "
                                          "before it writes them) the local its argument")
                        soft = "the local its argument" in d and not live
                    if not getattr(self.opts, "all_diffs", False) and not soft:
                        return f"{head}: DIFFERS: {d}{note} [{mode}, seed {seed} {fm}]", stats
                    # --all-diffs: keep going; group differing runs by the original's address(es)
                    m = re.search(r"\bat (0x[0-9a-f]+)", d)  # the first is the original's in every format
                    site = (d.split(" ")[0] + " " + m.group(1)) if m else d[:40]
                    if site not in stats["diffs"]:
                        stats["diffs"][site] = [0, f"{d}{note} [{mode}, seed {seed} {fm}]"]
                    stats["diffs"][site][0] += 1
                    continue
                if ro["status"] == "fault":
                    stats["alike"] += 1
                if ro["status"] == "noreturn":
                    stats["noreturn"] += 1
        cmp_n = stats["n"] - stats["capped"] - stats["unmapped_runs"]
        full = cmp_n - stats["layout"] - stats["uninit"] - stats["reliance_runs"]
        line, st_ = self._verdict(head, stats, fsig, modes, cmp_n, full)
        if stats["reliance"]:
            rel = " | ".join(f"{v[1]}, in {v[0]} runs" for _, v in sorted(stats["reliance"].items(),
                                                                         key=lambda kv: -kv[1][0]))
            line = (f"{head}: relies on caller-saved reg across call ({rel}; {stats['reliance_runs']} differing "
                    f"runs counted here); otherwise {line[len(head) + 2:]}")
        return line, st_

    def _verdict(self, head, stats, fsig, modes, cmp_n, full):
        w = self.w
        # thin: few compared runs that did not just fault alike (under 50, or under a tenth of all runs)
        live = full - stats["alike"]
        thin = ", thin" if live < 50 or live * 10 < stats["n"] else ""
        if stats["diffs"]:
            # differences in what a callee is handed in a local (often a field the source never sets,
            # e.g. a VuVec's w, holding each frame's own stale bytes) rank after calls/stores/returns;
            # when they are all there is, the line says "pointee differs", not DIFFERS
            def blob(v):
                return "the local its argument" in v[1] and "the original's callee reads" not in v[1]
            ds = sorted(stats["diffs"].items(), key=lambda kv: (blob(kv[1]), -kv[1][0]))
            nd = sum(v[0] for _, v in ds)
            nb = sum(v[0] for _, v in ds if blob(v))
            kind = (f" ({nd - nb} in calls/stores/return, {nb} only in locals passed by pointer)" if nb and nb < nd
                    else "")
            verdict = "pointee differs" if nb == nd else "DIFFERS"
            dead = (f", {stats['dead_pointee']} only in bytes the callee writes before it reads them"
                    if stats["dead_pointee"] else "")
            return (f"{head}: {verdict} in {nd} of {stats['n']} runs ({full} compared{thin}{dead}){kind}, at "
                    f"{len(ds)} original site(s): " + " | ".join(f"[{k}] x{v[0]}: {v[1]}" for k, v in ds)), stats
        names = sorted({w.name_r(a) + f"@{a:#x}" for a in stats["unmapped"]})[:3]
        if stats["unmapped_runs"] * 2 > stats["n"]:
            return (f"{head}: untestable: unmapped global in {stats['unmapped_runs']} of {stats['n']} inputs "
                    f"({', '.join(names)})"), stats
        if cmp_n == 0:
            return f"{head}: untestable: every input hit the step cap", stats
        if full == 0:
            return (f"{head}: untestable: no run could be compared ({stats['layout']} layout-dependent, "
                    f"{stats['uninit']} unset-stack, {stats['capped']} capped, "
                    f"{stats['unmapped_runs']} unmapped-global of {stats['n']})"), stats
        if stats["alike"] == full:
            return (f"{head}: untestable: every compared input faulted alike ({full}; "
                    f"{stats['layout']} layout-dependent, {stats['capped']} capped)"), stats
        extra = f", {stats['capped']} capped" if stats["capped"] else ""
        if stats["layout"]:
            extra += f", {stats['layout']} layout-dependent"
        if stats["uninit"]:
            extra += (f", {stats['uninit']} unset-stack (the original's result depends on stack bytes "
                      f"nothing wrote: an uninitialised local, or the output of a stubbed callee "
                      f"its signature does not show), first: {stats['uninit_first']}")
        if stats["unmapped_runs"]:
            extra += f", {stats['unmapped_runs']} unmapped-global ({', '.join(names)})"
        if stats["dead_pointee"]:
            extra += (f", {stats['dead_pointee']} differing only in pointee bytes the callee writes "
                      f"before it reads them")
        md = "/".join(modes)
        if fsig["ret"][0] == "unknown":
            extra += "; no PDB signature: return value not compared"
        return (f"{head}: same over {stats['n']} inputs, {full} compared{thin} ({stats['alike']} faulted alike, "
                f"{len(stats['edges'])} paths seen{extra}; {md})"), stats


def _pointee_live(self, addr, fill, cw, fsig, ro, rr, d, blob_at):
    """--exec, a run that differs only in the bytes a stubbed callee is handed in a local: run the
    original again with that callee executed for real, watching which bytes of each pointee it
    reads before it writes them (the original's callee is the reference), and compare the run again
    on those bytes only. Returns (the next difference, d itself when the probe cannot tell (the
    callee faulted or did not return), or None when only dead bytes differed; whether the probe
    showed the original's callee reading the differing bytes first: then it is a real difference).
    """
    dead = {}
    BLOB_AT[:] = blob_at
    for _ in range(4):
        if not BLOB_AT:
            return d, False
        i = BLOB_AT[-1]
        first = self.so.probe_run(addr, fill, cw, fsig, i)
        if first is None:
            return d, False
        dead[i] = {k: {off for off in range(len(x)) if first.get(k, {}).get(off) != "r"}
                   for k, x, _m in ro["calls"][i][5]}
        LAYOUT.clear()
        d2 = compare(self.w, ro, rr, dead)
        if d2 is None or "the local its argument" not in d2:
            return d2, False
        if BLOB_AT and BLOB_AT[-1] == i:
            return d2, True
        d = d2
    return d, False


Tester.pointee_live = _pointee_live


def _has_gs(self, addr):
    """The original's function has a /GS cookie (it calls __security_check_cookie): it has a local
    char array. When only a callee-saved register's preservation differs in such a function, a string
    from random input ran past the array (NuFileExtRemove's 0 written past xAnimEntry's buffer), into
    a saved register in one frame and elsewhere in the other: the frames differ, so the run is
    layout-dependent."""
    memo = self.__dict__.setdefault("_gs", {})
    if addr not in memo:
        memo[addr] = any(i.mnemonic == "call" and re.fullmatch(r"0x[0-9a-f]+", i.op_str) and
                         self.w.names_o.get(int(i.op_str, 16)) == "__security_check_cookie"
                         for i in insns(self.w.orig, addr, min(self.w.size_o.get(addr) or 0x400, 0x4000)))
    return memo[addr]


Tester.has_gs = _has_gs


def _reliance_diff(self, ro, rr):
    """{(side, register, callee): text} for each read of a stub-clobbered caller-saved register that
    one side makes and the other does not (by callee and occurrence; see Side.clobber_walk)."""
    w = self.w
    ko = {(k, r_): (site, pc) for k, site, r_, pc in ro["reliance"]}
    kr = {(k, r_): (site, pc) for k, site, r_, pc in rr["reliance"]}
    out = {}
    for side, a, b, me, other in (("ours", kr, ko, rr, ro), ("orig", ko, kr, ro, rr)):
        for (k, r_), (site, pc) in a.items():
            if (k, r_) in b or k not in other["sites"]:
                continue  # both rely on it there, or the other side never got to that call
            osite = (other["sites"].get(k) or (None,))[0]
            ck = me["sites"][k][1]
            nm = next((fmt_key(w, c[0]) for c in me["calls"] + me["pure"] if repr(c[0]) == ck), ck)
            if side == "ours":
                where = f"called at orig {osite:#x} / ours {site:#x}" if osite else f"called at ours {site:#x}"
            else:
                where = f"called at orig {site:#x}" + (f" / ours {osite:#x}" if osite else "")
            how = "handed to the next call" if pc and any(c[4] == pc for c in me["calls"]) else "read"
            out[(side, r_, ck, site)] = (f"{side} only: {r_} after {nm} {where}, {how} at {side} {pc:#x} "
                                        f"without being written; the other side does not rely on it there")
    return out


Tester.reliance_diff = _reliance_diff


def selfcheck():
    """The x87 precision-control check quoted in the docstring."""
    from unicorn import UC_ARCH_X86, UC_MODE_32, Uc
    from unicorn import x86_const as X
    mu = Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(0x100000, 0x10000)
    out = []
    for name, code in (("1/3 as double", b"\xd9\xe8\xd8\x35\x04\x10\x10\x00\xdd\x1d\x10\x10\x10\x00\xf4"),
                       ("(1+2^-60)-1", b"\xd9\xe8\xdc\x05\x20\x10\x10\x00\xd9\xe8\xde\xe9\xdd\x1d\x10\x10\x10\x00\xf4")):
        for m, cw in CW.items():
            mu.mem_write(0x100000, code)
            mu.mem_write(0x101004, struct.pack("<f", 3.0))
            mu.mem_write(0x101020, struct.pack("<d", 2.0 ** -60))
            mu.reg_write(X.UC_X86_REG_FPCW, cw)
            mu.emu_start(0x100000, 0x100000 + len(code) - 1)
            out.append(f"{name} {m}: {struct.unpack('<d', bytes(mu.mem_read(0x101010, 8)))[0].hex()}")
    return out


_T = None


def worker(args):
    global _T
    opts, addrs = args
    if _T is None:
        _T = Tester(opts)
    t = _T
    res = []
    for a in addrs:
        t0 = time.time()
        try:
            line, _ = t.test(a)
        except Exception as e:  # noqa: BLE001
            line = f"{a:#x} {t.w.names_o.get(a, '?')}: untestable: harness error {type(e).__name__}: {e}"
        res.append((a, line, time.time() - t0))
        if os.environ.get("DIFFTEST_PID"):
            sys.stderr.write(f"pid {os.getpid()} {a:#x} {line[:80]}\n")
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--list")
    ap.add_argument("-n", type=int, default=500)
    ap.add_argument("--pc", default="single,extended")
    ap.add_argument("--fill", default="mixed", choices=["random", "biased", "sparse", "mixed"])
    ap.add_argument("--exec", dest="exec_mode", action="store_true")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--steps", type=int, default=100000)
    ap.add_argument("--pages", type=int, default=300, help="lazily mapped pages per run before it counts as capped")
    ap.add_argument("--ours", default=str(ROOT / "build" / "Bionicle.exe"))
    ap.add_argument("--no-outfill", action="store_true", help="don't fill stack out-parameters at stubs")
    ap.add_argument("--all-diffs", action="store_true",
                    help="don't stop at the first differing run: list every differing site with a count")
    ap.add_argument("--map")
    ap.add_argument("--report", help="report.json for --ours (exact set, names); default build/report.json "
                    "for the default exe")
    ap.add_argument("-j", type=int, default=1)
    ap.add_argument("--out")
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--dump-map")
    ap.add_argument("--selfcheck", action="store_true")
    opts = ap.parse_args()
    if opts.dump_map:
        dump_map(opts.dump_map)
        return
    if opts.selfcheck:
        print("\n".join(selfcheck()))
        return
    addrs = [int(a, 16) for a in opts.addrs]
    if opts.list:
        addrs += [int(a, 16) for a in re.split(r"[,\s]+", Path(opts.list).read_text()) if a.strip()]
    load_map(opts.ours, opts.map)  # once, before any fork
    out = open(opts.out, "w") if opts.out else None
    if opts.j <= 1:
        t = Tester(opts)
        for a in addrs:
            line, _ = t.test(a, log=print if opts.v else None)
            print(line, flush=True)
            if out:
                out.write(line + "\n")
                out.flush()
        return
    import multiprocessing as mp
    chunks = [(opts, [a]) for a in addrs]
    done = {}
    with mp.get_context("fork").Pool(opts.j) as pool:
        for res in pool.imap_unordered(worker, chunks):
            for a, line, dt in res:
                done[a] = line
                print(line, flush=True)
                if out:
                    out.write(line + "\n")
                    out.flush()
    if out:
        out.close()
        Path(opts.out).write_text("".join(done[a] + "\n" for a in addrs if a in done))


if __name__ == "__main__":
    main()
