#!/usr/bin/env python3
"""Builds gui-mod's data/ folder: the game's gui/game_global.guic with a window added to the title screen.

  make-data.py OUT [--dat DAT]      writes OUT/data/gui/game_global.guic

DAT is the game's bionicle.dat (default: $BH_DAT, else run/game/bionicle.dat of this tree). The script reads
the file out of the dat (tools/datfile.py), finds the window "MainMenu" (the title: the logo and "Press any
button"), and adds a child window before its button list. The added lines are the whole mod:

  Begin Text                         a text window, in the GUI's units (640x480)
  Name GuiModBanner
  Position 120,212                   between the logo and "Press any button"
  Size 400,20
  Style SMALLWHITE1                  a style of the game's (white, small)
  align center
  Text ? gui_demo_text 0             the text: gui-demo's query, asked each time the window draws
  OnActivate gui_demo_opened int 7   gui-demo's actions: when the title opens (with the number 7) ...
  OnProcess gui_demo_tick            ... and every frame it is up
  End

The game tries game_global.guic before game_global.gui (GUIMaker::LoadScript), and the dat has only the
.guic, so that is the name to replace.
"""
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import datfile  # noqa: E402

ADDED = [
    "Begin Text",
    "Name GuiModBanner",
    "Position 120,212",
    "Size 400,20",
    "Style SMALLWHITE1",
    "align center",
    "Text ? gui_demo_text 0",
    "OnActivate gui_demo_opened int 7",
    "OnProcess gui_demo_tick",
    "End",
]


def main():
    args = sys.argv[1:]
    if not args or args[0].startswith("-"):
        print(__doc__, file=sys.stderr)
        return 2
    out = Path(args[0])
    dat = Path(os.environ.get("BH_DAT", ROOT / "run" / "game" / "bionicle.dat"))
    if args[1:2] == ["--dat"]:
        dat = Path(args[2])
    if not dat.exists():
        print(f"make-data.py: no {dat} (set BH_DAT or --dat to your bionicle.dat)", file=sys.stderr)
        return 1
    _, files = datfile.read_dat(dat)
    entry = next((f for f in files if f[0].lower() == "gui\\game_global.guic"), None)
    if entry is None or entry[4]:
        print(f"make-data.py: {dat} has no unpacked gui\\game_global.guic", file=sys.stderr)
        return 1
    with open(dat, "rb") as f:
        f.seek(entry[1])
        text = f.read(entry[2]).decode("latin-1")
    lines = text.split("\r\n")
    try:
        at = next(i for i, l in enumerate(lines) if l.strip() == "Name MainMenu")
        at = next(i for i in range(at, len(lines)) if lines[i].strip() == "Begin List")
    except StopIteration:
        print("make-data.py: no window MainMenu with a list in the script: a different game version?", file=sys.stderr)
        return 1
    lines[at:at] = ADDED
    dest = out / "data" / "gui" / "game_global.guic"
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes("\r\n".join(lines).encode("latin-1"))
    print(f"{dest}: the game's script with {len(ADDED)} lines added to MainMenu")
    return 0


if __name__ == "__main__":
    sys.exit(main())
