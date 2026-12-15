#!/usr/bin/env python3
"""Selftest of tools/regparam.py: hand-assembled functions in a raw image, and the two
functions the rule was worked out on when the exes are present (tools/regparam.py --selftest)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import regparam as R

BASE = 0x400000
# name: (code, expected live-in, expected `ecx?`). Each function is padded to 0x20 bytes.
CASES = [
    # mov eax,[eax]; add eax,[edx]; ret
    ("two scratch parameters", "8b00 0302 c3", {"eax", "edx"}, set()),
    # push ebx; mov ebx,[esp+8]; mov eax,[ebx]; pop ebx; ret           (a save, not a parameter)
    ("saved register", "53 8b5c2408 8b03 5b c3", set(), set()),
    # push esi; push ebx; call +0 (next function); add esp,8; ret      (pushed as arguments, never popped)
    ("callee-saved registers pushed as arguments", "56 53 e8 00000000 83c408 c3".replace("e8 00000000", "e8 19000000"), {"esi", "ebx"}, set()),
    # push ecx; mov [esp],eax... : push ecx; fld [esp+8]; fstp [esp]; pop ecx; ret   (a 4-byte frame)
    ("push ecx frame with pop ecx", "51 d9442408 d91c24 59 c3", set(), set()),
    # xor eax,eax; sub edx,edx; ret
    ("xor and sub are writes", "33c0 2bd2 c3", set(), set()),
    # test ecx,ecx; je +5; mov eax,1; ret
    ("read in a test", "85c9 7405 b801000000 c3", {"ecx"}, set()),
    # cmp [esp+4],0; je +5; mov esi,1; mov eax,esi; ret                (defined on one path only)
    ("defined on one path only", "837c240400 7405 be01000000 8bc6 c3", {"esi"}, set()),
    # mov edx,[esp+4]; call case 0; ret                                 (inherits eax from its callee)
    ("forwarder inherits the callee's register", "8b542404 e8 %s c3", {"eax"}, set()),
    # push ecx; mov eax,[esp+8]; mov [esp],eax; add esp,4; ret          (ambiguous without callers)
    ("push ecx frame without pop", "51 8b442408 890424 83c404 c3", set(), {"ecx"}),
    # mov eax,[esp+4]; jmp [eax*4+table]; table: 2 entries; L0: mov eax,edi; ret; L1: xor eax,eax; ret
    ("jump table", "8b442404 ff2485 %s 8bc7 c3 33c0 c3", {"edi"}, set()),
    # push ebp; mov ebp,esp; mov eax,[ebp+8]; leave; ret                (ebp frames are ignored)
    ("ebp frame", "55 8bec 8b4508 c9 c3", set(), set()),
]


def build_image():
    blob, starts = bytearray(), []
    for i, (name, code, _, _) in enumerate(CASES):
        start = BASE + 0x20 * i
        if name.startswith("forwarder"):
            rel = (BASE - (start + 4 + 5)) & 0xFFFFFFFF
            code = code % rel.to_bytes(4, "little").hex()
        if name == "jump table":
            code = code % (start + 0x14).to_bytes(4, "little").hex()
        b = bytearray(bytes.fromhex(code.replace(" ", "")))
        if name == "jump table":
            body = b[:11]                       # the load and the jmp
            l0, l1 = start + 11, start + 14
            b = body + bytes.fromhex("8bc7c333c0c3") + b"\xcc" * (0x14 - 17)
            b += l0.to_bytes(4, "little") + l1.to_bytes(4, "little")
        assert len(b) <= 0x20, name
        blob += b + b"\xcc" * (0x20 - len(b))
        starts.append(start)
    image = R.Image(raw=bytes(blob) + b"\xcc" * 16, base=BASE)
    image.set_starts(starts)
    return image, starts


def main():
    image, starts = build_image()
    bad = 0
    for (name, _, want, maybe), start in zip(CASES, starts):
        info = R.analyze(image, start)
        ok = info.live_in == want and info.maybe == maybe
        bad += not ok
        print(f"{'ok  ' if ok else 'FAIL'} {name}: {R.fmt(info.live_in, info.maybe)}" + ("" if ok else f" (want {R.fmt(want, maybe)})"))
    # A caller settles `ecx?`: mov ecx,[esp+4]; call <push ecx frame without pop>.
    idx = next(i for i, c in enumerate(CASES) if c[0] == "push ecx frame without pop")
    # the case-2 function's call lands on case 3 (offset 0x19 past the call): its callers are found by the scan
    sites = image.call_sites()
    ok = starts[3] in sites and starts[0] in sites
    bad += not ok
    print(f"{'ok  ' if ok else 'FAIL'} call sites found by the raw scan: {sorted(hex(t) for t in sites)}")
    regs, unsure, _ = R.resolve(image, starts[idx])
    ok = regs == set() and unsure == {"ecx"}
    bad += not ok
    print(f"{'ok  ' if ok else 'FAIL'} ecx? stays unsure without callers")
    if (R.ROOT / "orig" / "Bionicle.exe").exists() and (R.ROOT / "build" / "report.json").exists():
        orig, ours, entries, sizes = R.load_project()
        for addr, want in ((0x4DDAA0, {"eax", "edx", "ebx"}), (0x4D89B0, {"ebx", "esi"}), (0x4DDD90, set()), (0x540370, {"edx", "esi", "ecx", "edi"})):
            regs, unsure, sites = R.resolve(orig, addr)
            ok = regs == want
            bad += not ok
            print(f"{'ok  ' if ok else 'FAIL'} original {addr:#x}: {R.fmt(regs, unsure)}, {len(sites)} call sites")
    print("selftest:", "FAILED" if bad else "passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
