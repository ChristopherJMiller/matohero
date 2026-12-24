#!/usr/bin/env python3
"""Write an LLVM VFS overlay that makes directories case-insensitive, for the clang build.

  tools/vfsoverlay.py OUT.yaml [--replace FILE=COPY ...] [--file PATH=TARGET ...] [DIR ...]

The 2003 headers and libraries were written for Windows' file system: the source includes
<windows.h> (the Platform SDK has Windows.h), headers include each other in other cases than
their names, and the link asks for user32.lib (User32.Lib). clang (-ivfsoverlay) and lld-link
(/vfsoverlay:) look a name up in the overlay first, without regard to case, and fall back to the
real file system for anything else. Every file under each DIR is listed by its real name.
--replace serves COPY in place of FILE (a header patched for clang, cmake/msvc71-fixes.cmake).
--file serves TARGET at PATH, which need not exist: the original's blobs the clang build
generates into its own directory, at build/gen/<name>.inc where the sources include them
(tools/blobs.py). clang reports TARGET as the file it read (dependencies, __FILE__).
"""
import json
import sys
from pathlib import Path


def entries(d, replace):
    out = []
    for p in sorted(d.iterdir()):
        if p.is_dir():
            out.append({"name": p.name, "type": "directory", "contents": entries(p, replace)})
        elif p.is_file():
            out.append({"name": p.name, "type": "file", "external-contents": str(replace.pop(p, p))})
    return out


def main():
    args = sys.argv[2:]
    out = Path(sys.argv[1])
    replace, files = {}, {}
    while args[:1] in (["--replace"], ["--file"]):
        name, _, copy = args[1].partition("=")
        if args[0] == "--replace":
            replace[Path(name).resolve()] = Path(copy).resolve()
        else:
            path = Path(name).absolute()
            files.setdefault(path.parent, []).append((path.name, Path(copy).absolute()))
        args = args[2:]
    roots = []
    for d, names in sorted(files.items()):
        roots.append({"name": str(d), "type": "directory",
                      "contents": [{"name": n, "type": "file", "external-contents": str(c)} for n, c in sorted(names)]})
    for arg in args:
        d = Path(arg).resolve()
        if not d.is_dir():
            sys.exit(f"tools/vfsoverlay.py: {arg} is not a directory")
        # The root keeps the path as given (clang looks it up as the -imsvc/-libpath spelling).
        roots.append({"name": str(Path(arg).absolute()), "type": "directory", "contents": entries(d, replace)})
    if replace:
        sys.exit(f"tools/vfsoverlay.py: --replace names files outside the directories: {sorted(map(str, replace))}")
    text = json.dumps({"version": 0, "case-sensitive": "false", "roots": roots}, indent=1) + "\n"
    if not out.exists() or out.read_text() != text:
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text)


if __name__ == "__main__":
    main()
