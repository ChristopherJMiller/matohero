#!/usr/bin/env python3
"""Apply the best bodies a `tools/permute.py --list` batch found.

  tools/permapply.py WORKSPACE [--min-gain 0.0001]    list the batch's gains (dry run)
  tools/permapply.py WORKSPACE --apply                 write them into this tree's src

WORKSPACE is the batch's tree (e.g. ../BiHeroes-worktrees/permbatch): its
build/scratch/permute-results.txt lists address, name, before, best and the body file. Each
function whose best beats its baseline has its body (between the braces after its
`// FUNCTION:` marker) replaced by the batch's. The batch scored against its own tree, so
build and run reccmp/regress here afterwards: a function whose source changed since the
batch's build may score differently (revert any that regress). A function whose body in this
tree differs from the batch tree's (changed here since the batch started) is skipped, so a later
fix isn't undone; one already equal to the batch's best is left alone."""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REVIEW_MOVES = {"cache-read", "inline-local", "bracket-sum"}
# Held back (not applied without --allow-held): MSVC 7.1 picks a float sum's grouping from the
# surrounding code, and bracket-sum's gains came from scheduling: in MtxMul4 and ProcessLocatorLOS
# (2026-11-29) the variant broke a grouping that already matched the original's. Apply one only
# after checking each changed sum's faddp order in the original against the old build's.
HELD_MOVES = {"bracket-sum"}


def gains(ws, min_gain):
    out = []
    for line in (ws / "build" / "scratch" / "permute-results.txt").read_text().splitlines():
        m = re.match(r"^(0x[0-9a-f]+) (.+) ([\d.]+) ([\d.]+) (\S+) \(\d+ variants\)(?: moves (\S+))?$", line)
        if m and float(m.group(4)) - float(m.group(3)) >= min_gain:
            out.append((m.group(1), m.group(2), float(m.group(3)), float(m.group(4)), ws / m.group(5),
                        m.group(6) or ""))
    return out


def current_body(root, addr):
    """The body (between the braces) of the function marked addr under root/src, or None."""
    marker = f"// FUNCTION: BIONICLE {addr}"
    for f in (root / "src").rglob("*"):
        if f.suffix in (".c", ".cpp", ".h"):
            t = f.read_text(errors="replace")
            if marker in t:
                o = t.index("{", t.index(marker))
                depth, i = 0, o
                while True:
                    if t[i] == "{":
                        depth += 1
                    elif t[i] == "}":
                        depth -= 1
                        if depth == 0:
                            return t[o + 1:i]
                    i += 1
    return None


def replace_body(addr, body):
    marker = f"// FUNCTION: BIONICLE {addr}"
    hits = [f for f in (ROOT / "src").rglob("*") if f.suffix in (".c", ".cpp", ".h")
            and marker in f.read_text(errors="replace")]
    if len(hits) != 1:
        return f"{len(hits)} definitions"
    f = hits[0]
    t = f.read_text()
    o = t.index("{", t.index(marker))
    depth, i = 0, o
    while True:
        if t[i] == "{":
            depth += 1
        elif t[i] == "}":
            depth -= 1
            if depth == 0:
                break
        i += 1
    f.write_text(t[:o + 1] + body.rstrip("\n") + "\n" + t[i:])
    return str(f.relative_to(ROOT))


def plan(ws, min_gain=0.0001):
    """One dict per gain in the batch's results: addr, name, before, best, body (Path), moves,
    review (moves needing a diff read), held (held moves) and status: "apply", "applied" (this
    tree's body already equals the best) or "changed" (changed here since the batch started)."""
    out = []
    for addr, name, before, best, body, moves in gains(ws, min_gain):
        new, cur = body.read_text(), current_body(ROOT, addr)
        names = set(moves.split("+")) if moves else set()
        status = ("applied" if cur is not None and cur.strip() == new.strip()
                  else "changed" if cur != current_body(ws, addr) else "apply")
        out.append(dict(addr=addr, name=name, before=before, best=best, body=body, moves=moves,
                        review=sorted(names & REVIEW_MOVES), held=sorted(names & HELD_MOVES), status=status))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("workspace", type=Path)
    ap.add_argument("--apply", action="store_true")
    ap.add_argument("--min-gain", type=float, default=0.0001)
    ap.add_argument("--allow-held", action="store_true",
                    help="also apply variants using a held move (read their diffs first)")
    args = ap.parse_args()
    ws = args.workspace.resolve()
    for g in plan(ws, args.min_gain):
        addr, name, before, best, moves = g["addr"], g["name"], g["before"], g["best"], g["moves"]
        if g["status"] == "applied":
            continue
        if g["status"] == "changed":
            print(f"{addr} {name} skipped: changed here since the batch started")
            continue
        # Moves whose safety depends on types or float rounding the text can't show: read the
        # diff before keeping such a variant.
        review, held = g["review"], g["held"]
        if held and not args.allow_held:
            print(f"{addr} {name} {before:.4f} -> {best:.4f} held ({', '.join(held)}: compare "
                  "tools/fgroup.py before and after the variant, then --allow-held; "
                  "tools/permbatch.py does it)")
            continue
        where = replace_body(addr, g["body"].read_text()) if args.apply else "(dry run)"
        note = f"  moves {moves}" + (f"  REVIEW ({', '.join(review)})" if review else "") if moves else ""
        print(f"{addr} {name} {before:.4f} -> {best:.4f} {where}{note}")

if __name__ == "__main__":
    sys.exit(main())
