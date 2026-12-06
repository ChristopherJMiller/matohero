#!/usr/bin/env python3
"""Search source variants of one function for a closer match to the original.

  tools/permute.py NuVecRotateX            report the best variant found
  tools/permute.py Cls::Method             a class member, constructor or destructor
  tools/permute.py 0x56d8f0                by the marker's address (static functions)
  tools/permute.py NuVecRotateX --apply    also write it into the source file
  tools/permute.py NuVecRotateX --try f    score hand-written bodies from file f instead
                                           (bodies between the braces, separated by
                                           lines of ----)
  tools/permute.py --list FILE [--seed S]  batch: each address in FILE (one per line, the
                                           rest of the line ignored, # comments) in turn,
                                           on an adaptive budget (below); writes
                                           build/scratch/permute-results.txt and the best
                                           bodies to build/scratch/permute-best/<addr>.txt;
                                           src is not touched
  tools/permute.py --list FILE --minutes N  the same with a fixed N minutes per function

Batch budget (an audit of 1,421 runs: gains come early, and 80% of the variants went to runs
that found nothing):
  * default, adaptive: a function stops when nothing better has turned up for --patience seconds
    (90) AND at least --min-variants (100) variants were tried since the last improvement; while it
    keeps improving it runs on, up to --max-minutes (8);
  * --minutes N (without --patience/--min-variants/--max-minutes) is the old fixed budget;
  * --max-score X (0.93): functions whose baseline is at X or above are skipped (hit rate is 0/50
    at 97%+, 4% at 93-97%); pass --max-score 1 to search everything;
  * --skip-searched FILE...: skip functions already listed in earlier results files (e.g.
    ../BiHeroes-worktrees/*/build/scratch/permute-results.txt). A results file inside a workspace
    tree lets the check compare bodies: a function whose body in this tree differs from that
    workspace's (changed since) is searched again; without the tree, or when the result line
    has no such body, the address alone decides.
Each function's line in the results is followed by `# ADDR stop=REASON variants=N
since-improvement=M first=F last=L seconds=T` (REASON: patience, max-time, fixed-time, exact,
exhausted); permapply ignores `#` lines. Skipped functions get `ADDR skipped: ...` lines.

Needs build/Bionicle.exe, .pdb, .map and build/obj up to date (tools/build.py): the score of
a variant is what reccmp would give it. Run it under a memory cap, e.g. (ulimit -v 6000000).

How a variant is scored (tools/permscore.py): the variant's translation unit is compiled the
way the build does (one cl run per batch of variants), the function cut out of the object,
its relocations resolved to the addresses the linked exe has for the same symbols, and the
result compared with the original by reccmp's own ParseAsm, name lookup, SequenceMatcher and
effective-match code. For the unmodified source the score equals the report's `matching`.
The ranking is (effective match, ratio, instructions already in place).

Moves (tools/permmoves.py; conservative, skipped where safety can't be told from the text):
  * flip the operands of one product `a * b`, or a comparison `a < b` <-> `b > a`;
  * swap two adjacent independent statements or declarations;
  * swap the arms of an if/else (condition negated);
  * `if (c) x = a; else x = b;` <-> `x = c ? a : b;`;
  * split / join a declaration's initialiser; move a declaration to the top of its block
    or (C++) to its first use;
  * `x += e` <-> `x = x + e` for scalars; reorder the terms of a sum of products.
Search: batches of random one- or two-move neighbours; the best is taken even on a tie, to
cross plateaus; after a few rounds without a new best it restarts near the best.
"""
import argparse
import difflib
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build  # noqa: E402
import permmoves  # noqa: E402

MOVE_SECONDS = 5  # one move generator on one body; the slowest real one takes well under a second


class MoveTimeout(Exception):
    pass


class move_time_limit:
    """Raise MoveTimeout if the block runs longer than `seconds` (main thread only; elsewhere a no-op)."""

    def __init__(self, seconds):
        self.seconds = seconds
        self.on = False

    def __enter__(self):
        import signal
        import threading
        if threading.current_thread() is threading.main_thread() and hasattr(signal, "setitimer"):
            def fire(*_):
                raise MoveTimeout()
            self.old = signal.signal(signal.SIGALRM, fire)
            signal.setitimer(signal.ITIMER_REAL, self.seconds)
            self.on = True
        return self

    def __exit__(self, *exc):
        if self.on:
            import signal
            signal.setitimer(signal.ITIMER_REAL, 0)
            signal.signal(signal.SIGALRM, self.old)
        return False

ROOT = build.ROOT
SCRATCH = build.BUILD / "scratch"


class Func:
    def __init__(self, src, addr, name, text, b0, b1, signature):
        self.src, self.addr, self.name, self.text = src, addr, name, text
        self.b0, self.b1, self.signature = b0, b1, signature

    @property
    def body(self):
        return self.text[self.b0:self.b1]

    @property
    def is_c(self):
        return self.src.suffix.lower() == ".c"

    @property
    def baseline_obj(self):
        return build.BUILD / "obj" / self.src.relative_to(build.SRC).with_suffix(".obj")


def find_function(name):
    """The annotated definition of a function name (Cls::Method for members) or marker address."""
    if re.fullmatch(r"0x[0-9a-fA-F]+", name):
        pat = re.compile(rf"// FUNCTION: BIONICLE {re.escape(name)}\b[^\n]*\n(?P<sig>[^{{;]*)\{{")
        want = None
    else:
        pat = re.compile(rf"// FUNCTION: BIONICLE (?P<addr>0x[0-9a-fA-F]+)\n(?P<sig>[^{{;]*\b{re.escape(name)}\s*\([^{{;]*)\{{")
        want = name
    for src in sorted(build.SRC.rglob("*")):
        if src.suffix.lower() not in (".c", ".cpp"):
            continue
        text = src.read_text()
        for m in pat.finditer(text):
            sig = m.group("sig")
            if sig.count("(") != sig.count(")"):
                continue
            body_start = m.end()
            depth, i = 1, body_start
            while depth:
                depth += {"{": 1, "}": -1}.get(text[i], 0)
                i += 1
            addr = int(name if want is None else m.group("addr"), 16)
            fname = name
            if want is None:
                cands = [x for x in re.findall(r"((?:~?\w+::)*~?\w+|operator\s*\S+)\s*\(", sig)
                         if x not in ("__declspec", "__attribute__")]
                fname = cands[0] if cands else name
            return Func(src, addr, fname, text, body_start, i - 1, sig)
    sys.exit(f"{name}: no annotated definition in src/")


class Searcher:
    def __init__(self, func, scorer, tmp, reduce=True):
        self.f, self.scorer, self.tmp = func, scorer, tmp
        self.reduce = reduce
        self.tu = (func.text, func.b0, func.b1)  # the text variants are spliced into
        self.reduce_note = "full translation unit" if not reduce else None
        self.guarded = not reduce
        self.pch = None
        self.seen = {}  # body -> (sort key or None, ratio, effective)
        self.gens = permmoves.generators(func.is_c, func.signature)
        self.slow_moves = set()
        self.cache = {}
        self.origin = {}  # body -> the moves (names) that led to it from the start

    @staticmethod
    def keyof(res):
        ratio, eff, same, full = res
        # the full-extent ratio ranks (a shorter variant isn't flattered); ratio is reccmp's own
        return (eff, round(full, 6), round(ratio, 6), same)

    def _compile_score(self, tu, bodies, pch=None):
        """Scores of the bodies spliced into tu = (text, b0, b1): (res or None) each. pch: the
        .pch file whose header prefix tu's text carries (tureduce.with_pch_split)."""
        f = self.f
        text, b0, b1 = tu
        paths = []
        for j, cand in enumerate(bodies):
            path = self.tmp / "src" / f"permvar_{j}{f.src.suffix}"
            path.parent.mkdir(exist_ok=True)
            path.write_text(text[:b0] + cand + text[b1:])
            paths.append(path)
        flags = ["/Yu", f"/Fp{build.winpath(pch)}"] if pch else ()
        build.compile_many(paths, self.tmp, extra_includes=[f.src.parent], project=build.project_of(f.src),
                           extra_flags=flags)
        out = []
        for path in paths:
            obj = self.tmp / (path.stem + ".obj")
            out.append(self.scorer.score_obj(obj) if obj.exists() else None)
            obj.unlink(missing_ok=True)
            path.unlink(missing_ok=True)
        return out

    def _make_pch(self, prefix):
        """Precompile the header prefix; returns the .pch path or None."""
        f = self.f
        d = self.tmp / "pch"
        d.mkdir(exist_ok=True)
        src = d / f"pchsrc{f.src.suffix}"
        src.write_text(prefix)
        pch = d / "perm.pch"
        build.compile_many([src], d, extra_includes=[f.src.parent], project=build.project_of(f.src),
                           extra_flags=["/Yc", f"/Fp{build.winpath(pch)}"])
        return pch if pch.exists() else None

    def guard(self):
        """Single-function TU mode. Candidates, fastest first: the reduced translation unit
        (tools/tureduce.py: the other functions' bodies stripped) with its header prefix
        precompiled; the reduced one alone; the full file with a precompiled prefix; the full
        file. A candidate is used only when the unmodified function scores exactly the same as
        in the full file; the reason for every fallback is printed and kept in reduce_note."""
        self.guarded = True
        f = self.f
        t0 = time.time()
        ref = self._compile_score((f.text, f.b0, f.b1), [f.body])[0]
        tfull = time.time() - t0
        if not self.reduce or ref is None:
            self.reduce_note = "full TU" + ("" if ref is not None else " (the unmodified source didn't compile)")
            self.reduce = False
            return
        import tureduce
        notes = []
        try:
            new, nb0, nb1, nstripped = tureduce.reduce_stats(f.text, f.b0, f.b1, f.is_c)
            reduced = (new, nb0, nb1)
        except Exception as e:
            reduced, nstripped = None, 0
            notes.append(f"reducer failed: {e}")
        cands = []
        for label, base in (("reduced", reduced), ("full", (f.text, f.b0, f.b1))):
            if base is None:
                continue
            split = tureduce.with_pch_split(*base)
            if split:
                cands.append((label + "+pch", (split[0], split[1], split[2]), split[3]))
            if label == "reduced":
                cands.append((label, base, None))
        pch_cache = {}
        for label, tu, prefix in cands:
            pch = None
            if prefix is not None:
                pch = pch_cache.get(prefix)
                if pch is None:
                    pch = pch_cache[prefix] = self._make_pch(prefix)
                if pch is None:
                    notes.append(f"{label}: precompiled header failed")
                    continue
            t1 = time.time()
            res = self._compile_score(tu, [f.body], pch)[0]
            dt = time.time() - t1
            if res is not None and tuple(res) == tuple(ref):
                self.tu, self.pch, self.reduce = tu, pch, True
                self.reduce_note = (f"{label} TU (baseline {ref[0]:.4f} equal to the full file's"
                                    f"{f'; {nstripped} bodies stripped, {len(f.text)} -> {len(reduced[0])} chars' if label.startswith('reduced') else ''}"
                                    f"; {tfull:.1f} s full, {dt:.1f} s this)")
                break
            notes.append(f"{label}: " + ("didn't compile or the function is missing" if res is None else
                         f"baseline differs: full {tuple(round(x, 4) for x in ref[:3])} vs {tuple(round(x, 4) for x in res[:3])}"))
        else:
            self.reduce = False
            self.reduce_note = "full TU (" + "; ".join(notes) + ")"
        if self.reduce and notes:
            self.reduce_note += "; skipped: " + "; ".join(notes)
        print(f"  {f.name}: {self.reduce_note}", flush=True)

    def evaluate_many(self, bodies, deadline=None):
        f = self.f
        if not self.guarded:
            self.guard()
        new = [b for b in dict.fromkeys(bodies) if b not in self.seen]
        for i in range(0, len(new), 24):
            if deadline and time.time() > deadline:
                break
            chunk = new[i:i + 24]
            for cand, res in zip(chunk, self._compile_score(self.tu, chunk, self.pch)):
                self.seen[cand] = (self.keyof(res), res[0], res[1]) if res else (None, -1.0, False)
        return [self.seen.get(b, (None, -1.0, False)) for b in bodies]

    def neighbours(self, body):
        if body not in self.cache:
            res = []
            for name, g in self.gens:
                if name in self.slow_moves:
                    continue
                try:
                    with move_time_limit(MOVE_SECONDS):
                        res += [(name, b) for b in g(body) if b != body and markers_attached(b)]
                except MoveTimeout:  # a runaway regex must not hang a batch: drop the move here
                    self.slow_moves.add(name)
                    print(f"  (move {name} took over {MOVE_SECONDS} s: off for this function)")
                except Exception as e:  # a move bug must not end a long run
                    print(f"  (move {name} failed: {e})")
            self.cache[body] = res
        return self.cache[body]

    def step(self, body, rng, n=1):
        for _ in range(n):
            ns = self.neighbours(body)
            if not ns:
                break
            # pick a move kind first, so rare kinds get tried as often as the common flips
            kind = rng.choice(sorted({k for k, _ in ns}))
            new = rng.choice([b for k, b in ns if k == kind])
            self.origin.setdefault(new, self.origin.get(body, ()) + (kind,))
            body = new
        return body

    def run(self, seconds, budget, seed, patience=None, min_variants=0):
        """Search until `seconds` have passed, or (patience given) until nothing better has turned
        up for `patience` seconds and `min_variants` variants; `seconds` is then the hard cap.
        self.stats says how it ended."""
        rng = random.Random(seed)
        f = self.f
        t0 = time.time()
        deadline = t0 + seconds
        last_imp_t, last_imp_n, first_imp, last_imp = t0, 1, None, None
        stop = "exhausted"
        self.stats = {}
        body = f.body
        base = self.evaluate_many([body])[0]
        if base[0] is None:
            print(f"{f.name} @ {f.addr:#x}: the unmodified source didn't compile or the function isn't in the object")
            self.stats = dict(stop="no-baseline", since=0, first=None, last=None, seconds=0)
            return base, body, base, 0
        best, best_val = body, base
        rep, rep_val = body, base  # best by what reccmp reports (the search ranks by full extent)
        cur, cur_val = body, base
        print(f"{f.name} @ {f.addr:#x}: baseline {base[1]:.4f}{' (effective)' if base[2] and base[1] < 1 else ''}; "
              f"{len(self.neighbours(body))} moves from the start", flush=True)
        stale = empty = 0
        while True:
            now = time.time()
            if best_val[1] >= 1.0:
                stop = "exact"
                break
            if len(self.seen) >= budget:
                stop = "budget"
                break
            if now >= deadline:
                stop = "max-time" if patience else "fixed-time"
                break
            if (patience and now - last_imp_t >= patience
                    and len(self.seen) - last_imp_n >= min_variants):
                stop = "patience"
                break
            batch = []
            for _ in range(24):
                b = self.step(cur, rng, 1 if rng.random() < 0.7 else 2)
                if b not in self.seen and b not in batch:
                    batch.append(b)
            if not batch:
                empty += 1
                if empty >= 20:
                    print("  search space exhausted")
                    stop = "exhausted"
                    break
                cur = self.step(best, rng, 3)
                continue
            empty = 0
            vals = self.evaluate_many(batch, deadline)
            ok = [(v, b) for v, b in zip(vals, batch) if v[0] is not None]
            for v, b in ok:
                if (v[2], v[1]) > (rep_val[2], rep_val[1]):
                    rep, rep_val = b, v
            if not ok:
                stale += 1
            else:
                v, b = max(ok, key=lambda t: t[0][0])
                if v[0] > best_val[0]:
                    best, best_val = b, v
                    stale = 0
                    last_imp_t, last_imp_n = time.time(), len(self.seen)
                    last_imp = last_imp_n
                    first_imp = first_imp or last_imp_n
                    print(f"  {v[1]:.4f}{' effective' if v[2] and v[1] < 1 else ''} (rank {v[0][1]:.4f}) after "
                          f"{len(self.seen)} variants; moves {'+'.join(self.origin.get(b, ())) or '-'}", flush=True)
                else:
                    stale += 1
                if v[0] >= cur_val[0]:
                    cur, cur_val = b, v  # ties accepted: crosses plateaus
            if stale >= 4:
                cur = self.step(best, rng, 3)
                cur_val = self.evaluate_many([cur])[0]
                if cur_val[0] is None:
                    cur, cur_val = best, best_val
                stale = 0
        self.stats = dict(stop=stop, since=len(self.seen) - last_imp_n, first=first_imp, last=last_imp,
                          seconds=round(time.time() - t0))
        print(f"best {rep_val[1]:.4f} after {len(self.seen)} variants (baseline {base[1]:.4f}); "
              f"moves {'+'.join(self.origin.get(rep, ())) or '-'}; stop {stop} "
              f"({self.stats['since']} variants since the last improvement, {self.stats['seconds']} s)", flush=True)
        self.best_moves = self.origin.get(rep, ())
        return base, rep, rep_val, len(self.seen)


def markers_attached(body):
    """True when every `// STRING:` marker is directly followed by a line with a string
    literal: reccmp drops the whole function from the report when a marker isn't (a split
    declaration moved `Action_RoodakaMove`'s literal off the marker's next line)."""
    lines = body.split("\n")
    for i, line in enumerate(lines):
        if "// STRING:" in line:
            if i + 1 >= len(lines) or '"' not in lines[i + 1]:
                return False
    return True


def make_scorer(func):
    import permscore
    s = permscore.Scorer(func.addr)
    ok = s.set_baseline(func.baseline_obj) if func.baseline_obj.exists() else False
    if not ok:
        print(f"warning: {func.baseline_obj.relative_to(ROOT)} is missing or differs from the linked exe "
              f"for this function; run tools/build.py first (scores may be off)", file=sys.stderr)
    return s


REDUCE = True  # --full-tu clears it


def search_one(func, seconds, budget, seed, patience=None, min_variants=0):
    tmp = Path(tempfile.mkdtemp(dir=SCRATCH, prefix="permute-"))
    try:
        sr = Searcher(func, make_scorer(func), tmp, REDUCE)
        res = sr.run(seconds, budget, seed, patience, min_variants)
        return res + (getattr(sr, "best_moves", ()), sr.stats)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def show_diff(old, new):
    diff = difflib.unified_diff(old.splitlines(), new.splitlines(), lineterm="", n=0)
    print("\n".join(list(diff)[2:]), flush=True)


RESULT_LINE = re.compile(r"^(0x[0-9a-f]+) (.+?) ([\d.]+) ([\d.]+) (\S+) \(\d+ variants\)")


def searched_before(files, root=ROOT):
    """{address: [(results file, body file or None)]} for the earlier results files."""
    out = {}
    for fn in files:
        fn = Path(fn)
        for line in fn.read_text().splitlines():
            m = RESULT_LINE.match(line)
            if m:
                out.setdefault(m.group(1), []).append((fn, m.group(5)))
            elif re.match(r"^0x[0-9a-f]+ skipped", line):
                pass  # a skip says nothing about a search
    return out


def already_searched(addr, history):
    """The earlier results file that searched addr on the body this tree still has, or None."""
    import permapply
    for fn, body in history.get(addr, ()):
        ws = fn.resolve().parent.parent.parent  # <ws>/build/scratch/results
        if (ws / "src").is_dir() and ws.resolve() != ROOT.resolve():
            there, here = permapply.current_body(ws, addr), permapply.current_body(ROOT, addr)
            if there is not None and here is not None and there.strip() != here.strip():
                continue  # changed since: worth another pass
        return fn
    return None


def batch(list_file, minutes, seed, patience=None, min_variants=0, max_score=0.93, skip_files=()):
    out = SCRATCH / "permute-results.txt"
    bestdir = SCRATCH / "permute-best"
    bestdir.mkdir(parents=True, exist_ok=True)
    addrs = []
    for line in Path(list_file).read_text().splitlines():
        line = line.split("#")[0].strip()
        if line:
            addrs.append(line.split()[0])
    history = searched_before(skip_files)
    scores = baseline_scores()
    total = {}
    with open(out, "a") as fh:
        fh.write("# address name before best body (variants)\n")
        for k, a in enumerate(addrs):
            # A function with no source (a compiler-generated destructor) or one that fails
            # to compile is skipped, not the end of the batch.
            try:
                func = find_function(a)
                score = scores.get(f"{func.addr:#x}")
                if score is not None and score >= max_score:
                    msg = f"score {score:.4f} >= --max-score {max_score}"
                    print(f"{a}: {msg}")
                    fh.write(f"{a} skipped: {msg}\n")
                    fh.flush()
                    continue
                prev = already_searched(f"{func.addr:#x}", history)
                if prev:
                    msg = f"already searched ({prev})"
                    print(f"{a}: {msg}")
                    fh.write(f"{a} skipped: {msg}\n")
                    fh.flush()
                    continue
                base, best_body, best_val, n, moves, st = search_one(func, minutes * 60, 10**9, seed + k,
                                                                      patience, min_variants)
            except (SystemExit, Exception) as err:
                fh.write(f"{a} skipped: {err}\n")
                fh.flush()
                continue
            path = bestdir / f"{func.addr:#x}.txt"
            path.write_text(best_body)
            show_diff(func.body, best_body)
            fh.write(f"{func.addr:#x} {func.name} {base[1]:.4f} {best_val[1]:.4f} {path.relative_to(ROOT)} ({n} variants)"
                     f" moves {'+'.join(moves) or '-'}\n")
            fh.write(f"# {func.addr:#x} stop={st['stop']} variants={n} since-improvement={st['since']} "
                     f"first={st['first'] or '-'} last={st['last'] or '-'} seconds={st['seconds']}\n")
            fh.flush()
            total[st["stop"]] = total.get(st["stop"], 0) + 1
    print("stop reasons: " + ", ".join(f"{v} {k}" for k, v in sorted(total.items())))
    print(f"results in {out.relative_to(ROOT)}")


def baseline_scores():
    """{address: matching} from build/report.json (the last reccmp run), or {}."""
    import json
    try:
        return {e["address"]: e.get("matching", 0.0) for e in json.load(open(build.BUILD / "report.json"))["data"]}
    except (OSError, ValueError, KeyError):
        return {}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("function", nargs="?")
    ap.add_argument("--apply", action="store_true", help="write the best variant into the source")
    ap.add_argument("--budget", type=int, default=400, help="max variants to compile")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--time", type=int, default=900, help="wall-clock limit in seconds")
    ap.add_argument("--try", dest="try_file", type=Path, help="score the bodies in this file")
    ap.add_argument("--list", type=Path, help="batch: file of function addresses")
    ap.add_argument("--minutes", type=float, help="batch: fixed minutes per function (old behaviour)")
    ap.add_argument("--patience", type=float, help="batch: stop after this many seconds without improvement (90)")
    ap.add_argument("--min-variants", type=int, help="batch: ... and this many variants since the last one (100)")
    ap.add_argument("--max-minutes", type=float, help="batch: hard cap per function (8)")
    ap.add_argument("--max-score", type=float, default=0.93, help="batch: skip functions at or above this score")
    ap.add_argument("--skip-searched", type=Path, nargs="+", default=[], metavar="FILE",
                    help="batch: skip functions listed in these earlier results files")
    ap.add_argument("--full-tu", action="store_true",
                    help="compile the whole translation unit for every variant (default: a reduced one "
                         "with the other functions' bodies stripped, checked once per function)")
    args = ap.parse_args()
    global REDUCE
    REDUCE = not args.full_tu
    SCRATCH.mkdir(parents=True, exist_ok=True)

    if args.list:
        adaptive = any(x is not None for x in (args.patience, args.min_variants, args.max_minutes)) \
            or args.minutes is None
        if adaptive:
            minutes, patience = args.max_minutes or 8, args.patience if args.patience is not None else 90
            minv = args.min_variants if args.min_variants is not None else 100
        else:
            minutes, patience, minv = args.minutes, None, 0
        batch(args.list, minutes, args.seed, patience, minv, args.max_score, args.skip_searched)
        return 0
    if not args.function:
        ap.error("a function or --list is required")

    func = find_function(args.function)
    if args.try_file:
        bodies = [b.strip("\n") for b in re.split(r"(?m)^----$", args.try_file.read_text())]
        bodies = ["\n" + b + "\n" for b in bodies if b.strip()]
        tmp = Path(tempfile.mkdtemp(dir=SCRATCH, prefix="permute-"))
        try:
            vals = Searcher(func, make_scorer(func), tmp, REDUCE).evaluate_many([func.body] + bodies)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        print(f"{func.name} @ {func.addr:#x}: current source {vals[0][1]:.4f}")
        for i, v in enumerate(vals[1:]):
            print(f"  variant {i}: {v[1]:.4f}" + ("  (effective)" if v[2] and v[1] < 1 else "")
                  + ("  (doesn't compile)" if v[0] is None else ""))
        return 0

    base, best_body, best_val, n, _moves, _stop = search_one(func, args.time, args.budget, args.seed)
    if best_body != func.body:
        show_diff(func.body, best_body)
    if args.apply and best_body != func.body:
        func.src.write_text(func.text[:func.b0] + best_body + func.text[func.b1:])
        print(f"applied to {func.src.relative_to(ROOT)}; confirming with reccmp...")
        subprocess.run([str(ROOT / "tools" / "build.py")], check=True, capture_output=True)
        out = subprocess.run([str(ROOT / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE"],
                             capture_output=True, text=True).stdout
        for line in out.splitlines():
            if f"({func.addr:#x})" in line:
                print(re.sub(r"\x1b\[[0-9;]*m", "", line).strip())


if __name__ == "__main__":
    sys.exit(main())
