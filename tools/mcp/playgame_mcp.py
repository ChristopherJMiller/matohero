#!/usr/bin/env python3
"""An MCP server (stdio, JSON-RPC 2.0) that exposes tools/playgame's commands as tools.

  PLAYGAME_OWNER=NAME [BH_PLAY_DIR=DIR] python3 tools/mcp/playgame_mcp.py

Each tool runs this tree's tools/playgame with the same arguments a shell line would give it, so everything
playgame does stays as it is: the game lock and the Linux lock (start queues with wait=true), the session's
owner, the private Xvfb, software rendering (llvmpipe and lavapipe only), the muted sound, the crash report.
The server adds three rules of its own: it refuses to run without an owner (PLAYGAME_OWNER, or the workspace's
name when it runs inside a tools/workspace.py worktree, as playgame defaults it; every session has an owner);
it drops DISPLAY and WAYLAND_DISPLAY from playgame's environment (never the desktop); and it offers neither
playgame's --sound (aloud under Wine) nor stop's --force (only the owner stops a session).

Tools: playgame_start, playgame_key, playgame_keys, playgame_hold, playgame_mouse, playgame_pad,
playgame_shot (the screenshot's path, and the picture itself, scaled to 512 pixels wide when ImageMagick is
there), playgame_wait, playgame_status, playgame_log, playgame_stop, and playgame_run (one run of the Linux
build without a session: playgame run --linux; with `route`, a list of playgame command lines, the run is driven
like a session, playgame run --route, and its screenshots come back). Each takes `linux` (the native Linux build's
session, as playgame's --linux).

Nothing turns it on by itself: an MCP client is configured to start it (CONTRIBUTING.md, "Tools").
It uses only Python's standard library.
"""
import base64
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
PLAYGAME = ROOT / "tools" / "playgame"
sys.path.insert(0, str(ROOT / "tools"))
VERSIONS = ("2025-06-18", "2025-03-26", "2024-11-05")

LINUX = {"type": "boolean", "description": "the native Linux build's session (playgame --linux)", "default": False}


def schema(props, required=()):
    props = dict(props, linux=LINUX)
    return {"type": "object", "properties": props, "required": list(required), "additionalProperties": False}


TOOLS = [
    ("playgame_start", "Start a headless game session (tools/playgame start). wait=true queues behind another "
     "session instead of failing with 75. Without exe: the original under Wine, or this tree's build-linux/bionicle "
     "with linux=true. Boot takes minutes: the movies play; take a screenshot before each key on the save screens.",
     schema({"exe": {"type": "string", "description": "the exe to run (a build)"},
             "wait": {"type": "boolean", "default": True},
             "timeout": {"type": "number", "description": "minutes before playgame ends the session (default 120)"},
             "prefix": {"type": "string", "description": "Wine only: a copy of run/prefix to use"},
             "plugins": {"type": "string", "description": "a folder of plugin folders for a BH_PLUGINS=ON exe"},
             "args": {"type": "array", "items": {"type": "string"}, "description": "arguments for the game"}})),
    ("playgame_run", "Linux only: run the Linux build once, without a session, on a private Xvfb until the game "
     "exits or timeout seconds pass (default 600); returns the log's tail and the exit status (124: the timeout "
     "stopped it). Takes no lock: it may run alongside a session. With route (playgame command lines: "
     "[\"wait 60\", \"shot title\", \"key Return\", \"pad attach\", ...]) the run is driven like a session and "
     "stopped after the last line; its screenshots come back with image=true (default), at most 8.",
     schema({"exe": {"type": "string", "description": "the exe to run (default build-linux/bionicle)"},
             "timeout": {"type": "number", "description": "seconds before the game is stopped (default 600)"},
             "out": {"type": "string", "description": "the run's folder (default the Linux session folder's run/)"},
             "plugins": {"type": "string", "description": "a folder of plugin folders for a BH_PLUGINS=ON exe"},
             "lines": {"type": "integer", "description": "lines of the log to return (default 20)"},
             "route": {"type": "array", "items": {"type": "string"},
                       "description": "playgame commands, one a line: key, keys, hold, down, up, mouse, shot, wait, "
                                      "pad (playgame run --route)"},
             "image": {"type": "boolean", "default": True, "description": "return the route's screenshots"},
             "args": {"type": "array", "items": {"type": "string"}, "description": "arguments for the game"}})),
    ("playgame_key", "Press one key (xdotool names: Return, Escape, Up, space, KP_0 ...), held 0.3 s or hold s.",
     schema({"key": {"type": "string"}, "hold": {"type": "number"}}, ["key"])),
    ("playgame_keys", "Press keys in order: \"Return wait:4 Down Return\"; KEY:HOLD holds one longer.",
     schema({"keys": {"type": "string"}, "gap": {"type": "number", "description": "seconds after each (0.5)"}},
            ["keys"])),
    ("playgame_hold", "Hold several keys together for some seconds (walk and turn): \"Up Left\"; mouse1..mouse5 "
     "are mouse buttons.", schema({"keys": {"type": "string"}, "seconds": {"type": "number"}}, ["keys", "seconds"])),
    ("playgame_mouse", "Mouse: action move X Y | rel DX DY [STEPS] | click [BUTTON] [HOLD] | down B | up B.",
     schema({"action": {"type": "string", "enum": ["move", "rel", "click", "down", "up"]},
             "args": {"type": "array", "items": {"type": ["string", "number"]}}}, ["action"])),
    ("playgame_pad", "Linux only: a virtual gamepad line, e.g. [\"attach\"], [\"press\", 0, \"a\"], "
     "[\"axis\", 0, \"leftx\", -32768] (docs/running.md, playgame --linux).",
     schema({"args": {"type": "array", "items": {"type": ["string", "number"]}}}, ["args"])),
    ("playgame_shot", "Take a screenshot; returns its path and, with image=true (default), the picture.",
     schema({"name": {"type": "string", "description": "file name in the session folder, or a path with /"},
             "image": {"type": "boolean", "default": True}}, ["name"])),
    ("playgame_wait", "Wait some seconds (returns early if the game ends or crashes).",
     schema({"seconds": {"type": "number"}}, ["seconds"])),
    ("playgame_status", "Whether the session runs: uptime, owner, crash.", schema({})),
    ("playgame_log", "The game's log (Wine noise filtered) and any crash.",
     schema({"lines": {"type": "integer"}, "all": {"type": "boolean"}})),
    ("playgame_stop", "End your own session (never another owner's); first cancels your own detached starts still "
     "queued in the session folder.", schema({})),
]


def words(v):
    return [str(x) for x in (v or [])]


def argv_for(name, a):
    """playgame's command line for a tool call."""
    cmd = name.removeprefix("playgame_")
    if cmd == "start":
        out = ["start"]
        if a.get("exe"):
            out += ["--exe", a["exe"]]
        if a.get("wait", True):
            out.append("--wait")
        if a.get("timeout"):
            out += ["--timeout", str(a["timeout"])]
        if a.get("prefix"):
            out += ["--prefix", a["prefix"]]
        if a.get("plugins"):
            out += ["--plugins", a["plugins"]]
        if a.get("args"):
            out += ["--"] + words(a["args"])
        return out
    if cmd == "run":
        out = ["run"]
        for k in ("exe", "timeout", "out", "plugins", "lines", "route"):
            if a.get(k) is not None:
                out += ["--" + k, str(a[k])]
        if a.get("args"):
            out += ["--"] + words(a["args"])
        return out
    if cmd == "key":
        return ["key", a["key"]] + ([str(a["hold"])] if a.get("hold") else [])
    if cmd == "keys":
        return ["keys", a["keys"]] + (["--gap", str(a["gap"])] if a.get("gap") is not None else [])
    if cmd == "hold":
        return ["hold", a["keys"], str(a["seconds"])]
    if cmd == "mouse":
        return ["mouse", a["action"]] + words(a.get("args"))
    if cmd == "pad":
        return ["pad"] + words(a["args"])
    if cmd == "shot":
        return ["shot", a["name"]]
    if cmd == "wait":
        return ["wait", str(a["seconds"])]
    if cmd == "log":
        return ["log"] + ([str(a["lines"])] if a.get("lines") else []) + (["--all"] if a.get("all") else [])
    return [cmd]  # status, stop


def in_workspace():
    """The working directory is in a tools/workspace.py worktree: playgame defaults the owner to its name."""
    try:
        from workspace import current
        return current() is not None
    except Exception:  # noqa: BLE001
        return False


def picture(path):
    """The screenshot as MCP image content, scaled down when ImageMagick is there."""
    data = None
    magick = shutil.which("magick")
    if magick:
        r = subprocess.run([magick, str(path), "-resize", "512x", "png:-"], capture_output=True)
        if r.returncode == 0:
            data = r.stdout
    if data is None:
        data = Path(path).read_bytes()
    return {"type": "image", "data": base64.b64encode(data).decode(), "mimeType": "image/png"}


def call(name, a):
    if name not in {t[0] for t in TOOLS}:
        raise KeyError(name)
    if not os.environ.get("PLAYGAME_OWNER") and not in_workspace():
        return [{"type": "text", "text": "refused: start the server with PLAYGAME_OWNER set (the session's owner)"}], True
    if name in ("playgame_pad", "playgame_run") and not a.get("linux"):
        return [{"type": "text", "text": f"{name.removeprefix('playgame_')} is for the Linux build only "
                                         "(linux=true)"}], True
    if name == "playgame_run" and a.get("timeout") is not None and float(a["timeout"]) <= 0:
        return [{"type": "text", "text": "run needs a timeout above 0 seconds"}], True
    route = None
    if name == "playgame_run" and a.get("route"):
        # The lines go to playgame as a route file, a temporary one.
        route = tempfile.NamedTemporaryFile("w", prefix="playgame-route-", suffix=".txt", delete=False)
        route.write("".join(str(l).replace("\n", " ") + "\n" for l in a["route"]))
        route.close()
        a = dict(a, route=route.name)
    argv = [sys.executable, str(PLAYGAME)] + (["--linux"] if a.get("linux") else []) + argv_for(name, a)
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    limit = None if name == "playgame_start" else float(a.get("seconds", 0)) + 600
    if name == "playgame_run" and limit is not None:
        limit += float(a.get("timeout") or 600)
    try:
        r = subprocess.run(argv, cwd=os.getcwd(), env=env, capture_output=True, text=True, timeout=limit,
                           stdin=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        return [{"type": "text", "text": f"playgame {name} did not return in {limit:.0f} s"}], True
    finally:
        if route is not None:
            os.unlink(route.name)
    text = (r.stdout + r.stderr).strip() or f"(exit {r.returncode})"
    if r.returncode:
        text += f"\n(playgame exit {r.returncode}{': busy' if r.returncode == 75 else ''})"
    content = [{"type": "text", "text": text}]
    if name == "playgame_shot" and r.returncode == 0 and a.get("image", True):
        path = r.stdout.strip().splitlines()[-1] if r.stdout.strip() else ""
        if path and Path(path).exists():
            content.append(picture(path))
    if route is not None and a.get("image", True):
        # The route's shots: playgame prints each one's path on a line of its own.
        shots = [l.strip() for l in r.stdout.splitlines() if l.strip().endswith(".png") and Path(l.strip()).exists()]
        content += [picture(s) for s in shots[:8]]
    return content, r.returncode != 0


def handle(msg):
    method, mid = msg.get("method"), msg.get("id")
    if mid is None:
        return None  # a notification (notifications/initialized, cancelled ...)
    if method == "initialize":
        asked = (msg.get("params") or {}).get("protocolVersion")
        return {"jsonrpc": "2.0", "id": mid, "result": {
            "protocolVersion": asked if asked in VERSIONS else VERSIONS[0],
            "capabilities": {"tools": {}},
            "serverInfo": {"name": "bh-playgame", "version": "0.1.0"},
            "instructions": "Headless BIONICLE Heroes sessions through tools/playgame. Start with "
                            "playgame_start, look with playgame_shot before each key, always playgame_stop."}}
    if method == "ping":
        return {"jsonrpc": "2.0", "id": mid, "result": {}}
    if method == "tools/list":
        return {"jsonrpc": "2.0", "id": mid, "result": {"tools": [
            {"name": n, "description": d, "inputSchema": s} for n, d, s in TOOLS]}}
    if method == "tools/call":
        p = msg.get("params") or {}
        try:
            content, err = call(p.get("name"), p.get("arguments") or {})
        except KeyError:
            return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32602, "message": f"no tool {p.get('name')}"}}
        except Exception as exc:  # a bad argument: report it as the tool's error
            content, err = [{"type": "text", "text": f"error: {exc!r}"}], True
        return {"jsonrpc": "2.0", "id": mid, "result": {"content": content, "isError": err}}
    return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32601, "message": f"no method {method}"}}


def main():
    if len(sys.argv) > 1 and sys.argv[1] in ("-h", "--help"):
        print(__doc__)
        return 0
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except json.JSONDecodeError as exc:
            reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": str(exc)}}
        else:
            reply = handle(msg) if isinstance(msg, dict) else {
                "jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "batches are not supported"}}
        if reply is not None:
            sys.stdout.write(json.dumps(reply) + "\n")
            sys.stdout.flush()
    return 0


if __name__ == "__main__":
    sys.exit(main())
