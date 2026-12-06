#!/usr/bin/env python3
"""Tests for tools/permmoves.py's statement-swap safety (run: tools/permmoves_test.py)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import permmoves  # noqa: E402


def swaps(body):
    return permmoves.swap_statements(body)


def pair(a, b):
    """True when swap_statements will swap the two adjacent statements a and b."""
    return bool(swaps(f"\n    {a}\n    {b}\n"))


CASES = [
    # ReadSplineSet (db8a4a38): a union pointer's advance moved above stores through it
    ("dptr.f32[0] = ptr.f32[0];", "dptr.u8 += size;", False),
    ("ptr.u8 += 12;", "dptr.f32[1] = ptr.f32[1];", False),
    ("dptr.f32[0] = ptr.f32[0];", "dptr.f32[2] = ptr.f32[2];", False),  # conservative
    # a pointer advanced against a use of it
    ("p = p + 4;", "x = p->a;", False),
    ("x = p->a;", "p->a = 1;", False),
    ("p->pos.x = 1.0f;", "y = p->pos.y;", False),
    # a store through memory against the same member read through another pointer
    ("p->x = 1.0f;", "y = q->x;", False),
    ("v[2] = 1;", "y = v[1];", False),
    # independent
    ("a = 1;", "b = 2;", True),
    ("p->a = 1;", "p->b = 2;", True),
    ("p->a = x;", "y = q->b;", True),
]


def main():
    bad = 0
    for a, b, want in CASES:
        got = pair(a, b)
        if got != want:
            bad += 1
            print(f"FAIL: {a!r} / {b!r}: swapped={got}, want {want}")
    print(f"{len(CASES) - bad}/{len(CASES)} passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
