#!/usr/bin/env python3
"""Check that the one instruction table covers the code: every instruction form both images contain.

  tools/insn_table_check.py [--report FILE] [--orig EXE] [--ours EXE] [--list FILE]

tools/relocsafe.py's TABLE_ROWS is the one table of instruction effects both behaviour checks read (relocsafe's frame
walk and offsetmatch's walk: each operand read and written, whole or in part, the implicit ones, the flags, the x87 and
xmm state, the flow; docs/matching.md, "Behaviour equivalence", round 12). An instruction with no row is refused by
both walks, so a form the code contains that has no row costs whatever reaches it, and a row the code never uses is a
row no function of the report rests on. This command walks every function of the reccmp report (build/report.json) in
each image (orig/Bionicle.exe, build/Bionicle.exe) from its start, as the walks read code (relocsafe.image_insn: the
table's decoding; relocsafe.image_succ: a fall, a jump's target, both ways of a conditional jump, a call's return and
its direct target; a switch's dispatch by its guard, or where no guard is found by the dwords of its table in the
function's own code, table_dwords, which for a listing only adds code), and sorts each instruction by its form:
(mnemonic, operand kinds, prefix bytes).

  ROW       the form is on a row of the table
  REFUSED   the form has a row but decode() refuses this use of it by design (a store to fs:[0], an SEH
            registration; a gs: override; a string instruction through fs:): listed, not a failure
  NOROW     no row: decode() makes it a barrier with unknown flow (a form the table does not list, a prefix its row
            does not allow, an instruction capstone cannot decode)

Prints one summary line per image, the REFUSED and NOROW forms (each with its count and one example: image,
address, text); --list FILE writes every form (ROW ones too) to FILE. Exit status: 0 when no form lacks a row, 1
when one does, 2 when the check cannot run (a missing report or image). Run it in the dev shell (capstone). Unit rs16
(2027-01-02) made it from unit rs15's scan (its 373 forms on a row, the SEH registration the one refused)."""
import argparse
import collections
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))


def functions(report, key):
    """The starts of the report's functions in one image (key "address": the original's, "recomp": ours)."""
    data = json.loads(Path(report).read_text())["data"]
    return sorted({int(e[key], 16) for e in data if e.get(key) and e.get("type") == 1})


def scan(name, path, starts, forms, refused, norow):
    """Walk the image at path (name: orig or ours) from each start; count each instruction's form into forms, refused
    or norow (Tally: a count per form and its first example). Returns the number of instructions read."""
    import offsetmatch as om
    import relocsafe as rs
    img = om.Image(path)
    read = img.read
    seen = set()
    for s0 in starts:
        succ, work = rs.image_succ(read, s0), [s0]
        while work:
            a = work.pop()
            if a in seen:
                continue
            seen.add(a)
            ins = rs.image_insn(read, a)[0]
            if ins is None:
                norow.add(("(undecodable)", None, ""), (name, a, "capstone decodes nothing here"))
                continue
            w = rs._walk_insn(ins, read)  # (frame_walk's view: an SSE instruction with its registers and memory)
            row = w.enc[1] if w.enc else None
            form = w.enc[2] if w.enc else None
            pfx = w.enc[0].hex() if w.enc else ""
            example = (name, a, w.text)
            if row is None:
                norow.add((w.mnemonic, w.why_barrier or "no row", pfx), example)
            elif w.flow == "unknown":
                refused.add((w.mnemonic, w.why_barrier, pfx), example)
            else:
                forms.add((w.mnemonic, form, pfx), example)
            try:
                nx = succ(a, ins)
            except (KeyError, IndexError, ValueError):
                nx = None
            if nx is None and ins.flow == "jmp" and not ins.targets:
                nx = rs.table_dwords(read, s0, ins.text)  # (no guard found: the table's dwords, code only added)
            work.extend(t for t in nx or () if t not in seen)
            if ins.call and ins.targets:
                work.append(ins.targets[0])
    return len(seen)


class Tally:
    def __init__(self):
        self.count, self.example = collections.Counter(), {}

    def add(self, key, example):
        self.count[key] += 1
        self.example.setdefault(key, example)

    def lines(self, tag):
        for key, n in sorted(self.count.items(), key=lambda kv: (str(kv[0][0]), str(kv[0][1]), kv[0][2])):
            side, a, text = self.example[key]
            form = " ".join(key[1]) if isinstance(key[1], tuple) else key[1]
            yield f"{tag} {n} {key[0]} [{form}] {key[2] or '-'}  e.g. {side} {a:#x} `{text}`"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], epilog=__doc__.split("\n\n", 1)[1],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--report", default=str(ROOT / "build" / "report.json"), help="the reccmp report (its functions)")
    ap.add_argument("--orig", default=str(ROOT / "orig" / "Bionicle.exe"), help="the original exe")
    ap.add_argument("--ours", default=str(ROOT / "build" / "Bionicle.exe"), help="our exe")
    ap.add_argument("--list", metavar="FILE", help="also write every form, ROW ones too, to FILE")
    args = ap.parse_args()
    for p in (args.report, args.orig, args.ours):
        if not Path(p).exists():
            print(f"insn_table_check.py: {p} missing", file=sys.stderr)
            return 2
    forms, refused, norow = Tally(), Tally(), Tally()
    for name, path, key in (("orig", args.orig, "address"), ("ours", args.ours, "recomp")):
        n = scan(name, path, functions(args.report, key), forms, refused, norow)
        print(f"{name}: {n} instructions read")
    print(f"{len(forms.count)} forms on a row, {len(refused.count)} refused by design, {len(norow.count)} with no row")
    for line in list(refused.lines("REFUSED")) + list(norow.lines("NOROW")):
        print(line)
    if args.list:
        Path(args.list).write_text("\n".join(list(forms.lines("ROW")) + list(refused.lines("REFUSED"))
                                             + list(norow.lines("NOROW"))) + "\n")
    return 1 if norow.count else 0


if __name__ == "__main__":
    sys.exit(main())
