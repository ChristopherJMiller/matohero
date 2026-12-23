#!/usr/bin/env python3
"""The DIK table test (docs/linux.md 5.4, L5): the Linux build's keyboard reaches every key the game names.

    tools/diktable.py [--sdl-header H] [--nuconfig FILE]... [--mappings FILE]... [-v]

The port turns SDL's scancodes (USB HID usages) into DirectInput key codes (port/shim/dinput.c, sdl_to_dik);
the game knows keys only by those codes: nuconfig.txt's key names (NuConfigKeyNames, src/stubs/0x6115c8.c:
the index is the code), the built-in keyboard configurations (PcStaticInputConfigs' "KeyboardMouse" and
"Keyboard", pcapi.cpp), and the configurations the controls menu saves (Mappings.dat).  Checked:

1. every entry of the table agrees with DirectInput's name for its code (SDL_SCANCODE_LEFTBRACKET is
   DIK_LBRACKET; an alias list below for the names that differ), or, for codes dinput.h has no name for,
   with what Windows sends for that usage. DirectInput's names are the game's (NUKEY_ for DIK_) where the
   game's table is right: it isn't at 0x54-0x57 (two off: the original names 0x55 F11, 0x56 F12 and 0x57 F13,
   so its "F13" is the F11 key, "F12" the <> key, and F12 has no name) nor at 0x98 (NEXTTRACK, which is 0x99);
2. every key the game names is reached by some scancode, except the ones no USB keyboard sends on Windows
   either (UNREACHABLE, each with its reason): a key that becomes reachable must leave that list;
3. every key the built-in keyboard configurations bind, and every key bound in each --nuconfig file (default:
   the main tree's run/game/nuconfig.txt, the installer's) and each --mappings file, is reached.

Exit status 0 when all hold; the report lists what failed.
"""
import argparse
import re
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent

# SDL names whose NUKEY_ name differs (the rest match after the prefixes).
ALIASES = {
    "BACKSPACE": "BACK", "LEFTBRACKET": "LBRACKET", "RIGHTBRACKET": "RBRACKET", "NONUSHASH": "BACKSLASH",
    "CAPSLOCK": "CAPITAL", "SCROLLLOCK": "SCROLL", "NUMLOCKCLEAR": "NUMLOCK", "PRINTSCREEN": "SYSRQ",
    "PAGEUP": "PRIOR", "PAGEDOWN": "NEXT", "KP_DIVIDE": "DIVIDE", "KP_MULTIPLY": "MULTIPLY",
    "KP_MINUS": "SUBTRACT", "KP_PLUS": "ADD", "KP_ENTER": "NUMPADENTER", "KP_PERIOD": "DECIMAL",
    "NONUSBACKSLASH": "OEM_102", "APPLICATION": "APPS", "LCTRL": "LCONTROL", "LALT": "LMENU", "LGUI": "LWIN",
    "RCTRL": "RCONTROL", "RALT": "RMENU", "RGUI": "RWIN", "KP_COMMA": "ABNT_C2", "INTERNATIONAL1": "ABNT_C1",
    "INTERNATIONAL2": "KANA", "INTERNATIONAL3": "YEN", "INTERNATIONAL4": "CONVERT",
    "INTERNATIONAL5": "NOCONVERT", "MEDIA_PREVIOUS_TRACK": "PREVTRACK", "MEDIA_NEXT_TRACK": "NEXTTRACK", "MEDIA_STOP": "MEDIASTOP",
    "MEDIA_PLAY_PAUSE": "PLAYPAUSE", "MEDIA_SELECT": "MEDIASELECT", "AC_SEARCH": "WEBSEARCH",
    "AC_HOME": "WEBHOME", "AC_BACK": "WEBBACK", "AC_FORWARD": "WEBFORWARD", "AC_STOP": "WEBSTOP",
    "AC_REFRESH": "WEBREFRESH", "AC_BOOKMARKS": "WEBFAVORITES",
}
ALIASES.update({f"KP_{d}": f"NUMPAD{d}" for d in range(10)})

# dinput.h's names where the game's table (NuConfigKeyNames, checked against the original exe) differs.
DINPUT_FIXES = {0x54: "", 0x55: "", 0x56: "OEM_102", 0x57: "F11", 0x58: "F12", 0x64: "F13", 0x98: "",
                0x99: "NEXTTRACK"}

# Codes dinput.h has no name for, and what Windows makes of a USB keyboard's usage there (the same code).
UNNAMED = {
    "KP_EQUALS": 0x59,              # keypad = (Mac keyboards): set 1 0x59; DIK_NUMPADEQUALS is NEC PC-98's
    **{f"F{n}": 0x67 + n - 16 for n in range(16, 24)},  # F16-F23: 0x67-0x6e
    "F24": 0x76,
}

# Keys the game names that no USB keyboard sends through Windows' translation (nor, so, through SDL here).
UNREACHABLE = {
    "NUMPADEQUALS": "NEC PC-98 (a USB keypad = sends 0x59)",
    "NUMPADCOMMA": "NEC PC-98 (a USB keypad , sends DIK_ABNT_C2)",
    "AT": "NEC PC-98", "COLON": "NEC PC-98", "UNDERLINE": "NEC PC-98", "STOP": "NEC PC-98",
    "KANJI": "NEC PC-98 (Japanese USB keyboards send their kanji key as DIK_GRAVE)",
    "AX": "Japan AX", "UNLABELED": "J3100",
    "NEXTTRACK": "the game's name for 0x98; DIK_NEXTTRACK is 0x99, which the next-track key sends",
    "OEM_102": "the game's name for 0x54 (its table is two off there); the <> key sends 0x56, \"NUKEY_F12\"",
    "F11": "the game's name for 0x55 (two off); the F11 key sends 0x57, \"NUKEY_F13\"",
    "CALCULATOR": "no SDL scancode (SDL 3 dropped the launch keys)",
    "MYCOMPUTER": "no SDL scancode (SDL 3 dropped the launch keys)",
    "MAIL": "no SDL scancode (SDL 3 dropped the launch keys)",
}


def main_tree():
    try:
        common = subprocess.run(["git", "-C", str(HERE), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                                capture_output=True, text=True, check=True).stdout.strip()
        return Path(common).parent
    except (OSError, subprocess.CalledProcessError):
        return HERE


def port_table():
    s = (HERE / "port/shim/dinput.c").read_text()
    body = s[s.index("sdl_to_dik["):]
    body = body[:body.index("};")]
    return {int(a): int(b, 16) for a, b in re.findall(r"\[(\d+)\]\s*=\s*(0x[0-9a-f]+)", body)}


def sdl_names(header):
    names = {}
    for name, value in re.findall(r"\bSDL_SCANCODE_([A-Z0-9_]+)\s*=\s*(\d+)", Path(header).read_text()):
        names.setdefault(int(value), name)
    return names


def nukey_names():
    s = (HERE / "src/stubs/0x6115c8.c").read_text()
    names = re.findall(r'^\s*"([^"]*)",', s, re.M)
    return {i: n[len("NUKEY_"):] for i, n in enumerate(names) if n.startswith("NUKEY_")}


def static_keyboard_keys():
    """The keys PcStaticInputConfigs' keyboard configurations bind: kinds 7-9 (one key) and 10 (a key pair).
    The "Keyboard" entry's initializer is shifted in the original (its key pairs start in unknown_9a), so its
    numbers are read as they stand: every value of those two entries above 0 that isn't a kind or a count."""
    s = (HERE / "src/nu2api/nuwin32/pcapi.cpp").read_text()
    keys = {}
    for name in ("KeyboardMouse", "Keyboard"):
        m = re.search(r'\{"%s", 0x[0-9a-f]+, (.*?)\}\}\},' % name, s, re.S)
        nums = [int(x) for x in re.findall(r"\d+", m.group(1))]
        # Skip the GUID tail (0, 0, 80, 73, 68, 86, 73, 68) and read the pairs (kind, key) / triples (10, a, b).
        rest = nums[10:]
        vals = set()
        i = 0
        while i < len(rest):
            kind = rest[i]
            if kind == 10 and i + 2 < len(rest):
                vals.update(rest[i + 1:i + 3])
                i += 3
            elif kind in (7, 8, 9) and i + 1 < len(rest):
                vals.add(rest[i + 1])
                i += 2
            else:
                i += 1
        keys[name] = sorted(v for v in vals if 0 < v < 0xf0)
    return keys


def nuconfig_keys(path, nukeys):
    by_name = {v: k for k, v in nukeys.items()}
    keys = set()
    for line in Path(path).read_bytes().decode("latin-1").splitlines():
        for word in line.split()[1:]:
            if word.upper().startswith("NUKEY_") and word.upper()[6:] in by_name:
                keys.add(by_name[word.upper()[6:]])
    return sorted(keys)


def mappings_keys(path):
    """Mappings.dat: 'VPAM', version 4, then PC_INPUT_CONFIGs (0xdc bytes): the keyboard ones' key bindings."""
    data = Path(path).read_bytes()
    keys = set()
    if data[:4] != b"VPAM" or struct.unpack_from("<I", data, 4)[0] != 4:
        return None
    for off in range(8, len(data) - 0xdb, 0xdc):
        rec = data[off:off + 0xdc]
        if rec[0] == 0 or struct.unpack_from("<I", rec, 0x80)[0] not in (1, 2):
            continue
        for a in range(8):
            kind, x, y = rec[0xa4 + 3 * a:0xa7 + 3 * a]
            if kind == 10:
                keys.update((x, y))
        for b in range(16):
            kind, x = rec[0xbc + 2 * b:0xbe + 2 * b]
            if kind in (7, 8, 9):
                keys.add(x)
    return sorted(k for k in keys if 0 < k < 0xf0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdl-header", default=str(HERE / "build/deps/sdl3/include/SDL3/SDL_scancode.h"))
    ap.add_argument("--nuconfig", action="append")
    ap.add_argument("--mappings", action="append", default=[])
    ap.add_argument("-v", action="store_true", help="list the whole table")
    a = ap.parse_args()
    if not Path(a.sdl_header).exists():
        sys.exit(f"diktable: no {a.sdl_header} (port/deps/build.sh builds SDL3)")
    table, sdl, nukey = port_table(), sdl_names(a.sdl_header), nukey_names()
    dik_names = {**nukey, **DINPUT_FIXES}
    reached = {}
    for sc, dik in table.items():
        reached.setdefault(dik, []).append(sc)
    bad = []

    # 1. Each entry's name.
    for sc, dik in sorted(table.items()):
        name = sdl.get(sc, f"#{sc}")
        want = ALIASES.get(name, name)
        din = dik_names.get(dik, "")
        ok = din == want if din else UNNAMED.get(name) == dik
        if a.v or not ok:
            game = nukey.get(dik, "")
            print(f"  {'ok ' if ok else 'BAD'} SDL_SCANCODE_{name} ({sc}) -> 0x{dik:02x} "
                  f"{('DIK_' + din) if din else '(no DIK name)'}" + (f", the game's {'NUKEY_' + game if game else 'none'}" if game != din else ""))
        if not ok:
            bad.append(f"table: SDL_SCANCODE_{name} -> 0x{dik:02x} ({din or 'unnamed'})")

    # 2. Every named key reached, or known not to be.
    unreached = []
    for dik, name in sorted(nukey.items()):
        if dik >= 0xf0:
            continue
        if dik in reached:
            if name in UNREACHABLE:
                bad.append(f"NUKEY_{name} (0x{dik:02x}) is reached now: take it out of UNREACHABLE")
        elif name in UNREACHABLE:
            unreached.append(f"NUKEY_{name} (0x{dik:02x}): {UNREACHABLE[name]}")
        else:
            bad.append(f"NUKEY_{name} (0x{dik:02x}): no SDL scancode reaches it")
    named = sum(1 for d in nukey if d < 0xf0)
    print(f"keys the game names: {named}, reached {named - len(unreached)}, not reachable on a USB keyboard "
          f"{len(unreached)}:")
    for u in unreached:
        print("  " + u)

    # 3. The bindings.
    sources = {f"PcStaticInputConfigs {k}": v for k, v in static_keyboard_keys().items()}
    for path in a.nuconfig or [str(main_tree() / "run/game/nuconfig.txt")]:
        if Path(path).exists():
            sources[path] = nuconfig_keys(path, nukey)
        else:
            print(f"  (no {path})")
    for path in a.mappings:
        keys = mappings_keys(path)
        if keys is None:
            bad.append(f"{path}: not a version 4 Mappings.dat")
        else:
            sources[path] = keys
    for src, keys in sources.items():
        missing = [k for k in keys if k not in reached]
        print(f"{src}: {len(keys)} keys bound" + (f", unreached {['0x%02x' % k for k in missing]}" if missing else
                                                   ", all reached"))
        bad += [f"{src}: 0x{k:02x} ({nukey.get(k, '?')}) unreached" for k in missing]
    if bad:
        print("DIKTABLE FAIL")
        for b in bad:
            print("  " + b)
        return 1
    print(f"DIKTABLE PASS: {len(table)} scancodes, {len(reached)} key codes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
