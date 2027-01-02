#!/usr/bin/env python3
"""Regenerate docs/progress.md from a reccmp run.

Counts against the game + engine code only: every function Ghidra found below
the statically linked CRT or in the engine block linked after it (LATE_ENGINE;
ghidra/export/functions.csv), plus annotated functions Ghidra missed; reccmp's library
entries and their fragments are then left out. Functions are grouped into
original modules through orig/ps2proto/pc_objects.csv when it exists.

  tools/progress.py            run reccmp, rewrite docs/progress.md, print the summary
  tools/progress.py --no-write print only (always, in a worker workspace: docs are the
                               integrator's)
  --list FILE                  also write the counted functions to FILE, and to FILE.relocsafe
                               the reccmp-effective ones tools/relocsafe.py rejects, with why

Every run but --no-equivalent's also writes build/counted.json, a build artefact (worker
workspaces too): the counted functions' original addresses, each with its status (exact or
effective), stamped with the report it counted (report_digest) and the time. tools/hook.py
hooks only functions listed there, and refuses a list stamped from another report (Chris's
decision, 2026-12-23, "Align with the rule").

Effective functions and moved instructions (Chris's decision, 2026-12-22). reccmp's effective
flag excuses an instruction deleted at one place and inserted with the same text at another
when no instruction it moves past writes one of its general registers (relocate_instructions in
reccmp/compare/asm/fixes.py). That is not a dependence check: it let float sums regrouped by a
moved faddp, and loads moved past stores through another pointer, count as matched. A
reccmp-effective function now counts as effective only when tools/relocsafe.py proves it the
same code under a pairing of the two listings' lines: branches and jump targets in place; lines
moved only within their basic block, and every two whose order differs independent on both sides
(registers including EFLAGS, xmm and the x87 stack and status word; memory accesses provably
disjoint: same base and disjoint offsets, frame against static, frame against a pointer before
the frame's address is taken, a push's fresh slot, a read-only constant; a call reads and writes
every register, as this exe passes arguments in any register, and all memory that may be
reached); a block whose only conflicts are on the x87 stack is instead evaluated symbolically in
both orders, with no re-association, and must store the same values and leave the same stack and
status word. Every line whose text differs is a verified compare or commutative swap, or the
original's line with registers renamed consistently (Chris's decision, 2026-12-22, "Consistency
check"): a dataflow over the shared control flow proves each register part read holds the
original's value. Since Chris's decision "Refine, then re-audit" (2026-12-22) what a ret and a
call use is modelled by convention: at a ret the return registers our PDB's declaration gives,
eax for a constructor, what the function's callers read after it returns (both images; a fixpoint
over the call graph, as the original relies on custom conventions for globals too) and the
callee-saved registers, which each side must restore or else must agree; a push that only saves
a callee-saved register is no use of it; an indirect call reads ecx and edx and keeps the
callee-saved registers; commutative operands and a scale-1 base and index match either way
round; registers are tracked by part (al, ah, the upper half). Under Chris's standing rule
(2026-12-22: the check is sound, and what stays unproven stops counting) the later audits'
changes made it stricter where it had been unsound: a callee's restoring pop is no write of the
register (round 5), a conditional jump reads EFLAGS, cmovcc/bsf/bsr/cmpxchg read their
destination, flags left by a call may not be read after it; only a switch's dispatch through a
listed table goes to the table's labels, any other indirect jump is unknown flow, and lines the
walk from the entry cannot reach (exception handlers, catch blocks) are checked too, from an
entry with every register in place (round 6); a function whose address the image holds is its
own entry in the call graph and has eax and edx in its live-out (Chris's decision, 2026-12-23).
Sound because two orders of the same instructions within basic blocks compute the same state
when every pair whose order differs is independent, and a line reading the same values as its
partner computes the same; the assumptions it rests on (C's object model for frames, no red
zone, flags dead across calls, a callee reading only its own arguments, reccmp's listing giving
the function's extent) are in tools/relocsafe.py's docstring and docs/matching.md. A function
the check rejects counts only when tools/dfequiv.py proves it the same code (the existing proven
route below), and else is partial; `--list` writes the rejections and their reasons.

Exact functions and their bytes (unit rs6, 2026-12-31, after the audit aud13b). reccmp's exact
compares the two listings' texts only, and capstone's text hides some prefixes (`f0 f3 31 c0`
prints as `xor eax, eax`, `f3 f2 a5` as `a5`'s `movsd`). A reccmp-exact function counts as exact
only when its code is the original's byte for byte up to relocations (relocsafe.same_bytes: each
paired line the same length and the same bytes outside its displacement and immediate fields,
which hold the addresses reccmp names); else it is partial, unless tools/dfequiv.py proves it,
and `--list` gives it with the line that differs. Every exact function passed when it came in.
(Unit rs7, after the audit aud14b) The compare goes on after a jump or data table, and an address
reccmp shows by a placeholder (`<OFFSETn>`, numbered by first use on each side) must be one place
on both sides: the same offset from the function's start in .text, the same bytes in .rdata, the
same value; neither image has a .reloc section, so "up to relocations" is reccmp's substitution
of an address by a name (the annotations') or a placeholder.

Code that is not written while it runs (unit rs8, the maintainer's decision 168, 2026-12-31). Every
check reads a function's code, and its callees', from the image's bytes (a callee's `ret 4` is read
as `ret 4`), which holds only where no code is written while the game runs. The count checks it:
where either image has an executable section (IMAGE_SCN_CNT_CODE or IMAGE_SCN_MEM_EXECUTE) that is
also writable (IMAGE_SCN_MEM_WRITE), tools/progress.py stops with an error and counts nothing
(writable_code). Code that is not writable cannot be written: a write to it faults, and the checks
assume no fault happens. Both images' .text is read and execute only.
"""
import argparse
import collections
import csv
import datetime
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FUNCS = ROOT / "ghidra" / "export" / "functions.csv"
OBJECTS = ROOT / "orig" / "ps2proto" / "pc_objects.csv"
REPORT = ROOT / "build" / "report.json"
OUT = ROOT / "docs" / "progress.md"
ASSUMED = ROOT / "tools" / "assumed.csv"
COUNTED = ROOT / "build" / "counted.json"
LIBRARY_START = 0x5B4A34  # MSVC CRT and EH funclets (docs/binary-notes.md)
# Engine code the linker placed after the CRT (nugamma.c, nudbgprint.c): from 0x5c4fe0, after
# __strdup (the CRT's last function), to the RtlUnwind import thunk at 0x5c51d8, which precedes the
# EH funclets (docs/binary-notes.md). Counted with the game (approved by Chris, 2026-12-17; see
# docs/roadmap.md, Decisions).
LATE_ENGINE = (0x5C4FE0, 0x5C51D8)


IMAGE_SCN_CNT_CODE, IMAGE_SCN_MEM_EXECUTE, IMAGE_SCN_MEM_WRITE = 0x20, 0x20000000, 0x80000000


def writable_code(img):
    """(unit rs8, decision 168) The sections of the image img (offsetmatch.Image) that hold code (IMAGE_SCN_CNT_CODE or
    IMAGE_SCN_MEM_EXECUTE) and are writable (IMAGE_SCN_MEM_WRITE), by name. Every check reads the code from the image's
    bytes (a callee's `ret 4` stays `ret 4`): sound only where no code is written while it runs, which the maintainer
    accepted on the condition that the counting checks it. Code that is not writable cannot be written (a write to it
    faults, and the checks assume no fault), so main() refuses to count where this is not empty in either image."""
    return [name for name, _, _, ch in img.sections
            if ch & (IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE) and ch & IMAGE_SCN_MEM_WRITE]


def in_game(a):
    """Game and engine code: below the CRT, or the engine block linked after it."""
    return a < LIBRARY_START or LATE_ENGINE[0] <= a < LATE_ENGINE[1]


def region_end(a):
    """The end of the code region holding a, which bounds the size of a function Ghidra missed."""
    return LIBRARY_START if a < LIBRARY_START else LATE_ENGINE[1]


def report_digest(report):
    """build/counted.json's stamp for a reccmp report (its parsed JSON): the sha256 of the report
    without its `timestamp`, in canonical form. reccmp stamps each run with the time, the only
    thing two runs on one build differ in, and tools/hook.py reruns reccmp before it reads the list."""
    rest = {k: v for k, v in report.items() if k != "timestamp"}
    return hashlib.sha256(json.dumps(rest, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def read_counted(report, path=COUNTED):
    """(counted, problem): build/counted.json's {original address: "exact" or "effective"} and None
    when it was written from this report (parsed JSON), else None and what is wrong with it."""
    try:
        data = json.loads(Path(path).read_text())
        stamp, functions = data["report_sha256"], data["functions"]
    except FileNotFoundError:
        return None, f"{path} is missing"
    except (ValueError, KeyError, TypeError) as e:
        return None, f"{path} is unreadable ({e!r})"
    if stamp != report_digest(report):
        return None, (f"{path} (written {data.get('written')}) counts another build/report.json "
                      f"than the current one")
    return {int(a, 16): s for a, s in functions.items()}, None


def module_of(obj):
    """'nu2api.bionicleps2/nucore/nufile.o' -> 'nu2api/nucore'; 'Bionicle.ps2/x.o' -> 'Bionicle'."""
    if not obj or "|" in obj:
        return "(unplaced)"
    parts = obj.split("/")
    project = parts[0].split(".")[0]
    return "/".join([project] + parts[1:-1][:1]) if len(parts) > 2 else project


def read_assumed():
    """tools/assumed.csv (address,kind,reason) -> ({address: reason} excluded, {address: reason} assumed).
    exclude: not counted, whatever reccmp says (a known stand-in). assumed: counted, but listed on its
    own line: it rests on a declaration the audit judges probable but could not prove."""
    exclude, assumed = {}, {}
    if ASSUMED.exists():
        for row in csv.DictReader(open(ASSUMED)):
            target = {"exclude": exclude, "assumed": assumed}[row["kind"].strip()]
            target[int(row["address"], 16)] = row["reason"]
    return exclude, assumed


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--no-write", action="store_true")
    ap.add_argument("--list", metavar="FILE", help="write the counted functions (address, size, status) to FILE")
    ap.add_argument("--no-equivalent", action="store_true",
                    help="skip the tools/dfequiv.py proofs (about 40 s): a quick look only, the counts then "
                         "miss its effective matches, so nothing is written")
    args = ap.parse_args()
    if args.no_equivalent:
        args.no_write = True
    sys.path.insert(0, str(ROOT / "tools"))
    import workspace
    if not args.no_write and (workspace.info(ROOT) or {}).get("role") == "worker":
        print("worker workspace: not writing docs/progress.md")
        args.no_write = True

    funcs = {}
    for row in csv.DictReader(open(FUNCS)):
        a = int(row["address"], 16)
        if in_game(a):  # thunks too: single-jump functions such as NuLstAlloc
            funcs[a] = int(row["size"])
    placed = {}
    if OBJECTS.exists():
        for row in csv.DictReader(open(OBJECTS)):
            if row["status"] in ("named", "inside"):
                placed[int(row["pc_address"], 16)] = row["object"]

    subprocess.run([str(ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE", "--silent",
                    "--json", str(REPORT)], check=True, capture_output=True)
    report = json.loads(REPORT.read_bytes())
    entries = report["data"]
    stamp = report_digest(report)
    # Functions Ghidra missed (small callbacks reached only through tables, statics after
    # data) that we've annotated: none fall inside a function Ghidra found, so each one is
    # added with the bytes up to the next known function start or the end of its region, less trailing int3/nop
    # alignment padding.
    import offsetmatch
    orig = offsetmatch.Image(offsetmatch.ORIG)
    # (unit rs8, decision 168) no code is written while it runs: checked, in both images, before anything counts
    for path, img in ((offsetmatch.ORIG, orig), (offsetmatch.RECOMP, offsetmatch.Image(offsetmatch.RECOMP))):
        bad = writable_code(img)
        if bad:
            sys.exit(f"tools/progress.py: {path} has writable code ({', '.join(bad)}): every check reads the code from "
                     f"the image's bytes, which holds only where no code is written while it runs (decision 168): "
                     f"refusing to count")
    starts = sorted(set(funcs) | {int(e["address"], 16) for e in entries
                                  if in_game(int(e["address"], 16))})
    for i, a in enumerate(starts):
        if a not in funcs:
            size = min(starts[i + 1] if i + 1 < len(starts) else region_end(a), region_end(a)) - a
            code = orig.read(a, size)
            funcs[a] = len(code.rstrip(b"\xcc\x90")) or size
    # Identical code that reccmp scores below 100% because it can't name an address
    # (tools/offsetmatch.py) counts as effective.
    import offsetmatch
    identical = offsetmatch.find(REPORT)
    import pushdiff
    import relocsafe
    relocs = relocsafe.Checker()
    reloc_rejected = {}  # reccmp-effective functions relocsafe does not prove the same code: the reasons
    status = {}
    for e in entries:
        a = int(e["address"], 16)
        if a not in funcs:
            continue
        if e.get("stub"):
            status[a] = "stub"
        elif e["matching"] == 1.0:
            # reccmp's exact compares texts only, and capstone's text hides some prefixes (unit rs6, after the
            # audit aud13b): an exact function counts as exact only when its bytes are the original's up to
            # relocations (relocsafe.Checker.exact_bytes); if not, it is partial unless tools/dfequiv.py proves it
            why = relocs.exact_bytes(a)
            if why is None:
                status[a] = "exact"
            else:
                status[a] = "partial"
                reloc_rejected[a] = [f"reccmp-exact, but not the original's bytes: {why}"]
        elif e["address"] in identical:
            status[a] = "effective"
        elif e.get("effective") and not pushdiff.permuted_arguments(e):
            # reccmp's effective match accepts relocated pushes; a call with its constant
            # arguments in another order behaves differently, so it doesn't count
            # (tools/pushdiff.py, approved by Chris on 2026-11-28). Every line it accepts as
            # relocated must move only past instructions it is independent of
            # (tools/relocsafe.py, Chris's decision of 2026-12-22); if not, the function is
            # partial unless tools/dfequiv.py proves it below.
            v = relocs.verdict(a, e.get("effective"))
            if v.safe:
                status[a] = "effective"
            else:
                status[a] = "partial"
                reloc_rejected[a] = v.rejects + v.problems
        else:
            status[a] = "partial"
    # Header statics folded by the original's linker, which reccmp drops from the report
    # when several objects hold a copy (tools/offsetmatch.py).
    for addr, info in identical.items():
        a = int(addr, 16)
        if info.get("folded") and a in funcs and a not in status:
            status[a] = "effective"

    # Ghidra-split fragments: a Ghidra entry with no report entry of its own, lying wholly
    # inside the original range reccmp compared for a function we count (the original from its
    # start over the length of our function, which reccmp reads and scored as matched), is
    # part of that function's code.
    ours = offsetmatch.Image(offsetmatch.RECOMP)
    # `$`-prefixed symbols (catch-block labels such as $L63598, __ehhandler$...) are inside a
    # function, not the start of the next one: skip them when sizing ours.
    code_syms = sorted({int(m.group(2), 16) for m in map(offsetmatch.MAP_LINE.match,
                        open(offsetmatch.MAP, encoding="latin-1")) if m and not m.group(1).startswith("$")})
    counted = sorted((int(e["address"], 16), int(e["recomp"], 16)) for e in entries
                     if int(e["address"], 16) in funcs and status.get(int(e["address"], 16)) in ("exact", "effective")
                     and e.get("recomp") and not e.get("stub"))
    import bisect
    fragments = []
    for a in sorted(funcs):
        if a in status:
            continue
        i = bisect.bisect_right([c[0] for c in counted], a) - 1
        if i < 0:
            continue
        o, r = counted[i]
        j = bisect.bisect_right(code_syms, r)
        end = code_syms[j] if j < len(code_syms) else r
        our_size = len(ours.read(r, end - r).rstrip(b"\xcc"))
        if a + funcs[a] <= o + our_size:
            status[a] = "effective"
            fragments.append((a, funcs[a], o))
    # Partial functions tools/dfequiv.py proves to behave the same. Counted as effective when the
    # code is also the same (dfequiv.same_code: only order, naming and register/x87 copies
    # differ): the second audit's recommendation, 2026-12-03, after two Fable audits, a game run
    # with the proven set hooked and a sound slot-renaming rule. Proven functions whose
    # instruction forms differ (a folded load, `inc mem`, `lea` for `mov+add`) are reported
    # beside the counts, not counted. Also counted, on their own line, since the 2026-12-04 audit
    # of the product graph: functions whose code is the same up to block layout and branch sense
    # (dfequiv.same_code_layout); a tail merged or duplicated differently, which changes the code
    # size, is not.
    equivalent = set()
    proven_same = set()
    proven_layout = set()  # of proven_same: the same code up to block layout and branch sense
    if not args.no_equivalent:
        import dfequiv
        ctx = dfequiv.Ctx()
        for a, s in list(status.items()):
            if s == "partial":
                try:
                    ok, _why = dfequiv.check(ctx, a)
                    same = ok and dfequiv.same_code(ctx, a)
                    layout = ok and not same and dfequiv.same_code_layout(ctx, a)
                except Exception:
                    ok = same = layout = False
                if same or layout:
                    status[a] = "effective"
                    proven_same.add(a)
                if layout:
                    proven_layout.add(a)
                elif ok and not same:
                    equivalent.add(a)
    # reccmp's library entries (`// LIBRARY:` markers: the linker's import thunks and standard-library
    # header code) are not the project's source, so they leave both totals, with the Ghidra fragments
    # found inside them (approved by Chris, 2026-12-17; docs/roadmap.md, Decisions). They leave only
    # here, after the status pass (which skips addresses not in funcs) has given them a status and the
    # fragment pass has assigned their fragments to them. A removed entry that is neither an import
    # thunk (`jmp [mem]`, FF 25) nor named std:: is reported, in case a marker is on project code.
    names = {int(e["address"], 16): e["name"] for e in entries}
    library_entries = {int(e["address"], 16) for e in entries if e.get("library") and int(e["address"], 16) in funcs}
    library_fragments = {a for a, n, o in fragments if o in library_entries}
    library = library_entries | library_fragments
    library_bytes = sum(funcs[a] for a in library)
    # Library entries of other kinds that Chris approved (2026-12-17): the D3DX SDK header's inline
    # D3DXVECTOR4 constructors and the compiler's `vector constructor iterator'. Only the warning skips them.
    approved_library = {0x401090, 0x558E40, 0x585960}
    for a in sorted(library_entries):
        if orig.read(a, 2) != b"\xff\x25" and "std::" not in names.get(a, "") and a not in approved_library:
            print(f"warning: library entry {a:#x} {names.get(a)} is neither an import thunk nor std:: code")
    for a in library:
        funcs.pop(a, None)
        status.pop(a, None)
    fragments = [f for f in fragments if f[0] not in library]
    for proven in (equivalent, proven_same, proven_layout):
        proven -= library
    for a in library:
        reloc_rejected.pop(a, None)
    if args.list:
        with open(args.list + ".fragments", "w") as f:
            for a, n, o in fragments:
                f.write(f"{a:#x} {n} inside {o:#x}\n")
        with open(args.list + ".relocsafe", "w") as f:
            for a in sorted(reloc_rejected):
                proof = (" (dfequiv: same code up to block layout)" if a in proven_layout
                         else " (dfequiv: same code)" if a in proven_same else "")
                f.write(f"{a:#x} {names.get(a)}: {status.get(a)}{proof}\n")
                for why in reloc_rejected[a]:
                    f.write(f"    {why}\n")
    excluded, assumed = read_assumed()
    for a in excluded:
        if status.get(a) in ("exact", "effective"):
            status[a] = "partial"
    done = {a for a, s in status.items() if s in ("exact", "effective")}
    assumed_done = sorted(a for a in assumed if a in done)
    if args.list:
        with open(args.list, "w") as f:
            for a in sorted(done):
                f.write(f"{a:#x} {funcs[a]} {status[a]}\n")
    if not args.no_equivalent:
        # What tools/hook.py may hook (module docstring). Not after --no-equivalent: its count
        # misses dfequiv's proofs. Written whole, then renamed, so a reader never sees half of it.
        tmp = COUNTED.with_name(COUNTED.name + ".tmp")
        tmp.write_text(json.dumps({
            "report": str(REPORT.relative_to(ROOT)), "report_sha256": stamp,
            "report_timestamp": report.get("timestamp"),
            "written": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
            "count": len(done), "functions": {f"{a:#x}": status[a] for a in sorted(done)}}, indent=0) + "\n")
        tmp.replace(COUNTED)
    total_bytes = sum(funcs.values())
    done_bytes = sum(funcs[a] for a in done)
    counts = collections.Counter(status.values())

    modules = collections.defaultdict(lambda: [0, 0, 0, 0])  # funcs, bytes, done funcs, done bytes
    for a, size in funcs.items():
        m = modules[module_of(placed.get(a))]
        m[0] += 1
        m[1] += size
        if a in done:
            m[2] += 1
            m[3] += size

    today = datetime.date.today().isoformat()
    summary = (f"{len(done)}/{len(funcs)} functions ({100 * len(done) / len(funcs):.2f}%), "
               f"{done_bytes}/{total_bytes} bytes ({100 * done_bytes / total_bytes:.2f}%)")
    print(summary)
    if not args.no_equivalent:
        eq_bytes = sum(funcs[a] for a in equivalent)
        print(f"of the effective: {len(proven_same)} proven the same code by tools/dfequiv.py "
              f"({sum(funcs[a] for a in proven_same)} bytes; {len(proven_layout)} of them up to block "
              f"layout and branch sense); proven equivalent with different "
              f"instruction forms, not counted: {len(equivalent)} ({eq_bytes} bytes)")
    rescued = sorted(a for a in reloc_rejected if a in proven_same)
    print(f"reccmp-effective that tools/relocsafe.py does not prove the same code: {len(reloc_rejected)}; "
          f"of them proven the same code by tools/dfequiv.py and counted: {len(rescued)}"
          + (" (dfequiv skipped: --no-equivalent)" if args.no_equivalent else ""))
    print(f"left out as library code: {len(library_entries)} reccmp library entries and "
          f"{len(library_fragments)} fragments inside them ({library_bytes} bytes)")
    if assumed_done or excluded:
        print(f"{len(assumed_done)} counted on an assumed declaration "
              f"({', '.join(f'{a:#x}' for a in assumed_done)}; tools/assumed.csv)"
              + (f"; {len(excluded)} excluded from the count" if excluded else ""))
    if args.no_write:
        return

    history = []
    if OUT.exists():
        text = OUT.read_text()
        if "## History" in text:
            history = [l for l in text.split("## History", 1)[1].splitlines() if l.startswith("| 20")]
    row = (f"| {today} | {counts['exact']} | {counts['effective']} | {counts['partial']} | "
           f"{100 * done_bytes / total_bytes:.2f}% |")
    if history and history[-1].split("|")[1].strip() == today:
        history[-1] = row
    elif not history or history[-1].split("|")[2:] != row.split("|")[2:]:
        history.append(row)

    lines = [
        "# Progress",
        "",
        "Generated by `tools/progress.py`; don't edit by hand (the history table is kept).",
        "",
        f"**Matched: {summary}** of game + engine code.",
        "",
        "| | Functions |",
        "|---|---:|",
        f"| exact (100%) | {counts['exact']} |",
        f"| effective (same code; register/ordering differences, or addresses reccmp can't name) | {counts['effective']} |",
        f"| of which proven the same code reordered or renamed (`tools/dfequiv.py`) | {len(proven_same)} |",
        f"| of those, the same code up to block layout and branch sense (`dfequiv.same_code_layout`) | {len(proven_layout)} |",
        f"| partial (in progress) | {counts['partial']} |",
        f"| of which proven equivalent with different instruction forms (`tools/dfequiv.py`; not counted) | {len(equivalent)} |",
        f"| of the matched, counted on an assumed declaration (`tools/assumed.csv`) | {len(assumed_done)} |",
        f"| stubs | {counts['stub']} |",
        f"| total, game + engine | {len(funcs)} |",
        "",
        "Counted on an assumed declaration: " + ("; ".join(f"`{a:#x}` {assumed[a]}" for a in assumed_done) or "none")
        + ". Excluded by hand (`kind=exclude`): " + (", ".join(f"`{a:#x}`" for a in sorted(excluded)) or "none") + ".",
        "",
        "Excludes the statically linked MSVC CRT (from `0x5b4a34`), the EH funclets and the compiler-generated static initialisers and atexit destructors after it, but counts the engine code linked after the CRT (`0x5c4fe0`-`0x5c51d8`: nugamma.c, nudbgprint.c). Also excludes reccmp's library entries (`// LIBRARY:` markers: import thunks, standard-library and D3DX header code, and the compiler's vector constructor iterator) and the Ghidra fragments inside them: " + f"{len(library_entries)} entries and {len(library_fragments)} fragments, {library_bytes} bytes.",
        "",
        "## By module",
        "",
        "Modules come from the PS2 prototype's source tree (`docs/ps2-prototype.md`);",
        "`(unplaced)` is code not yet assigned to an original file.",
        "",
        "| Module | Functions | Matched | Bytes matched |",
        "|---|---:|---:|---:|",
    ]
    for name, (n, b, dn, db) in sorted(modules.items(), key=lambda kv: (-kv[1][2], -kv[1][0])):
        lines.append(f"| `{name}` | {n} | {dn} | {100 * db / b:.1f}% |")
    lines += ["", "## History", "", "Rows before 2026-12-17 count reccmp's library entries (about 35 functions) and leave out the",
              "engine code linked after the CRT (8 functions); later rows the reverse.", "",
              "| Date | Exact | Effective | Partial | Bytes |", "|---|---:|---:|---:|---:|"]
    lines += history
    OUT.write_text("\n".join(lines) + "\n")
    print(f"wrote {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    sys.exit(main())
