#!/usr/bin/env python3
"""Check the relative links and images in Markdown files.

  tools/linkcheck.py [FILE.md ...]   default: README.md, CONTRIBUTING.md, AGENTS.md, docs/**/*.md, sdk/**/*.md,
                                     tests/**/*.md, port/**/*.md (not under build/ or target/)

Each [text](path), ![alt](path), [ref]: path and <img src="path"> outside code blocks and inline code: the
file or folder must exist, relative to the Markdown file; a #fragment must name a heading of the target file
(GitHub's anchors: lower case, punctuation dropped, spaces to hyphens). Web links (http:, https:, mailto:)
are not fetched. Exit status: 0 all good, 1 a broken link (each printed as FILE:LINE: link: why).
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT = ["README.md", "CONTRIBUTING.md", "AGENTS.md", "CLAUDE.md"]
TREES = ["docs", "sdk", "tests", "port"]
LINK = re.compile(r"!?\[(?:[^\]\[]|\[[^\]]*\])*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
REFDEF = re.compile(r"^\s{0,3}\[[^\]]+\]:\s*<?(\S+?)>?(?:\s+.*)?$")
IMG = re.compile(r"<img\b[^>]*\bsrc=\"([^\"]+)\"", re.I)
FENCE = re.compile(r"^\s*(```|~~~)")


def slug(heading):
    s = heading.strip().lower()
    s = re.sub(r"<[^>]+>", "", s)
    s = re.sub(r"[`*_~]", "", s)
    s = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", s)
    s = re.sub(r"[^\w\- ]", "", s)
    return s.replace(" ", "-")


def anchors(path, cache={}):
    if path not in cache:
        found, counts = set(), {}
        fence = False
        for line in path.read_text(errors="replace").splitlines():
            if FENCE.match(line):
                fence = not fence
                continue
            m = None if fence else re.match(r"^#{1,6}\s+(.*?)\s*#*\s*$", line)
            if m:
                base = slug(m.group(1))
                n = counts.get(base, 0)
                counts[base] = n + 1
                found.add(base if n == 0 else f"{base}-{n}")
            for a in re.findall(r"<a\s+(?:name|id)=\"([^\"]+)\"", line):
                found.add(a)
        cache[path] = found
    return cache[path]


def links(text):
    """(line number, target) for each link outside code."""
    fence = False
    for n, line in enumerate(text.splitlines(), 1):
        if FENCE.match(line):
            fence = not fence
            continue
        if fence:
            continue
        bare = re.sub(r"(`+)(?:(?!\1).)*?\1", "", line)  # inline code
        for m in LINK.finditer(bare):
            yield n, m.group(1)
        m = REFDEF.match(bare)
        if m:
            yield n, m.group(1)
        for m in IMG.finditer(bare):
            yield n, m.group(1)


def check(md):
    bad = []
    for n, target in links(md.read_text(errors="replace")):
        if re.match(r"^[a-z][a-z0-9+.-]*:", target, re.I):
            continue  # http:, https:, mailto: ...
        path, _, frag = target.partition("#")
        dest = (md.parent / path).resolve() if path else md
        if path and not dest.exists():
            bad.append(f"{md.relative_to(ROOT)}:{n}: {target}: no such file")
            continue
        if frag and dest.is_file() and dest.suffix == ".md" and frag.lower() not in anchors(dest):
            bad.append(f"{md.relative_to(ROOT)}:{n}: {target}: no heading #{frag} in {dest.relative_to(ROOT)}")
    return bad


def main():
    if len(sys.argv) > 1 and sys.argv[1] in ("-h", "--help"):
        print(__doc__)
        return 0
    if len(sys.argv) > 1:
        files = [Path(a).resolve() for a in sys.argv[1:]]
    else:
        files = [ROOT / f for f in DEFAULT if (ROOT / f).exists()]
        for t in TREES:
            files += sorted(p for p in (ROOT / t).rglob("*.md")
                            if not {"build", "target", "node_modules"} & set(p.relative_to(ROOT).parts))
    bad = []
    count = 0
    for md in files:
        if not md.exists():
            bad.append(f"{md}: no such file")
            continue
        found = check(md)
        count += 1
        bad += found
    for b in bad:
        print(b)
    print(f"linkcheck: {count} files, {len(bad)} broken links")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
