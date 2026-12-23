#!/usr/bin/env python3
"""Tests for tools/datacheck.py's pure helpers (no reccmp, no exe needed).

  tools/datacheck_test.py

Pins the parts whose mistakes would silently change the report: how code-derived references
vote for a symbol's original address (the file-static swap of creature_rahkshi.cpp and
creature_lerahk.cpp, where reccmp paired two `Timer`s by name, is the case that matters), the
alignment of two disassemblies, the classes, coverage arithmetic and the C-string test used for
pointers to unannotated strings.
"""
import collections
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import datacheck as dc  # noqa: E402


class Votes(unittest.TestCase):
    def container(self, r):
        # our symbols: 0x1000 (16 bytes), 0x2000 (4 bytes)
        for start, size in ((0x1000, 16), (0x2000, 4)):
            if start <= r < start + size:
                return start, r - start
        return None

    def test_offsets_vote_for_the_start(self):
        # Three references into one table at offsets 0, 4 and 12 all imply 0x9000.
        votes = dc.vote_bases([(0x9000, 0x1000), (0x9004, 0x1004), (0x900c, 0x100c)], self.container)
        self.assertEqual(votes[0x1000], collections.Counter({0x9000: 3}))
        self.assertEqual(dc.decide(votes[0x1000]), 0x9000)

    def test_outside_any_symbol_is_ignored(self):
        votes = dc.vote_bases([(0x9000, 0x3000)], self.container)
        self.assertEqual(dict(votes), {})

    def test_disagreeing_votes_decide_nothing(self):
        c = collections.Counter({0x9000: 3, 0x9100: 2})
        self.assertIsNone(dc.decide(c))
        self.assertEqual(dc.decide(collections.Counter({0x9000: 4, 0x9100: 1})), 0x9000)  # 80%
        self.assertIsNone(dc.decide(collections.Counter()))

    def test_swapped_statics(self):
        # Two file statics named Timer: ours 0x1000 marked (by reccmp's name pairing) with the
        # other file's address. Every exact reference says the opposite pairing.
        votes = dc.vote_bases([(0x5f9c3c, 0x1000)] * 20 + [(0x5f9b68, 0x2000)] * 11, self.container)
        self.assertEqual(dc.decide(votes[0x1000]), 0x5f9c3c)
        self.assertEqual(dc.decide(votes[0x2000]), 0x5f9b68)


class Align(unittest.TestCase):
    def test_equal_sequences_align_by_index(self):
        a = [("mov", []), ("call", []), ("ret", [])]
        self.assertEqual(dc.align_instructions(a, a), [(0, 0), (1, 1), (2, 2)])

    def test_original_read_past_its_end(self):
        # The original's size is only a bound: padding (int3) after its ret.
        ours = [("push", []), ("ret", [])]
        orig = ours + [("int3", []), ("int3", [])]
        self.assertEqual(dc.align_instructions(orig, ours), [(0, 0), (1, 1)])

    def test_differing_code_aligns_equal_blocks_only(self):
        orig = [("push", []), ("mov", []), ("add", []), ("ret", [])]
        ours = [("push", []), ("lea", []), ("add", []), ("ret", [])]
        self.assertEqual(dc.align_instructions(orig, ours), [(0, 0), (2, 2), (3, 3)])


class Classes(unittest.TestCase):
    def test_same(self):
        self.assertEqual(dc.classify(b"\1\0", b"\1\0", [], True, True), "same")

    def test_zero_in_bss_against_initialised_zero(self):
        self.assertEqual(dc.classify(b"\0\0", b"\0\0", [], True, False), "same, bss")

    def test_missing_initialiser(self):
        self.assertEqual(dc.classify(b"\1\0", b"\0\0", [(0, "", "1", "0")], True, False), "missing-init")

    def test_extra_initialiser(self):
        self.assertEqual(dc.classify(b"\0\0", b"\0\1", [(1, "", "0", "1")], False, True), "extra-init")

    def test_differs(self):
        self.assertEqual(dc.classify(b"\1\0", b"\2\0", [(0, "", "1", "2")], True, True), "differs")


class Coverage(unittest.TestCase):
    def test_union_and_count(self):
        self.assertEqual(dc.interval_union([(5, 8), (0, 2), (1, 4)]), [(0, 4), (5, 8)])
        self.assertEqual(dc.covered_bytes([(0, 10)], [(2, 4), (3, 6), (8, 20)]), 6)

    def test_uncovered_runs(self):
        # nonzero runs [0,10) and [40,50); covered [2,4) and [42,50): the pieces [0,2) and
        # [4,10) are under 16 bytes apart and join; [40,42) stays apart
        self.assertEqual(dc.uncovered_runs([(0, 10), (40, 50)], [(2, 4), (42, 50)]), [(0, 10), (40, 42)])
        self.assertEqual(dc.uncovered_runs([(0, 10)], [(0, 10)]), [])


class Thunks(unittest.TestCase):
    class FakeImg:
        def __init__(self, base, code):
            self.base, self.code = base, code

        def read(self, a, n):
            o = a - self.base
            return self.code[o:o + n] if 0 <= o and o + n <= len(self.code) else None

        def section(self, a):
            return ".text" if self.base <= a < self.base + 0x1000 else None

    def test_jmp_thunk(self):
        # 0x1000: jmp 0x1020 (e9 rel32 = 0x1b); 0x1010: ret
        code = b"\xe9\x1b\0\0\0" + b"\xcc" * 11 + b"\xc3"
        img = self.FakeImg(0x1000, code)
        self.assertEqual(dc.Checker.thunk_target(None, img, 0x1000), 0x1020)
        self.assertIsNone(dc.Checker.thunk_target(None, img, 0x1010))      # not a jmp
        far = self.FakeImg(0x1000, b"\xe9\x00\x10\0\0")                  # jmp out of .text
        self.assertIsNone(dc.Checker.thunk_target(None, far, 0x1000))


class Strings(unittest.TestCase):
    def test_cstring(self):
        self.assertEqual(dc.printable_cstring(b"idle\0shoot\0"), b"idle")
        self.assertIsNone(dc.printable_cstring(b"\0abc"))          # empty
        self.assertIsNone(dc.printable_cstring(b"abc"))            # no NUL
        self.assertIsNone(dc.printable_cstring(b"\x01\x02\0"))     # control bytes: not text
        self.assertEqual(dc.printable_cstring(b"a\tb\n\0"), b"a\tb\n")


if __name__ == "__main__":
    unittest.main()
