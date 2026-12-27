#!/usr/bin/env python3
"""Workspaces for decompiling in parallel: one git worktree per worker (docs/parallel.md).

  tools/workspace.py create NAME [NAME ...]   worktree + branch worker/NAME off main, built
  tools/workspace.py list                     branches, changed files, scores, collisions
  tools/workspace.py merge NAME [-m MSG]      squash worker/NAME into staging and check it
  tools/workspace.py merge --continue         after fixing a failed merge in staging
  tools/workspace.py merge --abort            drop it
  tools/workspace.py remove NAME [NAME ...]   delete workspaces (branches stay unless
                                              --delete-branch)
  tools/workspace.py link-ref [NAME ...]      link build/smoke-ref to the main tree's in existing
                                              workspaces (default: the one you are in)

Workspaces live next to the main tree in <tree>-worktrees/ (BH_WORKTREES). Each has
symlinks to the main tree's read-only data (orig, .venv, toolchain/msvc71 and the
compiler's Wine prefix), its own copy of the Ghidra project (headless Ghidra locks a
project even read-only), reccmp yml files with relative paths, and a copy of the seed's
build/ (.seed/ is a clean worktree of main, built and compared), so the first build is
incremental, with build/report.base.json to compare against, and build/smoke-ref, the smoke
routes' reference screenshots, as a symlink to the main tree's (read only), so tools/smoke.py and
tools/smoke_linux.py find them (link-ref links it into a workspace made before). BH_WINEPREFIX
shares another compiler prefix than the main tree's; BH_MAIN_BRANCH integrates into another
branch than main.

merge works in the staging workspace (branch staging): it squash-merges worker/NAME, then
runs tools/dupcheck.py, tools/build.py, reccmp and tools/regress.py against the report
from before the merge, then tools/syntax64.py --check (the 64-bit ratchet, docs/64bit.md 5) and
tools/scan64.py --check (the raw-offset ratchet, the same section), and commits only if all of
that passes. Moving main up to staging (git merge --ff-only staging) is left to the integrator.
The checks read staging's working tree, and the commit has what they read: merge (and
--continue, after a fix made in staging) stages every change to a tracked file and the new
files under src/, tools/ and docs/, and stops on a new file elsewhere until it is git-added or
removed (docs/parallel.md).
"""
import argparse
import contextlib
import datetime
import fcntl
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

ROOT = Path(__file__).resolve().parent.parent
STAGING = "staging"
MAIN = os.environ.get("BH_MAIN_BRANCH") or "main"
# Read-only data shared with the main tree.
LINKS = ["orig", ".venv", "toolchain/msvc71"]
# The smoke routes' references (tools/smoke.py --original --update-ref: the original under Wine), read only:
# linked by create and link-ref, not by provision (the seed's build/ is copied into each workspace).
SMOKE_REF = "build/smoke-ref"


def git(*args, cwd=ROOT, check=True):
    r = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True)
    if check and r.returncode:
        sys.exit(f"git {' '.join(args)} (in {cwd}): {(r.stderr or r.stdout).strip()}")
    return r.stdout.strip() if check else r


def info(tree=ROOT):
    """The workspace record of a tree ({"role": "worker" | "staging" | "seed", ...}), kept in
    its git dir; None for the main tree and any other worktree."""
    r = subprocess.run(["git", "rev-parse", "--absolute-git-dir"], cwd=tree, capture_output=True, text=True)
    record = Path(r.stdout.strip()) / "bh-workspace"
    return json.loads(record.read_text()) if r.returncode == 0 and record.exists() else None


def current(path=None):
    """(name, tree) of the workspace PATH (default: the working directory) is in, a worker's or staging;
    None in the main tree, in the seed and outside any worktree. tools/playgame takes its per-workspace
    defaults from it (docs/running.md)."""
    try:
        r = subprocess.run(["git", "rev-parse", "--show-toplevel"], cwd=path or os.getcwd(), capture_output=True,
                           text=True)
    except OSError:  # no such directory, or no git
        return None
    if r.returncode:
        return None
    tree = Path(r.stdout.strip())
    record = info(tree)
    if not record or record.get("role") == "seed":
        return None
    return record.get("name") or tree.name, tree


def save_info(tree, record):
    (Path(git("rev-parse", "--absolute-git-dir", cwd=tree)) / "bh-workspace").write_text(json.dumps(record, indent=1))


def main_tree():
    return Path(git("rev-parse", "--path-format=absolute", "--git-common-dir")).parent


def worktrees_dir(main):
    return Path(os.environ.get("BH_WORKTREES") or main.parent / f"{main.name}-worktrees")


@contextlib.contextmanager
def locked(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "a") as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        yield


def run_step(label, cmd, cwd):
    """Run a build/compare step; returns (ok, output)."""
    print(f"  {label}...", flush=True)
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    return r.returncode == 0, (r.stdout + r.stderr).strip()


def build_and_compare(tree, clean=False):
    """tools/build.py and reccmp in tree, with tree's own tools; exits on failure."""
    ok, out = run_step("build", [str(tree / "tools" / "build.py")] + (["--clean"] if clean else []), tree)
    if ok:
        ok, out = run_step("reccmp", [str(tree / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE",
                                      "--silent", "--json", "build/report.json"], tree)
    if not ok:
        sys.exit(f"{tree}: {out}")


def provision(tree, main, own_prefix):
    """Links to the main tree's data, the Ghidra copy and the yml files."""
    for rel in LINKS:
        if not (main / rel).exists():
            sys.exit(f"{main / rel} missing")
        (tree / rel).parent.mkdir(parents=True, exist_ok=True)
        (tree / rel).symlink_to(main / rel)
    prefix = tree / "toolchain" / "wineprefix"
    shared = Path(os.environ.get("BH_WINEPREFIX") or main / "toolchain" / "wineprefix")
    if own_prefix:
        shutil.copytree(shared, prefix, symlinks=True)
    else:
        prefix.symlink_to(shared)
    if (main / "ghidra").is_dir():
        shutil.copytree(main / "ghidra", tree / "ghidra", symlinks=True,
                        ignore=shutil.ignore_patterns("*.lock", "*.lock~", ".bh-lock"))
    (tree / "reccmp-user.yml").write_text("targets:\n  BIONICLE:\n    path: orig/Bionicle.exe\n")
    (tree / "reccmp-build.yml").write_text(
        "project: .\ntargets:\n  BIONICLE:\n    path: build/Bionicle.exe\n    pdb: build/Bionicle.pdb\n")


def link_smoke_ref(tree, main):
    """build/smoke-ref in tree as a symlink to the main tree's; a message when it isn't made, else None."""
    link, target = tree / SMOKE_REF, main / SMOKE_REF
    if not target.is_dir():
        return f"no {SMOKE_REF} link: the main tree has none ({target})"
    if link.is_symlink() and link.resolve() == target.resolve():
        return f"{link} already links to {target}"
    if link.exists() or link.is_symlink():
        return f"{link} exists: left as it is (move it aside to link the main tree's)"
    link.parent.mkdir(parents=True, exist_ok=True)
    link.symlink_to(target)
    return None


def unprovision(tree):
    """Remove the symlinks into the main tree before anything deletes the worktree."""
    for rel in LINKS + ["toolchain/wineprefix", SMOKE_REF]:
        if (tree / rel).is_symlink():
            (tree / rel).unlink()


def seed(main, wt, commit):
    """The seed worktree, built and compared at commit. Call with the seed lock held."""
    path = wt / ".seed"
    if not path.exists():
        print(f"seed: new at {commit[:7]}", flush=True)
        git("worktree", "add", "--detach", str(path), commit)
        provision(path, main, own_prefix=False)
        save_info(path, {"role": "seed"})
    record = info(path)
    if git("rev-parse", "HEAD", cwd=path) != commit:
        print(f"seed: {git('rev-parse', '--short', 'HEAD', cwd=path)} -> {commit[:7]}", flush=True)
        git("checkout", "--detach", "--force", commit, cwd=path)
    if record.get("built") != commit or not (path / "build" / "report.json").exists():
        # build.py only tracks source and header times; new flags need a clean build.
        clean = bool(record.get("built")) and git("diff", "--quiet", record["built"], commit, "--",
                                                  "tools/build.py", cwd=path, check=False).returncode != 0
        build_and_compare(path, clean)
        record["built"] = commit
        save_info(path, record)
    return path


def copy_build(src, tree):
    """build/ from src. Copies, not hardlinks (cl rewrites objects in place), with new
    mtimes, so every object counts as newer than the sources checked out just before."""
    shutil.copytree(src / "build", tree / "build", copy_function=shutil.copy,
                    ignore=shutil.ignore_patterns("hook", "msvctest", "tmp*", "*.log", "*.bak*"))
    shutil.copy(tree / "build" / "report.json", tree / "build" / "report.base.json")


def new_workspace(main, wt, name, branch, base, role, own_prefix):
    path = wt / name
    if path.exists():
        sys.exit(f"{path} exists")
    exists = git("rev-parse", "--verify", "--quiet", f"refs/heads/{branch}", check=False).returncode == 0
    if exists:
        base = git("rev-parse", branch)
    # The seed must stay at the commit checked out here until its build/ is copied: the
    # objects get newer mtimes than these sources.
    with locked(wt / ".seed.lock"):
        s = seed(main, wt, base)
        if exists:
            git("worktree", "add", str(path), branch)
        else:
            git("worktree", "add", "-b", branch, str(path), base)
        provision(path, main, own_prefix)
        copy_build(s, path)
    record = {"role": role, "name": name, "base": base, "own_prefix": own_prefix,
              "created": datetime.datetime.now().isoformat(timespec="seconds")}
    if role == STAGING:
        record["baseline"] = base
    save_info(path, record)
    return path


def check_name(name):
    if not re.fullmatch(r"[a-z0-9][a-z0-9_-]*", name) or name == STAGING:
        sys.exit(f"bad workspace name {name!r} (lowercase letters, digits, - and _; not {STAGING!r})")


def create(args):
    main = main_tree()
    wt = worktrees_dir(main)
    base = git("rev-parse", "--verify", f"{args.base}^{{commit}}")
    for name in args.names:
        check_name(name)
        if (wt / name).exists():
            sys.exit(f"{wt / name} exists")
        if git("rev-parse", "--verify", "--quiet", f"refs/heads/worker/{name}", check=False).returncode == 0:
            sys.exit(f"branch worker/{name} exists (git branch -D worker/{name}, or pick another name)")
    for name in args.names:
        path = new_workspace(main, wt, name, f"worker/{name}", base, "worker", args.own_prefix)
        print(f"{path}  branch worker/{name} at {base[:7]}")
        note = link_smoke_ref(path, main)
        if note:
            print(f"  {note}")


def link_ref(args):
    """build/smoke-ref linked to the main tree's in existing workspaces (create does it for new ones)."""
    main = main_tree()
    wt = worktrees_dir(main)
    if args.names:
        trees = []
        for name in args.names:
            record = info(wt / name) if (wt / name).is_dir() else None
            if not record or record["role"] not in ("worker", STAGING):
                sys.exit(f"{wt / name}: not a workspace")
            trees.append(wt / name)
    else:
        here = current()
        if not here:
            sys.exit("not in a workspace: name one (tools/workspace.py link-ref NAME)")
        trees = [here[1]]
    for tree in trees:
        note = link_smoke_ref(tree, main)
        print(note or f"{tree / SMOKE_REF} -> {main / SMOKE_REF}")


def worktree_list():
    for block in git("worktree", "list", "--porcelain").split("\n\n"):
        yield dict(l.split(" ", 1) for l in block.splitlines() if " " in l)


def workspaces():
    """(path, branch, record) of every workspace (not the seed)."""
    for fields in worktree_list():
        path = Path(fields.get("worktree", ""))
        record = info(path) if path.is_dir() else None
        if record and record["role"] != "seed":
            yield path, fields.get("branch", "").removeprefix("refs/heads/"), record


def report_summary(tree):
    """Exact count of build/report.json against build/report.base.json, and staleness."""
    import regress
    build = tree / "build"
    if not (build / "report.json").exists() or not (build / "report.base.json").exists():
        return "no report"
    before, after = regress.load(build / "report.base.json"), regress.load(build / "report.json")
    exact = lambda d: sum(1 for _, m in d.values() if m == 1.0)
    better = worse = 0
    for addr in before.keys() & after.keys():
        old, new = before[addr][1], after[addr][1]
        if (old == 1.0 and new < 1.0) or new < old - 0.005:
            worse += 1
        elif new > old + 0.005 or (new == 1.0 and old < 1.0):
            better += 1
    newest = max((p.stat().st_mtime for p in (tree / "src").rglob("*") if p.is_file()), default=0)
    age = (build / "report.json").stat().st_mtime
    stale = ", STALE (src changed since)" if newest > age else ""
    mins = (datetime.datetime.now().timestamp() - age) / 60
    return (f"exact {exact(before)} -> {exact(after)}, {better} better, {worse} worse "
            f"(report {mins:.0f} min old{stale})")


def collisions(trees):
    """Annotation problems the workspaces would cause together or against main now."""
    import dupcheck
    key = lambda a: (a.kind, a.offset, a.name, a.file)
    main_annots = dupcheck.annotations(dupcheck.rev_files(MAIN))
    main_keys = {key(a) for a in main_annots}
    bases = {}
    added = {}
    lines = []
    for name, path in trees:
        base = info(path)["base"]
        if base not in bases:
            bases[base] = {key(a) for a in dupcheck.annotations(dupcheck.rev_files(base))}
        annots = dupcheck.annotations(dupcheck.tree_files(path))
        keys = {key(a) for a in annots}
        added[name] = [a for a in annots if key(a) not in bases[base]]
        mine = {key(a) for a in added[name]}
        # The workspace's changes since its base, applied to main as it is now.
        merged = [a for a in main_annots if key(a) in keys or key(a) not in bases[base]]
        merged += [a for a in added[name] if key(a) not in main_keys]
        for severity, _, message, group in dupcheck.problems(merged):
            if any(key(a) in mine for a in group):
                lines.append(f"{name} vs {MAIN}: {severity}: {message}: "
                             + ", ".join(f"{a.kind} {a.file}" for a in group))
    by_offset = {}
    for name, annots in added.items():
        for a in annots:
            by_offset.setdefault(a.offset, []).append((name, a))
    for offset, hits in sorted(by_offset.items()):
        if len({n for n, _ in hits}) > 1:
            lines.append(f"{offset:#x} added by several: " + ", ".join(f"{n} ({a.kind} {a.file})" for n, a in hits))
    return lines


def list_(args):
    sys.path.insert(0, str(ROOT / "tools"))
    trees = []
    for path, branch, record in workspaces():
        name = record["name"]
        ahead = git("rev-list", "--count", f"{MAIN}..{branch}")
        behind = git("rev-list", "--count", f"{branch}..{MAIN}")
        dirty = [l for l in git("status", "--porcelain", cwd=path, check=False).stdout.splitlines() if l]
        print(f"{name}: {branch}, {ahead} ahead of {MAIN}, {behind} behind, "
              f"{len(dirty)} uncommitted  ({path})")
        print(f"    {report_summary(path)}")
        changed = git("diff", "--name-status", f"{MAIN}...{branch}").splitlines()
        for l in changed + [f"{l[:2].strip() or '?'}\t{l[3:]} (uncommitted)" for l in dirty]:
            print(f"    {l}")
        if record["role"] == "worker":
            trees.append((name, path))
    if trees and not args.no_check:
        found = collisions(trees)
        print("collisions:" if found else "collisions: none")
        for l in found:
            print(f"    {l}")


def busy(path):
    """PIDs whose working directory is inside path."""
    pids = []
    for proc in Path("/proc").iterdir():
        try:
            cwd = os.readlink(proc / "cwd")
        except OSError:
            continue
        inside = cwd == str(path) or cwd.startswith(f"{path}/")
        if inside and proc.name.isdigit() and proc.name != str(os.getpid()):
            pids.append(proc.name)
    return pids


def remove(args):
    main = main_tree()
    wt = worktrees_dir(main)
    for name in args.names:
        path = wt / name
        record = info(path) if path.is_dir() else None
        if not record or record["role"] not in ("worker", STAGING):
            sys.exit(f"{path}: not a workspace")
        branch = git("branch", "--show-current", cwd=path)
        dirty = git("status", "--porcelain", cwd=path)
        if dirty and not args.force:
            sys.exit(f"{name} has uncommitted changes (--force discards them):\n{dirty}")
        pids = busy(path)
        if pids and not args.force:
            sys.exit(f"{name} is in use by pids {' '.join(pids)} (--force anyway)")
        merged = (info(wt / STAGING) or {}).get("merged", {}) if (wt / STAGING).exists() else {}
        tip = git("rev-parse", branch)
        done = merged.get(branch) == tip or git("rev-list", "--count", f"{MAIN}..{branch}") == "0"
        unprovision(path)
        git("worktree", "remove", "--force", str(path))
        print(f"removed {path}")
        if args.delete_branch:
            if not done and not args.force:
                print(f"kept branch {branch}: {tip[:7]} isn't merged (--force deletes it)")
            else:
                git("branch", "-D", branch)
                print(f"deleted branch {branch} ({tip[:7]})")


def staging_tree(main, wt):
    path = wt / STAGING
    if not path.exists():
        print(f"creating {path}", flush=True)
        new_workspace(main, wt, STAGING, STAGING, git("rev-parse", MAIN), STAGING, own_prefix=False)
    return path


def merge(args):
    sys.path.insert(0, str(ROOT / "tools"))
    main = main_tree()
    wt = worktrees_dir(main)
    with locked(wt / ".staging.lock"):
        st = staging_tree(main, wt)
        record = info(st)
        state = record.get("merging")
        if args.abort:
            if not state:
                sys.exit("no merge in progress")
            git("reset", "--hard", "HEAD", cwd=st)
            shutil.copy(st / "build" / "report.base.json", st / "build" / "report.json")
            del record["merging"]
            save_info(st, record)
            print(f"dropped the merge of {state['branch']}; staging is at {git('rev-parse', '--short', 'HEAD', cwd=st)}")
            return 0
        if args.cont:
            if not state:
                sys.exit("no merge in progress")
        else:
            if not args.name:
                sys.exit("merge NAME, --continue or --abort")
            if state:
                sys.exit(f"a merge of {state['branch']} is in progress in {st}: --continue or --abort")
            if git("status", "--porcelain", cwd=st):
                sys.exit(f"{st} has uncommitted changes")
            state = start_merge(st, record, args)
            if state is None:
                return 1
        return check_and_commit(main, st, record, state, args)


def start_merge(st, record, args):
    branch = f"worker/{args.name}"
    if git("rev-parse", "--verify", "--quiet", f"refs/heads/{branch}", check=False).returncode:
        sys.exit(f"no branch {branch}")
    for path, b, _ in workspaces():
        if b == branch:
            dirty = git("status", "--porcelain", cwd=path)
            if dirty:
                sys.exit(f"{path} has uncommitted changes; commit them on {branch} first:\n{dirty}")
    # Staging follows main: fast-forward once main has everything staging had.
    if git("merge-base", "--is-ancestor", MAIN, "HEAD", cwd=st, check=False).returncode:
        if git("merge-base", "--is-ancestor", "HEAD", MAIN, cwd=st, check=False).returncode:
            sys.exit("staging and main have diverged; bring main up to staging (or reset staging) first")
        git("merge", "--ff-only", MAIN, cwd=st)
        print(f"staging fast-forwarded to main ({git('rev-parse', '--short', 'HEAD', cwd=st)})")
    head = git("rev-parse", "HEAD", cwd=st)
    if record.get("baseline") != head:
        print("baseline report for staging:", flush=True)
        build_and_compare(st)
        shutil.copy(st / "build" / "report.json", st / "build" / "report.base.json")
        record["baseline"] = head
        save_info(st, record)
    subjects = git("log", "--reverse", "--format=%s", f"HEAD..{branch}", cwd=st).splitlines()
    if not subjects:
        sys.exit(f"{branch} has nothing staging doesn't")
    tip = git("rev-parse", branch)
    state = {"branch": branch, "tip": tip, "subjects": subjects, "message": args.message}
    record["merging"] = state
    save_info(st, record)
    r = git("merge", "--squash", branch, cwd=st, check=False)
    if r.returncode:
        conflicts = git("diff", "--name-only", "--diff-filter=U", cwd=st)
        print(f"{branch}: merge conflicts in {st}:\n{conflicts or r.stdout + r.stderr}")
        print("resolve them there (git add), then: tools/workspace.py merge --continue  (or --abort)")
        return None
    return state


def check_and_commit(main, st, record, state, args):
    import dupcheck
    branch = state["branch"]
    fail = f"\nfix it in {st}, then tools/workspace.py merge --continue (or --abort)"
    unmerged = git("diff", "--name-only", "--diff-filter=U", cwd=st)
    if unmerged:
        print(f"still conflicted: {unmerged}{fail}")
        return 1
    markers = git("grep", "-n", "-I", "-E", "^(<<<<<<<|>>>>>>>) ", cwd=st, check=False).stdout
    if markers:
        print(f"conflict markers left:\n{markers}{fail}")
        return 1
    # The checks below read the working tree, so what they check must be what is committed: stage it. Every change
    # to a tracked file goes in, wherever it is (replay4, 2026-12-24: a fix made in staging's port/ after the 64-bit
    # ratchet failed, without git add, passed --continue's checks and was left out of the commit, which staged only
    # src/, tools/ and docs/), and so do new files under src/, tools/ and docs/. A new file anywhere else is refused
    # until it is added by hand (part of the merge) or removed: it may be a stray, and the checks would read it.
    new = [l[3:] for l in git("status", "--porcelain", "--untracked-files=all", cwd=st).splitlines()
           if l.startswith("?? ")]
    stray = [p for p in new if not p.startswith(("src/", "tools/", "docs/"))]
    if stray:
        print(f"new files in {st} outside src/, tools/ and docs/, which the checks would read but the commit would "
              "leave out:\n" + "".join(f"  {p}\n" for p in stray) +
              f"git add them there if they belong to the merge, or remove them; then tools/workspace.py merge "
              "--continue (or --abort)")
        return 1
    unstaged = git("diff", "--name-only", cwd=st).splitlines() + [p for p in new if p not in stray]
    git("add", "-A", "--", "src", "tools", "docs", cwd=st)
    git("add", "-u", cwd=st)
    if unstaged:
        print(f"staged the changes made in {st} (they go into the commit):\n" + "".join(f"  {p}\n" for p in unstaged),
              end="", flush=True)
    print(f"checking {branch} ({state['tip'][:7]}) in {st}:", flush=True)
    print("  dupcheck...", flush=True)
    # Pass the alert lists too: without them a marker reccmp's parser rejects (which drops a
    # function from the report) passed the merge unnoticed.
    old_alerts, new_alerts = [], []
    old = {key for _, key, _, _ in dupcheck.problems(
        dupcheck.annotations(dupcheck.rev_files("HEAD", st), old_alerts), old_alerts)}
    found = [p for p in dupcheck.problems(dupcheck.annotations(dupcheck.tree_files(st), new_alerts), new_alerts)
             if p[1] not in old]
    if any(p[0] == "error" for p in found):
        dupcheck.report(found)
        print(f"annotation collisions{fail}")
        return 1
    dupcheck.report(found)
    ok, out = run_step("build", [str(st / "tools" / "build.py")], st)
    if not ok:
        print(f"{out}\nbuild failed{fail}")
        return 1
    # The link runs under /FORCE, so a symbol one branch renamed and another still uses
    # (a placeholder folded into a field meanwhile) links "fine" and only breaks the hook.
    m = re.search(r"\((\d+) unresolved externals\)", out)
    if m and int(m.group(1)):
        print(f"{out}\n{m.group(1)} unresolved externals after the merge{fail}")
        return 1
    ok, out = run_step("reccmp", [str(st / "tools" / "reccmp"), "reccmp", "--target", "BIONICLE", "--silent",
                                  "--json", "build/report.json"], st)
    if not ok:
        print(f"{out}\nreccmp failed{fail}")
        return 1
    r = subprocess.run([sys.executable, str(st / "tools" / "regress.py"), "build/report.base.json",
                        "build/report.json"], cwd=st, capture_output=True, text=True)
    print(r.stdout.rstrip())
    if r.returncode:
        print(f"regressions against staging before the merge{fail}")
        return 1
    # The 64-bit ratchet (docs/64bit.md 5; Chris, 2026-12-24): the x86_64-only diagnostics in code must not
    # rise. A rise that was decided goes in with the branch's own `tools/syntax64.py --update --force`.
    # Staging has no build/deps (the port's libraries), so the main tree's are used.
    s64 = st / "tools" / "syntax64.py"
    if s64.exists():
        deps = main / "build" / "deps"
        ok, out = run_step("syntax64", [sys.executable, str(s64), "--check", "-j", "4"]
                           + (["--deps", str(deps)] if deps.is_dir() else []), st)
        if not ok:
            print(f"{out}\nthe 64-bit count rose, or the check could not run (tools/syntax64.py --check, "
                  f"in the dev shell; docs/64bit.md 5){fail}")
            return 1
        print("".join(f"  {l.strip()}\n" for l in out.splitlines() if "diagnostics on" in l).rstrip())
    # The raw-offset ratchet (docs/64bit.md 5; Chris, 2026-12-27): scan64's raw-offset kinds in the port builds
    # must not rise either. A decided rise goes in with the branch's own `tools/scan64.py --update --force`.
    sc64 = st / "tools" / "scan64.py"
    if sc64.exists():
        ok, out = run_step("scan64", [sys.executable, str(sc64), "--check"], st)
        if not ok:
            print(f"{out}\na raw-offset count rose, or the check could not run (tools/scan64.py --check; "
                  f"docs/64bit.md 5){fail}")
            return 1
        print("".join(f"  {l.strip()}\n" for l in out.splitlines() if l.startswith("tools/scan64.py:")).rstrip())
    if not git("diff", "--cached", "--name-only", cwd=st):
        del record["merging"]
        save_info(st, record)
        print(f"{branch} changes nothing in staging; nothing to commit")
        return 1
    if args.no_commit:
        print(f"checks passed; staged in {st}, not committed (--continue commits)")
        return 0
    message = args.message or state.get("message")
    if not message:
        subjects = state["subjects"]
        message = subjects[0] if len(subjects) == 1 else f"Merge {branch}\n\n" + "\n".join(f"- {s}" for s in subjects)
    squashed = f"Squashed from {branch} at {state['tip'][:7]}."
    # Keep a trailer block (Co-Authored-By:, Claude-Session: ...) last: the note goes before it.
    body, sep, last = message.rstrip("\n").rpartition("\n\n")
    if sep and last and all(re.match(r"^[A-Za-z][\w-]*: ", l) for l in last.splitlines()):
        message = f"{body}\n\n{squashed}\n\n{last}"
    else:
        message += f"\n\n{squashed}"
    git("commit", "-q", "-m", message, cwd=st)
    shutil.copy(st / "build" / "report.json", st / "build" / "report.base.json")
    record["baseline"] = git("rev-parse", "HEAD", cwd=st)
    record.setdefault("merged", {})[branch] = state["tip"]
    del record["merging"]
    save_info(st, record)
    print(f"committed {git('log', '-1', '--format=%h %s', cwd=st)} on staging")
    tree = next((Path(f["worktree"]) for f in worktree_list() if f.get("branch") == f"refs/heads/{MAIN}"), None)
    print(f"to bring it into {MAIN}: " + (f"git -C {tree} merge --ff-only {STAGING}" if tree
                                         else f"git fetch . {STAGING}:{MAIN}  (fast-forward only)"))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("create", help="new workspaces off main")
    p.add_argument("names", nargs="+")
    p.add_argument("--base", default=MAIN, help=f"commit to start from (default {MAIN})")
    p.add_argument("--own-prefix", action="store_true",
                   help="copy the compiler's Wine prefix instead of sharing the main tree's")
    p.set_defaults(func=create)
    p = sub.add_parser("list", help="workspaces, changes, scores and collisions")
    p.add_argument("--no-check", action="store_true", help="skip the collision check")
    p.set_defaults(func=list_)
    p = sub.add_parser("merge", help="squash a worker branch into staging and check it")
    p.add_argument("name", nargs="?")
    p.add_argument("-m", "--message", help="commit message (default: the worker's commit subjects)")
    p.add_argument("--no-commit", action="store_true", help="stop after the checks, leaving it staged")
    p.add_argument("--continue", dest="cont", action="store_true", help="check and commit after fixing")
    p.add_argument("--abort", action="store_true", help="drop the merge in progress")
    p.set_defaults(func=merge)
    p = sub.add_parser("remove", help="delete workspaces")
    p.add_argument("names", nargs="+")
    p.add_argument("--force", action="store_true", help="even with uncommitted changes or processes in it")
    p.add_argument("--delete-branch", action="store_true", help="also delete the branch if it was merged")
    p.set_defaults(func=remove)
    p = sub.add_parser("link-ref", help="link build/smoke-ref to the main tree's in existing workspaces")
    p.add_argument("names", nargs="*", help="workspaces (default: the one you are in)")
    p.set_defaults(func=link_ref)
    args = ap.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
