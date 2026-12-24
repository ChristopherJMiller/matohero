#!/usr/bin/env python3
"""The video settings of headless runs: the same, realistic ones for every exe (the original, the hooked
original and our builds), as the game looks on period hardware.  tools/rungame and tools/playgame run
this before each game start; it is idempotent and changes nothing when the prefix is already set.

    tools/gamesettings.py            apply (quiet unless something changed)
    tools/gamesettings.py --check    exit 1 if anything would change
    tools/gamesettings.py --undo     take all three back out (the shipped defaults, Wine's own D3DX)
    tools/gamesettings.py --screen   print the resolution, WxH (the virtual desktop's size)

What the game decides from (docs/running.md, "Video settings"), and what this sets in run/prefix:
1. nuconfig.txt: PCLoadNuConfig reads the user folder's copy (%LOCALAPPDATA%\\EIDOS\\BIONICLE Heroes\\
   nuconfig.txt) and falls back to the game folder's, the disc's file (640x480, NU_PCSHADERVER 0,
   NU_PCTEXQUALITY 0).  With shader version 0 PCInitGraphicsCaps picks shader model 1 with software
   vertex processing; texture quality 0 loads the low-resolution characters.  This writes the user
   copy: the shipped file with 1024x768, shader version 3.0 (4) and High textures (1).
2. The GPU: PCDetectGpuVendor knows only NVIDIA cards (pc_gpu_table); without a record
   PCDetectHardwareFeatures turns off shadow maps, depth textures and the extra render targets.  Wine
   reports what HKCU\\Software\\Wine\\Direct3D says (VideoPciVendorID, VideoPciDeviceID,
   VideoMemorySize): a GeForce 7800 GT (0x10de:0x0092, 256 MB), a period card both the game's table
   and Wine's GPU list know (Wine ignores ids outside its list, such as the 7800 GTX's 0x0091).
3. D3DX: the game compiles its generated HLSL at run time (D3DXCompileShader, PCShaderCreateD3DShaders).
   Wine's builtin d3dx9_30 fails the shader model 2.0/3.0 programs, so nothing 3D is drawn.  On Windows
   the installer's DirectX setup installs Microsoft's d3dx9_30.dll; this takes the same file from the
   game's own redistributable (run/game/DirectX_9c_Runtime_aug/Apr2006_d3dx9_30_x86.cab, cabextract)
   into the prefix's syswow64, with HKCU\\Software\\Wine\\DllOverrides d3dx9_30=native,builtin.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import softgpu  # noqa: E402  software rendering only, for every program this tool starts
softgpu.apply()

HERE = Path(__file__).resolve().parent.parent

# The resolution must be the Wine virtual desktop's (tools/rungame and tools/playgame read it from
# here), so the game fills it; with a smaller mode the game's 800x600 window shows white around it.
WIDTH, HEIGHT = 1024, 768
SETTINGS = {
    "NU_PCRESW": WIDTH,
    "NU_PCRESH": HEIGHT,
    "NU_PCSHADERVER": 4,     # shader model 3.0 (1 = 1.1, 2 = 2.0, 3 = 2.x, 4 = 3.0; -1 = best, written back)
    "NU_PCTEXQUALITY": 1,    # High
    "NU_PCANTIALIAS": 0,     # none (the game's default)
    "NU_PCWIDESCREEN": 0,
}
REG = {  # key -> values (int: REG_DWORD, str: REG_SZ)
    r"HKCU\Software\Wine\Direct3D": {"VideoPciVendorID": 0x10de, "VideoPciDeviceID": 0x0092, "VideoMemorySize": "256"},
    r"HKCU\Software\Wine\DllOverrides": {"d3dx9_30": "native,builtin"},
}
D3DX_CAB = "DirectX_9c_Runtime_aug/Apr2006_d3dx9_30_x86.cab"


def main_tree():
    try:
        common = subprocess.run(["git", "-C", str(HERE), "rev-parse", "--path-format=absolute",
                                 "--git-common-dir"], capture_output=True, text=True, check=True).stdout.strip()
        return Path(common).parent
    except (subprocess.CalledProcessError, FileNotFoundError):
        return HERE


def prefix():
    return Path(os.environ.get("WINEPREFIX") or main_tree() / "run/prefix")


def user_config():
    users = prefix() / "drive_c/users"
    name = os.environ.get("USER") or ""
    if not name or not (users / name).is_dir():
        cands = [p for p in users.iterdir() if p.is_dir() and p.name not in ("Public", "Default")] if users.is_dir() else []
        if len(cands) != 1:
            sys.exit("gamesettings: can't tell the Wine user folder under %s" % users)
        name = cands[0].name
    return users / name / "AppData/Local/EIDOS/BIONICLE Heroes/nuconfig.txt"


def wanted_config():
    src = main_tree() / "run/game/nuconfig.txt"
    if not src.exists():
        src = main_tree() / "orig/nuconfig.txt"
    text = src.read_bytes().decode("latin-1")
    for key, val in SETTINGS.items():
        pat = re.compile(r"^(%s)([ \t]+)(-?\d+)" % key, re.M)
        if pat.search(text):
            text = pat.sub(lambda m: m.group(1) + m.group(2) + str(val), text, count=1)
        else:
            text = text.rstrip("\r\n") + "\r\n%s\t\t%d\r\n" % (key, val)
    return text.encode("latin-1")


def reg_values(key):
    """KEY's values in user.reg (the text the wineserver saves)."""
    try:
        reg = (prefix() / "user.reg").read_text(errors="replace")
    except OSError:
        return {}
    name = key.split("\\", 1)[1].replace("\\", "\\\\\\\\")
    m = re.search(r"^\[%s\][^\n]*\n(.*?)(?:\n\n|\Z)" % name, reg, re.M | re.S | re.I)
    out = {}
    if m:
        for line in m.group(1).splitlines():
            v = re.match(r'"([^"]+)"=(?:dword:([0-9a-fA-F]+)|"([^"]*)")', line)
            if v:
                out[v.group(1)] = int(v.group(2), 16) if v.group(2) else v.group(3)
    return out


def wine_env():
    env = dict(os.environ, WINEPREFIX=str(prefix()), WINEDEBUG="-all")
    for k in ("DISPLAY", "WAYLAND_DISPLAY"):
        env.pop(k, None)
    return env


def wine_reg(*args):
    r = subprocess.run(["wine", "reg", *args], env=wine_env(), capture_output=True, text=True)
    if r.returncode:
        sys.exit("gamesettings: wine reg %s failed: %s" % (" ".join(args), (r.stdout + r.stderr).strip()))


def d3dx_target():
    return prefix() / "drive_c/windows/syswow64/d3dx9_30.dll"


def d3dx_native():
    """Microsoft's d3dx9_30.dll from the game's DirectX redistributable."""
    for base in (main_tree() / "run/game", main_tree() / "orig/game"):
        cab = base / D3DX_CAB
        if cab.exists():
            break
    else:
        sys.exit("gamesettings: %s missing (tools/rungame setup)" % D3DX_CAB)
    with tempfile.TemporaryDirectory() as tmp:
        r = subprocess.run(["cabextract", "-q", "-F", "d3dx9_30.dll", "-d", tmp, str(cab)], capture_output=True, text=True)
        dll = Path(tmp) / "d3dx9_30.dll"
        if not dll.exists():
            sys.exit("gamesettings: cabextract %s failed: %s" % (cab, r.stderr.strip()))
        return dll.read_bytes()


def d3dx_builtin():
    """Wine's own d3dx9_30.dll (what wineboot put in the prefix), for --undo."""
    wine = shutil.which("wine")
    if wine:
        p = Path(wine).resolve().parent.parent / "lib/wine/i386-windows/d3dx9_30.dll"
        if p.exists():
            return p.read_bytes()
    return None


def is_native(data):
    return data is not None and b"Wine builtin DLL" not in data


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true", help="exit 1 if anything would change")
    ap.add_argument("--undo", action="store_true", help="the shipped settings and Wine's D3DX again")
    ap.add_argument("--screen", action="store_true", help="print the resolution (WxH), the virtual desktop's size")
    ap.add_argument("-v", "--verbose", action="store_true")
    a = ap.parse_args()
    if a.screen:
        print("%dx%d" % (WIDTH, HEIGHT))
        return 0
    cfg, dll = user_config(), d3dx_target()
    have = {k: reg_values(k) for k in REG}
    cur_dll = dll.read_bytes() if dll.exists() else None
    reg_changed = False
    if a.undo:
        if cfg.exists():
            cfg.unlink()
            print("gamesettings: removed", cfg)
        for key, vals in REG.items():
            for k in vals:
                if k in have[key]:
                    wine_reg("delete", key, "/v", k, "/f")
                    reg_changed = True
                    print("gamesettings: removed %s\\%s" % (key, k))
        if is_native(cur_dll):
            builtin = d3dx_builtin()
            if builtin is None:
                sys.exit("gamesettings: can't find Wine's d3dx9_30.dll to put back (wineboot -u does it)")
            dll.write_bytes(builtin)
            print("gamesettings: put Wine's d3dx9_30.dll back in", dll.parent)
    else:
        want = wanted_config()
        cfg_ok = cfg.exists() and cfg.read_bytes() == want
        native = d3dx_native()
        dll_ok = cur_dll == native
        todo = [(key, k, v) for key, vals in REG.items() for k, v in vals.items() if have[key].get(k) != v]
        if a.check:
            if not cfg_ok:
                print("gamesettings: %s differs" % cfg)
            if not dll_ok:
                print("gamesettings: %s is not the game's d3dx9_30.dll" % dll)
            for key, k, v in todo:
                print("gamesettings: %s\\%s is %r, not %r" % (key, k, have[key].get(k), v))
            return 1 if (not cfg_ok or not dll_ok or todo) else 0
        if not cfg_ok:
            cfg.parent.mkdir(parents=True, exist_ok=True)
            cfg.write_bytes(want)
            print("gamesettings: wrote %s (%dx%d, shader 3.0, textures High)" % (cfg, WIDTH, HEIGHT))
        if not dll_ok:
            dll.write_bytes(native)
            print("gamesettings: installed the game's d3dx9_30.dll (Microsoft's, from %s) in %s" % (D3DX_CAB, dll.parent))
        for key, k, v in todo:
            if isinstance(v, int):
                wine_reg("add", key, "/v", k, "/t", "REG_DWORD", "/d", str(v), "/f")
            else:
                wine_reg("add", key, "/v", k, "/t", "REG_SZ", "/d", v, "/f")
            reg_changed = True
            print("gamesettings: set %s\\%s = %s" % (key, k, v))
        if a.verbose and cfg_ok and dll_ok and not todo:
            print("gamesettings: already set")
    if reg_changed:
        # let that wineserver write user.reg and exit, so the game starts its own
        subprocess.run(["wineserver", "-w"], env=wine_env())
    return 0


if __name__ == "__main__":
    sys.exit(main())
