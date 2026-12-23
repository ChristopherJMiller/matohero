#!/usr/bin/env python3
"""Build the hook DLL: matched decompiled code that runs inside the original game.

The DLL is named xinput1_1.dll (the game imports it; the real API is forwarded to
xinput1_3). On load it patches each hooked function in the exe with a jump to its
recompiled copy, so decompiled code gets exercised in-game long before the whole game
is decompiled.

What goes in:
  * every object from the matching build (tools/build.py) with at least one matched
    function (exact per reccmp; effective per reccmp or identical per tools/offsetmatch.py,
    and counted: below), as a patched copy (tools/coffpatch.py):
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

Only what tools/progress.py counts is hooked (Chris's decision, 2026-12-23, "Align with the
rule"). progress.py writes build/counted.json on every run, the counted functions stamped
with the build/report.json it counted (progress.report_digest); this reads it after its own
build and reccmp run, and refuses to build when it is missing or stamped from another report
(run tools/progress.py --no-write, about 8 minutes; tools/smoke.py does when it is stale).
A function that isn't exact is hooked only when it is matched as above and also listed: the
reccmp-effective functions tools/relocsafe.py doesn't prove and tools/dfequiv.py doesn't prove
the same code run as the original's until they are proven, each printed as `not hooked: NAME
(ADDR): effective, but not counted`. It is the intersection, no wider: a function progress.py
counts only through dfequiv on a partial reccmp score stays unhooked, as hooking those would be
a new widening of the hook set, not part of that decision. Exact functions are hooked whatever
the list says: reccmp's 100% is the same code, and the list leaves out some exact ones for
what code they are (reccmp's library entries: std:: and D3DX header code, 18 hooked on
2026-12-23), not for how they match. --also and --skip work as before (an --also name is
hooked counted or not). On 2cdc7484 this left 38 functions to the exe, 6402 -> 6364 hooked.

The scored exe is linked /OPT:ICF (2026-12-22), so one of our addresses can carry the names
of several functions with identical code, and the map then attributes every one of those
names to the object whose copy the linker kept (`?xUnlockBonusEnd@@...` listed under
WeaponManager.obj, which does not define it). The map alone would hook a report entry
through a name its object does not define (the DLL link fails on it) and unbind a stub's
neighbours instead of the stub. So at an address with more than one function name
(own_name below):
  * the entry's name is one defined in the object of its marker's source file (its COFF
    symbol table, section > 0), its object that object; with the marker in a header, any
    name there; among those, one that is plainly the name reccmp shows (`NuMtxCopy`:
    `?NuMtxCopy@@...`) first, else the map's choice. reccmp shows the name of the copy the
    fold kept, so this is the entry's NOICF name or another function's with the same code
    (27 hook targets, 2026-12-22, e.g. `??1GUIStyle@@` for GUINamed::~GUINamed; the DLL,
    linked /OPT:ICF, folds them into one body anyway). The DLL's objects and unbindings are
    the NOICF link's (checked against the same source linked NOICF: 249 objects, the same
    unbound functions but the 7 now hooked);
  * another name there that an object defines is a different function, not an alias (an
    alias, a weak external or an /alternatename, is defined in no object): it takes the
    entry's original address (for callers in objects the DLL leaves out) only when the
    entry is matched, so that the original's code at that address is the code
    our folded body has. A stub file's original address goes to the names its object
    defines, not to every name the map lists under it.
The original's own folded targets (0x414140 NuMtxCopy, every object's copy) need nothing
more: with ours folded too, reccmp pairs them like any function, and they get hooked.

  tools/hook.py              build build/hook/xinput1_1.dll
  tools/hook.py --install    also copy it into run/game (see tools/rungame); takes the game
                             lock (tools/gamelock) and only works from the main tree
  tools/hook.py --trace      count calls to each hooked function; the DLL rewrites
                             bhhook-trace.txt next to the exe every 5 s. Calls between
                             hooked functions inside the DLL count too
                             (count_internal_calls; its sites: build/hook/trace-sites.txt)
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
import struct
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


class Image:
    """A linked PE: its bytes, sections and base relocations, by virtual address."""

    def __init__(self, path):
        self.data = d = bytearray(Path(path).read_bytes())
        pe = struct.unpack_from("<I", d, 0x3c)[0]
        opt = pe + 24
        self.base = struct.unpack_from("<I", d, opt + 28)[0]
        self.reloc_dir = struct.unpack_from("<II", d, opt + 96 + 8 * 5)
        o = opt + struct.unpack_from("<H", d, pe + 20)[0]
        self.sections = []  # (name, address, bytes present in the file, file offset, executable)
        for _ in range(struct.unpack_from("<H", d, pe + 6)[0]):
            vsize, rva, rsize, rptr = struct.unpack_from("<IIII", d, o + 8)
            flags = struct.unpack_from("<I", d, o + 36)[0]
            self.sections.append((bytes(d[o:o + 8]).rstrip(b"\0").decode(), self.base + rva,
                                  min(vsize, rsize), rptr, bool(flags & 0x20000000)))
            o += 40

    def off(self, va):
        for _, start, size, rptr, _ in self.sections:
            if start <= va < start + size:
                return rptr + va - start
        return None

    def u32(self, va):
        return struct.unpack_from("<I", self.data, self.off(va))[0]

    def relocs(self):
        """Addresses of the 32-bit absolute addresses the loader would rebase."""
        rva, size = self.reloc_dir
        out, o = set(), self.off(self.base + rva) if size else 0
        end = o + size
        while o < end:
            page, block = struct.unpack_from("<II", self.data, o)
            if not block:
                break
            for (e,) in struct.iter_unpack("<H", self.data[o + 8:o + block]):
                if e >> 12 == 3:
                    out.add(self.base + page + (e & 0xfff))
            o += block
        return out


PADDING = re.compile(r"nop|int3|mov edi, edi|lea (e[a-z]{2}), \[\1(?: \+ 0)?\]|jmp 0x[0-9a-f]+")  # (MSVC pads with jmp $+5 too)


def decode_code(img, relocs, starts):
    """Follow the code of img from every known entry: the map's functions (starts), each
    address a relocated pointer outside the code holds (vtables, EH tables, callback
    tables, the hook table), each address a code immediate holds (push offset handler) and
    each jump table entry. Jump tables sit in .text, so nothing is decoded linearly: a
    table is found through its `jmp [reg*4+table]`, and its entries are the relocated
    dwords from there. Returns (instructions: address -> size, direct branches:
    address -> (mnemonic, target, offset of the rel32 or None), table entry addresses,
    data labels in the code (byte tables of two-level switches), problems)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = [(start, size, rptr) for _, start, size, rptr, x in img.sections if x]

    def in_code(va):
        return any(start <= va < start + size for start, size, _ in code)

    insns, branches, tables, labels, problems = {}, {}, set(), set(), []
    inside = set()  # addresses inside an instruction, past its first byte
    work = [a for a in starts if in_code(a)]
    work += [v for v in (img.u32(r) for r in relocs if not in_code(r)) if in_code(v)]
    data = bytes(img.data)
    while work:
        a = work.pop()
        while a is not None and a not in insns:
            if a in inside or a in tables:
                problems.append(f"{a:#x}: an entry inside another instruction or a jump table")
                break
            if not in_code(a):
                problems.append(f"{a:#x}: code runs out of the section")
                break
            o = img.off(a)
            chunk, a = a, None  # a: where to go on when the chunk ends in mid-run
            for addr, size, mn, ops in md.disasm_lite(data[o:o + 4096], chunk):
                if addr in insns:
                    break
                if addr in inside or any(addr + k in insns or addr + k in tables for k in range(size)):
                    problems.append(f"{addr:#x}: overlaps another instruction or a jump table")
                    break
                insns[addr] = size
                inside.update(range(addr + 1, addr + size))
                if re.fullmatch(r"0x[0-9a-f]+", ops) and (mn[0] == "j" or mn.startswith("loop") or mn == "call"):
                    b0 = data[o + addr - chunk]
                    rel = 1 if b0 in (0xe8, 0xe9) and size == 5 else 2 if b0 == 0x0f and size == 6 else None
                    branches[addr] = (mn, int(ops, 16), rel)
                    work.append(int(ops, 16))
                else:
                    # A relocated address in the instruction that points into the code: a
                    # table when it is the displacement of a memory operand, an entry
                    # point (a handler, a callback) when it is an immediate.
                    for p in range(addr + 1, addr + size - 3):
                        v = img.u32(p) if p in relocs else 0
                        if not in_code(v):
                            continue
                        if not re.search(r"\[[^\]]*%#x[^\]]*\]" % v, ops):
                            work.append(v)
                        elif mn in ("jmp", "call") and "*4" in ops:
                            t = v
                            while t in relocs and t not in tables and in_code(img.u32(t)):
                                tables.add(t)
                                work.append(img.u32(t))
                                t += 4
                        else:
                            labels.add(v)
                if mn in ("jmp", "ret", "retf", "int3", "iretd", "hlt", "ud2"):
                    break
            else:
                # The chunk ran out, or stopped at bytes that aren't an instruction
                # (disasm_lite just ends): the second when a fresh chunk gives nothing.
                a = addr + size if chunk in insns else chunk
                if a == chunk:
                    problems.append(f"{a:#x}: not an instruction")
                    break
    for t in tables:
        if any(t + k in insns or t + k in inside for k in range(4)):
            problems.append(f"{t:#x}: a jump table entry overlaps an instruction")
    for v in labels:
        if v in insns or v in inside:
            problems.append(f"{v:#x}: read as data and run as code")
    return insns, branches, tables, labels, problems


STUB_JMP = 30  # offset of a trace stub's final jmp (see the stub layout in main)


def count_internal_calls(dll, reloc_dll, map_path, display):
    """Send the trace DLL's own calls to hooked functions through their trace stubs.

    The exe's calls reach trace{i} through the patched original, but a call from one of
    our functions to another is linked straight to the callee, so the trace missed every
    call whose caller is hooked too (FPSPlayer::ProcessCharInst under FPSPlayer::Process).
    Here every `call rel32` to the start of a hooked function is retargeted to its stub, and
    so is every `jmp rel32`/`jcc rel32` to one from another function (tail calls), and
    every relocated pointer to one (function pointers in our code and data; found in
    reloc_dll, the same link without /FIXED, whose sections must be the same bytes).
    The stub only changes the arithmetic flags (lock inc and cmp; not DF; eax is saved and
    restored) before jumping on, and no MSVC convention passes anything in flags, so the callee sees the call as
    it was made; registers and the stack, a static's private register convention too,
    pass untouched.

    The sites come from following the code from its entries (decode_code), never from a
    linear pass, and are checked: each is a whole decoded instruction, its old target is
    exactly a hooked function's start, and after patching the code decodes to the same
    instructions with each site on its target's stub."""
    import bisect
    img, rel = Image(dll), Image(reloc_dll)
    for (name, start, size, rptr, _), other in zip(img.sections, rel.sections):
        a, b = img.data[rptr:rptr + size], rel.data[other[3]:other[3] + other[2]]
        # (.rdata differs in the export directory's timestamp)
        if other[:3] != (name, start, size) or (a != b and sum(x != y for x, y in zip(a, b)) > 4):
            sys.exit(f"{reloc_dll.name}: section {name} differs from {dll.name}'s; can't take its relocations")
    relocs = rel.relocs()
    syms, hooks_at = [], None
    for line in open(map_path, encoding="latin-1"):
        m = MAP_LINE.match(line)
        if m and m.group(1) != "0000":
            if m.group(5):
                syms.append((int(m.group(4), 16), m.group(3)))
            if m.group(3) == "_bh_hooks":
                hooks_at = int(m.group(4), 16)
    syms.sort()
    starts = [a for a, _ in syms]

    # The hook table names the stubs; each stub names its function.
    stub_of, stubs, shared = {}, {}, 0  # function -> stub; stub -> function
    while img.u32(hooks_at):
        stub = img.u32(hooks_at + 4)
        o = img.off(stub)
        if (img.data[o:o + 3] != b"\xf0\xff\x05" or img.data[o + 7:o + 14] != b"\x50\x64\xa1\x24\0\0\0"
                or img.data[o + 20:o + 26] != b"\x58\x74\x07\xf0\xff\x05" or img.data[o + STUB_JMP] != 0xe9):
            sys.exit(f"hook table entry {img.u32(hooks_at):#x}: {stub:#x} isn't a trace stub")
        func = (stub + STUB_JMP + 5 + struct.unpack_from("<i", img.data, o + STUB_JMP + 1)[0]) & 0xffffffff
        stubs[stub] = func
        if func in stub_of:
            shared += 1  # two originals on one of our functions: its calls count for the first
        else:
            stub_of[func] = stub
        hooks_at += 8

    insns, branches, tables, labels, problems = decode_code(img, relocs, starts)
    if problems:
        sys.exit("trace: the DLL's code doesn't decode cleanly, so no call is rerouted:\n  " + "\n  ".join(problems[:20]))

    def owner(a):
        i = bisect.bisect_right(starts, a) - 1
        return syms[i] if i >= 0 else (0, "?")

    counts = collections.Counter()
    sites, listing = {}, []  # address of the dword -> (old, new)
    for addr, (mn, target, relo) in sorted(branches.items()):
        if target not in stub_of or addr - STUB_JMP in stubs:  # (a stub's own jump stays)
            continue
        kind = "call" if mn == "call" else "jmp" if mn == "jmp" else "jcc"
        if kind != "call" and owner(addr)[0] == target:
            counts[f"{kind} to its own function's start (a loop, left)"] += 1
            continue
        if relo is None:
            counts[f"short or prefixed {kind} (can't be rerouted)"] += 1
            continue
        counts[kind] += 1
        end = addr + insns[addr]
        sites[addr + relo] = (target - end) & 0xffffffff, (stub_of[target] - end) & 0xffffffff
        listing.append((addr, kind, owner(addr)[1], target))
    for r in sorted(relocs):
        o = img.off(r)
        if o is None:
            continue
        target = img.u32(r)
        if target not in stub_of:
            continue
        if any(start <= r < start + size for _, start, size, _, x in img.sections if x):
            if r in tables or not any(r - k in insns and r - k + insns[r - k] >= r + 4 for k in range(1, 12)):
                counts["pointer in code outside an instruction (left)"] += 1
                continue
            kind = "pointer in code"
        else:
            kind = "pointer in data"
        counts[kind] += 1
        sites[r] = target, stub_of[target]
        listing.append((r, kind, owner(r)[1] if kind == "pointer in code" else "", target))
    for a, (old, new) in sites.items():
        o = img.off(a)
        if struct.unpack_from("<I", img.data, o)[0] != old:
            sys.exit(f"trace: {a:#x} doesn't hold {old:#x}")
        struct.pack_into("<I", img.data, o, new)

    # The patched code must decode to the same instructions, each site now on the stub
    # of its old target.
    insns2, branches2, tables2, _, problems = decode_code(img, relocs, starts)
    if problems or insns2 != insns or tables2 != tables:
        sys.exit("trace: the patched DLL decodes differently; left unpatched\n  " + "\n  ".join(problems[:20]))
    for addr, kind, _, target in listing:
        now = branches2[addr][1] if kind in ("call", "jmp", "jcc") else img.u32(addr)
        if stubs.get(now) != target:
            sys.exit(f"trace: {addr:#x} should reach {target:#x} through its stub, and reaches {now:#x}")
    changed = sum(1 for a, (m, t, _) in branches2.items() if branches[a][1] != t)
    if changed != sum(counts[k] for k in ("call", "jmp", "jcc")):
        sys.exit("trace: a branch outside the sites changed")

    # What the walk never reached: bytes of the code sections in no instruction or table.
    # Padding aside they are byte tables (labels) or code nothing visibly refers to; a
    # call in such code would stay uncounted, so say how many there could be.
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    unseen = unseen_bytes = maybe = total = 0
    for _, start, size, rptr, x in img.sections:
        if not x:
            continue
        total += size
        a = start
        while a < start + size:
            if a in insns:
                a += insns[a]
            elif a in tables:
                a += 4
            else:
                b = a
                while b < start + size and b not in insns and b not in tables:
                    b += 1
                gap = bytes(img.data[rptr + a - start:rptr + b - start])
                dec = list(md.disasm_lite(gap, a))
                pad = sum(s for _, s, mn, ops in dec) == len(gap) and all(
                    PADDING.fullmatch(f"{mn} {ops}".strip()) for _, _, mn, ops in dec)
                if not (pad or not gap.strip(b"\0\xcc") or a in labels):
                    unseen += 1
                    unseen_bytes += len(gap)
                    for k in range(len(gap) - 4):
                        if gap[k] in (0xe8, 0xe9) and (a + k + 5 + struct.unpack_from("<i", gap, k + 1)[0]) & 0xffffffff in stub_of:
                            maybe += 1
                a = b
    Path(dll).write_bytes(img.data)
    with open(OUT / "trace-sites.txt", "w") as f:
        by_addr = {a: n for a, n in syms}
        for addr, kind, caller, target in listing:
            name = by_addr.get(target, "?")
            f.write(f"{addr:#x} {kind}: {display.get(caller, caller)} -> {display.get(name, name)}\n")
    left = "; ".join(f"{n} {k}" for k, n in sorted(counts.items()) if k not in ("call", "jmp", "jcc", "pointer in code", "pointer in data"))
    print(f"trace: {counts['call']} calls, {counts['jmp']} tail jumps and {counts['jcc']} conditional jumps inside the DLL "
          f"now go through the stubs of {len({t for _, _, _, t in listing})} functions, and {counts['pointer in code']} function "
          f"pointers in code and {counts['pointer in data']} in data (build/hook/trace-sites.txt)"
          + (f"; {left}" if left else "")
          + (f"; {shared} hooks share a function with another" if shared else ""))
    print(f"trace: decoded {len(insns)} instructions and {len(tables)} jump table entries, the same after patching; "
          f"{unseen_bytes} of {total} code bytes in {unseen} runs were never reached ({maybe} possible calls to hooked functions in them)")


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
# The C++ allocation operators, by decorated name -> their line in src/library.h: the same heap
# rule as malloc/free (a block from one CRT's heap must go back to the same heap). Added
# 2026-12-06 while chasing a boot failure that turned out to be the trace buffer overflow in
# hookmain.c; no failure of its own was observed. operator delete's marker is a SYMBOL one since
# 2026-12-22 (its line in library.h is the decorated name; see the comment there).
EXE_CXX = {"??2@YAPAXI@Z": "operator new(unsigned int)", "??3@YAXPAX@Z": "??3@YAXPAX@Z",
           "??_V@YAXPAX@Z": "operator delete[]"}


def library_functions(text=False):
    """C name -> original address, from the LIBRARY markers in src/library.h (text=True: the
    whole name line, such as 'operator new(unsigned int)', -> address)."""
    out = {}
    lines = (ROOT / "src" / "library.h").read_text().splitlines()
    for i, line in enumerate(lines):
        m = re.match(r"// LIBRARY: BIONICLE (0x[0-9a-fA-F]+)", line)
        if m and i + 1 < len(lines):
            n = re.match(r"//\s*(.*\S)" if text else r"//\s*(\w+)", lines[i + 1])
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
    report_json = json.load(open(report))
    entries = report_json["data"]
    # Only what tools/progress.py counts (docstring): its build/counted.json, written from this
    # very report, or nothing.
    import progress
    counted, why = progress.read_counted(report_json)
    if why:
        sys.exit(f"{why}: run tools/progress.py --no-write (about 8 minutes) to count the current "
                 f"build, then this again (tools/smoke.py does both)")
    # Also hook functions identical apart from addresses reccmp can't name.
    import offsetmatch
    identical = offsetmatch.find(report)
    publics = parse_map(BUILD / "Bionicle.map")
    by_recomp = {addr: (name, is_func, obj) for name, (addr, is_func, obj) in publics.items()}
    sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(FUNCS))}
    # The fold puts several functions' names at one address (docstring, /OPT:ICF): which
    # objects really define each name, and which marker's file each original address has.
    defined = collections.defaultdict(set)  # symbol -> our objects that define it
    for path in (BUILD / "obj").rglob("*.obj"):
        for _, sym, _, section, _ in coffpatch.symbols(path.read_bytes()):
            if section > 0:
                defined[sym].add(path.name)
    funcs_at = collections.defaultdict(list)  # our address -> the function names there
    for pname, (addr, is_func, _) in publics.items():
        if is_func:
            funcs_at[addr].append(pname)
    marker_objs = collections.defaultdict(set)  # original address -> objects of its markers
    for kind, addr, src, code, func in annotations():
        marker_objs[addr].add(src.with_suffix(".obj").name)

    def decorated_like(shown, n):
        """Whether decorated name n is plainly the function reccmp shows as `shown` (simple
        names only: `f`, `C::f`, `C::C`, `C::~C`, C's deleting destructors, or n itself)."""
        base = re.sub(r"\(.*", "", shown).strip()
        if base == n:
            return True
        m = re.fullmatch(r"(\w+)::(?:~(\w+)|`(scalar|vector) deleting destructor'|(\w+))", base)
        if m:
            cls, dtor, deleting, fn = m.groups()
            if dtor:
                return dtor == cls and n.startswith(f"??1{cls}@@")
            if deleting:
                return n.startswith(f"??_{'G' if deleting == 'scalar' else 'E'}{cls}@@")
            return n.startswith(f"??0{cls}@@" if fn == cls else f"?{fn}@{cls}@@")
        return bool(re.fullmatch(r"\w+", base)) and (n == "_" + base or n.startswith(f"?{base}@@")
                                                     or n.startswith(f"@{base}@"))

    def own_name(orig, recomp, name, obj, shown):
        """The name and object of the function an entry pairs, where the fold put several
        functions' names at our address: a name its marker's object defines (for a marker in a
        header, any name there: all have its code), the one plainly reccmp's for it first."""
        names = funcs_at.get(recomp, [])
        if len(names) < 2:
            return name, obj
        mine = [n for n in names if defined[n] & marker_objs[orig]] or names
        alike = [n for n in mine if decorated_like(shown, n)]
        if alike and name not in alike:
            name = alike[0]
        elif name not in mine:
            name = mine[0]
        if defined[name] & marker_objs[orig]:
            return name, sorted(defined[name] & marker_objs[orig])[0]
        if defined[name] and obj not in defined[name]:
            obj = sorted(defined[name])[0]
        return name, obj

    # Every function the matching build knows: mangled -> (original address, status, object).
    funcs = {}
    display = {}
    also_recomp = []  # our addresses of the --also functions
    uncounted = {}  # name -> report entry: reccmp-matched, left to the exe as progress.py doesn't count it
    for e in entries:
        recomp = int(e["recomp"], 16) if e.get("recomp") else None
        if recomp not in by_recomp:
            continue
        name, is_func, obj = by_recomp[recomp]
        if is_func:
            name, obj = own_name(int(e["address"], 16), recomp, name, obj, e["name"])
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
        if status == "matched" and e["matching"] != 1.0 and int(e["address"], 16) not in counted:
            # Not counted (docstring): reccmp-effective (or offsetmatch-identical), but proven
            # neither by tools/relocsafe.py nor by tools/dfequiv.py. Exact functions are hooked
            # whatever the list says: reccmp's 100% is the same code, and the list leaves out
            # some because of what code they are, not how well they match. progress.py counts game
            # and engine code only, without reccmp's library entries, and 18 hooked exact functions
            # are such entries (2026-12-23: std:: header code for ShaderCompiler's vector and
            # basic_string, the D3DX header's D3DXVECTOR4 constructor, the compiler's `vector
            # constructor iterator'); hooking only listed ones would drop those for no reason.
            status = "partial"
            uncounted[name] = e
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
    # With the scored exe folded, another name there that an object defines (an alias is a
    # weak external or an /alternatename, defined nowhere) is a different function with the
    # same code: the original's address stands for it only when the entry is matched
    # (docstring, /OPT:ICF).
    for n in list(funcs):
        for alias in names_at[publics[n][0]]:
            if alias != n and defined[alias] and funcs[n][1] != "matched":
                continue
            orig_of.setdefault(alias, funcs[n][0])
    # A stub file (src/stubs/0xADDR.*) is one original address: an unannotated function next
    # to the STUB is an alias the original folded into it (creaturedata's empty Creature
    # members in 0x49ef90.cpp beside GUIMaker::ResetBuffer). The names the stub's object
    # defines, not every name the folded map lists under it.
    for pname, (_, is_func, obj) in publics.items():
        for o in sorted(defined[pname] or {obj}):
            m = re.fullmatch(r"(0x[0-9a-f]+)\.obj", o or "")
            if is_func and m:
                orig_of.setdefault(pname, int(m.group(1), 16))
    obj_paths = {p.name: p for p in (BUILD / "obj").rglob("*.obj")}
    # The ones the old rule would have hooked: in our own objects (not the CRT's, which reccmp
    # also scores), patchable, and not hooked through --also after all.
    uncounted = {n: e for n, e in uncounted.items() if funcs[n][1] != "matched" and funcs[n][2] in obj_paths
                 and sizes.get(funcs[n][0], MIN_PATCH) >= MIN_PATCH}
    for e in sorted(uncounted.values(), key=lambda e: int(e["address"], 16)):
        print(f"not hooked: {e['name']} ({e['address']}): effective, but not counted by tools/progress.py")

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
    lib_text = library_functions(text=True)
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
        for k_, (sym, text) in enumerate(sorted(EXE_CXX.items())):
            if sym in referenced:
                if text not in lib_text:
                    sys.exit(f"src/library.h has no LIBRARY marker for {text}")
                changes[sym] = ("unbind", f"_bh_crt_cxx{k_}")
                orig_of[f"_bh_crt_cxx{k_}"] = lib_text[text]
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

    # /OPT:ICF, as the original was linked: identical copies (each object's NuMtxCopy, vfx_sys.c's
    # VuMtxRotateX/Y and debris.c's DebrisMtxRotateX/Y, derived destructors) become one body, so
    # our calls to a copy reach the hooked function's body. The scored exe stayed /OPT:NOICF
    # until it was linked /OPT:ICF too, later on 2026-12-22 (tools/build.py; docs/matching.md,
    # "ICF in the hook DLL only" and "ICF in the scored exe").
    def link(extra, stem="xinput1_1", fixed=True):
        rsp = OUT / "link.rsp"
        rsp.write_text("\n".join(
            ["/nologo", "/DLL"] + ["/FIXED"] * fixed + [f"/BASE:{DLL_BASE:#x}", "/OPT:NOREF", "/OPT:ICF",
             f"/DEF:{winpath(HOOK_SRC / 'xinput1_1.def')}", f"/OUT:{winpath(OUT / f'{stem}.dll')}",
             f"/MAP:{winpath(OUT / f'{stem}.map')}", f'"{winpath(OUT / "hookmain.obj")}"']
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
              "PUBLIC _bh_offmain", f"_bh_offmain DD {max(n_trace, 1)} DUP (0)",
              "PUBLIC _bh_names", "_bh_names LABEL DWORD"]
    lines += [f"    DD OFFSET tname{i}" for i in range(n_trace)]
    for i in range(n_trace):
        text = display.get(hooks[i][1], hooks[i][1]).replace('"', "'")
        lines.append(f'tname{i} DB "{text}", 0')
    lines += ["_DATA ENDS", "", "EXTERN _bh_main_tid:DWORD", "_TEXT SEGMENT"]
    for i, s in enumerate(func_syms):
        lines += [f"PUBLIC {s}", f"{s} PROC", f"    jmp DWORD PTR slot{i}", f"{s} ENDP"]
    # Each stub counts the call, then counts it again in _bh_offmain when it is made on a thread
    # other than the main one (fs:[24h] is the thread id; hookmain.c saves the main thread's at
    # attach): the background loader and the sound workers. The layout is fixed, so that
    # count_internal_calls can find the final jmp at STUB_JMP: lock inc (7), push eax (1),
    # mov eax, fs:[24h] (6, as bytes), cmp eax, [_bh_main_tid] (6), pop eax (1), je short +7 (2,
    # as bytes), lock inc (7), jmp rel32. Only flags change, which no convention passes.
    for i in range(n_trace):
        lines += [f"trace{i} PROC", f"    lock inc DWORD PTR _bh_counts+{4 * i}",
                  "    push eax", "    DB 64h, 0A1h, 24h, 0, 0, 0", "    cmp eax, DWORD PTR _bh_main_tid", "    pop eax",
                  "    DB 74h, 7", f"    lock inc DWORD PTR _bh_offmain+{4 * i}",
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
    if args.trace:
        # The same link again without /FIXED, only for its relocations: they say which
        # dwords are addresses (jump tables in the code, function pointers).
        third = link([OUT / "glue.obj"], stem="xinput1_1.reloc", fixed=False)
        if third.returncode:
            sys.exit(third.stdout)
        count_internal_calls(dll, OUT / "xinput1_1.reloc.dll", OUT / "xinput1_1.map", display)
    print(f"built {dll.relative_to(ROOT)}{' (trace)' if args.trace else ''}: {len(hooks)} hooked functions from "
          f"{len(include)} objects ({unbound} unmatched functions left to the exe); "
          f"{len(data_syms)} globals and {len(func_syms)} functions bound to the exe; "
          f"{len(uncounted)} reccmp-effective functions not hooked as tools/progress.py doesn't count them")
    if args.install:
        game = ROOT / "run" / "game"
        if not game.exists():
            sys.exit("run/game missing; run tools/rungame setup")
        shutil.copy2(dll, game / "xinput1_1.dll")
        print(f"installed to {(game / 'xinput1_1.dll').relative_to(ROOT)}")


if __name__ == "__main__":
    sys.exit(main())
