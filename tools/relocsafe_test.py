#!/usr/bin/env python3
"""Tests for tools/relocsafe.py: real hunks and mutants of them.

  tools/relocsafe_test.py          (inside the dev shell: it needs reccmp and capstone)

Each case is one stretch of both listings as reccmp compares them (address, reccmp's text, the
instruction's bytes), copied from orig/Bionicle.exe and our build at main 57ed9e21 (the
generator: build/scratch/c02/gentest.py in worker c02's workspace), or built from such a hunk.
The test diffs the two texts as reccmp does (SequenceMatcherWithPins), checks that reccmp's own
find_effective_match accepts the stretch through a relocation (the hole the check closes), and
then that relocsafe.check() gives the expected verdict.

  safe:     rename (CompoundGeom::UpdateMinMax: the loads of two MtxMul4 arguments and their adds
            exchanged; reccmp excuses it as relocations plus a positional renaming of ecx and
            edx in the adds),
            stack_slots (WeaponResidentManager::Process: a store to [esp+0x1c] past stores to
            [esp+0x14] and [esp+0x18]), push_past_load (GUIMaker::DrawChar: `push gui_char_buf`
            past two pointer loads), x87_products (Action_VisorakLaunch: two products exchanged
            under a faddp), x87_equality (GUI_SaveVidOptions: the operands of an equality-only
            fucompp exchanged), frame_before_escape (a frame store past a pointer store in a
            function that never takes its frame's address);
  rejected: numtx_pretranslate (NuMtxPreTranslate's _31 row as it was before e19's fix: the
            moved faddp regroups (m2*z + m1*y) + m0*x into (m2*z + m0*x) + m1*y), vuvecdistsqr
            (VuVecDistSqr at 57ed9e21, fix list A), load_past_store (GameProgressList::
            InsertBefore, fix list B: the load before->prev past the store node->next through
            another pointer), across_branch (LevelManager::ProcessFaceOn3D: a load moved past a
            je), and the mutants x87_products_fsub (the faddp made fsubp: the exchange now
            changes the value), x87_equality_ordered (the test made `test ah, 0x41`: C0 sees the
            order) and frame_after_escape (the frame's address taken first: the pointer may
            reach the slot).
The audit of 09dd64e4 constructed cases reccmp accepts and that check had accepted wrongly; each
is now rejected for its reason:
  A_fild_fld, A_fisub_fsub   an integer and a float load of the same operand are two values
  B_setb, B_rol              stores capstone 5.0.7 does not report (setb, rol to memory)
  C_ebp_index                ebp as an index in an ebp frame is a frame access
  D_call_esi, D_icall_esi    a call may take an argument in, or write, any register (esi here)
  E_xmm                      xmm registers are resources
  F_ijmp                     an indirect jump with no jump table listed: the blocks are unknown
  G_chain, G_swap_ptrs       reccmp's positional renaming: G_chain is a reorder (the moved line
                             reads what the other writes), G_swap_ptrs exchanges two pointers
and G_consistent (safe) is a consistent renaming: eax and edx exchanged, both rewritten before
the ret. G_* have no relocation: reccmp excuses them positionally. The audit's theoretical case:
T_fnstsw_top (an fld moved past fnstsw, whose reader tests TOP, 0x38: rejected) and its control
T_fnstsw_cc (the reader tests C3 and C2 only, which an fld does not change: safe).
Rounds 3 and 5 add a case per refinement and per named change (R*, A1-E1, comments at each); round 6
(the final audit's named changes, 2026-12-23): J1_table_and_tail_jmp and J1b_table_and_jmp_eax (an
indirect jump in a function with a jump table is no dispatch: rejected) and J5_dispatch_renamed
(the dispatch's index register renamed: safe), U1_funclet_renamed and U2_dead_code_renamed (lines
the walk from the entry cannot reach are checked: rejected), U_padding_control (identical padding
before a label: safe), U4_handler_escaped_frame (code the runtime enters runs after the frame's
address is taken: rejected), B4_jb_after_jl and B5_ja_at_target (a compare swap with a second flags
reader: rejected); S_absorbed_pointer and S_absorbed_control (G), S_address_taken (H),
S_constructor_template (I).
Round 7 (unit chk1, 2026-12-26): S_inner_site_inline, S_inner_site_jump_first (C: bytes inside an
instruction that read as a call are no call target) and S_inner_site_real_call (a real call still
ends a function); B7_hoist_frame_load and B7_hoist_pointer_load (B: a load hoisted above a branch,
safe), B7_store_to_slot_between, B7_pointer_store_between and B7_successor_other_load (a store
between, a store through another pointer between, an arm that begins with another load: rejected,
hoist_variants gives no variant); A7_save_after_early_out, A7_aligned_callee and
A7_callee_pops_args (A: a callee's save the frame walk now proves: popped before a join with an
early out, in an aligned frame, and the caller's own saves across a callee that pops its arguments;
safe, rejected before), A7_callee_reads_reg, A7_callee_callee_reads_reg and A7_callee_passes_reg_on
(the callee, or its callee, reads the register, or the callee passes its entry value on as a stack
argument: rejected).
The audit of round 7 (unit aud1, 2026-12-27): AUD7_aligned_stale_entry_slot and
AUD7_aligned_stale_aligned_slot (A.3: a slot of one region of an aligned frame that persists below esp,
overwritten through the other region, read back as a restore) and AUD7_inner_site_table_overread (C: a
real call inside the span jump_table reads past a table's end) are counterexamples: chk1's code gets
them wrong, main's right; AUD7_table_overread_drops_site (the same span makes caller() drop a real call
of a known function) is wrong on main too (round 6). All four were expected failures (XFAIL) until
chk1's fixes after the audit; they pass now, and XFAIL is empty. AUD7_hoist_x87_between and
AUD7_hoist_addr_reg_written (B: an x87 line, or a write of the load's address register, between the
load and the branch: no variant) pass.
chk1's fixes after the audit: A7_aligned_between_push (A.3: esp moved between the regions by an `add esp`,
a push there writing an entry slot; wrongly safe with the audit's two suggested fixes alone: rejected);
C7_table_bound_guard, C7_table_bound_byte_table, C7_table_bound_paths, C7_table_bound_frame_slot (a jump
table's entries bounded by the code before its dispatch: a cmp and ja, a byte index table, the largest
over the paths, a frame slot), C7_table_bound_bypass, C7_table_bound_slot_store, C7_table_bound_call (no
bound: a path that skips the check, a store or a call between); C7_table_overread_in_range and
C7_table_false_entry_interior (why neither fix the audit offered was taken: the dword after a table can
be an address in the function's range, and an entry read past the table decodes as an instruction whose
interior holds a real call; each fails with that fix alone).
The second audit (aud1) of table_bound: its bound is an upper bound on the indices a run can reach, but
the body takes the bound for the table's extent (its span no site, its entries the function's code),
which needs it not to pass the table's end. AUD8_table_false_fixpoint (the iteration from above keeps a
bound its own false entry supports; from below it is the table's size) and AUD8_table_bound_barrier (a
barrier instruction, rdtsc, between the check and the dispatch passes as writing nothing) were expected
failures until chk1's fixes (the bounds a least fixpoint from below; a barrier ends the walk back), with
C7_table_bound_barriers (every barrier kind decode() makes) and C7_table_bound_byte_table_writable (a byte
index table must be read-only). AUD8_table_guard_past_end (a check looser than its table) shows the
assumption P (Chris's decision, 2026-12-27: a switch's bounds check lets through no more indices than its
table has): main() reports it as ASSUMES, counted neither passed nor failed.
Round 8 (unit chk2, 2026-12-28), B, a push whose value nothing reads (dead_push): B8_dead_push_renamed
(GetManifoldEllipseEllipse's shape: two materials renamed and pushed in the same order, then `push ecx;
fstp dword ptr [esp]`, which pushes another material on each side) and B8_dead_push_esi (the slot made by
pushing esi, holding a different value on each side and no save on either): safe, rejected before; the
negatives B8_pushes_swapped (the two materials pushed the other way round), B8_slot_not_overwritten (the
store goes to [esp + 4]: the pushed value stays an argument), B8_store_not_next (the push's next line is
no store: `fstp st(0)`, the two-byte store after it), B8_slot_read_first (`fld dword ptr [esp]` before the
store), B8_rename_past_restore (a renaming across a callee-saved register's restore), B8_save_overwritten
(a save whose slot is overwritten, so its pop gives the register another value, renamed between the sides:
a guard on mode "save", which comes before "dead") and B8_dead_push_popped (the same with no save, so the
push is dead: the ret still needs the callee-saved registers in place): rejected.
The audit of round 8, B (unit aud2, 2026-12-29): AUDB8_masked_store and AUDB8_xsave_store are
counterexamples: the store after the push writes its slot only on a condition (an AVX-512 writemask;
xsave's EDX:EAX bit 0), the slot is read back, and chk2's code called them safe, main's not.
AUDB8_xsave_extent (xsave's four-byte extent lets a load of [esp + 8] move past it) was wrong on main
too. AUDB8_store_reads_pushed_reg (the store reads the pushed register itself), AUDB8_half_written_next
(the two-byte store as the push's next line; B8_store_not_next's next line is `fstp st(0)`) and
AUDB8_line_between (a line between the push and its store on one side, a relocation): rejected;
AUDB8_whole_store_read_back (a whole four-byte store, the slot read back): safe. chk2's fixes after the
audit: dead_push takes only the stores in DEAD_PUSH_STORES with no writemask (U_dead_push_stores), and
decode() makes xsave and xrstor barriers, an instruction that names a ymm, zmm or k register a barrier
(AVX code), a masked store also a read, a VSIB index an access anywhere, and the VEX compares flag
writers (U_decode_avx), bt/bts/btr/btc with a register bit offset an access anywhere (U_decode_bitstring),
and lists a read-modify-write's read before its write (U_decode_read_first), which frame_walk needs to see
a saved slot read: R8_rmw_saved_slot and R8_masked_saved_slot, called safe before, on main too. The three
expected failures pass (xsave and the masked store now barriers, every register in place there: rejected
earlier, at the renaming).
The audit of those fixes (aud2, 2026-12-29): AUDB8F_bitstring_param is a counterexample on the fixes and
on main: frame_walk places an "any" access (a bit string's, a VSIB one) with an esp base at its operand,
so a callee's `bt dword ptr [esp + 4], eax` gives it four bytes of arguments where it reads eight, and a
caller's renamed argument push is taken for a save (AUDB8F_plain_param, its control: rejected);
AUDB8F_vldmxcsr_moved (vldmxcsr is no barrier) and AUDB8F_stmxcsr_sticky (SSE arithmetic writes MXCSR's
flags) are wrong on main too: XFAIL. AUDB8F_unlisted_store (movbe after the push: dead_push's list, end to
end) and U_AUDB8F_dead_push_list (the list with decode()'s barriers taken away) check the list itself,
which the B tests no longer reach. chk2's fixes after it: the frame walk takes an "any" access like an
indexed one (frame objects, arguments unknown), vldmxcsr is a barrier, and SSE instructions write MXCSR's
sticky flags (which stmxcsr reads; two writes commute: R8_sse_commute, safe): the three pass. End to end
through the frame walk, a callee with each kind decode() makes anywhere or a barrier (R8_vsib_param,
R8_kmask_param, R8_xrstor_param, R8_vldmxcsr_param, each called safe on main): rejected.
The audit of those (aud2): AUDB8G_cvt_stmxcsr, a conversion from memory to a general register (it names
no xmm register, so decode() takes it for no SSE instruction) moved past stmxcsr: called safe, on main
too; XFAIL. chk2's fix: decode() knows the scalar conversions to a general register by mnemonic and
the other SSE and AVX instructions by capstone's groups (U_decode_mx_convert): it passes.
Chris's decision (2026-12-29): the SSE exceptions are not assumed masked, so all SSE and AVX code is a
barrier: R8_sse_commute (two SSE instructions exchanged) and R8_sse_past_store (an addss moved past a
store) are rejected, R8_stores_beside_sse (two stores exchanged beside SSE code) stays safe; E_xmm,
R8_masked_saved_slot, U_decode_avx and U_decode_mx_convert now see the barrier.
The check of that (aud2): a load must not pass SSE code either (with an exception unmasked, orig may
trap before a load ours has already run), nor may the SSE instruction's own memory operand pass one:
AUDB8H_sse_past_load and AUDB8H_sse_mem_past_load, safe on 8714908c, rejected; U_AUDB8H_simd_barriers:
the SIMD forms that name no xmm register (MXCSR's loads and stores, MMX, 3DNow!, a k-register move, a
ymm-only broadcast, vzeroupper, movnti, prefetchnta, the conversions to a general register) are barriers.
"""
import sys
from pathlib import Path

R3 = ("R1", "R2", "R3", "R4", "R5", "R6")

sys.path.insert(0, str(Path(__file__).resolve().parent))

CASES = {
    'rename': (
        # orig
        [
            (0x5ab2b0, 'mov ecx, dword ptr [esi + 0x2c]', '8b4e2c'),
            (0x5ab2b3, 'mov edx, dword ptr [esi + 0x30]', '8b5630'),
            (0x5ab2b6, 'mov eax, dword ptr [esi + 8]', '8b4608'),
            (0x5ab2b9, 'add ecx, ebx', '03cb'),
            (0x5ab2bb, 'add edx, ebx', '03d3'),
            (0x5ab2bd, 'call MtxMul4 (FUNCTION)', 'e89efbffff'),
            (0x5ab2c2, 'mov eax, dword ptr [esi + 0x28]', '8b4628'),
            (0x5ab2c5, 'mov ecx, dword ptr [eax + edi*4]', '8b0cb8'),
            (0x5ab2c8, 'mov edx, dword ptr [ecx]', '8b11'),
            (0x5ab2ca, 'call dword ptr [edx + 0xc]', 'ff520c'),
            (0x5ab2cd, 'mov eax, dword ptr [esi + 0x20]', '8b4620'),
            (0x5ab2d0, 'inc edi', '47'),
            (0x5ab2d1, 'add ebx, 0x40', '83c340'),
            (0x5ab2d4, 'cmp edi, eax', '3bf8'),
            (0x5ab2d6, 'jl -0x28', '7cd8'),
        ],
        # ours
        [
            (0x4c6950, 'mov edx, dword ptr [esi + 0x30]', '8b5630'),
            (0x4c6953, 'mov ecx, dword ptr [esi + 0x2c]', '8b4e2c'),
            (0x4c6956, 'mov eax, dword ptr [esi + 8]', '8b4608'),
            (0x4c6959, 'add edx, ebx', '03d3'),
            (0x4c695b, 'add ecx, ebx', '03cb'),
            (0x4c695d, 'call MtxMul4 (FUNCTION)', 'e85efcffff'),
            (0x4c6962, 'mov eax, dword ptr [esi + 0x28]', '8b4628'),
            (0x4c6965, 'mov ecx, dword ptr [eax + edi*4]', '8b0cb8'),
            (0x4c6968, 'mov edx, dword ptr [ecx]', '8b11'),
            (0x4c696a, 'call dword ptr [edx + 0xc]', 'ff520c'),
            (0x4c696d, 'mov eax, dword ptr [esi + 0x20]', '8b4620'),
            (0x4c6970, 'inc edi', '47'),
            (0x4c6971, 'add ebx, 0x40', '83c340'),
            (0x4c6974, 'cmp edi, eax', '3bf8'),
            (0x4c6976, 'jl -0x28', '7cd8'),
        ]),
    'stack_slots': (
        # orig
        [
            (0x429eda, 'mov edx, dword ptr [eax + 0x24]', '8b5024'),
            (0x429edd, 'imul edx, edx, 0x690', '69d290060000'),
            (0x429ee3, 'add edx, DAT_0063a7c0[0].NewWeaponAttrib (OFFSET)', '81c270aa6300'),
            (0x429ee9, 'lea ecx, [esp + 8]', '8d4c2408'),
            (0x429eed, 'mov dword ptr [ebp + 0x11c], edx', '89951c010000'),
            (0x429ef3, 'mov eax, dword ptr [eax + 0x24]', '8b4024'),
            (0x429ef6, 'push ecx', '51'),
            (0x429ef7, 'mov ecx, dword ptr [TheDownloadManager (DATA)]', '8b0d84ce6400'),
            (0x429efd, 'push 1', '6a01'),
            (0x429eff, 'mov dword ptr [esp + 0x14], 4', 'c744241404000000'),
            (0x429f07, 'mov dword ptr [esp + 0x18], 0', 'c744241800000000'),
            (0x429f0f, 'mov dword ptr [esp + 0x1c], eax', '8944241c'),
            (0x429f13, 'mov dword ptr [esp + 0x10], DownloadManager::BGPostRequestCallback (FUNCTION)', 'c7442410c0764200'),
            (0x429f1b, 'call DownloadManager::BGPostRequest(int, struct DOWNLOADINFO *) (FUNCTION)', 'e8f0d5ffff'),
        ],
        # ours
        [
            (0x44bfca, 'mov edx, dword ptr [eax + 0x24]', '8b5024'),
            (0x44bfcd, 'imul edx, edx, 0x690', '69d290060000'),
            (0x44bfd3, 'add edx, DAT_0063a7c0[0].NewWeaponAttrib (OFFSET)', '81c2f0c18300'),
            (0x44bfd9, 'lea ecx, [esp + 8]', '8d4c2408'),
            (0x44bfdd, 'mov dword ptr [ebp + 0x11c], edx', '89951c010000'),
            (0x44bfe3, 'mov eax, dword ptr [eax + 0x24]', '8b4024'),
            (0x44bfe6, 'push ecx', '51'),
            (0x44bfe7, 'mov ecx, dword ptr [TheDownloadManager (DATA)]', '8b0d286c6200'),
            (0x44bfed, 'push 1', '6a01'),
            (0x44bfef, 'mov dword ptr [esp + 0x1c], eax', '8944241c'),
            (0x44bff3, 'mov dword ptr [esp + 0x14], 4', 'c744241404000000'),
            (0x44bffb, 'mov dword ptr [esp + 0x18], 0', 'c744241800000000'),
            (0x44c003, 'mov dword ptr [esp + 0x10], DownloadManager::BGPostRequestCallback (FUNCTION)', 'c744241090b04400'),
            (0x44c00b, 'call DownloadManager::BGPostRequest(int, struct DOWNLOADINFO *) (FUNCTION)', 'e8508fffff'),
        ]),
    'push_past_load': (
        # orig
        [
            (0x4bb3a8, 'push edi', '57'),
            (0x4bb3a9, 'push eax', '50'),
            (0x4bb3aa, 'call NuQFntMove (FUNCTION)', 'e8c1ce0700'),
            (0x4bb3af, 'push gui_char_buf_6a7550 (DATA)', '6850756a00'),
            (0x4bb3b4, 'mov ecx, dword ptr [esi + 0x50]', '8b4e50'),
            (0x4bb3b7, 'mov edx, dword ptr [ecx + 0x44]', '8b5144'),
            (0x4bb3ba, 'push edx', '52'),
            (0x4bb3bb, 'call NuQFntPrintW (FUNCTION)', 'e8f0ce0700'),
            (0x4bb3c0, 'add esp, 0x20', '83c420'),
        ],
        # ours
        [
            (0x53c758, 'push edi', '57'),
            (0x53c759, 'push eax', '50'),
            (0x53c75a, 'call NuQFntMove (FUNCTION)', 'e811290300'),
            (0x53c75f, 'mov ecx, dword ptr [esi + 0x50]', '8b4e50'),
            (0x53c762, 'mov edx, dword ptr [ecx + 0x44]', '8b5144'),
            (0x53c765, 'push gui_char_buf_6a7550 (DATA)', '6830258400'),
            (0x53c76a, 'push edx', '52'),
            (0x53c76b, 'call NuQFntPrintW (FUNCTION)', 'e840290300'),
            (0x53c770, 'add esp, 0x20', '83c420'),
        ]),
    'load_past_store': (
        # orig
        [
            (0x476648, 'mov edx, dword ptr [esp + 4]', '8b542404'),
            (0x47664c, 'push esi', '56'),
            (0x47664d, 'mov dword ptr [edx], eax', '8902'),
            (0x47664f, 'mov esi, dword ptr [eax + 4]', '8b7004'),
            (0x476652, 'mov dword ptr [edx + 4], esi', '897204'),
            (0x476655, 'mov esi, dword ptr [eax + 4]', '8b7004'),
            (0x476658, 'test esi, esi', '85f6'),
            (0x47665a, 'je 0x10', '7410'),
        ],
        # ours
        [
            (0x483c18, 'mov edx, dword ptr [esp + 4]', '8b542404'),
            (0x483c1c, 'push esi', '56'),
            (0x483c1d, 'mov esi, dword ptr [eax + 4]', '8b7004'),
            (0x483c20, 'mov dword ptr [edx], eax', '8902'),
            (0x483c22, 'mov dword ptr [edx + 4], esi', '897204'),
            (0x483c25, 'mov esi, dword ptr [eax + 4]', '8b7004'),
            (0x483c28, 'test esi, esi', '85f6'),
            (0x483c2a, 'je 0x10', '7410'),
        ]),
    'x87_products': (
        # orig
        [
            (0x4417b1, 'fld dword ptr [esi + 0x768]', 'd98668070000'),
            (0x4417b7, 'fmul dword ptr [esi + 0x718]', 'd88e18070000'),
            (0x4417bd, 'fld dword ptr [esi + 0x764]', 'd98664070000'),
            (0x4417c3, 'fmul dword ptr [esi + 0x714]', 'd88e14070000'),
            (0x4417c9, 'faddp st(1)', 'dec1'),
            (0x4417cb, 'fld dword ptr [esi + 0x760]', 'd98660070000'),
            (0x4417d1, 'fmul dword ptr [esi + 0x710]', 'd88e10070000'),
            (0x4417d7, 'faddp st(1)', 'dec1'),
            (0x4417d9, 'fcomp dword ptr [0.0 (FLOAT)]', 'd81d645f5f00'),
            (0x4417df, 'fnstsw ax', 'dfe0'),
            (0x4417e1, 'test ah, 5', 'f6c405'),
            (0x4417e4, 'jp 0x3b', '7a3b'),
        ],
        # ours
        [
            (0x467b21, 'fld dword ptr [esi + 0x764]', 'd98664070000'),
            (0x467b27, 'fmul dword ptr [esi + 0x714]', 'd88e14070000'),
            (0x467b2d, 'fld dword ptr [esi + 0x768]', 'd98668070000'),
            (0x467b33, 'fmul dword ptr [esi + 0x718]', 'd88e18070000'),
            (0x467b39, 'faddp st(1)', 'dec1'),
            (0x467b3b, 'fld dword ptr [esi + 0x760]', 'd98660070000'),
            (0x467b41, 'fmul dword ptr [esi + 0x710]', 'd88e10070000'),
            (0x467b47, 'faddp st(1)', 'dec1'),
            (0x467b49, 'fcomp dword ptr [0.0 (FLOAT)]', 'd81dd8b85f00'),
            (0x467b4f, 'fnstsw ax', 'dfe0'),
            (0x467b51, 'test ah, 5', 'f6c405'),
            (0x467b54, 'jp 0x3b', '7a3b'),
        ]),
    'x87_equality': (
        # orig
        [
            (0x45d060, 'mov ecx, dword ptr [theGuiMaker (DATA)]', '8b0d48756a00'),
            (0x45d066, 'push ebx', '53'),
            (0x45d067, 'push esi', '56'),
            (0x45d068, 'push edi', '57'),
            (0x45d069, 'push "WidescreenPC" (STRING)', '68ac0e5d00'),
            (0x45d06e, 'call GUIMaker::FindWindowIncChildren (FUNCTION)', 'e84dd00500'),
            (0x45d073, 'mov esi, dword ptr [esp + 0x14]', '8b742414'),
            (0x45d077, 'mov edi, dword ptr [esp + 0x10]', '8b7c2410'),
            (0x45d07b, 'push esi', '56'),
            (0x45d07c, 'push edi', '57'),
            (0x45d07d, 'mov ebx, eax', '8bd8'),
            (0x45d07f, 'call GUI_SetShader (FUNCTION)', 'e84cf4ffff'),
            (0x45d084, 'push esi', '56'),
            (0x45d085, 'push edi', '57'),
            (0x45d086, 'call GUI_AdjustRes (FUNCTION)', 'e865e9ffff'),
            (0x45d08b, 'push esi', '56'),
            (0x45d08c, 'push edi', '57'),
            (0x45d08d, 'call GUI_SetHiDef (FUNCTION)', 'e8bef3ffff'),
            (0x45d092, 'push esi', '56'),
            (0x45d093, 'push edi', '57'),
            (0x45d094, 'call GUI_SetAA (FUNCTION)', 'e8b7f6ffff'),
            (0x45d099, 'fld dword ptr [GammaSlider (DATA)]', 'd905403e6000'),
            (0x45d09f, 'fld dword ptr [GammaCurrent (DATA)]', 'd905443e6000'),
            (0x45d0a5, 'add esp, 0x20', '83c420'),
            (0x45d0a8, 'fucompp ', 'dae9'),
            (0x45d0aa, 'fnstsw ax', 'dfe0'),
            (0x45d0ac, 'test ah, 0x44', 'f6c444'),
            (0x45d0af, 'jnp 0x16', '7b16'),
            (0x45d0b1, 'fld dword ptr [GammaSlider (DATA)]', 'd905403e6000'),
            (0x45d0b7, 'call _ftol2 (FUNCTION)', 'e8507c1500'),
            (0x45d0bc, 'push eax', '50'),
            (0x45d0bd, 'push 0x17', '6a17'),
            (0x45d0bf, 'call PCSetConfigValue (FUNCTION)', 'e89ce31100'),
            (0x45d0c4, 'add esp, 8', '83c408'),
            (0x45d0c7, 'fld dword ptr [BrightSlider (DATA)]', 'd905483e6000'),
            (0x45d0cd, 'fld dword ptr [BrightCurrent (DATA)]', 'd9054c3e6000'),
            (0x45d0d3, 'fucompp ', 'dae9'),
            (0x45d0d5, 'fnstsw ax', 'dfe0'),
            (0x45d0d7, 'test ah, 0x44', 'f6c444'),
            (0x45d0da, 'jnp 0x16', '7b16'),
            (0x45d0dc, 'fld dword ptr [BrightSlider (DATA)]', 'd905483e6000'),
            (0x45d0e2, 'call _ftol2 (FUNCTION)', 'e8257c1500'),
            (0x45d0e7, 'push eax', '50'),
            (0x45d0e8, 'push 0x16', '6a16'),
            (0x45d0ea, 'call PCSetConfigValue (FUNCTION)', 'e871e31100'),
            (0x45d0ef, 'add esp, 8', '83c408'),
            (0x45d0f2, 'test ebx, ebx', '85db'),
            (0x45d0f4, 'je 0x19', '7419'),
            (0x45d0f6, 'mov ebx, dword ptr [ebx + 0x88]', '8b9b88000000'),
            (0x45d0fc, 'test ebx, ebx', '85db'),
            (0x45d0fe, 'je 0xf', '740f'),
            (0x45d100, 'movsx eax, word ptr [ebx + 0x28]', '0fbf4328'),
            (0x45d104, 'push eax', '50'),
            (0x45d105, 'push 0x15', '6a15'),
            (0x45d107, 'call PCSetConfigValue (FUNCTION)', 'e854e31100'),
            (0x45d10c, 'add esp, 8', '83c408'),
            (0x45d10f, 'mov ecx, TheProfile (DATA)', 'b9382d6500'),
            (0x45d114, 'call Profile::WriteNuConfig (FUNCTION)', 'e8e7e90300'),
            (0x45d119, 'mov eax, dword ptr [VideoOptionsChanged (DATA)]', 'a1f0076500'),
            (0x45d11e, 'test eax, eax', '85c0'),
            (0x45d120, 'pop edi', '5f'),
            (0x45d121, 'pop esi', '5e'),
            (0x45d122, 'pop ebx', '5b'),
            (0x45d123, 'je 0x1c', '741c'),
            (0x45d125, 'mov ecx, dword ptr [theGuiMaker (DATA)]', '8b0d48756a00'),
            (0x45d12b, 'push 1', '6a01'),
            (0x45d12d, 'push "ResetChanges" (STRING)', '689c0e5d00'),
            (0x45d132, 'mov dword ptr [VideoOptionsChanged (DATA)], 0', 'c705f007650000000000'),
            (0x45d13c, 'call GUIMaker::ActivateWindow (FUNCTION)', 'e8ef050600'),
            (0x45d141, 'ret ', 'c3'),
        ],
        # ours
        [
            (0x408fe0, 'mov ecx, dword ptr [theGuiMaker (DATA)]', '8b0d28258400'),
            (0x408fe6, 'push ebx', '53'),
            (0x408fe7, 'push esi', '56'),
            (0x408fe8, 'push edi', '57'),
            (0x408fe9, 'push "WidescreenPC" (STRING)', '68780c5d00'),
            (0x408fee, 'call GUIMaker::FindWindowIncChildren (FUNCTION)', 'e8cd131300'),
            (0x408ff3, 'mov esi, dword ptr [esp + 0x14]', '8b742414'),
            (0x408ff7, 'mov edi, dword ptr [esp + 0x10]', '8b7c2410'),
            (0x408ffb, 'push esi', '56'),
            (0x408ffc, 'push edi', '57'),
            (0x408ffd, 'mov ebx, eax', '8bd8'),
            (0x408fff, 'call GUI_SetShader (FUNCTION)', 'e80cf4ffff'),
            (0x409004, 'push esi', '56'),
            (0x409005, 'push edi', '57'),
            (0x409006, 'call GUI_AdjustRes (FUNCTION)', 'e8e5edffff'),
            (0x40900b, 'push esi', '56'),
            (0x40900c, 'push edi', '57'),
            (0x40900d, 'call GUI_SetHiDef (FUNCTION)', 'e87ef3ffff'),
            (0x409012, 'push esi', '56'),
            (0x409013, 'push edi', '57'),
            (0x409014, 'call GUI_SetAA (FUNCTION)', 'e877f6ffff'),
            (0x409019, 'fld dword ptr [GammaCurrent (DATA)]', 'd905b4f15f00'),
            (0x40901f, 'fld dword ptr [GammaSlider (DATA)]', 'd905b0f15f00'),
            (0x409025, 'add esp, 0x20', '83c420'),
            (0x409028, 'fucompp ', 'dae9'),
            (0x40902a, 'fnstsw ax', 'dfe0'),
            (0x40902c, 'test ah, 0x44', 'f6c444'),
            (0x40902f, 'jnp 0x16', '7b16'),
            (0x409031, 'fld dword ptr [GammaSlider (DATA)]', 'd905b0f15f00'),
            (0x409037, 'call _ftol2 (FUNCTION)', 'e894f31a00'),
            (0x40903c, 'push eax', '50'),
            (0x40903d, 'push 0x17', '6a17'),
            (0x40903f, 'call PCSetConfigValue (FUNCTION)', 'e80c931a00'),
            (0x409044, 'add esp, 8', '83c408'),
            (0x409047, 'fld dword ptr [BrightCurrent (DATA)]', 'd905bcf15f00'),
            (0x40904d, 'fld dword ptr [BrightSlider (DATA)]', 'd905b8f15f00'),
            (0x409053, 'fucompp ', 'dae9'),
            (0x409055, 'fnstsw ax', 'dfe0'),
            (0x409057, 'test ah, 0x44', 'f6c444'),
            (0x40905a, 'jnp 0x16', '7b16'),
            (0x40905c, 'fld dword ptr [BrightSlider (DATA)]', 'd905b8f15f00'),
            (0x409062, 'call _ftol2 (FUNCTION)', 'e869f31a00'),
            (0x409067, 'push eax', '50'),
            (0x409068, 'push 0x16', '6a16'),
            (0x40906a, 'call PCSetConfigValue (FUNCTION)', 'e8e1921a00'),
            (0x40906f, 'add esp, 8', '83c408'),
            (0x409072, 'test ebx, ebx', '85db'),
            (0x409074, 'je 0x19', '7419'),
            (0x409076, 'mov ebx, dword ptr [ebx + 0x88]', '8b9b88000000'),
            (0x40907c, 'test ebx, ebx', '85db'),
            (0x40907e, 'je 0xf', '740f'),
            (0x409080, 'movsx eax, word ptr [ebx + 0x28]', '0fbf4328'),
            (0x409084, 'push eax', '50'),
            (0x409085, 'push 0x15', '6a15'),
            (0x409087, 'call PCSetConfigValue (FUNCTION)', 'e8c4921a00'),
            (0x40908c, 'add esp, 8', '83c408'),
            (0x40908f, 'mov ecx, TheProfile (DATA)', 'b9d8f06200'),
            (0x409094, 'call Profile::WriteNuConfig (FUNCTION)', 'e897ea1a00'),
            (0x409099, 'mov eax, dword ptr [VideoOptionsChanged (DATA)]', 'a108da6000'),
            (0x40909e, 'test eax, eax', '85c0'),
            (0x4090a0, 'pop edi', '5f'),
            (0x4090a1, 'pop esi', '5e'),
            (0x4090a2, 'pop ebx', '5b'),
            (0x4090a3, 'je 0x1c', '741c'),
            (0x4090a5, 'mov ecx, dword ptr [theGuiMaker (DATA)]', '8b0d28258400'),
            (0x4090ab, 'push 1', '6a01'),
            (0x4090ad, 'push "ResetChanges" (STRING)', '68680c5d00'),
            (0x4090b2, 'mov dword ptr [VideoOptionsChanged (DATA)], 0', 'c70508da600000000000'),
            (0x4090bc, 'call GUIMaker::ActivateWindow (FUNCTION)', 'e8bfec1200'),
            (0x4090c1, 'ret ', 'c3'),
        ]),
    'vuvecdistsqr': (
        # orig
        [
            (0x4a3450, 'push ebp', '55'),
            (0x4a3451, 'mov ebp, esp', '8bec'),
            (0x4a3453, 'mov eax, dword ptr [ebp + 0xc]', '8b450c'),
            (0x4a3456, 'mov ecx, dword ptr [ebp + 8]', '8b4d08'),
            (0x4a3459, 'fld dword ptr [eax]', 'd900'),
            (0x4a345b, 'fsub dword ptr [ecx]', 'd821'),
            (0x4a345d, 'and esp, 0xfffffff0', '83e4f0'),
            (0x4a3460, 'fld dword ptr [eax + 4]', 'd94004'),
            (0x4a3463, 'fsub dword ptr [ecx + 4]', 'd86104'),
            (0x4a3466, 'fld dword ptr [eax + 8]', 'd94008'),
            (0x4a3469, 'fsub dword ptr [ecx + 8]', 'd86108'),
            (0x4a346c, 'fld st(0)', 'd9c0'),
            (0x4a346e, 'fmul st(1)', 'd8c9'),
            (0x4a3470, 'fld st(3)', 'd9c3'),
            (0x4a3472, 'fmul st(4)', 'd8cc'),
            (0x4a3474, 'faddp st(1)', 'dec1'),
            (0x4a3476, 'fld st(2)', 'd9c2'),
            (0x4a3478, 'fmul st(3)', 'd8cb'),
            (0x4a347a, 'faddp st(1)', 'dec1'),
            (0x4a347c, 'fstp st(3)', 'dddb'),
            (0x4a347e, 'fstp st(0)', 'ddd8'),
            (0x4a3480, 'fstp st(0)', 'ddd8'),
            (0x4a3482, 'mov esp, ebp', '8be5'),
            (0x4a3484, 'pop ebp', '5d'),
            (0x4a3485, 'ret ', 'c3'),
        ],
        # ours
        [
            (0x4aa770, 'push ebp', '55'),
            (0x4aa771, 'mov ebp, esp', '8bec'),
            (0x4aa773, 'mov eax, dword ptr [ebp + 0xc]', '8b450c'),
            (0x4aa776, 'mov ecx, dword ptr [ebp + 8]', '8b4d08'),
            (0x4aa779, 'fld dword ptr [eax]', 'd900'),
            (0x4aa77b, 'fsub dword ptr [ecx]', 'd821'),
            (0x4aa77d, 'and esp, 0xfffffff0', '83e4f0'),
            (0x4aa780, 'fld dword ptr [eax + 4]', 'd94004'),
            (0x4aa783, 'fsub dword ptr [ecx + 4]', 'd86104'),
            (0x4aa786, 'fld dword ptr [eax + 8]', 'd94008'),
            (0x4aa789, 'fsub dword ptr [ecx + 8]', 'd86108'),
            (0x4aa78c, 'fld st(0)', 'd9c0'),
            (0x4aa78e, 'fmul st(1)', 'd8c9'),
            (0x4aa790, 'fld st(2)', 'd9c2'),
            (0x4aa792, 'fmul st(3)', 'd8cb'),
            (0x4aa794, 'faddp st(1)', 'dec1'),
            (0x4aa796, 'fld st(3)', 'd9c3'),
            (0x4aa798, 'fmul st(4)', 'd8cc'),
            (0x4aa79a, 'faddp st(1)', 'dec1'),
            (0x4aa79c, 'fstp st(3)', 'dddb'),
            (0x4aa79e, 'fstp st(0)', 'ddd8'),
            (0x4aa7a0, 'fstp st(0)', 'ddd8'),
            (0x4aa7a2, 'mov esp, ebp', '8be5'),
            (0x4aa7a4, 'pop ebp', '5d'),
            (0x4aa7a5, 'ret ', 'c3'),
        ]),
    'across_branch': (
        # orig
        [
            (0x472857, 'mov esi, dword ptr [edx + 0xa4]', '8bb2a4000000'),
            (0x47285d, 'fld dword ptr [esp + 0x60]', 'd9442460'),
            (0x472861, 'test esi, esi', '85f6'),
            (0x472863, 'je 0x4f', '744f'),
            (0x472865, 'mov esi, dword ptr [esi + 0x58]', '8b7658'),
            (0x472868, 'mov esi, dword ptr [esi + 0x10]', '8b7610'),
            (0x47286b, 'mov esi, dword ptr [esi + 4]', '8b7604'),
            (0x47286e, 'lea ecx, [ecx + ecx*4]', '8d0c89'),
            (0x472871, 'shl ecx, 4', 'c1e104'),
            (0x472874, 'add esi, ecx', '03f1'),
            (0x472876, 'mov ecx, 0x10', 'b910000000'),
            (0x47287b, 'lea edi, [esp + 0x70]', '8d7c2470'),
            (0x47287f, 'rep movsd dword ptr es:[edi], dword ptr [esi]', 'f3a5'),
            (0x472881, 'fsub dword ptr [esp + 0xa0]', 'd8a424a0000000'),
            (0x472888, 'fstp dword ptr [esp + 0x10]', 'd95c2410'),
            (0x47288c, 'fld dword ptr [esp + 0x64]', 'd9442464'),
            (0x472890, 'fsub dword ptr [esp + 0xa4]', 'd8a424a4000000'),
            (0x472897, 'fstp dword ptr [esp + 0x14]', 'd95c2414'),
            (0x47289b, 'fld dword ptr [esp + 0x68]', 'd9442468'),
            (0x47289f, 'fsub dword ptr [esp + 0xa8]', 'd8a424a8000000'),
            (0x4728a6, 'mov dword ptr [esp + 0x1c], 0x3f800000', 'c744241c0000803f'),
            (0x4728ae, 'jmp 0x26', 'eb26'),
        ],
        # ours
        [
            (0x47ff07, 'mov esi, dword ptr [edx + 0xa4]', '8bb2a4000000'),
            (0x47ff0d, 'test esi, esi', '85f6'),
            (0x47ff0f, 'je 0x4f', '744f'),
            (0x47ff11, 'mov esi, dword ptr [esi + 0x58]', '8b7658'),
            (0x47ff14, 'fld dword ptr [esp + 0x60]', 'd9442460'),
            (0x47ff18, 'mov esi, dword ptr [esi + 0x10]', '8b7610'),
            (0x47ff1b, 'mov esi, dword ptr [esi + 4]', '8b7604'),
            (0x47ff1e, 'lea ecx, [ecx + ecx*4]', '8d0c89'),
            (0x47ff21, 'shl ecx, 4', 'c1e104'),
            (0x47ff24, 'add esi, ecx', '03f1'),
            (0x47ff26, 'mov ecx, 0x10', 'b910000000'),
            (0x47ff2b, 'lea edi, [esp + 0x70]', '8d7c2470'),
            (0x47ff2f, 'rep movsd dword ptr es:[edi], dword ptr [esi]', 'f3a5'),
            (0x47ff31, 'fsub dword ptr [esp + 0xa0]', 'd8a424a0000000'),
            (0x47ff38, 'fstp dword ptr [esp + 0x10]', 'd95c2410'),
            (0x47ff3c, 'fld dword ptr [esp + 0x64]', 'd9442464'),
            (0x47ff40, 'fsub dword ptr [esp + 0xa4]', 'd8a424a4000000'),
            (0x47ff47, 'fstp dword ptr [esp + 0x14]', 'd95c2414'),
            (0x47ff4b, 'fld dword ptr [esp + 0x68]', 'd9442468'),
            (0x47ff4f, 'fsub dword ptr [esp + 0xa8]', 'd8a424a8000000'),
            (0x47ff56, 'mov dword ptr [esp + 0x1c], 0x3f800000', 'c744241c0000803f'),
            (0x47ff5e, 'jmp 0x26', 'eb26'),
        ]),
}

# The _31 row of NuMtxPreTranslate (orig 0x56e482-0x56e49a) and ours as it was before e19
# (grouped (m2*z + m0*x) + m1*y): the original's instructions, reordered, at new addresses.
_O = [(0x56e482, 'fld dword ptr [eax + 0x24]', 'd94024'), (0x56e485, 'fmul dword ptr [ecx + 8]', 'd84908'),
      (0x56e488, 'fld dword ptr [eax + 0x14]', 'd94014'), (0x56e48b, 'fmul dword ptr [ecx + 4]', 'd84904'),
      (0x56e48e, 'faddp st(1)', 'dec1'), (0x56e490, 'fld dword ptr [eax + 4]', 'd94004'),
      (0x56e493, 'fmul dword ptr [ecx]', 'd809'), (0x56e495, 'faddp st(1)', 'dec1'),
      (0x56e497, 'fadd dword ptr [eax + 0x34]', 'd84034'), (0x56e49a, 'fstp dword ptr [eax + 0x34]', 'd95834'),
      (0x56e49d, 'ret', 'c3')]


def relaid(rows, base):
    """rows at consecutive addresses from base (each keeps its bytes)."""
    out = []
    for _, t, b in rows:
        out.append((base, t, b))
        base += len(b) // 2
    return out


CASES["numtx_pretranslate"] = (_O, relaid([_O[k] for k in (0, 1, 5, 6, 4, 2, 3, 7, 8, 9, 10)], 0x5a3c7a))


def mutate(case, old, text, hexbytes):
    """Both sides of a case with the line `old` replaced by (text, bytes) (same length)."""
    return tuple([(a, text, hexbytes) if t == old else (a, t, b) for a, t, b in side] for side in case)


def replace_first(rows, old, text, hexbytes):
    out, done = [], False
    for a, t, b in rows:
        if t == old and not done:
            out.append((a, text, hexbytes))
            done = True
        else:
            out.append((a, t, b))
    return out


o, r = CASES["x87_products"]
CASES["x87_products_fsub"] = (replace_first(o, "faddp st(1)", "fsubp st(1)", "dee9"),
                              replace_first(r, "faddp st(1)", "fsubp st(1)", "dee9"))
CASES["x87_equality_ordered"] = mutate(CASES["x87_equality"], "test ah, 0x44", "test ah, 0x41", "f6c441")
_F = [(0x1000, 'mov dword ptr [esp + 0x10], eax', '89442410'), (0x1004, 'mov dword ptr [esi + 4], ecx', '894e04'),
      (0x1007, 'ret', 'c3')]
CASES["frame_before_escape"] = (_F, relaid([_F[1], _F[0], _F[2]], 0x2000))
_L = (0xff0, 'lea edx, [esp + 0x10]', '8d542410')
CASES["frame_after_escape"] = ([_L] + _F, relaid([_L, _F[1], _F[0], _F[2]], 0x1ff0))

# The audit's constructed cases (A-G; assembled by build/scratch/c02/r2/gen_audit_tests.py in
# worker c02's workspace with the auditor's harness, build/scratch/audit/adv.py).
CASES['A_fild_fld'] = (
    [(0x401000, 'fild dword ptr [esp + 8]', 'db442408'), (0x401004, 'fld dword ptr [esp + 8]', 'd9442408'), (0x401008, 'fsubp st(1)', 'dee9'), (0x40100a, 'fstp dword ptr [eax]', 'd918')],
    [(0x501000, 'fld dword ptr [esp + 8]', 'd9442408'), (0x501004, 'fild dword ptr [esp + 8]', 'db442408'), (0x501008, 'fsubp st(1)', 'dee9'), (0x50100a, 'fstp dword ptr [eax]', 'd918')])
CASES['A_fisub_fsub'] = (
    [(0x401000, 'fld dword ptr [ecx]', 'd901'), (0x401002, 'fisub dword ptr [edx]', 'da22'), (0x401004, 'fsub dword ptr [edx]', 'd822'), (0x401006, 'fstp dword ptr [eax]', 'd918')],
    [(0x501000, 'fld dword ptr [ecx]', 'd901'), (0x501002, 'fsub dword ptr [edx]', 'd822'), (0x501004, 'fisub dword ptr [edx]', 'da22'), (0x501006, 'fstp dword ptr [eax]', 'd918')])
CASES['B_setb'] = (
    [(0x401000, 'setb byte ptr [eax + 3]', '0f924003'), (0x401004, 'mov ebx, dword ptr [edx]', '8b1a'), (0x401006, 'ret', 'c3')],
    [(0x501000, 'mov ebx, dword ptr [edx]', '8b1a'), (0x501002, 'setb byte ptr [eax + 3]', '0f924003'), (0x501006, 'ret', 'c3')])
CASES['B_rol'] = (
    [(0x401000, 'rol dword ptr [eax], 1', 'd100'), (0x401002, 'mov ebx, dword ptr [edx]', '8b1a'), (0x401004, 'ret', 'c3')],
    [(0x501000, 'mov ebx, dword ptr [edx]', '8b1a'), (0x501002, 'rol dword ptr [eax], 1', 'd100'), (0x501004, 'ret', 'c3')])
CASES['C_ebp_index'] = (
    [(0x401000, 'push ebp', '55'), (0x401001, 'mov ebp, esp', '89e5'), (0x401003, 'mov edx, dword ptr [ebp - 8]', '8b55f8'), (0x401006, 'mov dword ptr [eax + ebp - 8], ecx', '894c28f8'), (0x40100a, 'pop ebp', '5d'), (0x40100b, 'ret', 'c3')],
    [(0x501000, 'push ebp', '55'), (0x501001, 'mov ebp, esp', '89e5'), (0x501003, 'mov dword ptr [eax + ebp - 8], ecx', '894c28f8'), (0x501007, 'mov edx, dword ptr [ebp - 8]', '8b55f8'), (0x50100a, 'pop ebp', '5d'), (0x50100b, 'ret', 'c3')])
CASES['D_call_esi'] = (
    [(0x401000, 'push eax', '50'), (0x401001, 'or esi, 1', '83ce01'), (0x401004, 'call FindCutLocator (FUNCTION)', 'e8fc0f0000'), (0x401009, 'ret', 'c3')],
    [(0x501000, 'push eax', '50'), (0x501001, 'call FindCutLocator (FUNCTION)', 'e8fc0f0000'), (0x501006, 'or esi, 1', '83ce01'), (0x501009, 'ret', 'c3')])
CASES['D_icall_esi'] = (
    [(0x401000, 'push eax', '50'), (0x401001, 'or esi, 1', '83ce01'), (0x401004, 'call dword ptr [0x5d1234]', 'ff1534125d00'), (0x40100a, 'ret', 'c3')],
    [(0x501000, 'push eax', '50'), (0x501001, 'call dword ptr [0x5d1234]', 'ff1534125d00'), (0x501007, 'or esi, 1', '83ce01'), (0x50100a, 'ret', 'c3')])
CASES['E_xmm'] = (
    [(0x401000, 'movaps xmm1, xmm0', '0f28c8'), (0x401003, 'movaps xmm0, xmm2', '0f28c2'), (0x401006, 'ret', 'c3')],
    [(0x501000, 'movaps xmm0, xmm2', '0f28c2'), (0x501003, 'movaps xmm1, xmm0', '0f28c8'), (0x501006, 'ret', 'c3')])
CASES['F_ijmp'] = (
    [(0x401000, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (0x401004, 'mov edx, dword ptr [esp + 8]', '8b542408'), (0x401008, 'jmp dword ptr [ecx*4 + 0x5d0000]', 'ff248d00005d00')],
    [(0x501000, 'mov edx, dword ptr [esp + 8]', '8b542408'), (0x501004, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (0x501008, 'jmp dword ptr [ecx*4 + 0x5d0000]', 'ff248d00005d00')])
CASES['G_chain'] = (
    [(0x401000, 'mov eax, dword ptr [ecx + 4]', '8b4104'), (0x401003, 'mov ecx, dword ptr [eax + 4]', '8b4804'), (0x401006, 'ret', 'c3')],
    [(0x501000, 'mov ecx, dword ptr [eax + 4]', '8b4804'), (0x501003, 'mov eax, dword ptr [ecx + 4]', '8b4104'), (0x501006, 'ret', 'c3')])
CASES['G_swap_ptrs'] = (
    [(0x401000, 'mov eax, dword ptr [esi]', '8b06'), (0x401002, 'add eax, 4', '83c004'), (0x401005, 'mov dword ptr [edi], eax', '8907'), (0x401007, 'ret', 'c3')],
    [(0x501000, 'mov eax, dword ptr [edi]', '8b07'), (0x501002, 'add eax, 4', '83c004'), (0x501005, 'mov dword ptr [esi], eax', '8906'), (0x501007, 'ret', 'c3')])
CASES['G_consistent'] = (
    [(0x401000, 'mov eax, dword ptr [ecx + 4]', '8b4104'), (0x401003, 'mov edx, dword ptr [eax + 4]', '8b5004'), (0x401006, 'mov dword ptr [esi], edx', '8916'), (0x401008, 'xor eax, eax', '31c0'), (0x40100a, 'xor edx, edx', '31d2'), (0x40100c, 'ret', 'c3')],
    [(0x501000, 'mov edx, dword ptr [ecx + 4]', '8b5104'), (0x501003, 'mov eax, dword ptr [edx + 4]', '8b4204'), (0x501006, 'mov dword ptr [esi], eax', '8906'), (0x501008, 'xor eax, eax', '31c0'), (0x50100a, 'xor edx, edx', '31d2'), (0x50100c, 'ret', 'c3')])

CASES['T_fnstsw_top'] = (
    [(0x401000, 'fld dword ptr [ecx]', 'd901'), (0x401002, 'fnstsw ax', 'dfe0'), (0x401004, 'test ah, 0x38', 'f6c438'), (0x401007, 'sete byte ptr [edx]', '0f9402'), (0x40100a, 'xor eax, eax', '31c0'), (0x40100c, 'fstp dword ptr [edx + 4]', 'd95a04'), (0x40100f, 'ret', 'c3')],
    [(0x501000, 'fnstsw ax', 'dfe0'), (0x501002, 'fld dword ptr [ecx]', 'd901'), (0x501004, 'test ah, 0x38', 'f6c438'), (0x501007, 'sete byte ptr [edx]', '0f9402'), (0x50100a, 'xor eax, eax', '31c0'), (0x50100c, 'fstp dword ptr [edx + 4]', 'd95a04'), (0x50100f, 'ret', 'c3')])
CASES["T_fnstsw_cc"] = mutate(CASES["T_fnstsw_top"], "test ah, 0x38", "test ah, 0x44", "f6c444")

# Round 3 (Chris's decision, 2026-12-22, "Refine, then re-audit"): one case per refinement,
# positive and negative, assembled from Intel syntax by build/scratch/c02/r3/mkcases.py (the
# auditor's harness, build/scratch/audit/adv.py). RET_LIVE gives each one's live-out at the ret.
# The re-audit's R1a and R1b (build/scratch/audit/r3_adv.py): a register the original's callers
# read after the call, and a constructor's this in eax.
CASES['R1a_kept_ecx'] = (
    [(4198400, 'mov eax, dword ptr [ecx]', '8b01'), (4198402, 'mov dword ptr [eax], 0', 'c70000000000'), (4198408, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [ecx]', '8b09'), (5246978, 'mov dword ptr [ecx], 0', 'c70100000000'), (5246984, 'ret', 'c3')])
CASES['R1b_ctor_this'] = (
    [(4198400, 'mov eax, ecx', '89c8'), (4198402, 'mov dword ptr [eax], 5', 'c70005000000'), (4198408, 'ret', 'c3')],
    [(5246976, 'mov edx, ecx', '89ca'), (5246978, 'mov dword ptr [edx], 5', 'c70205000000'), (5246984, 'ret', 'c3')])
CASES['R1_ret_int'] = (
    [(4198400, 'mov edx, dword ptr [esp + 4]', '8b542404'), (4198404, 'mov eax, dword ptr [edx]', '8b02'), (4198406, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'mov eax, dword ptr [ecx]', '8b01'), (5246982, 'ret', 'c3')])
CASES['R1_ret_64'] = (
    [(4198400, 'mov edx, dword ptr [esp + 4]', '8b542404'), (4198404, 'mov eax, dword ptr [edx]', '8b02'), (4198406, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'mov eax, dword ptr [ecx]', '8b01'), (5246982, 'ret', 'c3')])
CASES['R1_ret_static_ecx'] = (
    [(4198400, 'mov edx, dword ptr [esp + 4]', '8b542404'), (4198404, 'mov eax, dword ptr [edx]', '8b02'), (4198406, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'mov eax, dword ptr [ecx]', '8b01'), (5246982, 'ret', 'c3')])
CASES['R1_callee_saved'] = (
    [(4198400, 'mov edx, dword ptr [esp + 4]', '8b542404'), (4198404, 'mov eax, dword ptr [edx]', '8b02'), (4198406, 'ret', 'c3')],
    [(5246976, 'mov esi, dword ptr [esp + 4]', '8b742404'), (5246980, 'mov eax, dword ptr [esi]', '8b06'), (5246982, 'ret', 'c3')])
CASES['R2_saves'] = (
    [(4198400, 'push esi', '56'), (4198401, 'mov esi, dword ptr [esp + 8]', '8b742408'), (4198405, 'mov eax, dword ptr [esi]', '8b06'), (4198407, 'add eax, dword ptr [esi + 4]', '034604'), (4198410, 'pop esi', '5e'), (4198411, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'mov edi, dword ptr [esp + 8]', '8b7c2408'), (5246981, 'mov eax, dword ptr [edi]', '8b07'), (5246983, 'add eax, dword ptr [edi + 4]', '034704'), (5246986, 'pop edi', '5f'), (5246987, 'ret', 'c3')])
CASES['R2_saves_unrestored'] = (
    [(4198400, 'push esi', '56'), (4198401, 'mov esi, dword ptr [esp + 8]', '8b742408'), (4198405, 'mov eax, dword ptr [esi]', '8b06'), (4198407, 'add eax, dword ptr [esi + 4]', '034604'), (4198410, 'pop esi', '5e'), (4198411, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'mov edi, dword ptr [esp + 8]', '8b7c2408'), (5246981, 'mov eax, dword ptr [edi]', '8b07'), (5246983, 'add eax, dword ptr [edi + 4]', '034704'), (5246986, 'pop esi', '5e'), (5246987, 'ret', 'c3')])
CASES['R2_save_read'] = (
    [(4198400, 'push esi', '56'), (4198401, 'mov esi, dword ptr [esp + 8]', '8b742408'), (4198405, 'mov eax, dword ptr [esp]', '8b0424'), (4198408, 'add eax, dword ptr [esi + 4]', '034604'), (4198411, 'pop esi', '5e'), (4198412, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'mov edi, dword ptr [esp + 8]', '8b7c2408'), (5246981, 'mov eax, dword ptr [esp]', '8b0424'), (5246984, 'add eax, dword ptr [edi + 4]', '034704'), (5246987, 'pop edi', '5f'), (5246988, 'ret', 'c3')])
CASES['R3_icall_edx'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'mov eax, dword ptr [ecx]', '8b01'), (4198406, 'call dword ptr [eax + 8]', 'ff5008'), (4198409, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'mov edx, dword ptr [ecx]', '8b11'), (5246982, 'call dword ptr [edx + 8]', 'ff5208'), (5246985, 'ret', 'c3')])
CASES['R3_icall_ecx'] = (
    [(4198400, 'mov edx, dword ptr [esp + 4]', '8b542404'), (4198404, 'mov eax, dword ptr [edx]', '8b02'), (4198406, 'call dword ptr [eax + 8]', 'ff5008'), (4198409, 'ret', 'c3')],
    [(5246976, 'mov eax, dword ptr [esp + 4]', '8b442404'), (5246980, 'mov ecx, dword ptr [eax]', '8b08'), (5246982, 'call dword ptr [ecx + 8]', 'ff5108'), (5246985, 'ret', 'c3')])
CASES['R3_icall_ebx_kept'] = (
    [(4198400, 'push ebx', '53'), (4198401, 'mov ebx, dword ptr [esp + 8]', '8b5c2408'), (4198405, 'mov eax, dword ptr [ebx]', '8b03'), (4198407, 'push 1', '6a01'), (4198409, 'call dword ptr [eax + 8]', 'ff5008'), (4198412, 'add esp, 4', '83c404'), (4198415, 'mov eax, dword ptr [ebx + 4]', '8b4304'), (4198418, 'pop ebx', '5b'), (4198419, 'ret', 'c3')],
    [(5246976, 'push esi', '56'), (5246977, 'mov esi, dword ptr [esp + 8]', '8b742408'), (5246981, 'mov eax, dword ptr [esi]', '8b06'), (5246983, 'push 1', '6a01'), (5246985, 'call dword ptr [eax + 8]', 'ff5008'), (5246988, 'add esp, 4', '83c404'), (5246991, 'mov eax, dword ptr [esi + 4]', '8b4604'), (5246994, 'pop esi', '5e'), (5246995, 'ret', 'c3')])
CASES['R4_commute'] = (
    [(4198400, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198404, 'mov ecx, dword ptr [esp + 8]', '8b4c2408'), (4198408, 'add eax, ecx', '01c8'), (4198410, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'mov eax, dword ptr [esp + 8]', '8b442408'), (5246984, 'add eax, ecx', '01c8'), (5246986, 'ret', 'c3')])
CASES['R4_sub'] = (
    [(4198400, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198404, 'mov ecx, dword ptr [esp + 8]', '8b4c2408'), (4198408, 'sub eax, ecx', '29c8'), (4198410, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'mov eax, dword ptr [esp + 8]', '8b442408'), (5246984, 'sub eax, ecx', '29c8'), (5246986, 'ret', 'c3')])
CASES['R4_address'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'mov edx, dword ptr [esp + 8]', '8b542408'), (4198408, 'mov eax, dword ptr [ecx + edx + 4]', '8b441104'), (4198412, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 4]', '8b542404'), (5246980, 'mov ecx, dword ptr [esp + 8]', '8b4c2408'), (5246984, 'mov eax, dword ptr [ecx + edx + 4]', '8b441104'), (5246988, 'ret', 'c3')])
CASES['R4_address_scaled'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'mov edx, dword ptr [esp + 8]', '8b542408'), (4198408, 'mov eax, dword ptr [ecx + edx*2 + 4]', '8b445104'), (4198412, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 4]', '8b542404'), (5246980, 'mov ecx, dword ptr [esp + 8]', '8b4c2408'), (5246984, 'mov eax, dword ptr [ecx + edx*2 + 4]', '8b445104'), (5246988, 'ret', 'c3')])
CASES['R5_byte'] = (
    [(4198400, 'mov edx, dword ptr [esp + 8]', '8b542408'), (4198404, 'mov al, byte ptr [esp + 4]', '8a442404'), (4198408, 'mov byte ptr [edx], al', '8802'), (4198410, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 8]', '8b542408'), (5246980, 'mov cl, byte ptr [esp + 4]', '8a4c2404'), (5246984, 'mov byte ptr [edx], cl', '880a'), (5246986, 'ret', 'c3')])
CASES['R5_movsx'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'movsx eax, cx', '0fbfc1'), (4198407, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 4]', '8b542404'), (5246980, 'movsx eax, dx', '0fbfc2'), (5246983, 'ret', 'c3')])
CASES['R5_high_byte'] = (
    [(4198400, 'mov edx, dword ptr [esp + 8]', '8b542408'), (4198404, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198408, 'mov cl, byte ptr [edx]', '8a0a'), (4198410, 'mov byte ptr [edx + 1], cl', '884a01'), (4198413, 'mov dword ptr [edx + 4], eax', '894204'), (4198416, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 8]', '8b542408'), (5246980, 'mov eax, dword ptr [esp + 4]', '8b442404'), (5246984, 'mov ah, byte ptr [edx]', '8a22'), (5246986, 'mov byte ptr [edx + 1], ah', '886201'), (5246989, 'mov dword ptr [edx + 4], eax', '894204'), (5246992, 'ret', 'c3')])
CASES['R5_low_byte_clobber'] = (
    [(4198400, 'mov edx, dword ptr [esp + 8]', '8b542408'), (4198404, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198408, 'mov al, byte ptr [edx]', '8a02'), (4198410, 'mov byte ptr [edx + 1], al', '884201'), (4198413, 'mov dword ptr [edx + 4], ecx', '894a04'), (4198416, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 8]', '8b542408'), (5246980, 'mov eax, dword ptr [esp + 4]', '8b442404'), (5246984, 'mov al, byte ptr [edx]', '8a02'), (5246986, 'mov byte ptr [edx + 1], al', '884201'), (5246989, 'mov dword ptr [edx + 4], eax', '894204'), (5246992, 'ret', 'c3')])
CASES['R6_join_same'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'test ecx, ecx', '85c9'), (4198406, 'je 0x4', '7404'), (4198408, 'mov edx, dword ptr [ecx]', '8b11'), (4198410, 'jmp 0x2', 'eb02'), (4198412, 'xor edx, edx', '31d2'), (4198414, 'mov dword ptr [esp + 4], edx', '89542404'), (4198418, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'test ecx, ecx', '85c9'), (5246982, 'je 0x4', '7404'), (5246984, 'mov eax, dword ptr [ecx]', '8b01'), (5246986, 'jmp 0x2', 'eb02'), (5246988, 'xor eax, eax', '31c0'), (5246990, 'mov dword ptr [esp + 4], eax', '89442404'), (5246994, 'ret', 'c3')])
CASES['R6_join_split'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'test ecx, ecx', '85c9'), (4198406, 'je 0x4', '7404'), (4198408, 'mov edx, dword ptr [ecx]', '8b11'), (4198410, 'jmp 0x2', 'eb02'), (4198412, 'xor edx, edx', '31d2'), (4198414, 'mov dword ptr [esp + 4], edx', '89542404'), (4198418, 'ret', 'c3')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'test ecx, ecx', '85c9'), (5246982, 'je 0x4', '7404'), (5246984, 'mov eax, dword ptr [ecx]', '8b01'), (5246986, 'jmp 0x2', 'eb02'), (5246988, 'xor edx, edx', '31d2'), (5246990, 'mov dword ptr [esp + 4], eax', '89442404'), (5246994, 'ret', 'c3')])

# Round 5 (the fourth audit's named changes, 2026-12-23; Chris's standing rule: the check is sound,
# and what stays unproven stops counting): the audit's cases, assembled with its harness
# (build/scratch/audit/r4/h.py; generator build/scratch/c02/r5/mkcases5.py, which also runs both
# sides under unicorn). CALLEE_CODE gives each side's callee instructions, which the check reads.
#   A1_restore_pop   G saves and restores esi, so its pop is no must-write: our esi after the call
#                    is not orig's (A1_control: the consistent renaming, safe)
#   A2_nested        F reads esi after calling G2, which saves and restores it: F's live-in has esi
#   A3_tail_call     T2 saves and restores esi and edi: the tail call needs both in place
#   B1_jcc_flags, B2_two_cmps, B3_sub_esp_cmp   two flag writers exchanged before the jcc that
#                    reads the second one's flags
#   C_cmovne_keeps   cmovne keeps its destination when the condition fails: it reads it
#                    (C_cmovne_renamed: renamed consistently, safe)
#   D_partial_slot   a byte store into a saved slot, then a dword load of it: the push is used
#   E1_flags_after_call   CF read after a call (whose callee keeps the flags): enforced
CALLEE_CODE = {}
CASES['A1_restore_pop'] = (
    [(4198400, 'push esi', '56'), (4198401, 'mov esi, dword ptr [ecx]', '8b31'), (4198403, 'push 5', '6a05'), (4198405, 'call G (FUNCTION)', 'e8f6070000'), (4198410, 'add esp, 4', '83c404'), (4198413, 'mov eax, esi', '89f0'), (4198415, 'pop esi', '5e'), (4198416, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'mov edi, dword ptr [ecx]', '8b39'), (5246979, 'push 5', '6a05'), (5246981, 'call G (FUNCTION)', 'e8f6070000'), (5246986, 'add esp, 4', '83c404'), (5246989, 'mov eax, esi', '89f0'), (5246991, 'pop edi', '5f'), (5246992, 'ret', 'c3')])
CALLEE_CODE['A1_restore_pop'] = (
    [(4200448, '56'), (4200449, '8b742408'), (4200453, '893500016000'), (4200459, '5e'), (4200460, 'c3')],
    [(5249024, '56'), (5249025, '8b742408'), (5249029, '893500016000'), (5249035, '5e'), (5249036, 'c3')])
CASES['A1_control'] = (
    [(4198400, 'push esi', '56'), (4198401, 'mov esi, dword ptr [ecx]', '8b31'), (4198403, 'push 5', '6a05'), (4198405, 'call G (FUNCTION)', 'e8f6070000'), (4198410, 'add esp, 4', '83c404'), (4198413, 'mov eax, esi', '89f0'), (4198415, 'pop esi', '5e'), (4198416, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'mov edi, dword ptr [ecx]', '8b39'), (5246979, 'push 5', '6a05'), (5246981, 'call G (FUNCTION)', 'e8f6070000'), (5246986, 'add esp, 4', '83c404'), (5246989, 'mov eax, edi', '89f8'), (5246991, 'pop edi', '5f'), (5246992, 'ret', 'c3')])
CALLEE_CODE['A1_control'] = (
    [(4200448, '56'), (4200449, '8b742408'), (4200453, '893500016000'), (4200459, '5e'), (4200460, 'c3')],
    [(5249024, '56'), (5249025, '8b742408'), (5249029, '893500016000'), (5249035, '5e'), (5249036, 'c3')])
CASES['A2_nested'] = (
    [(4198400, 'push esi', '56'), (4198401, 'mov esi, dword ptr [ecx]', '8b31'), (4198403, 'call F (FUNCTION)', 'e8f8070000'), (4198408, 'pop esi', '5e'), (4198409, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'mov edi, dword ptr [ecx]', '8b39'), (5246979, 'call F (FUNCTION)', 'e8f8070000'), (5246984, 'pop edi', '5f'), (5246985, 'ret', 'c3')])
CALLEE_CODE['A2_nested'] = (
    [(4200448, 'e80b000000'), (4200453, '89f0'), (4200455, 'c3'), (4200464, '56'), (4200465, 'be03000000'), (4200470, '5e'), (4200471, 'c3')],
    [(5249024, 'e80b000000'), (5249029, '89f0'), (5249031, 'c3'), (5249040, '56'), (5249041, 'be03000000'), (5249046, '5e'), (5249047, 'c3')])
CASES['A3_tail_call'] = (
    [(4198400, 'mov esi, 1', 'be01000000'), (4198405, 'jmp T2 (FUNCTION)', 'e9f6070000')],
    [(5246976, 'mov edi, 1', 'bf01000000'), (5246981, 'jmp T2 (FUNCTION)', 'e9f6070000')])
CALLEE_CODE['A3_tail_call'] = (
    [(4200448, '56'), (4200449, '57'), (4200450, '8b3500006000'), (4200456, '893500016000'), (4200462, '5f'), (4200463, '5e'), (4200464, 'c3')],
    [(5249024, '56'), (5249025, '57'), (5249026, '8b3500006000'), (5249032, '893500016000'), (5249038, '5f'), (5249039, '5e'), (5249040, 'c3')])
CASES['B1_jcc_flags'] = (
    [(4198400, 'add esp, 8', '83c408'), (4198403, 'test eax, eax', '85c0'), (4198405, 'je L4', '7407'), (4198407, 'mov byte ptr [0x600141], 1', 'c6054101600001'), (4198414, 'ret', 'c3')],
    [(5246976, 'test eax, eax', '85c0'), (5246978, 'add esp, 8', '83c408'), (5246981, 'je L4', '7407'), (5246983, 'mov byte ptr [0x600141], 1', 'c6054101600001'), (5246990, 'ret', 'c3')])
CASES['B2_two_cmps'] = (
    [(4198400, 'cmp edx, esi', '39f2'), (4198402, 'cmp esi, edx', '39d6'), (4198404, 'jl L4', '7c07'), (4198406, 'mov byte ptr [0x600141], 1', 'c6054101600001'), (4198413, 'ret', 'c3')],
    [(5246976, 'cmp esi, edx', '39d6'), (5246978, 'cmp edx, esi', '39f2'), (5246980, 'jl L4', '7c07'), (5246982, 'mov byte ptr [0x600141], 1', 'c6054101600001'), (5246989, 'ret', 'c3')])
CASES['B3_sub_esp_cmp'] = (
    [(4198400, 'sub esp, 0x10', '83ec10'), (4198403, 'cmp eax, ebp', '39e8'), (4198405, 'jge L4', '7d07'), (4198407, 'mov byte ptr [0x600141], 1', 'c6054101600001'), (4198414, 'add esp, 0x10', '83c410'), (4198417, 'ret', 'c3')],
    [(5246976, 'cmp eax, ebp', '39e8'), (5246978, 'sub esp, 0x10', '83ec10'), (5246981, 'jge L4', '7d07'), (5246983, 'mov byte ptr [0x600141], 1', 'c6054101600001'), (5246990, 'add esp, 0x10', '83c410'), (5246993, 'ret', 'c3')])
CASES['C_cmovne_keeps'] = (
    [(4198400, 'mov eax, 1', 'b801000000'), (4198405, 'mov ecx, dword ptr [0x600800]', '8b0d00086000'), (4198411, 'test ecx, ecx', '85c9'), (4198413, 'cmovne eax, ecx', '0f45c1'), (4198416, 'ret', 'c3')],
    [(5246976, 'mov edx, 1', 'ba01000000'), (5246981, 'mov ecx, dword ptr [0x600800]', '8b0d00086000'), (5246987, 'test ecx, ecx', '85c9'), (5246989, 'cmovne eax, ecx', '0f45c1'), (5246992, 'ret', 'c3')])
CASES['C_cmovne_renamed'] = (
    [(4198400, 'mov eax, dword ptr [0x600000]', 'a100006000'), (4198405, 'mov ecx, dword ptr [0x600800]', '8b0d00086000'), (4198411, 'test ecx, ecx', '85c9'), (4198413, 'cmovne eax, ecx', '0f45c1'), (4198416, 'mov dword ptr [0x600140], eax', 'a340016000'), (4198421, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [0x600000]', '8b1500006000'), (5246982, 'mov ecx, dword ptr [0x600800]', '8b0d00086000'), (5246988, 'test ecx, ecx', '85c9'), (5246990, 'cmovne edx, ecx', '0f45d1'), (5246993, 'mov dword ptr [0x600140], edx', '891540016000'), (5246999, 'ret', 'c3')])
CASES['D_partial_slot'] = (
    [(4198400, 'push esi', '56'), (4198401, 'push esi', '56'), (4198402, 'mov byte ptr [esp + 4], 7', 'c644240407'), (4198407, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198411, 'pop esi', '5e'), (4198412, 'add esp, 4', '83c404'), (4198415, 'ret', 'c3')],
    [(5246976, 'push edi', '57'), (5246977, 'push edi', '57'), (5246978, 'mov byte ptr [esp + 4], 7', 'c644240407'), (5246983, 'mov eax, dword ptr [esp + 4]', '8b442404'), (5246987, 'pop edi', '5f'), (5246988, 'add esp, 4', '83c404'), (5246991, 'ret', 'c3')])
CASES['E1_flags_after_call'] = (
    [(4198400, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (4198406, 'cmp ebp, edi', '39fd'), (4198408, 'je L4', '7401'), (4198410, 'nop', '90'), (4198411, 'call N (FUNCTION)', 'e8f0070000'), (4198416, 'sbb edx, edx', '19d2'), (4198418, 'mov dword ptr [0x600140], edx', '891540016000'), (4198424, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (5246982, 'cmp edi, ebp', '39ef'), (5246984, 'je L4', '7401'), (5246986, 'nop', '90'), (5246987, 'call N (FUNCTION)', 'e8f0070000'), (5246992, 'sbb edx, edx', '19d2'), (5246994, 'mov dword ptr [0x600140], edx', '891540016000'), (5247000, 'ret', 'c3')])
CALLEE_CODE['E1_flags_after_call'] = (
    [(4200448, 'c3')],
    [(5249024, 'c3')])

# Cases reccmp excuses positionally (naive_register_replacement), with no relocation.
NO_RELOC = {"G_chain", "G_swap_ptrs", "G_consistent"} | {n for n in CASES if n[:2] in R3} \
    | {"A1_restore_pop", "A1_control", "A2_nested", "A3_tail_call", "C_cmovne_keeps", "C_cmovne_renamed",
       "D_partial_slot", "E1_flags_after_call"}

# The registers each case's callers read after it returns (check's ret_live; others: every register).
RET_LIVE = {
    'R1a_kept_ecx': {'ecx'},
    'R1b_ctor_this': {'eax'},
    'R1_ret_int': {'eax'},
    'R1_ret_64': {'edx', 'eax'},
    'R1_ret_static_ecx': {'eax', 'ecx'},
    'R1_callee_saved': {'eax'},
    'R2_saves': {'eax'},
    'R2_saves_unrestored': {'eax'},
    'R2_save_read': {'eax'},
    'R3_icall_edx': set(),
    'R3_icall_ecx': set(),
    'R3_icall_ebx_kept': {'eax'},
    'R4_commute': {'eax'},
    'R4_sub': {'eax'},
    'R4_address': {'eax'},
    'R4_address_scaled': {'eax'},
    'R5_byte': set(),
    'R5_movsx': {'eax'},
    'R5_high_byte': set(),
    'R5_low_byte_clobber': set(),
    'R6_join_same': set(),
    'R6_join_split': set(),
}

# Cases whose callees' code the check reads (callee_live_in: does the callee take an argument
# in eax, where a compare's status word sits?). Their code is not part of the case: a call
# target outside the listing reads as a bare `ret`, a callee that takes no register argument.
STUB_CALLEES = {"x87_equality"}

# name -> (safe?, a phrase the rejection must contain)
EXPECT = {
    "rename": (True, None),
    "stack_slots": (True, None),
    "push_past_load": (True, None),
    "x87_products": (True, None),
    "x87_equality": (True, None),
    "frame_before_escape": (True, None),
    "numtx_pretranslate": (False, "the two orders store different values"),
    "vuvecdistsqr": (False, "the x87 stack differs at the end of the block"),
    "load_past_store": (False, "memory: load ptr[eax + 0x4:4] against store ptr[edx + 0x0:4]"),
    "across_branch": (False, "a branch moved"),
    "x87_products_fsub": (False, "x87"),
    "x87_equality_ordered": (False, "the status word fnstsw reads"),
    "frame_after_escape": (False, "memory: store ptr[esi + 0x4:4] against store frame[esp + 0x10:4]"),
    "A_fild_fld": (False, "the two orders store different values"),
    "A_fisub_fsub": (False, "the two orders store different values"),
    "B_setb": (False, "memory: store ptr[eax + 0x3:1]"),
    "B_rol": (False, "memory: store ptr[eax + 0x0:4]"),
    "C_ebp_index": (False, "memory: load frame"),
    "D_call_esi": (False, "register esi"),
    "D_icall_esi": (False, "register esi"),
    "E_xmm": (False, "SSE code (movaps)"),  # a barrier since 2026-12-29 (was: register xmm0)
    "F_ijmp": (False, "no jump table listed"),
    "G_chain": (False, "register eax/ecx"),
    "G_swap_ptrs": (False, "orig's esi is not in our edi"),
    "G_consistent": (True, None),
    "T_fnstsw_top": (False, "the status word fnstsw reads"),
    "T_fnstsw_cc": (True, None),
    'R1a_kept_ecx': (False, "orig's ecx[0-7], live, is overwritten"),
    'R1b_ctor_this': (False, "a ret sees orig's eax"),
    'R1_ret_int': (True, None),
    'R1_ret_64': (False, "a ret sees orig's edx"),
    'R1_ret_static_ecx': (False, "orig's ecx[0-7], live, is overwritten"),
    'R1_callee_saved': (False, "orig's esi[0-7], live, is overwritten"),
    'R2_saves': (True, None),
    'R2_saves_unrestored': (False, "orig's esi is not in our edi"),
    'R2_save_read': (False, "orig's esi is not in our edi"),
    'R3_icall_edx': (False, "orig's edx[0-7], live, is overwritten"),
    'R3_icall_ecx': (False, "orig's ecx[0-7], live, is overwritten"),
    'R3_icall_ebx_kept': (True, None),
    'R4_commute': (True, None),
    'R4_sub': (False, "orig's eax is not in our eax"),
    'R4_address': (True, None),
    'R4_address_scaled': (False, "orig's ecx is not in our ecx"),
    'R5_byte': (True, None),
    'R5_movsx': (True, None),
    'R5_high_byte': (False, 'not a renaming of registers'),
    'R5_low_byte_clobber': (False, "orig's ecx[0-7], live, is overwritten"),
    'R6_join_same': (True, None),
    'R6_join_split': (False, 'arrives in different registers of ours along different paths'),
}

RET_LIVE.update({'A1_restore_pop': {'eax'}, 'A1_control': {'eax'}, 'A2_nested': {'eax'}, 'A3_tail_call': {'eax'}, 'B1_jcc_flags': set(), 'B2_two_cmps': set(), 'B3_sub_esp_cmp': set(), 'C_cmovne_keeps': {'eax'}, 'C_cmovne_renamed': set(), 'D_partial_slot': {'eax'}, 'E1_flags_after_call': set()})
EXPECT.update({
    'A1_restore_pop': (False, "orig's esi is not in our esi"),
    'A1_control': (True, None),
    'A2_nested': (False, "a call sees orig's esi"),
    'A3_tail_call': (False, "orig's edi[0-7], live, is overwritten in ours"),
    'B1_jcc_flags': (False, 'register flags'),
    'B2_two_cmps': (False, 'register flags'),
    'B3_sub_esp_cmp': (False, 'register flags'),
    'C_cmovne_keeps': (False, "orig's eax is not in our eax"),
    'C_cmovne_renamed': (True, None),
    'D_partial_slot': (False, "orig's esi is not in our edi"),
    'E1_flags_after_call': (False, 'may read EFLAGS left by the call'),
})

# Round 6 (the final audit's named changes F1, F2 and B4/B5, 2026-12-23): built by
# build/scratch/c02/r6/mkcases6.py from the audit's hand cases (build/scratch/audit/r5/t2.py, t3.py,
# t4.py), each assembled and executed on both sides.
CASES['J1_table_and_tail_jmp'] = (
    [(4198400, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198404, 'and eax, 1', '83e001'), (4198407, 'jmp dword ptr [eax*4 + <OFFSET1>]', 'ff248520184000'), (4198414, 'mov ecx, 7', 'b907000000'), (4198419, 'jmp dword ptr [0x600200]', 'ff2500026000'), (4198425, 'xor eax, eax', '31c0'), (4198427, 'ret', 'c3'), (None, 'Jump table:', ''), (4200480, 'start + 0xe', '0e104000'), (4200484, 'start + 0x19', '19104000')],
    [(5246976, 'mov eax, dword ptr [esp + 4]', '8b442404'), (5246980, 'and eax, 1', '83e001'), (5246983, 'jmp dword ptr [eax*4 + <OFFSET1>]', 'ff248520185000'), (5246990, 'mov edx, 7', 'ba07000000'), (5246995, 'jmp dword ptr [0x600200]', 'ff2500026000'), (5247001, 'xor eax, eax', '31c0'), (5247003, 'ret', 'c3'), (None, 'Jump table:', ''), (5249056, 'start + 0xe', '0e105000'), (5249060, 'start + 0x19', '19105000')])
CALLEE_CODE['J1_table_and_tail_jmp'] = (
    [(4200448, '890d20016000'), (4200452, '600031c0'), (4200454, '31c0'), (4200456, 'c3'), (4200457, 'cc'), (4200458, 'cc'), (4200459, 'cc'), (4200460, 'cc'), (4200461, 'cc'), (4200462, 'cc'), (4200463, 'cc'), (4200464, 'c3'), (4200465, 'cc'), (4200466, 'cc'), (4200467, 'cc'), (4200468, 'cc'), (4200469, 'cc'), (4200470, 'cc'), (4200471, 'cc'), (4200472, 'cc'), (4200473, 'cc'), (4200474, 'cc'), (4200475, 'cc'), (4200476, 'cc'), (4200477, 'cc'), (4200478, 'cc'), (4200479, 'cc'), (4200480, '0e'), (4200481, '104000'), (4200484, '1910'), (4200486, '40'), (4200487, '00cc'), (4200488, 'cccccccc'), (4200489, 'cc'), (4200490, 'cc'), (4200491, 'cc'), (4200492, 'cc'), (4200493, 'cc'), (4200494, 'cc'), (4200495, 'cc')],
    [(5249024, '890d20016000'), (5249028, '600031c0'), (5249030, '31c0'), (5249032, 'c3'), (5249033, 'cc'), (5249034, 'cc'), (5249035, 'cc'), (5249036, 'cc'), (5249037, 'cc'), (5249038, 'cc'), (5249039, 'cc'), (5249040, 'c3'), (5249041, 'cc'), (5249042, 'cc'), (5249043, 'cc'), (5249044, 'cc'), (5249045, 'cc'), (5249046, 'cc'), (5249047, 'cc'), (5249048, 'cc'), (5249049, 'cc'), (5249050, 'cc'), (5249051, 'cc'), (5249052, 'cc'), (5249053, 'cc'), (5249054, 'cc'), (5249055, 'cc'), (5249056, '0e'), (5249057, '105000'), (5249060, '1910'), (5249062, '50'), (5249063, '00cc'), (5249064, 'cccccccc'), (5249065, 'cc'), (5249066, 'cc'), (5249067, 'cc'), (5249068, 'cc'), (5249069, 'cc'), (5249070, 'cc'), (5249071, 'cc')])
CASES['J1b_table_and_jmp_eax'] = (
    [(4198400, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198404, 'and eax, 1', '83e001'), (4198407, 'jmp dword ptr [eax*4 + <OFFSET1>]', 'ff248520184000'), (4198414, 'mov ecx, dword ptr [0x600004]', '8b0d04006000'), (4198420, 'mov eax, dword ptr [0x600200]', 'a100026000'), (4198425, 'jmp eax', 'ffe0'), (4198427, 'xor eax, eax', '31c0'), (4198429, 'ret', 'c3'), (None, 'Jump table:', ''), (4200480, 'start + 0xe', '0e104000'), (4200484, 'start + 0x1b', '1b104000')],
    [(5246976, 'mov eax, dword ptr [esp + 4]', '8b442404'), (5246980, 'and eax, 1', '83e001'), (5246983, 'jmp dword ptr [eax*4 + <OFFSET1>]', 'ff248520185000'), (5246990, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (5246996, 'mov eax, dword ptr [0x600200]', 'a100026000'), (5247001, 'jmp eax', 'ffe0'), (5247003, 'xor eax, eax', '31c0'), (5247005, 'ret', 'c3'), (None, 'Jump table:', ''), (5249056, 'start + 0xe', '0e105000'), (5249060, 'start + 0x1b', '1b105000')])
CALLEE_CODE['J1b_table_and_jmp_eax'] = (
    [(4200448, '890d20016000'), (4200452, '600031c0'), (4200454, '31c0'), (4200456, 'c3'), (4200457, 'cc'), (4200458, 'cc'), (4200459, 'cc'), (4200460, 'cc'), (4200461, 'cc'), (4200462, 'cc'), (4200463, 'cc'), (4200464, 'c3'), (4200465, 'cc'), (4200466, 'cc'), (4200467, 'cc'), (4200468, 'cc'), (4200469, 'cc'), (4200470, 'cc'), (4200471, 'cc'), (4200472, 'cc'), (4200473, 'cc'), (4200474, 'cc'), (4200475, 'cc'), (4200476, 'cc'), (4200477, 'cc'), (4200478, 'cc'), (4200479, 'cc'), (4200480, '0e'), (4200481, '104000'), (4200484, '1b10'), (4200486, '40'), (4200487, '00cc'), (4200488, 'cccccccc'), (4200489, 'cc'), (4200490, 'cc'), (4200491, 'cc'), (4200492, 'cc'), (4200493, 'cc'), (4200494, 'cc'), (4200495, 'cc')],
    [(5249024, '890d20016000'), (5249028, '600031c0'), (5249030, '31c0'), (5249032, 'c3'), (5249033, 'cc'), (5249034, 'cc'), (5249035, 'cc'), (5249036, 'cc'), (5249037, 'cc'), (5249038, 'cc'), (5249039, 'cc'), (5249040, 'c3'), (5249041, 'cc'), (5249042, 'cc'), (5249043, 'cc'), (5249044, 'cc'), (5249045, 'cc'), (5249046, 'cc'), (5249047, 'cc'), (5249048, 'cc'), (5249049, 'cc'), (5249050, 'cc'), (5249051, 'cc'), (5249052, 'cc'), (5249053, 'cc'), (5249054, 'cc'), (5249055, 'cc'), (5249056, '0e'), (5249057, '105000'), (5249060, '1b10'), (5249062, '50'), (5249063, '00cc'), (5249064, 'cccccccc'), (5249065, 'cc'), (5249066, 'cc'), (5249067, 'cc'), (5249068, 'cc'), (5249069, 'cc'), (5249070, 'cc'), (5249071, 'cc')])
CASES['J5_dispatch_renamed'] = (
    [(4198400, 'mov eax, dword ptr [esp + 4]', '8b442404'), (4198404, 'and eax, 1', '83e001'), (4198407, 'jmp dword ptr [eax*4 + <OFFSET1>]', 'ff248520184000'), (4198414, 'mov eax, 1', 'b801000000'), (4198419, 'ret', 'c3'), (4198420, 'mov eax, 2', 'b802000000'), (4198425, 'ret', 'c3'), (None, 'Jump table:', ''), (4200480, 'start + 0xe', '0e104000'), (4200484, 'start + 0x14', '14104000')],
    [(5246976, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (5246980, 'and ecx, 1', '83e101'), (5246983, 'jmp dword ptr [ecx*4 + <OFFSET1>]', 'ff248d20185000'), (5246990, 'mov eax, 1', 'b801000000'), (5246995, 'ret', 'c3'), (5246996, 'mov eax, 2', 'b802000000'), (5247001, 'ret', 'c3'), (None, 'Jump table:', ''), (5249056, 'start + 0xe', '0e105000'), (5249060, 'start + 0x14', '14105000')])
CALLEE_CODE['J5_dispatch_renamed'] = (
    [(4200448, '890d20016000'), (4200452, '600031c0'), (4200454, '31c0'), (4200456, 'c3'), (4200457, 'cc'), (4200458, 'cc'), (4200459, 'cc'), (4200460, 'cc'), (4200461, 'cc'), (4200462, 'cc'), (4200463, 'cc'), (4200464, 'c3'), (4200465, 'cc'), (4200466, 'cc'), (4200467, 'cc'), (4200468, 'cc'), (4200469, 'cc'), (4200470, 'cc'), (4200471, 'cc'), (4200472, 'cc'), (4200473, 'cc'), (4200474, 'cc'), (4200475, 'cc'), (4200476, 'cc'), (4200477, 'cc'), (4200478, 'cc'), (4200479, 'cc'), (4200480, '0e'), (4200481, '104000'), (4200484, '1410'), (4200486, '40'), (4200487, '00cc'), (4200488, 'cccccccc'), (4200489, 'cc'), (4200490, 'cc'), (4200491, 'cc'), (4200492, 'cc'), (4200493, 'cc'), (4200494, 'cc'), (4200495, 'cc')],
    [(5249024, '890d20016000'), (5249028, '600031c0'), (5249030, '31c0'), (5249032, 'c3'), (5249033, 'cc'), (5249034, 'cc'), (5249035, 'cc'), (5249036, 'cc'), (5249037, 'cc'), (5249038, 'cc'), (5249039, 'cc'), (5249040, 'c3'), (5249041, 'cc'), (5249042, 'cc'), (5249043, 'cc'), (5249044, 'cc'), (5249045, 'cc'), (5249046, 'cc'), (5249047, 'cc'), (5249048, 'cc'), (5249049, 'cc'), (5249050, 'cc'), (5249051, 'cc'), (5249052, 'cc'), (5249053, 'cc'), (5249054, 'cc'), (5249055, 'cc'), (5249056, '0e'), (5249057, '105000'), (5249060, '1410'), (5249062, '50'), (5249063, '00cc'), (5249064, 'cccccccc'), (5249065, 'cc'), (5249066, 'cc'), (5249067, 'cc'), (5249068, 'cc'), (5249069, 'cc'), (5249070, 'cc'), (5249071, 'cc')])
CASES['U1_funclet_renamed'] = (
    [(4198400, 'push esi', '56'), (4198401, 'push edi', '57'), (4198402, 'mov esi, 1', 'be01000000'), (4198407, 'mov edi, 2', 'bf02000000'), (4198412, 'call RT (FUNCTION)', 'e8ef070000'), (4198417, 'pop edi', '5f'), (4198418, 'pop esi', '5e'), (4198419, 'xor eax, eax', '31c0'), (4198421, 'ret', 'c3'), (4198422, 'mov dword ptr [0x600140], esi', '893540016000'), (4198428, 'ret', 'c3')],
    [(5246976, 'push esi', '56'), (5246977, 'push edi', '57'), (5246978, 'mov esi, 1', 'be01000000'), (5246983, 'mov edi, 2', 'bf02000000'), (5246988, 'call RT (FUNCTION)', 'e8ef070000'), (5246993, 'pop edi', '5f'), (5246994, 'pop esi', '5e'), (5246995, 'xor eax, eax', '31c0'), (5246997, 'ret', 'c3'), (5246998, 'mov dword ptr [0x600140], edi', '893d40016000'), (5247004, 'ret', 'c3')])
CALLEE_CODE['U1_funclet_renamed'] = (
    [(4200448, 'b816104000'), (4200452, '00030500'), (4200453, '030500086000'), (4200456, '086000ff'), (4200459, 'ffd0'), (4200460, 'd0c3cccc'), (4200461, 'c3'), (4200462, 'cc'), (4200463, 'cc'), (4200464, 'c3'), (4200465, 'cc'), (4200466, 'cc'), (4200467, 'cc'), (4200468, 'cc'), (4200469, 'cc'), (4200470, 'cc'), (4200471, 'cc'), (4200472, 'cc'), (4200473, 'cc'), (4200474, 'cc'), (4200475, 'cc'), (4200476, 'cc'), (4200477, 'cc'), (4200478, 'cc'), (4200479, 'cc')],
    [(5249024, 'b816105000'), (5249028, '00030500'), (5249029, '030500086000'), (5249032, '086000ff'), (5249035, 'ffd0'), (5249036, 'd0c3cccc'), (5249037, 'c3'), (5249038, 'cc'), (5249039, 'cc'), (5249040, 'c3'), (5249041, 'cc'), (5249042, 'cc'), (5249043, 'cc'), (5249044, 'cc'), (5249045, 'cc'), (5249046, 'cc'), (5249047, 'cc'), (5249048, 'cc'), (5249049, 'cc'), (5249050, 'cc'), (5249051, 'cc'), (5249052, 'cc'), (5249053, 'cc'), (5249054, 'cc'), (5249055, 'cc')])
CASES['U2_dead_code_renamed'] = (
    [(4198400, 'xor eax, eax', '31c0'), (4198402, 'ret', 'c3'), (4198403, 'mov eax, esi', '89f0'), (4198405, 'add eax, esi', '01f0'), (4198407, 'ret', 'c3')],
    [(5246976, 'xor eax, eax', '31c0'), (5246978, 'ret', 'c3'), (5246979, 'mov eax, edi', '89f8'), (5246981, 'add eax, ebx', '01d8'), (5246983, 'ret', 'c3')])
CALLEE_CODE['U2_dead_code_renamed'] = (
    [(4200448, 'c3'), (4200449, 'cc'), (4200450, 'cc'), (4200451, 'cc'), (4200452, 'cc'), (4200453, 'cc'), (4200454, 'cc'), (4200455, 'cc'), (4200456, 'cc'), (4200457, 'cc'), (4200458, 'cc'), (4200459, 'cc'), (4200460, 'cc'), (4200461, 'cc'), (4200462, 'cc'), (4200463, 'cc')],
    [(5249024, 'c3'), (5249025, 'cc'), (5249026, 'cc'), (5249027, 'cc'), (5249028, 'cc'), (5249029, 'cc'), (5249030, 'cc'), (5249031, 'cc'), (5249032, 'cc'), (5249033, 'cc'), (5249034, 'cc'), (5249035, 'cc'), (5249036, 'cc'), (5249037, 'cc'), (5249038, 'cc'), (5249039, 'cc')])
CASES['U_padding_control'] = (
    [(4198400, 'mov ecx, dword ptr [esp + 4]', '8b4c2404'), (4198404, 'test ecx, ecx', '85c9'), (4198406, 'jne L6', '7506'), (4198408, 'xor eax, eax', '31c0'), (4198410, 'ret', 'c3'), (4198411, 'lea esp, [esp]', '8d2424'), (4198414, 'mov eax, dword ptr [ecx]', '8b01'), (4198416, 'ret', 'c3')],
    [(5246976, 'mov edx, dword ptr [esp + 4]', '8b542404'), (5246980, 'test edx, edx', '85d2'), (5246982, 'jne L6', '7506'), (5246984, 'xor eax, eax', '31c0'), (5246986, 'ret', 'c3'), (5246987, 'lea esp, [esp]', '8d2424'), (5246990, 'mov eax, dword ptr [edx]', '8b02'), (5246992, 'ret', 'c3')])
CALLEE_CODE['U_padding_control'] = (
    [(4200448, 'c3'), (4200449, 'cc'), (4200450, 'cc'), (4200451, 'cc'), (4200452, 'cc'), (4200453, 'cc'), (4200454, 'cc'), (4200455, 'cc'), (4200456, 'cc'), (4200457, 'cc'), (4200458, 'cc'), (4200459, 'cc'), (4200460, 'cc'), (4200461, 'cc'), (4200462, 'cc'), (4200463, 'cc')],
    [(5249024, 'c3'), (5249025, 'cc'), (5249026, 'cc'), (5249027, 'cc'), (5249028, 'cc'), (5249029, 'cc'), (5249030, 'cc'), (5249031, 'cc'), (5249032, 'cc'), (5249033, 'cc'), (5249034, 'cc'), (5249035, 'cc'), (5249036, 'cc'), (5249037, 'cc'), (5249038, 'cc'), (5249039, 'cc')])
CASES['U4_handler_escaped_frame'] = (
    [(4198400, 'push ebp', '55'), (4198401, 'mov ebp, esp', '89e5'), (4198403, 'sub esp, 8', '83ec08'), (4198406, 'lea eax, [ebp - 8]', '8d45f8'), (4198409, 'mov dword ptr [0x600100], eax', 'a300016000'), (4198414, 'mov dword ptr [ebp - 4], 5', 'c745fc05000000'), (4198421, 'call RT (FUNCTION)', 'e8e6070000'), (4198426, 'mov esp, ebp', '89ec'), (4198428, 'pop ebp', '5d'), (4198429, 'ret', 'c3'), (4198430, 'mov ecx, dword ptr [0x600100]', '8b0d00016000'), (4198436, 'mov dword ptr [ecx + 4], 7', 'c7410407000000'), (4198443, 'mov eax, dword ptr [ebp - 4]', '8b45fc'), (4198446, 'ret', 'c3')],
    [(5246976, 'push ebp', '55'), (5246977, 'mov ebp, esp', '89e5'), (5246979, 'sub esp, 8', '83ec08'), (5246982, 'lea eax, [ebp - 8]', '8d45f8'), (5246985, 'mov dword ptr [0x600100], eax', 'a300016000'), (5246990, 'mov dword ptr [ebp - 4], 5', 'c745fc05000000'), (5246997, 'call RT (FUNCTION)', 'e8e6070000'), (5247002, 'mov esp, ebp', '89ec'), (5247004, 'pop ebp', '5d'), (5247005, 'ret', 'c3'), (5247006, 'mov ecx, dword ptr [0x600100]', '8b0d00016000'), (5247012, 'mov eax, dword ptr [ebp - 4]', '8b45fc'), (5247015, 'mov dword ptr [ecx + 4], 7', 'c7410407000000'), (5247022, 'ret', 'c3')])
CALLEE_CODE['U4_handler_escaped_frame'] = (
    [(4200448, 'b81e104000'), (4200452, '00030500'), (4200453, '030500086000'), (4200456, '086000ff'), (4200459, 'ffd0'), (4200460, 'd0a34001'), (4200461, 'a340016000'), (4200464, '6000c3cc'), (4200466, 'c3'), (4200467, 'cc'), (4200468, 'cc'), (4200469, 'cc'), (4200470, 'cc'), (4200471, 'cc'), (4200472, 'cc'), (4200473, 'cc'), (4200474, 'cc'), (4200475, 'cc'), (4200476, 'cc'), (4200477, 'cc'), (4200478, 'cc'), (4200479, 'cc'), (4200480, 'c3'), (4200481, 'cc'), (4200482, 'cc'), (4200483, 'cc'), (4200484, 'cc'), (4200485, 'cc'), (4200486, 'cc'), (4200487, 'cc'), (4200488, 'cc'), (4200489, 'cc'), (4200490, 'cc'), (4200491, 'cc'), (4200492, 'cc'), (4200493, 'cc'), (4200494, 'cc'), (4200495, 'cc')],
    [(5249024, 'b81e105000'), (5249028, '00030500'), (5249029, '030500086000'), (5249032, '086000ff'), (5249035, 'ffd0'), (5249036, 'd0a34001'), (5249037, 'a340016000'), (5249040, '6000c3cc'), (5249042, 'c3'), (5249043, 'cc'), (5249044, 'cc'), (5249045, 'cc'), (5249046, 'cc'), (5249047, 'cc'), (5249048, 'cc'), (5249049, 'cc'), (5249050, 'cc'), (5249051, 'cc'), (5249052, 'cc'), (5249053, 'cc'), (5249054, 'cc'), (5249055, 'cc'), (5249056, 'c3'), (5249057, 'cc'), (5249058, 'cc'), (5249059, 'cc'), (5249060, 'cc'), (5249061, 'cc'), (5249062, 'cc'), (5249063, 'cc'), (5249064, 'cc'), (5249065, 'cc'), (5249066, 'cc'), (5249067, 'cc'), (5249068, 'cc'), (5249069, 'cc'), (5249070, 'cc'), (5249071, 'cc')])
CASES['B4_jb_after_jl'] = (
    [(4198400, 'mov eax, dword ptr [0x600000]', 'a100006000'), (4198405, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (4198411, 'cmp eax, edx', '39d0'), (4198413, 'jl L6', '7c0c'), (4198415, 'jb L8', '720d'), (4198417, 'mov dword ptr [0x600140], 1', 'c7054001600001000000'), (4198427, 'xor eax, eax', '31c0'), (4198429, 'ret', 'c3'), (4198430, 'mov dword ptr [0x600144], 2', 'c7054401600002000000'), (4198440, 'xor eax, eax', '31c0'), (4198442, 'ret', 'c3')],
    [(5246976, 'mov eax, dword ptr [0x600000]', 'a100006000'), (5246981, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (5246987, 'cmp edx, eax', '39c2'), (5246989, 'jg L6', '7f0c'), (5246991, 'jb L8', '720d'), (5246993, 'mov dword ptr [0x600140], 1', 'c7054001600001000000'), (5247003, 'xor eax, eax', '31c0'), (5247005, 'ret', 'c3'), (5247006, 'mov dword ptr [0x600144], 2', 'c7054401600002000000'), (5247016, 'xor eax, eax', '31c0'), (5247018, 'ret', 'c3')])
CASES['B5_ja_at_target'] = (
    [(4198400, 'mov eax, dword ptr [0x600000]', 'a100006000'), (4198405, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (4198411, 'cmp eax, edx', '39d0'), (4198413, 'jge L7', '7d0d'), (4198415, 'mov dword ptr [0x600140], 1', 'c7054001600001000000'), (4198425, 'xor eax, eax', '31c0'), (4198427, 'ret', 'c3'), (4198428, 'ja L10', '7703'), (4198430, 'xor eax, eax', '31c0'), (4198432, 'ret', 'c3'), (4198433, 'mov dword ptr [0x600144], 2', 'c7054401600002000000'), (4198443, 'xor eax, eax', '31c0'), (4198445, 'ret', 'c3')],
    [(5246976, 'mov eax, dword ptr [0x600000]', 'a100006000'), (5246981, 'mov edx, dword ptr [0x600004]', '8b1504006000'), (5246987, 'cmp edx, eax', '39c2'), (5246989, 'jle L7', '7e0d'), (5246991, 'mov dword ptr [0x600140], 1', 'c7054001600001000000'), (5247001, 'xor eax, eax', '31c0'), (5247003, 'ret', 'c3'), (5247004, 'ja L10', '7703'), (5247006, 'xor eax, eax', '31c0'), (5247008, 'ret', 'c3'), (5247009, 'mov dword ptr [0x600144], 2', 'c7054401600002000000'), (5247019, 'xor eax, eax', '31c0'), (5247021, 'ret', 'c3')])
NO_RELOC |= {'J1_table_and_tail_jmp', 'J1b_table_and_jmp_eax', 'J5_dispatch_renamed', 'U1_funclet_renamed', 'U2_dead_code_renamed', 'U_padding_control', 'B4_jb_after_jl', 'B5_ja_at_target'}
RET_LIVE.update({'J1_table_and_tail_jmp': {'eax'}, 'J1b_table_and_jmp_eax': {'eax'}, 'J5_dispatch_renamed': {'eax'}, 'U1_funclet_renamed': {'eax'}, 'U2_dead_code_renamed': {'eax'}, 'U_padding_control': {'eax'}, 'U4_handler_escaped_frame': set(), 'B4_jb_after_jl': {'eax'}, 'B5_ja_at_target': {'eax'}})
EXPECT.update({
    'J1_table_and_tail_jmp': (False, "orig's edx[0-7], live, is overwritten in ours"),
    'J1b_table_and_jmp_eax': (False, "orig's edx[0-7], live, is overwritten in ours"),
    'J5_dispatch_renamed': (True, None),
    'U1_funclet_renamed': (False, "orig's esi is not in our edi"),
    'U2_dead_code_renamed': (False, "orig's esi is not in our edi"),
    'U_padding_control': (True, None),
    'U4_handler_escaped_frame': (False, 'memory: load frame[ebp'),
    'B4_jb_after_jl': (False, None),
    'B5_ja_at_target': (False, None),
})

# Round 7, A: callee-saved registers renamed across a direct call (FPSPlayer::ResetToCheckpoint
# 0x4990a0, Action_VisorakAttackShort 0x440e20). F (A1_control's) holds [ecx] in esi, ours in edi,
# across `push 5; call G; add esp, 4`; G is the same code in both images (CALLEE_CODE). The callee's
# live-in comes from its code (callee_live_in, frame_walk), through its own callees.
def _g(code, at=0x401800):
    """CALLEE_CODE for G (and H at G + 0x40) at 0x401800 and 0x501800: [(offset, hex), ...]."""
    return tuple([(base + off, b) for off, b in code] for base in (at, at + 0x100000))


_F7 = CASES['A1_control']
# G saves esi only after an early out (a shrink-wrapped push, as 0x4e27b0's `push ebx` at 0x4e27d3):
# the popped slot meets the early out's path at the ret
CASES['A7_save_after_early_out'] = _F7
CALLEE_CODE['A7_save_after_early_out'] = _g([(0, '8b442404'), (4, '85c0'), (6, '740a'), (8, '56'), (9, '8b30'),
                                            (11, '893500016000'), (17, '5e'), (18, 'c3')])
# G in an aligned frame (`and esp, -16`, as FPSPlayer::ResetToMtx 0x498d50) saves esi there
CASES['A7_aligned_callee'] = _F7
CALLEE_CODE['A7_aligned_callee'] = _g([(0, '55'), (1, '8bec'), (3, '83e4f0'), (6, '83ec10'), (9, '56'), (10, '8b7508'),
                                      (13, '893500016000'), (19, '5e'), (20, '8be5'), (22, '5d'), (23, 'c3')])
# G pops its argument (`ret 4`) and takes its address, so its walk can't bound what it reads above
# its return address: F's own saves survive the call only through the bytes G pops
CASES['A7_callee_pops_args'] = (
    [(0x401000, 'push esi', '56'), (0x401001, 'mov esi, dword ptr [ecx]', '8b31'), (0x401003, 'push 5', '6a05'),
     (0x401005, 'call G (FUNCTION)', 'e8f6070000'), (0x40100a, 'mov eax, esi', '89f0'), (0x40100c, 'pop esi', '5e'),
     (0x40100d, 'ret', 'c3')],
    [(0x501000, 'push edi', '57'), (0x501001, 'mov edi, dword ptr [ecx]', '8b39'), (0x501003, 'push 5', '6a05'),
     (0x501005, 'call G (FUNCTION)', 'e8f6070000'), (0x50100a, 'mov eax, edi', '89f8'), (0x50100c, 'pop edi', '5f'),
     (0x50100d, 'ret', 'c3')])
CALLEE_CODE['A7_callee_pops_args'] = _g([(0, '8d442404'), (4, '8b00'), (6, 'a300016000'), (11, 'c20400')])
# negatives: G reads esi (a custom convention: it takes an argument there), G's callee H reads it
# before G changes it, G passes its entry esi on to H as H's stack argument (`push esi; call H`)
CASES['A7_callee_reads_reg'] = _F7
CALLEE_CODE['A7_callee_reads_reg'] = _g([(0, '893500016000'), (6, 'c3')])
CASES['A7_callee_callee_reads_reg'] = _F7
CALLEE_CODE['A7_callee_callee_reads_reg'] = _g([(0, '56'), (1, 'e83a000000'), (6, '5e'), (7, 'c3'),
                                               (0x40, '893500016000'), (0x46, 'c3')])
CASES['A7_callee_passes_reg_on'] = _F7
CALLEE_CODE['A7_callee_passes_reg_on'] = _g([(0, '56'), (1, 'e83a000000'), (6, '83c404'), (9, 'c3'),
                                            (0x40, '8b442404'), (0x44, 'a300016000'), (0x49, 'c3')])
NO_RELOC |= {n for n in CASES if n.startswith('A7_')}
RET_LIVE.update({n: {'eax'} for n in CASES if n.startswith('A7_')})
EXPECT.update({
    'A7_save_after_early_out': (True, None),
    'A7_aligned_callee': (True, None),
    'A7_callee_pops_args': (True, None),
    'A7_callee_reads_reg': (False, 'the callee may read them'),
    'A7_callee_callee_reads_reg': (False, 'the callee may read them'),
    'A7_callee_passes_reg_on': (False, 'the callee may read them'),
})

# The audit of round 7 (unit aud1, 2026-12-27), A.3: the two regions of an aligned frame do alias
# below the `and`'s d. A = (esp0 + d) & mask may equal esp0 + d, so the aligned region's slot
# [A - 4] can be the entry region's esp0 + d - 4; the walk keeps the two regions' slots apart, and a
# slot of one that persists below esp (a pop leaves it in place) is read later as the value it
# pushed. Both G below return with esi changed when esp0 + d is 16-aligned; the walk proves esi
# preserved, so F's esi (orig) and edi (ours) both survive the call: wrongly safe (rejected before
# round 7, where `and esp` lost esp and the slots). Expected failures on chk1's first code; since
# its fix (_frame_step keeps the regions apart) both are rejected.
#   stale entry slot: push ebp; mov ebp, esp; push esi; pop esi (the slot stays at -8);
#     and esp, -16; sub esp, 0x10; mov [esp + 0xc], eax (A - 4: esp0 - 8 when A = esp0 - 4);
#     mov esp, ebp; sub esp, 4; pop esi (reads esp0 - 8: eax); pop ebp; ret
CASES['AUD7_aligned_stale_entry_slot'] = _F7
CALLEE_CODE['AUD7_aligned_stale_entry_slot'] = _g([(0, '55'), (1, '8bec'), (3, '56'), (4, '5e'), (5, '83e4f0'),
                                                  (8, '83ec10'), (11, '8944240c'), (15, '8be5'), (17, '83ec04'),
                                                  (20, '5e'), (21, '5d'), (22, 'c3')])
#   stale aligned slot: push ebp; mov ebp, esp; and esp, -16; push esi (A - 4); lea eax, [esp];
#     mov esp, ebp; push ecx (esp0 - 8: A - 4 when A = esp0 - 4); lea esp, [eax]; pop esi (ecx);
#     mov esp, ebp; pop ebp; ret
CASES['AUD7_aligned_stale_aligned_slot'] = _F7
CALLEE_CODE['AUD7_aligned_stale_aligned_slot'] = _g([(0, '55'), (1, '8bec'), (3, '83e4f0'), (6, '56'), (7, '8d0424'),
                                                    (10, '8be5'), (12, '51'), (13, '8d20'), (15, '5e'), (16, '8be5'),
                                                    (18, '5d'), (19, 'c3')])
NO_RELOC |= {'AUD7_aligned_stale_entry_slot', 'AUD7_aligned_stale_aligned_slot'}
RET_LIVE.update({'AUD7_aligned_stale_entry_slot': {'eax'}, 'AUD7_aligned_stale_aligned_slot': {'eax'}})
EXPECT.update({
    'AUD7_aligned_stale_entry_slot': (False, None),
    'AUD7_aligned_stale_aligned_slot': (False, None),
})
# A third (chk1, fixing the audit's two): esp moved between the regions by an `add esp`, where a
# push writes [A, A + 4), the entry slot at d when A = esp0 + d. push ebp; push esi; mov ebp, esp
# (d -8: esi's slot is esp0 - 8); and esp, -16; add esp, 4 (A + 4); push ecx ([A, A + 4): esi's slot
# when esp0 - 8 is 16-aligned); mov esp, ebp; pop esi (ecx); pop ebp; ret. Run under unicorn for
# each esp0 mod 16, G returns with esi changed when esp0 - 8 is 16-aligned; the walk proved esi
# preserved, also with the audit's two fixes alone; esp between the regions is now lost.
CASES['A7_aligned_between_push'] = _F7
CALLEE_CODE['A7_aligned_between_push'] = _g([(0, '55'), (1, '56'), (2, '8bec'), (4, '83e4f0'), (7, '83c404'),
                                            (10, '51'), (11, '8be5'), (13, '5e'), (14, '5d'), (15, 'c3')])
NO_RELOC.add('A7_aligned_between_push')
RET_LIVE['A7_aligned_between_push'] = {'eax'}
EXPECT['A7_aligned_between_push'] = (False, None)


# Round 8 (unit chk2, 2026-12-28), B: a push whose slot the next instruction overwrites reads
# nothing (dead_push). GetManifoldEllipseEllipse (0x5a4a60) holds its two materials in ecx and esi
# (orig) and in edx and ecx (ours), pushes them in the same order, and then makes the slot of a
# float argument with `push ecx; fstp dword ptr [esp]`, which pushes material A in the original
# and B in ours. _B8 lays out F at 0x401000 / 0x501000 calling G (CALLEE_CODE, a bare ret).
def _b8(rows, base, g):
    """rows [(text, hex)] at consecutive addresses from base; `call G` gets its rel32 to g."""
    out = []
    for t, b in rows:
        if t == 'call G (FUNCTION)':
            b = 'e8' + ((g - (base + 5)) & 0xFFFFFFFF).to_bytes(4, 'little').hex()
        out.append((base, t, b))
        base += len(b) // 2
    return out


def _b8_case(orig, ours):
    return _b8(orig, 0x401000, 0x401800), _b8(ours, 0x501000, 0x501800)


_B8_O = [('push esi', '56'), ('mov esi, dword ptr [esp + 8]', '8b742408'), ('mov ecx, dword ptr [esi + 4]', '8b4e04'),
         ('fld dword ptr [esi + 8]', 'd94608'), ('mov esi, dword ptr [esi + 0xc]', '8b760c'), ('push ecx', '51'),
         ('push esi', '56'), ('push ecx', '51'), ('fstp dword ptr [esp]', 'd91c24'), ('call G (FUNCTION)', ''),
         ('add esp, 0xc', '83c40c'), ('pop esi', '5e'), ('ret', 'c3')]
_B8_R = [('push esi', '56'), ('mov esi, dword ptr [esp + 8]', '8b742408'), ('mov edx, dword ptr [esi + 4]', '8b5604'),
         ('fld dword ptr [esi + 8]', 'd94608'), ('mov ecx, dword ptr [esi + 0xc]', '8b4e0c'), ('push edx', '52'),
         ('push ecx', '51'), ('push ecx', '51'), ('fstp dword ptr [esp]', 'd91c24'), ('call G (FUNCTION)', ''),
         ('add esp, 0xc', '83c40c'), ('pop esi', '5e'), ('ret', 'c3')]


def _b8_with(rows, k, *new):
    """rows with line k replaced by the lines new [(text, hex)]."""
    return rows[:k] + list(new) + rows[k + 1:]


CASES['B8_dead_push_renamed'] = _b8_case(_B8_O, _B8_R)
# negatives: ours pushes the two materials the other way round (B, then A: reccmp excuses the
# moved push; with the registers renamed as well it does not call the function effective); the
# slot is written at [esp + 4] instead, so the pushed value stays an argument; the push's next
# line is no store (`fstp st(0)`, the two-byte store after it: AUDB8_half_written_next puts that
# store next); the next line reads the slot first (`fld dword ptr [esp]`, the pushed bits into
# the x87 stack)
CASES['B8_pushes_swapped'] = _b8_case(_B8_O, _B8_O[:5] + [_B8_O[6], _B8_O[5]] + _B8_O[7:])
CASES['B8_slot_not_overwritten'] = _b8_case(*(_b8_with(s, 8, ('fstp dword ptr [esp + 4]', 'd95c2404'))
                                              for s in (_B8_O, _B8_R)))
CASES['B8_store_not_next'] = _b8_case(*(_b8_with(s, 8, ('fstp st(0)', 'ddd8'), ('mov word ptr [esp], ax', '66890424'))
                                        for s in (_B8_O, _B8_R)))
CASES['B8_slot_read_first'] = _b8_case(*(_b8_with(s, 8, ('fld dword ptr [esp]', 'd90424'), ('fstp dword ptr [esp]', 'd91c24'),
                                                  ('fstp st(0)', 'ddd8')) for s in (_B8_O, _B8_R)))
# a renaming across a callee-saved register's restore: after `pop esi` the original returns esi's
# entry value, ours the second material it still holds in ecx
CASES['B8_rename_past_restore'] = _b8_case(_b8_with(_B8_O, 11, ('pop esi', '5e'), ('mov eax, esi', '89f0')),
                                           _b8_with(_B8_R, 11, ('pop esi', '5e'), ('mov eax, ecx', '89c8')))
# a callee-saved register's save whose slot is overwritten at once, so its pop gives the register
# another value: orig pushes esi and pops eax's value into it, ours does that to edi and leaves esi
# alone. The frame walk takes each push for a save (nothing reads its value) and neither pop for a
# restore, so the ret needs esi and edi in place, which they are not: rejected. It never reaches
# mode "dead" (mode "save" comes first; the audit of round 8): a guard on the save mode. Its
# variant that does reach it, B8_dead_push_popped: each side copies an argument into the register
# first, so the push saves no entry value (no save), and dead_push takes it; the ret still needs
# esi and edi in place.
CASES['B8_save_overwritten'] = _b8_case(
    [('push esi', '56'), ('mov dword ptr [esp], eax', '890424'), ('pop esi', '5e'), ('ret', 'c3')],
    [('push edi', '57'), ('mov dword ptr [esp], eax', '890424'), ('pop edi', '5f'), ('ret', 'c3')])
CASES['B8_dead_push_popped'] = _b8_case(
    [('mov esi, dword ptr [esp + 4]', '8b742404'), ('push esi', '56'), ('mov dword ptr [esp], eax', '890424'),
     ('pop esi', '5e'), ('ret', 'c3')],
    [('mov edi, dword ptr [esp + 4]', '8b7c2404'), ('push edi', '57'), ('mov dword ptr [esp], eax', '890424'),
     ('pop edi', '5f'), ('ret', 'c3')])
# its control: the float argument's slot made by pushing esi, which holds the second material in
# the original and the argument pointer in ours (not its entry value: no save on either side)
CASES['B8_dead_push_esi'] = _b8_case(*(_b8_with(s, 7, ('push esi', '56')) for s in (_B8_O, _B8_R)))
for _n in [n for n in CASES if n.startswith('B8_')]:
    CALLEE_CODE[_n] = _g([(0, 'c3')])
    RET_LIVE[_n] = {'eax'}
NO_RELOC |= {n for n in CASES if n.startswith('B8_')} - {'B8_pushes_swapped'}
EXPECT.update({
    'B8_dead_push_renamed': (True, None),
    'B8_pushes_swapped': (False, 'change order'),
    'B8_slot_not_overwritten': (False, "orig's ecx is not in our ecx"),
    'B8_store_not_next': (False, "orig's ecx is not in our ecx"),
    'B8_slot_read_first': (False, "orig's ecx is not in our ecx"),
    'B8_rename_past_restore': (False, "orig's esi is not in our ecx"),
    'B8_save_overwritten': (False, 'is overwritten in ours'),
    'B8_dead_push_popped': (False, 'is overwritten in ours'),
    'B8_dead_push_esi': (True, None),
})


# The audit of round 8, B (unit aud2, 2026-12-29). dead_push takes decode()'s one write access of
# [esp, esp + 4) for a store that certainly rewrites the slot; two kinds of instruction decode() gives
# such an access write the slot only on a condition, and then the pushed value is read back (the
# `mov eax, dword ptr [esp]` after the store: the function's return value). AUDB8_masked_store: an
# AVX-512 down-converting store under a writemask (`vpmovdb dword ptr [esp] {k1}, xmm1` writes the
# bytes whose bits of k1 are set, none when k1 is 0). AUDB8_xsave_store: `xsave` writes the x87
# region's first bytes (FCW, FSW) only when bit 0 of EDX:EAX (and XCR0) is set, and capstone gives it
# a four-byte extent and no read of eax or edx. With the slot left alone, the original returns the
# first material (ecx) and ours the second (its ecx): not the same code. Neither instruction is in
# either image (the audit's scan); both were expected failures on chk2's code until its fixes.
_OBS = ('mov eax, dword ptr [esp]', '8b0424')
_POP = ('fstp st(0)', 'ddd8')
CASES['AUDB8_masked_store'] = _b8_case(*(_b8_with(s, 8, ('vpmovdb dword ptr [esp] {k1}, xmm1', '62f27e09310c24'),
                                                  _OBS, _POP) for s in (_B8_O, _B8_R)))
CASES['AUDB8_xsave_store'] = _b8_case(*(_b8_with(s, 8, ('xsave ptr [esp]', '0fae2424'), _OBS, _POP)
                                        for s in (_B8_O, _B8_R)))
# controls, refused and right on chk2's code: the store after the push reads the pushed register
# itself (`mov dword ptr [esp], ecx`, A in the original and B in ours: the store is checked as
# usual); the two-byte store as the push's next instruction (B8_slot_half_written puts `fstp st(0)`
# there, so its store is not the next line); a line between the push and its store on one side only
# (the original's static load, which ours has after the store: a relocation)
CASES['AUDB8_store_reads_pushed_reg'] = _b8_case(*(_b8_with(s, 8, ('mov dword ptr [esp], ecx', '890c24'), _POP)
                                                   for s in (_B8_O, _B8_R)))
CASES['AUDB8_half_written_next'] = _b8_case(*(_b8_with(s, 8, ('mov word ptr [esp], ax', '66890424'), _POP)
                                              for s in (_B8_O, _B8_R)))
_LDS = ('mov eax, dword ptr [0x600000]', 'a100006000')
CASES['AUDB8_line_between'] = _b8_case(_b8_with(_B8_O, 7, _B8_O[7], _LDS),
                                       _b8_with(_B8_R, 8, _B8_R[8], _LDS))
# and a whole four-byte store whose slot is read back: safe (the slot holds the same value after it)
CASES['AUDB8_whole_store_read_back'] = _b8_case(*(_b8_with(s, 8, ('mov dword ptr [esp], ebx', '891c24'), _OBS, _POP)
                                                  for s in (_B8_O, _B8_R)))
# Not B's: xsave's four-byte extent also lets a load of [esp + 8] (the FPU instruction pointer xsave
# writes there) move past it, on main too (check_moves: the two accesses disjoint)
CASES['AUDB8_xsave_extent'] = (
    [(0x401000, 'sub esp, 0x20', '83ec20'), (0x401003, 'xsave ptr [esp]', '0fae2424'),
     (0x401007, 'mov eax, dword ptr [esp + 8]', '8b442408'), (0x40100b, 'add esp, 0x20', '83c420'),
     (0x40100e, 'ret', 'c3')],
    [(0x501000, 'sub esp, 0x20', '83ec20'), (0x501003, 'mov eax, dword ptr [esp + 8]', '8b442408'),
     (0x501007, 'xsave ptr [esp]', '0fae2424'), (0x50100b, 'add esp, 0x20', '83c420'),
     (0x50100e, 'ret', 'c3')])
for _n in [n for n in CASES if n.startswith('AUDB8_')]:
    CALLEE_CODE[_n] = _g([(0, 'c3')])
    RET_LIVE[_n] = {'eax'}
NO_RELOC |= {n for n in CASES if n.startswith('AUDB8_')} - {'AUDB8_line_between', 'AUDB8_xsave_extent'}
EXPECT.update({
    'AUDB8_masked_store': (False, 'is overwritten in ours'),
    'AUDB8_xsave_store': (False, 'is overwritten in ours'),
    'AUDB8_store_reads_pushed_reg': (False, "orig's ecx is not in our ecx"),
    'AUDB8_half_written_next': (False, "orig's ecx is not in our ecx"),
    'AUDB8_line_between': (False, "orig's ecx is not in our ecx"),
    'AUDB8_whole_store_read_back': (True, None),
    'AUDB8_xsave_extent': (False, 'change order'),
})
# chk2's fixes after the audit of round 8, found while making them (on main too): frame_walk takes a
# line's accesses in decode()'s order, which listed a read-modify-write's write first, so the write
# forgot a saved register's slot (an exact clobber) before the read could mark its push used, and
# the push stayed a save. R8_rmw_saved_slot: the original saves esi, then edi, ours edi, then esi;
# each adds 1 to the last slot and returns it (orig edi + 1, ours esi + 1): called safe before.
# R8_masked_saved_slot: the same through vmaskmovps, a masked store (its read is the fix above).
CASES['R8_rmw_saved_slot'] = _b8_case(
    [('push esi', '56'), ('push edi', '57'), ('add dword ptr [esp], 1', '83042401'), ('mov eax, dword ptr [esp]', '8b0424'),
     ('add esp, 4', '83c404'), ('pop esi', '5e'), ('ret', 'c3')],
    [('push edi', '57'), ('push esi', '56'), ('add dword ptr [esp], 1', '83042401'), ('mov eax, dword ptr [esp]', '8b0424'),
     ('add esp, 4', '83c404'), ('pop edi', '5f'), ('ret', 'c3')])
CASES['R8_masked_saved_slot'] = _b8_case(
    [('push esi', '56'), ('push edi', '57'), ('push edi', '57'), ('push edi', '57'), ('push edi', '57'),
     ('vmaskmovps xmmword ptr [esp], xmm1, xmm2', 'c4e2712e1424'), ('mov eax, dword ptr [esp + 0xc]', '8b44240c'),
     ('add esp, 0x10', '83c410'), ('pop esi', '5e'), ('ret', 'c3')],
    [('push edi', '57'), ('push esi', '56'), ('push esi', '56'), ('push esi', '56'), ('push esi', '56'),
     ('vmaskmovps xmmword ptr [esp], xmm1, xmm2', 'c4e2712e1424'), ('mov eax, dword ptr [esp + 0xc]', '8b44240c'),
     ('add esp, 0x10', '83c410'), ('pop edi', '5f'), ('ret', 'c3')])
for _n in ('R8_rmw_saved_slot', 'R8_masked_saved_slot'):
    CALLEE_CODE[_n] = _g([(0, 'c3')])
    RET_LIVE[_n] = {'eax'}
NO_RELOC |= {'R8_masked_saved_slot'}
EXPECT.update({
    'R8_rmw_saved_slot': (False, "orig's edi is not in our esi"),
    # since 2026-12-29 vmaskmovps is SSE code, a barrier, so its read no longer decides: the barrier needs
    # every register in place, and the renamed saves fail first
    'R8_masked_saved_slot': (False, "orig's esi is not in our edi"),
})


# The audit of chk2's fixes after the audit of round 8 (unit aud2, 2026-12-29). decode() now gives a
# bit string with a register offset (and a VSIB access) kind "any", which may_alias takes for an
# access anywhere; frame_walk does not: its access() places an "any" access with an esp base at
# [esp + disp, + size) like any other, so a callee's params still come from bt's four bytes.
# AUDB8F_bitstring_param: G(struct {int lo, hi;} s) returns bit 32 of s, s.hi's bit 0 (`bt dword
# ptr [esp + 4], eax` with eax 32: `_bittest((long *)&s, 32)`, inside its argument); F, a fastcall
# with x in ecx, calls G((struct S){5, x}): `push ecx; push 5; call G; add esp, 8`. Ours pushes edx
# instead. The frame walk gives G four bytes of arguments, so F's `push ecx` is a save nobody reads
# (each side's), and the two calls pass different s.hi: called safe, on main too. The rule's own
# assumption allows G its eight bytes (the `add esp, 8` after the call). Expected failure. (Taking
# the access like an indexed one, frame objects and params unknown, rejects it.)
CASES['AUDB8F_bitstring_param'] = _b8_case(
    [('push ecx', '51'), ('push 5', '6a05'), ('call G (FUNCTION)', ''), ('add esp, 8', '83c408'), ('mov ecx, eax', '89c1'),
     ('ret', 'c3')],
    [('push edx', '52'), ('push 5', '6a05'), ('call G (FUNCTION)', ''), ('add esp, 8', '83c408'), ('mov edx, eax', '89c2'),
     ('ret', 'c3')])
CALLEE_CODE['AUDB8F_bitstring_param'] = _g([(0, 'b820000000'), (5, '0fa3442404'), (10, '0f92c0'), (13, '0fb6c0'),
                                           (16, 'c3')])
# its control: G reads s.hi with a plain load (`mov eax, dword ptr [esp + 8]; and eax, 1`): rejected
CASES['AUDB8F_plain_param'] = CASES['AUDB8F_bitstring_param']
CALLEE_CODE['AUDB8F_plain_param'] = _g([(0, '8b442408'), (4, '83e001'), (7, 'c3')])
# MXCSR, not B's and on main too (decode()): `vldmxcsr` (the VEX form of ldmxcsr, a barrier) is no
# barrier, so an addss moves past the rounding mode it loads (AUDB8F_vldmxcsr_moved); and SSE
# arithmetic is not taken to write MXCSR's sticky exception flags, so stmxcsr moves past the addss
# that sets them (AUDB8F_stmxcsr_sticky; the x87 analogue, fnstsw past fadd, is rejected). Expected
# failures. Neither image has vldmxcsr or ldmxcsr; stmxcsr only in the C runtime.
_ADDSS, _STSS = ('addss xmm0, xmm1', 'f30f58c1'), ('movss dword ptr [0x600000], xmm0', 'f30f110500006000')
_VLDM, _STM = ('vldmxcsr dword ptr [esp + 4]', 'c5f8ae542404'), ('stmxcsr dword ptr [esp + 4]', '0fae5c2404')
CASES['AUDB8F_vldmxcsr_moved'] = _b8_case([_VLDM, _ADDSS, _STSS, ('ret', 'c3')], [_ADDSS, _VLDM, _STSS, ('ret', 'c3')])
CASES['AUDB8F_stmxcsr_sticky'] = _b8_case(
    [_ADDSS, _STM, ('mov eax, dword ptr [esp + 4]', '8b442404'), ('ret', 'c3')],
    [_STM, _ADDSS, ('mov eax, dword ptr [esp + 4]', '8b442404'), ('ret', 'c3')])
# dead_push's list reached end to end: movbe, a whole store decode() gives one plain write, is not in
# DEAD_PUSH_STORES, so the push is checked as a read (conservative, not a soundness test: every store
# that writes on a condition is now a barrier or a read in decode() first; U_AUDB8F_dead_push_list
# checks the list alone)
CASES['AUDB8F_unlisted_store'] = _b8_case(*(_b8_with(s, 8, ('movbe dword ptr [esp], ebx', '0f38f11c24'), _OBS, _POP)
                                            for s in (_B8_O, _B8_R)))
for _n in ('AUDB8F_vldmxcsr_moved', 'AUDB8F_stmxcsr_sticky', 'AUDB8F_unlisted_store'):
    CALLEE_CODE[_n] = _g([(0, 'c3')])
RET_LIVE.update({'AUDB8F_bitstring_param': {'eax'}, 'AUDB8F_plain_param': {'eax'}, 'AUDB8F_vldmxcsr_moved': set(),
                 'AUDB8F_stmxcsr_sticky': {'eax'}, 'AUDB8F_unlisted_store': {'eax'}})
NO_RELOC |= {'AUDB8F_bitstring_param', 'AUDB8F_plain_param', 'AUDB8F_unlisted_store'}
EXPECT.update({
    'AUDB8F_bitstring_param': (False, "orig's ecx is not in our edx"),
    'AUDB8F_plain_param': (False, "orig's ecx is not in our edx"),
    'AUDB8F_vldmxcsr_moved': (False, 'change order'),
    'AUDB8F_stmxcsr_sticky': (False, 'change order'),
    'AUDB8F_unlisted_store': (False, "orig's ecx is not in our ecx"),
})
# Expected failures (main() reports them as XFAIL, and as XPASS once fixed): none. The audit's four
# (AUD7_aligned_stale_entry_slot, AUD7_aligned_stale_aligned_slot, AUD7_inner_site_table_overread,
# AUD7_table_overread_drops_site) were, until chk1's fixes after the audit, and the second audit's
# AUD8_table_false_fixpoint and AUD8_table_bound_barrier until chk1's fixes after it.
XFAIL = set()
# The audit of round 8 (aud2): AUDB8_masked_store and AUDB8_xsave_store were wrong on chk2's code
# (main right), AUDB8_xsave_extent on main too (decode(): xsave's extent), until chk2's fixes after
# the audit (dead_push's DEAD_PUSH_STORES; decode(): xsave and AVX code barriers). Each is now
# rejected earlier than the audit's phrase said: at a barrier every register must be in place, so
# the renamed material is live there.
# The audit of chk2's fixes (aud2): AUDB8F_bitstring_param (frame_walk places a bit string's access
# at its operand) and AUDB8F_vldmxcsr_moved, AUDB8F_stmxcsr_sticky (MXCSR) were wrong on chk2's code
# and on main, until chk2's fixes after this audit (frame_walk takes an "any" access like an indexed
# one; vldmxcsr a barrier; SSE instructions write MXCSR's sticky flags, which stmxcsr reads).

# chk2's fixes after the second audit, end to end through the frame walk: each kind decode() makes
# an access anywhere or a barrier, in a callee G whose code decides how many bytes of arguments F
# passes it (AUDB8F_bitstring_param's F: `push ecx` renamed to `push edx`, then `push 5`). R8_vsib_param:
# G gathers from [esp + xmm0*4 - 0xc] (an "any" access; at its operand it would give G no
# arguments, while a lane of 5 reads s.hi); R8_kmask_param: the same gather under a writemask (a k
# register: AVX code, a barrier); R8_xrstor_param: G's xrstor loads its state from [esp + 4] on
# (576 bytes, s.hi among them; capstone's extent is four bytes: a barrier); R8_vldmxcsr_param: G
# loads MXCSR from its argument (a barrier). Each makes G's arguments unknown, so F's renamed push is
# an argument, not a save: rejected. And R8_sse_commute: two SSE instructions exchanged (their
# sticky-flag writes commuted: safe until SSE code became a barrier, below).
_F8 = CASES['AUDB8F_bitstring_param']
for _n, _code in (('R8_vsib_param', [(0, 'c4e269904c84f4'), (7, 'c5f97ec8'), (11, 'c3')]),
                  ('R8_kmask_param', [(0, '62f27d09904c84fd'), (8, 'c5f97ec8'), (12, 'c3')]),
                  ('R8_xrstor_param', [(0, '0fae6c2404'), (5, 'c3')]),
                  ('R8_vldmxcsr_param', [(0, 'c5f8ae542404'), (6, 'c3')])):
    CASES[_n] = _F8
    CALLEE_CODE[_n] = _g(_code)
    RET_LIVE[_n] = {'eax'}
    NO_RELOC.add(_n)
    EXPECT[_n] = (False, "orig's ecx is not in our edx")
_MULSS = ('mulss xmm2, xmm3', 'f30f59d3')
CASES['R8_sse_commute'] = _b8_case([_ADDSS, _MULSS, _STSS, ('ret', 'c3')], [_MULSS, _ADDSS, _STSS, ('ret', 'c3')])
CALLEE_CODE['R8_sse_commute'] = _g([(0, 'c3')])
RET_LIVE['R8_sse_commute'] = set()
# Chris's decision (2026-12-29): the SSE exceptions are not assumed masked, so SSE code is a barrier and
# two SSE instructions keep their order: with an exception unmasked the first to raise one traps, and
# exchanged, another instruction traps, or with another state before it. Was safe (two writes of the
# sticky flags commuted).
EXPECT['R8_sse_commute'] = (False, 'SSE code (addss)')
# Nor does an SSE instruction move past a store (with an exception unmasked, the trap sees the store
# done or not): rejected; safe on 8714908c and on main.
_STORE_A = ('mov dword ptr [0x600010], eax', 'a310006000')
_STORE_C = ('mov dword ptr [0x600014], ecx', '890d14006000')
CASES['R8_sse_past_store'] = _b8_case([_ADDSS, _STORE_A, _STSS, ('ret', 'c3')], [_STORE_A, _ADDSS, _STSS, ('ret', 'c3')])
CALLEE_CODE['R8_sse_past_store'] = _g([(0, 'c3')])
RET_LIVE['R8_sse_past_store'] = set()
EXPECT['R8_sse_past_store'] = (False, 'SSE code (addss)')
# Two plain stores beside SSE code still change order where neither crosses an SSE line: safe.
CASES['R8_stores_beside_sse'] = _b8_case([_STORE_A, _STORE_C, _ADDSS, _STSS, ('ret', 'c3')],
                                         [_STORE_C, _STORE_A, _ADDSS, _STSS, ('ret', 'c3')])
CALLEE_CODE['R8_stores_beside_sse'] = _g([(0, 'c3')])
RET_LIVE['R8_stores_beside_sse'] = set()
EXPECT['R8_stores_beside_sse'] = (True, None)

# The audit of chk2's fixes after the second audit (aud2, 2026-12-29): decode() knows an SSE
# instruction by an xmm register among its operands, and a conversion from memory to a general
# register names none: `cvtss2si eax, dword ptr [esp + 8]` (and cvttss2si, cvtsd2si, cvttsd2si,
# their VEX forms, EVEX's vcvtss2usi) sets MXCSR's sticky flags (precision, invalid) yet is not
# taken to write mxflags, so stmxcsr moves past it and the flags it stores differ (orig's include
# the conversion's, ours' not). Expected failure, on main too. Neither image has such an
# instruction (one cvtsd2si in the C runtime, from xmm3).
CASES['AUDB8G_cvt_stmxcsr'] = _b8_case(
    [('cvtss2si eax, dword ptr [esp + 8]', 'f30f2d442408'), _STM, ('mov ecx, dword ptr [esp + 4]', '8b4c2404'),
     ('ret', 'c3')],
    [_STM, ('cvtss2si eax, dword ptr [esp + 8]', 'f30f2d442408'), ('mov ecx, dword ptr [esp + 4]', '8b4c2404'),
     ('ret', 'c3')])
CALLEE_CODE['AUDB8G_cvt_stmxcsr'] = _g([(0, 'c3')])
RET_LIVE['AUDB8G_cvt_stmxcsr'] = {'eax', 'ecx'}
EXPECT['AUDB8G_cvt_stmxcsr'] = (False, 'change order')
# Fixed by chk2 after the final check: decode() knows these conversions by mnemonic (MX_CONVERT) and
# the SSE and AVX instructions by capstone's groups (U_decode_mx_convert).

# The check of SSE code as a barrier (aud2, 2026-12-29): with the SSE exceptions not assumed
# masked, a load must not move past SSE code either. Orig runs the addss first: if it traps and
# the handler unwinds, the load never runs; ours has run it, and it may fault where orig did not.
# The barrier covers that, and the SSE instruction's own memory operand too (a fault of its own).
# Each was called safe on 8714908c (only a store's order was checked there): rejected.
_LD_STATIC = ('mov ecx, dword ptr [0x600010]', '8b0d10006000')
CASES['AUDB8H_sse_past_load'] = _b8_case([_ADDSS, _LD_STATIC, _STSS, ('ret', 'c3')],
                                         [_LD_STATIC, _ADDSS, _STSS, ('ret', 'c3')])
_ADDSS_M, _LD_PTR = ('addss xmm0, dword ptr [eax]', 'f30f5800'), ('mov ecx, dword ptr [ebx]', '8b0b')
CASES['AUDB8H_sse_mem_past_load'] = _b8_case([_ADDSS_M, _LD_PTR, _STSS, ('ret', 'c3')],
                                             [_LD_PTR, _ADDSS_M, _STSS, ('ret', 'c3')])
for _n in ('AUDB8H_sse_past_load', 'AUDB8H_sse_mem_past_load'):
    CALLEE_CODE[_n] = _g([(0, 'c3')])
    RET_LIVE[_n] = {'ecx'}
    EXPECT[_n] = (False, 'SSE code (addss)')
# Cases that show an assumption, not a bug: code relocsafe gets wrong only where one of its stated
# assumptions (relocsafe.py's docstring, "Assumptions") says compiled code never goes. main() reports
# each as ASSUMES, with the assumption, and counts it neither passed nor failed; one whose test holds
# anyway is reported as such (the assumption is then not needed for it).
ASSUMES = {
    'AUD8_table_guard_past_end': "P: a switch's bounds check lets through no more indices than its table has",
}


# Round 7, B: a load hoisted above a branch (hoist_variants). across_branch with the else arm
# (LevelManager::ProcessFaceOn3D 0x4728b0-0x4728ba, ours 0x47fe20-0x47fe2a) in the listing: the
# original's je goes past the arm's own `fld dword ptr [esp + 0x60]`, ours' to it.
_ARM_O = [(0x4728b0, 'fld dword ptr [esp + 0x60]', 'd9442460'), (0x4728b4, 'fsub dword ptr [eax + 0x1740]', 'd8a040170000'),
          (0x4728ba, 'fstp dword ptr [esp + 0x10]', 'd95c2410'), (0x4728be, 'ret ', 'c3')]
_HO, _HR = CASES['across_branch']
_HO, _HR = relaid(_HO + _ARM_O, 0x472857), relaid(_HR + _ARM_O, 0x47fdc7)


def _insert_after(rows, text, row):
    """rows with row (text, bytes) inserted after the line whose text is text."""
    k = next(k for k, (_, t, _) in enumerate(rows) if t == text)
    return rows[:k + 1] + [(0, row[0], row[1])] + rows[k + 1:]


def _je_to_arm(rows, ours):
    """rows with the hoisting je aimed at the else arm as in the hunk: the original's past the arm's
    first line (the fsub), ours' at it (displacements change when lines change length)."""
    k = next(k for k, (_, t, _) in enumerate(rows) if t.startswith('fsub dword ptr [eax + 0x1740]')) - (1 if ours else 0)
    j = next(j for j, (_, t, _) in enumerate(rows) if t == 'je 0x4f' or t.startswith('je ') and j > 1)
    d = rows[k][0] - (rows[j][0] + 2)
    return rows[:j] + [(rows[j][0], f'je {d:#x}', f'74{d:02x}')] + rows[j + 1:]


def _relaid_case(o, r):
    o, r = relaid(o, 0x472857), relaid(r, 0x47fdc7)
    return _je_to_arm(o, False), _je_to_arm(r, True)


CASES['B7_hoist_frame_load'] = (_HO, _HR)
# the slot stored between the hoisted load and the branch (ours stores before its test): the
# original loads the old value, ours the new one
_ST = ('mov dword ptr [esp + 0x60], 0', 'c744246000000000')
CASES['B7_store_to_slot_between'] = _relaid_case(_insert_after(_HO, 'fld dword ptr [esp + 0x60]', _ST),
                                                 _insert_after(_HR, 'mov esi, dword ptr [edx + 0xa4]', _ST))
# the load through a pointer (edi), and a store through another (ecx) between: it may alias
_PL = ('fld dword ptr [edi + 0x60]', 'd94760')
_HOP, _HRP = (mutate((_HO, _HR), 'fld dword ptr [esp + 0x60]', *_PL))
CASES['B7_hoist_pointer_load'] = _relaid_case(_HOP, _HRP)
_SP = ('mov dword ptr [ecx], 0', 'c70100000000')
CASES['B7_pointer_store_between'] = _relaid_case(_insert_after(_HOP, 'fld dword ptr [edi + 0x60]', _SP),
                                                 _insert_after(_HRP, 'mov esi, dword ptr [edx + 0xa4]', _SP))
# the arm the je reaches begins with another load ([esp + 0x64]) on both sides: on the jump the
# original has [esp + 0x60] on the stack, ours [esp + 0x64]
_OTHER = ('fld dword ptr [esp + 0x64]', 'd9442464')
CASES['B7_successor_other_load'] = _relaid_case(
    [(a, *_OTHER) if a == 0x4728b0 else (a, t, b) for a, t, b in _HO],
    [(a, *_OTHER) if a == 0x47fe20 else (a, t, b) for a, t, b in _HR])
RET_LIVE.update({n: set() for n in CASES if n.startswith('B7_')})
# hoist_variants on the original's side of each: the positives give the one variant, the negatives
# none (the rule refuses them, not the shape of the listing)
HOIST_VARIANTS = {'B7_hoist_frame_load': 1, 'B7_store_to_slot_between': 0, 'B7_hoist_pointer_load': 1,
                  'B7_pointer_store_between': 0, 'B7_successor_other_load': 0}
# The audit of round 7 (unit aud1), B: two more refusals. A line between the load and the branch
# touches the x87 stack (`fchs` negates the loaded value in the original, ours the value below it):
# hoist_variants gives no variant and the proof fails. (One that writes the load's address register,
# `mov edi, ecx` after `fld dword ptr [edi + 0x60]`, reccmp itself does not excuse: audit_hoist_cases
# checks hoist_variants on it directly.)
_CH = ('fchs', 'd9e0')
CASES['AUD7_hoist_x87_between'] = _relaid_case(_insert_after(_HO, 'fld dword ptr [esp + 0x60]', _CH),
                                               _insert_after(_HR, 'mov esi, dword ptr [edx + 0xa4]', _CH))
RET_LIVE.update({'AUD7_hoist_x87_between': set()})
HOIST_VARIANTS.update({'AUD7_hoist_x87_between': 0})
EXPECT.update({
    'B7_hoist_frame_load': (True, None),
    'B7_store_to_slot_between': (False, 'a branch moved'),
    'B7_hoist_pointer_load': (True, None),
    'B7_pointer_store_between': (False, 'a branch moved'),
    'B7_successor_other_load': (False, 'a branch moved'),
    'AUD7_hoist_x87_between': (False, 'a branch moved'),
})


def run(case, stub_callees=False, ret_live=None, callee_code=None):
    from reccmp.compare.asm import fixes as fx
    from reccmp.compare.pinned_sequences import SequenceMatcherWithPins
    import relocsafe
    orig, ours = case
    o, r = [t for _, t, _ in orig], [t for _, t, _ in ours]
    codes = SequenceMatcherWithPins(o, r, []).get_opcodes()
    pre = (fx.find_effective_match(codes, o, r), bool(fx.relocate_instructions(codes, o, r)))
    reads = []
    for n, side in enumerate((orig, ours)):
        mem = {a: bytes.fromhex(b) for a, _, b in side}
        if callee_code:
            mem.update({a: bytes.fromhex(b) for a, b in callee_code[n]})
        if stub_callees:
            for a, t, b in side:
                if b.startswith("e8") and len(b) == 10:  # call rel32
                    target = (a + 5 + int.from_bytes(bytes.fromhex(b[2:]), "little", signed=True)) & 0xFFFFFFFF
                    mem.setdefault(target, b"\xc3")
        reads.append(lambda a, n, mem=mem: (mem[a] + bytes(16))[:n])
    v = relocsafe.check(codes, [(a, t) for a, t, _ in orig], [(a, t) for a, t, _ in ours], *reads,
                        ret_live=ret_live)
    return pre, v


class FakeImage:
    """An image for site_live and address_taken: .text at 0x401000, .data at 0x402000."""
    def __init__(self, code, data=b""):
        self.mem = {0x401000: bytearray(code.ljust(0x100, b"\xcc")), 0x402000: bytearray(data.ljust(0x10, b"\0"))}
        self.sections = [(".text", 0x401000, 0x401100, 0x60000020), (".data", 0x402000, 0x402010, 0xC0000040)]

    def read(self, a, n):
        for base, b in self.mem.items():
            if base <= a < base + len(b):
                return bytes(b[a - base:a - base + n]).ljust(n, b"\0")
        return bytes(n)


def site_cases():
    """Rule 1 as the re-audit corrected it: a function's live-out is what its callers read after
    it returns, a caller's own ret reading the caller's live-out (CallGraph, a fixpoint over the
    call graph). F at 0x401080 is `xor eax, eax; ret`; G at 0x401000 calls F and returns; H at
    0x401040 calls G. Each: (name, test, description)."""
    import relocsafe, struct

    def rel(op, at, to):
        return op + struct.pack("<i", to - (at + len(op) + 4))
    stop = b"\xeb\xfe"  # jmp $: nothing after it is read
    fn = b"\x31\xc0\xc3"

    def graph(g, h, funcs=None):
        code = g.ljust(0x40, b"\xcc") + h.ljust(0x40, b"\xcc") + fn
        img = FakeImage(code)
        return relocsafe.CallGraph(img, funcs or {0x401000: frozenset(), 0x401040: frozenset(),
                                                  0x401080: frozenset()})
    g_ret = rel(b"\xe8", 0x401000, 0x401080) + b"\xc3"                       # call F; ret
    h_reads = rel(b"\xe8", 0x401040, 0x401000) + b"\x89\x0e" + stop          # call G; mov [esi], ecx
    h_writes = rel(b"\xe8", 0x401040, 0x401000) + b"\x31\xc9\x89\x0e" + stop  # call G; xor ecx, ecx; ...
    g_short = b"\xcc" * 0x3e + b"\xeb\x40"                                    # 0x40103e: jmp short F
    h_short = rel(b"\xe8", 0x401040, 0x40103e) + b"\x89\x0e" + stop
    a, b, c = graph(g_ret, h_reads), graph(g_ret, h_writes), graph(g_short, h_short)
    d = graph(g_ret, h_reads, {0x401040: frozenset(), 0x401080: frozenset()})
    e = graph(g_ret, h_reads, {0x401000: None, 0x401040: frozenset(), 0x401080: frozenset()})
    return [
        ("S_caller_ret_fixpoint", lambda: "ecx" in a.live_out(0x401080),
         "G returns right after calling F, and G's caller reads ecx: ecx is live after F"),
        ("S_caller_ret_precise", lambda: not {"ecx", "eax", "edx"} & b.live_out(0x401080),
         "G's caller writes ecx first: nothing but what it reads (esi) is live after F"),
        ("S_short_tail_jump", lambda: "ecx" in c.live_out(0x401080),
         "G reaches F by `jmp short` (EB, as at 0x592601): F's live-out takes G's"),
        ("S_unknown_caller", lambda: d.live_out(0x401080) == relocsafe.ALLREGS,
         "a call from code in no known function: every register"),
        ("S_undeclared_caller", lambda: e.live_out(0x401080) == relocsafe.ALLREGS,
         "a caller with no declaration returns in any register: every register"),
        ("S_constructor", lambda: relocsafe.is_constructor("RigidMass::RigidMass")
         and relocsafe.is_constructor("ns::A<int>::A(int)") and not relocsafe.is_constructor("RigidMass::Initialise"),
         "a constructor returns this in eax"),
    ] + absorbed_cases() + inner_site_cases() + audit_site_cases() + audit_hoist_cases() + table_bound_cases() \
        + audit_bound_cases()


def inner_site_cases():
    """Round 7, C: bytes inside an instruction that read as `call rel32` are no call, so their
    target is no function entry (NuInitHardware 0x57c8f0: `mov dword ptr [ebp - 0x18], 0` is
    C7 45 E8 00 00 00 00, its last five bytes `call $+5`; CallGraph.body stopped at the next
    instruction and the real call to NuMtlVariantsInit at 0x57d583 counted as in no function's
    code). G at 0x401000 calls F (0x401080, `xor eax, eax; ret`) and then reads ecx and esi; ROOT
    at 0x401040 calls G. Each: (name, test, description)."""
    import relocsafe, struct

    def rel(op, at, to):
        return op + struct.pack("<i", to - (at + len(op) + 4))
    fn = b"\x31\xc0\xc3"
    tail = b"\x89\x0e\xc3"  # mov [esi], ecx; ret
    # in line: the false site's target is the mov's own fall-through, the real call there
    g_line = b"\xc7\x45\xe8\x00\x00\x00\x00" + rel(b"\xe8", 0x401007, 0x401080) + tail
    # reached first by a jump: `test eax, eax; je T; mov dword ptr [ebp - 0x18], 4; ret; int3 x 3;
    # T: call F; ...`, the false site at 0x401006 reaching T = 0x40100f, which the walk meets (from
    # the je) before it decodes the mov
    g_jump = b"\x85\xc0\x74\x0b" + b"\xc7\x45\xe8\x04\x00\x00\x00" + b"\xc3\xcc\xcc\xcc" \
        + rel(b"\xe8", 0x40100f, 0x401080) + tail

    def graph(g, root):
        img = FakeImage(g.ljust(0x40, b"\xcc") + root.ljust(0x40, b"\xcc") + fn)
        return relocsafe.CallGraph(img, {0x401000: frozenset(), 0x401040: frozenset(), 0x401080: frozenset()})
    root = rel(b"\xe8", 0x401040, 0x401000) + b"\xc3"
    line, jump = graph(g_line, root), graph(g_jump, root)
    # the same, with ROOT calling T itself: a real call, so T is another function's entry
    real = graph(g_jump, rel(b"\xe8", 0x401040, 0x40100f) + b"\xc3")
    precise = relocsafe.CALLEE_SAVED | {"ecx"}
    return [
        ("S_inner_site_inline", lambda: line.live_out(0x401080) == precise and line.caller(0x401002) == relocsafe.FALSE
         and line.caller(0x401007) == 0x401000,
         "C: `mov dword ptr [ebp - 0x18], 0` holds `call $+5`; G's code goes on past it, so G's real call of F is "
         "G's and F's live-out is what G reads after it (ecx, esi) and the callee-saved registers"),
        ("S_inner_site_jump_first", lambda: jump.live_out(0x401080) == precise and jump.caller(0x40100f) == 0x401000,
         "C: the false site's target met first from a jump, before the instruction holding the site is decoded "
         "(a second pass): still G's code"),
        ("S_inner_site_real_call", lambda: real.live_out(0x401080) == relocsafe.ALLREGS
         and real.caller(0x40100f) == relocsafe.UNKNOWN,
         "C, negative: a real `call` reaches the same target from ROOT, so it is another function's entry: G's body "
         "stops there and the call of F at it is in no known function's code (every register live)"),
    ]


def audit_hoist_cases():
    """The audit of round 7 (unit aud1), B: hoist_variants on the original's side of shapes the
    rule must refuse, where reccmp's own check does not let the hunk through: a line between the
    load and the branch writes the load's address register (`mov edi, ecx` after `fld dword ptr
    [edi + 0x60]`; on the jump the arm's copy would load through the new edi)."""
    import relocsafe
    rows = _relaid_case(_insert_after(_HOP, 'fld dword ptr [edi + 0x60]', ('mov edi, ecx', '8bf9')),
                        _insert_after(_HRP, 'mov esi, dword ptr [edx + 0xa4]', ('mov edi, ecx', '8bf9')))[0]

    def variants():
        side = relocsafe.Side([(a, t) for a, t, _ in rows], lambda a, n, m={a: bytes.fromhex(b) for a, _, b in rows}:
                              (m[a] + bytes(16))[:n])
        return relocsafe.hoist_variants(side, [(a, t) for a, t, _ in rows], side.read, None)
    return [
        ("AUD7_hoist_addr_reg_written", lambda: variants() == [],
         "B: `mov edi, ecx` between `fld dword ptr [edi + 0x60]` and the je: no variant"),
    ]


def table_bound_cases():
    """Round 7, the fix of the audit's C (chk1): a jump table's entries are bounded by the code
    before its dispatch (table_bound), not by how far jump_table can read. F (0x401000) is each
    case's code; the next known function is at 0x4010f0 (`ret`), so [F, 0x4010f0) is F's range.
    Each case's table is at 0x401014 or 0x401020; the body's span of it gives the bound."""
    import relocsafe, struct

    def rel(op, at, to):
        return op + struct.pack("<i", to - (at + len(op) + 4))

    def image(parts, data=b""):
        code = bytearray(b"\xcc" * 0x100)
        for at, b in parts:
            code[at - 0x401000:at - 0x401000 + len(b)] = b
        code[0xf0] = 0xc3
        return FakeImage(bytes(code), data)

    def dd(*xs):
        return b"".join(struct.pack("<I", x) for x in xs)

    def entries(parts, table, extra=None, data=b""):
        """The bound the body proves for the table at `table`: its span's dwords, or None."""
        g = relocsafe.CallGraph(image(parts, data), dict({0x401000: frozenset(), 0x4010f0: frozenset()},
                                                         **(extra or {})))
        b = g.body(0x401000)
        if b is None:
            return None
        got = [(h - lo) // 4 for lo, h in b[1] if lo == table]
        return got[0] if len(got) == 1 else ("spans", got)
    h = bytes.fromhex
    # cmp eax, 0; ja 0x401010; jmp [eax*4 + 0x401014]; 0x401010: ret; the table: 0x401010, then U
    # (no known function): call T (0x40502d, known) at 0x401018, `add [esi], dl; ret`. The dword at
    # 0x401018 (E8 10 40 00: 0x4010e8) lies in [F, 0x4010f0): read as an entry it is in F's range.
    U = rel(b"\xe8", 0x401018, 0x40502d) + h("0016c3")
    over = [(0x401000, h("83f800" "770b" "ff248514104000")), (0x401010, h("c3")), (0x401014, dd(0x401010)),
            (0x401018, U), (0x4010e0, rel(b"\xe8", 0x4010e0, 0x401018) + h("c3"))]
    T = 0x40502d
    known = relocsafe.CallGraph(image(over), {0x401000: frozenset(), 0x4010f0: frozenset(), T: frozenset()})
    # test ecx, ecx; jne D; cmp eax, 1; ja L; D: jmp [eax*4 + 0x401014]; L: ret (the jne skips the check)
    bypass = [(0x401000, h("85c9" "7505" "83f801" "7707" "ff248514104000")), (0x401010, h("c3")),
              (0x401014, dd(0x401010, 0x401010))]
    # cmp eax, 2; ja L; movzx eax, byte ptr [eax + 0x401030]; jmp [eax*4 + 0x401020]; L: ret; the
    # cases: 0x401018 and 0x401019 (ret); bytes 0, 1, 1: two entries of three dwords read
    byte = [(0x401000, h("83f802" "7713" "0fb68030104000" "ff248520104000")), (0x401018, h("c3c3")),
            (0x401020, dd(0x401018, 0x401019, 0x401018)), (0x401030, h("000101"))]
    # test ecx, ecx; jne C; cmp eax, 1; ja L; jmp D; C: mov eax, 2; D: jmp [eax*4 + 0x401020]: the
    # paths give 2 and 3 values: 3 entries of 4 read
    const = [(0x401000, h("85c9" "7507" "83f801" "770f" "eb05" "b802000000" "ff248520104000")),
             (0x401018, h("c3")), (0x401020, dd(0x401018, 0x401018, 0x401018, 0x401018))]
    # the debug form: push ebp; mov ebp, esp; push ecx; mov [ebp - 4], ecx; cmp dword ptr [ebp - 4],
    # 1; ja L; mov edx, [ebp - 4]; jmp [edx*4 + 0x401020]; L: mov esp, ebp; pop ebp; ret
    slot = [(0x401000, h("558bec51" "894dfc" "837dfc01" "770b" "8b55fc" "ff249520104000")),
            (0x401018, h("8be55dc3")), (0x401020, dd(0x401018, 0x401018, 0x401018))]
    # the same with a store (mov [esi], eax) between the ja and the load of the slot
    slot_store = [(0x401000, h("558bec51" "894dfc" "837dfc01" "770f" "8906" "8b55fc" "ff249520104000")),
                  (0x40101c, h("8be55dc3")), (0x401020, dd(0x40101c, 0x40101c, 0x40101c))]
    # F as in `over`, but the bytes after the table (68 10 40 00) read as 0x401068, a stray byte (b8)
    # before V (0x401069, no known function: call T (0x401080, known); add [esi], dl; ret). Read as an
    # entry, 0x401068 decodes as `mov eax, 0x12e8`, whose interior holds V's real call of T.
    false_entry = [(0x401000, h("83f800" "770b" "ff248514104000")), (0x401010, h("c3")),
                   (0x401014, dd(0x401010)), (0x401018, h("68104000")), (0x401068, h("b8")),
                   (0x401069, rel(b"\xe8", 0x401069, 0x401080) + h("0016c3")), (0x401080, h("c3")),
                   (0x4010e0, rel(b"\xe8", 0x4010e0, 0x401069) + h("c3"))]
    fe = relocsafe.CallGraph(image(false_entry), {0x401000: frozenset(), 0x401080: frozenset(), 0x4010f0: frozenset()})
    # the byte index table in .data (0x402000, writable): movzx eax, byte ptr [eax + 0x402000]
    byte_rw = [(0x401000, h("83f802" "7713" "0fb68000204000" "ff248520104000")), (0x401018, h("c3c3")),
               (0x401020, dd(0x401018, 0x401019, 0x401018))]

    def barrier_bound(code):
        """table_bound of `cmp eax, 1; ja; CODE; jmp [eax*4 + 0x401020]`, two entries read, the
        edges given: (is CODE decoded as a barrier with no flow, the bound)."""
        jmp = 0x401005 + len(code)
        img = image([(0x401000, h("83f801" "7713")), (0x401005, code), (jmp, h("ff248520104000")),
                     (0x401018, h("c3")), (0x401020, dd(0x401018, 0x401018))])
        ins = relocsafe.image_insn(img.read, 0x401005)[0]
        preds = {jmp: [(0x401005, "fall")], 0x401005: [(0x401003, "fall")], 0x401003: [(0x401000, "fall")]}
        return (ins.barrier and ins.flow is None,
                relocsafe.table_bound(img.read, 0x401000, jmp, "jmp dword ptr [eax*4 + 0x401020]", 2, preds))
    # every kind decode() makes a barrier with no flow: BARRIER_MNEMONICS, an int, a lock prefix,
    # X87_BARRIERS, SSE_BARRIERS and MMX
    barriers = {"rdtsc": "0f31", "cpuid": "0fa2", "pushad": "60", "popad": "61", "popfd": "9d", "leave": "c9",
                "enter": "c8040000", "int 0x2e": "cd2e", "into": "ce", "lock inc": "f0ff06",
                "lock xadd": "f00fc106", "fninit": "dbe3", "fldenv": "d926", "emms": "0f77", "sfence": "0faef8",
                "ldmxcsr": "0fae16", "movd mm0, eax": "0f6ec0"}
    # cmp eax, 1; ja L; call 0x4010f0; jmp [eax*4 + 0x401020]: a call between
    call = [(0x401000, h("83f801" "7713") + rel(b"\xe8", 0x401005, 0x4010f0) + h("ff248520104000")),
            (0x401018, h("c3")), (0x401020, dd(0x401018, 0x401018))]
    return [
        ("C7_table_bound_guard", lambda: entries(over, 0x401014) == 1,
         "`cmp eax, 0; ja`: one entry, though jump_table reads two dwords (the next is U's call, 0x4010e8)"),
        ("C7_table_overread_in_range", lambda: 0x401000 <= struct.unpack("<I", bytes(U[:4]))[0] < 0x4010f0
         and "edx" in known.live_out(T),
         "the dword after the one-entry table is an address in F's range, so a bound at the first entry "
         "outside [entry, next entry) still takes U's real `call T` for table bytes (no site); with the guard's "
         "bound it is in no known function's code, and T's live-out has every register"),
        ("C7_table_false_entry_interior", lambda: "edx" in fe.live_out(0x401080),
         "an entry read past the table is followed as F's code: counting only instructions' interiors (no "
         "table spans) still takes V's real `call T` for the inside of a false `mov eax, 0x12e8` (no site); "
         "with the guard's bound it is in no known function's code"),
        ("C7_table_bound_bypass", lambda: entries(bypass, 0x401014) is None,
         "a path to the dispatch that skips the check: no bound, no body (every site in F's range: UNKNOWN)"),
        ("C7_table_bound_byte_table", lambda: entries(byte, 0x401020) == 2,
         "a byte index table bounds the dword table: bytes 0, 1, 1 at indices <= 2: two entries of three read"),
        ("C7_table_bound_paths", lambda: entries(const, 0x401020) == 3,
         "the largest over the paths: `cmp eax, 1; ja` (2) and `mov eax, 2` (3)"),
        ("C7_table_bound_frame_slot", lambda: entries(slot, 0x401020) == 2,
         "the index compared in a frame slot and loaded from it after the ja: two entries"),
        ("C7_table_bound_slot_store", lambda: entries(slot_store, 0x401020) is None,
         "a store between the check of the slot and its load: no bound"),
        ("C7_table_bound_call", lambda: entries(call, 0x401020) is None,
         "a call between the check and the dispatch: no bound"),
        ("C7_table_bound_barriers", lambda: barrier_bound(h("90")) == (False, 2)
         and all(barrier_bound(h(c)) == (True, None) for c in barriers.values()),
         "a barrier between the check and the dispatch (decode() gives it no registers): no bound, for each "
         "kind (" + ", ".join(barriers) + "); a nop there: 2"),
        ("C7_table_bound_byte_table_writable", lambda: entries(byte, 0x401020) == 2
         and entries(byte_rw, 0x401020, data=h("000101")) is None,
         "a byte index table in a writable section (.data): no bound (the same bytes in .text: 2)"),
    ]


def audit_site_cases():
    """The audit of round 7 (unit aud1, 2026-12-27), C: a call site inside a jump table's span that
    jump_table read past the table's end. jump_table takes dwords while each is within 64 KB of the
    jump ("extra entries only add paths"), so the span can cover the code after the table; C then
    takes a real call there for bytes of a table, and its target for no function entry. F0
    (0x401000, known) is `jmp dword ptr [eax*4 + 0x401008]`, its table one entry, T (0x401052), and
    right after it U (0x40100c, a function no list knows; ROOT calls it): `nop; call T; inc eax;
    add byte ptr [esi], dl; ret`. The dwords at 0x40100c (0x0040e890) and 0x401010 (0x00400000) are
    within 64 KB of the jump, so the table's span is [0x401008, 0x401014) and holds U's real
    `call T` (0x40100d). T is `call FN; ret`, FN (0x4010c0) `xor eax, eax; ret`. U reads dl after
    T returns, so FN's edx is live (U is no known function's code: every register). Before C, T
    ended F0's body and the call of FN in T was in no known function's code (every register);
    with C, T is F0's code and FN's live-out is F0's callers' reads (none) and the callee-saved
    registers: edx is missing. Expected failure on chk1's code."""
    import relocsafe, struct

    def rel(op, at, to):
        return op + struct.pack("<i", to - (at + len(op) + 4))
    code = bytearray(b"\xcc" * 0x100)

    def put(at, b):
        code[at - 0x401000:at - 0x401000 + len(b)] = b
    put(0x401000, bytes.fromhex("ff248508104000"))          # F0: jmp dword ptr [eax*4 + 0x401008]
    put(0x401008, struct.pack("<I", 0x401052))              # its table: T
    put(0x40100c, b"\x90" + rel(b"\xe8", 0x40100d, 0x401052) + bytes.fromhex("400016c3"))  # U
    put(0x401052, rel(b"\xe8", 0x401052, 0x4010c0) + b"\xc3")  # T: call FN; ret
    put(0x401080, rel(b"\xe8", 0x401080, 0x40100c) + b"\xc3")  # ROOT: call U; ret
    put(0x4010c0, b"\x31\xc0\xc3")                          # FN
    img = FakeImage(bytes(code))
    g = relocsafe.CallGraph(img, {0x401000: frozenset(), 0x401080: frozenset(), 0x4010c0: frozenset()})
    # the same image with T a known function: caller() takes U's real call of T for no site (FALSE),
    # as since round 6 (its spans are the same), so T's live-out misses what U reads after it
    known = relocsafe.CallGraph(img, {0x401000: frozenset(), 0x401052: frozenset(), 0x401080: frozenset(),
                                      0x4010c0: frozenset()})
    return [
        ("AUD7_inner_site_table_overread", lambda: "edx" in g.live_out(0x4010c0),
         "C: U's real `call T` lies in the span jump_table read past F0's one-entry table; T must not become "
         "F0's code: U reads dl after T, so edx is live after FN (expected failure on chk1's code)"),
        ("AUD7_table_overread_drops_site", lambda: "edx" in known.live_out(0x401052),
         "round 6 (pre-existing, fails on main too): T known, U's real `call T` in the over-read span is no site "
         "to caller(), so T's live-out misses U's read of dl (expected failure)"),
    ]


def audit_bound_cases():
    """The second audit of round 7 (unit aud1, 2026-12-27), chk1's table_bound (46676f57). The
    bound it proves is an upper bound on the indices a run can reach the dispatch with; the body
    uses it the other way, taking [TABLE, TABLE + 4 * bound) for table bytes (a site there is no
    site: FALSE) and each entry below it for the function's code. That needs the bound not to pass
    the table's end. The layout is chk1's C7_table_overread_in_range: F (0x401000) checks eax,
    then `jmp [eax*4 + 0x401014]`; the table is one entry (0x401010, a ret); right after it U
    (0x401018, no known function) is `call T` (T 0x40502d, known), `add [esi], dl; ret`, whose
    first dword (E8 10 40 00) reads as 0x4010e8, an address in F's range. U reads dl after T
    returns, so edx is in T's live-out unless U's call is taken for table bytes.
      guard past end: F checks `cmp eax, 1; ja` (two values) against its one-entry table: the
        bound is 2 and the span holds U's call. Sound only if a dispatch's check never allows
        more than its table has (true of compiler output: the assumption P, Chris's decision).
      false fixpoint: F's check is `cmp eax, 0` (one value, the table's size), but the first
        walk follows every dword jump_table reads, so 0x4010e8 too, where bytes in F's range
        decode as `cmp eax, 1; ja; jmp DISPATCH`: a second path with a bound of 2, which keeps
        0x4010e8 an entry, so the walk that uses 2 proves 2 again. The iteration from above
        settles on a bound its own false entry supports; from below (an unproved dispatch has
        no entries, the bounds only grow) it settles on 1.
      barrier: `cmp eax, 1; ja; rdtsc; jmp [eax*4 + TABLE]`: rdtsc writes eax, but decode()
        returns before a barrier's registers (rdtsc, cpuid, popad, popfd, leave, int, a lock
        prefix), so the walk back passes it as writing nothing and proves 2: no bound is right.
    Expected failures on chk1's code (XFAIL) until chk1's fixes after this audit: the bounds from
    below, a barrier ending the walk back. The guard past the end stays wrong: it is what the
    assumption P excludes (ASSUMES)."""
    import relocsafe, struct

    def rel(op, at, to):
        return op + struct.pack("<i", to - (at + len(op) + 4))

    def image(parts):
        code = bytearray(b"\xcc" * 0x100)
        for at, b in parts:
            code[at - 0x401000:at - 0x401000 + len(b)] = b
        return FakeImage(bytes(code))

    def dd(*xs):
        return b"".join(struct.pack("<I", x) for x in xs)
    h = bytes.fromhex
    T = 0x40502d
    U = rel(b"\xe8", 0x401018, T) + h("0016c3")
    # guard past end: as C7_table_overread_in_range with `cmp eax, 1`; known F, 0x4010f0 and T
    past = [(0x401000, h("83f801" "770b" "ff248514104000")), (0x401010, h("c3")), (0x401014, dd(0x401010)),
            (0x401018, U), (0x4010e0, rel(b"\xe8", 0x4010e0, 0x401018) + h("c3")), (0x4010f0, h("c3"))]
    g_past = relocsafe.CallGraph(image(past), {0x401000: frozenset(), 0x4010f0: frozenset(), T: frozenset()})
    # false fixpoint: `cmp eax, 0` (the table's size); at 0x4010e8 `cmp eax, 1; ja 0x4010f2; jmp
    # 0x401005` (the dispatch), 0x4010f2 ret; known F and T (F's range runs to T)
    fix = [(0x401000, h("83f800" "770b" "ff248514104000")), (0x401010, h("c3")), (0x401014, dd(0x401010)),
           (0x401018, U), (0x4010e8, h("83f801" "7705") + rel(b"\xe9", 0x4010ed, 0x401005) + h("c3"))]
    g_fix = relocsafe.CallGraph(image(fix), {0x401000: frozenset(), T: frozenset()})
    # barrier: cmp eax, 1; ja 0x401018; rdtsc; jmp [eax*4 + 0x401020]; 0x401018 ret; two entries
    bar = [(0x401000, h("83f801" "7713" "0f31" "ff248520104000")), (0x401018, h("c3")),
           (0x401020, dd(0x401018, 0x401018)), (0x4010f0, h("c3"))]

    def bar_entries():
        b = relocsafe.CallGraph(image(bar), {0x401000: frozenset(), 0x4010f0: frozenset()}).body(0x401000)
        return None if b is None else [(hi - lo) // 4 for lo, hi in b[1] if lo == 0x401020]
    return [
        ("AUD8_table_guard_past_end", lambda: "edx" in g_past.live_out(T),
         "a check that allows two indices before a one-entry table: the bound (2) passes the table's end, and "
         "the span takes U's real `call T` for table bytes (no site), so T's live-out misses U's read of dl"),
        ("AUD8_table_false_fixpoint", lambda: "edx" in g_fix.live_out(T),
         "the check fits the one-entry table, but the first walk's false entry (U's bytes, 0x4010e8) reaches a "
         "looser check that jumps to the dispatch: the walk that follows two entries proves two, the span takes "
         "U's real `call T` for table bytes (from below, the bound is 1)"),
        ("AUD8_table_bound_barrier", lambda: bar_entries() is None,
         "rdtsc between the check and the dispatch writes eax; decode() gives a barrier no registers, so "
         "table_bound passes it: no bound is right"),
    ]


def absorbed_cases():
    """Round 6, the final audit's G, H and I. The layout: ROOT at 0x401000 calls A, then calls
    through the pointer at 0x402000 and reads eax; A at 0x401040 tail-jumps to U at 0x401060,
    which no known function's entry is and nothing calls directly; U calls G (0x401080, `xor eax,
    eax; ret`) and returns. Known: ROOT, A and G, all void. Each: (name, test, description)."""
    import relocsafe, struct

    def rel(op, at, to):
        return op + struct.pack("<i", to - (at + len(op) + 4))
    root = rel(b"\xe8", 0x401000, 0x401040) + b"\x31\xc0\xff\x15\x00\x20\x40\x00\x89\x06\xeb\xfe"
    a = b"\xc7\x05\x08\x20\x40\x00\x01\x00\x00\x00" + rel(b"\xe9", 0x40104a, 0x401060)
    u = rel(b"\xe8", 0x401060, 0x401080) + b"\xc3"
    code = root.ljust(0x40, b"\xcc") + a.ljust(0x20, b"\xcc") + u.ljust(0x20, b"\xcc") + b"\x31\xc0\xc3"

    def graph(ptr, taken_rule=False):
        img = FakeImage(code, struct.pack("<I", ptr) if ptr else b"")
        known = {0x401000: "ROOT", 0x401040: "A", 0x401080: "G"}
        funcs = {f: relocsafe.declared_live(frozenset(), n, taken_rule and relocsafe.address_taken(img, f))
                 for f, n in known.items()}
        return relocsafe.CallGraph(img, funcs)
    absorbed, control, taken = graph(0x401060), graph(None), graph(0x401080, True)
    name = "std::basic_string<char,std::char_traits<char>,std::allocator<char> >::basic_string<char,std::char_traits<char>," \
           "std::allocator<char> >(char const *)"
    return [
        ("S_absorbed_pointer", lambda: absorbed.live_out(0x401080) == relocsafe.ALLREGS,
         "G: U's address is in data (a pointer to it, ROOT's call), so U is a function of its own, not code of A "
         "that A's callers return from: its call site is in no known function's code, every register is live after G"),
        ("S_absorbed_control", lambda: "eax" not in control.live_out(0x401080)
         and {"ecx", "edx"} <= control.live_out(0x401080),
         "the same with U's address nowhere in the image: U is A's code, and after A ROOT reads ecx and edx (the "
         "indirect call's), not eax"),
        ("S_address_taken", lambda: {"eax", "edx"} <= taken.live_out(0x401080)
         and relocsafe.declared_live(frozenset(), "G", False) == frozenset(),
         "H (Chris's decision, 2026-12-23): G's own address is in data, so its live-out has eax and edx, whatever "
         "its declaration returns"),
        ("S_constructor_template", lambda: relocsafe.is_constructor(name)
         and not relocsafe.is_constructor(name.replace("::basic_string<char,std::char_traits<char>,std::allocator<char> >(",
                                                       "::~basic_string<char,std::char_traits<char>,std::allocator<char> >("))
         and not relocsafe.is_constructor("A::operator<(A const &)"),
         "I: the name splits on `::` outside template arguments, so a template class's constructor returns this in "
         "eax (and its destructor and an operator< are no constructors)"),
    ]


def decode_cases():
    """Round 5: what decode gives the instructions the fourth audit named (B, C) and loop, which
    capstone 5 puts in no jump group. Each: (name, test, description)."""
    import relocsafe

    def dec(hexbytes, text, at=0x401000):
        code = bytes.fromhex(hexbytes)
        return relocsafe.decode(at, text, lambda a, n: code[a - at:].ljust(n, b"\0"))
    jl, loop, jecxz = dec("7c05", "jl 0x5"), dec("e2fe", "loop 0x401000"), dec("e305", "jecxz 0x5")
    cmov, bsf, xlat = dec("0f45c1", "cmovne eax, ecx"), dec("0fbcc1", "bsf eax, ecx"), dec("d7", "xlatb")

    def after_call(rows):
        """flags_read_after_call on a listing at 0x401000 [(text, bytes)] whose call targets a ret at 0x401040."""
        mem, lines, a = {0x401040: b"\xc3"}, [], 0x401000
        for t, b in rows:
            mem[a] = bytes.fromhex(b)
            lines.append((a, t))
            a += len(mem[a])
        side = relocsafe.Side(lines, lambda x, n: (mem.get(x, b"") + bytes(16))[:n])
        return relocsafe.flags_read_after_call(side)
    call = ("call 0x401040", "e83b000000")
    loop_zf = after_call([call, ("dec esi", "4e"), ("jne 0x401000", "75f8"), ("ret", "c3")])
    loop_cf = after_call([call, ("dec esi", "4e"), ("jb 0x401000", "72f8"), ("ret", "c3")])
    movs = after_call([call, ("rep movsd dword ptr es:[edi], dword ptr [esi]", "f3a5"), ("ret", "c3")])

    def dead(text, hexbytes):
        """dead_push on `push ecx` followed by the line (text, bytes)."""
        code = b"\x51" + bytes.fromhex(hexbytes)
        side = relocsafe.Side([(0x401000, "push ecx"), (0x401001, text)],
                              lambda a, n: code[a - 0x401000:].ljust(n, b"\0"))
        return relocsafe.dead_push(side, 0)
    dead_ok = [dead("fstp dword ptr [esp]", "d91c24"), dead("mov dword ptr [esp], eax", "890424"),
               dead("mov dword ptr [esp], 0", "c7042400000000"), dead("fistp dword ptr [esp]", "db1c24")]
    dead_no = [dead("movbe dword ptr [esp], eax", "0f38f10424"), dead("xsave ptr [esp]", "0fae2424"),
               dead("vpmovdb dword ptr [esp] {k1}, xmm1", "62f27e09310c24"), dead("add dword ptr [esp], eax", "010424"),
               dead("vmaskmovps xmmword ptr [esp], xmm1, xmm2", "c4e2712e1424"),
               dead("mov dword ptr [esp] {k1}, eax", "890424")]
    xs = [dec(h, t) for h, t in (("0fae2424", "xsave ptr [esp]"), ("0fae2c24", "xrstor ptr [esp]"),
                                 ("0fc72424", "xsavec ptr [esp]"), ("0fae3424", "xsaveopt ptr [esp]"),
                                 ("0fc72c24", "xsaves ptr [esp]"), ("0fc71c24", "xrstors ptr [esp]"))]
    ymm, kst = dec("c5fc28ca", "vmovaps ymm1, ymm2"), dec("62f27e09310c24", "vpmovdb dword ptr [esp] {k1}, xmm1")
    mask = dec("c4e2712e1424", "vmaskmovps xmmword ptr [esp], xmm1, xmm2")
    gather = dec("c4e269900c84", "vpgatherdd xmm1, dword ptr [esp + xmm0*4], xmm2")
    vcom = dec("c5f82fc1", "vcomiss xmm0, xmm1")
    bts_r, bts_i = dec("0fab0424", "bts dword ptr [esp], eax"), dec("0fba2c2401", "bts dword ptr [esp], 1")
    bt_r = dec("0fa30424", "bt dword ptr [esp], eax")
    add_m = dec("83042401", "add dword ptr [esp], 1")
    cvts = [dec(h, t) for h, t in (("f30f2d442408", "cvtss2si eax, dword ptr [esp + 8]"),
                                   ("f30f2c442408", "cvttss2si eax, dword ptr [esp + 8]"),
                                   ("f20f2d442408", "cvtsd2si eax, qword ptr [esp + 8]"),
                                   ("f20f2c442408", "cvttsd2si eax, qword ptr [esp + 8]"),
                                   ("c5fa2d442408", "vcvtss2si eax, dword ptr [esp + 8]"),
                                   ("62f17e0878442402", "vcvttss2usi eax, dword ptr [esp + 8]"))]
    stm = dec("0fae5c2404", "stmxcsr dword ptr [esp + 4]")
    return [
        ("U_decode_mx_convert", lambda: all(i.barrier and i.why_barrier.startswith("SSE code") for i in cvts + [stm]),
         "the final check of round 8: the scalar conversions to a general register (no xmm register named; SSE, "
         "VEX and EVEX forms) and stmxcsr are SSE code, a barrier (Chris's decision, 2026-12-29: the SSE "
         "exceptions are not assumed masked)"),
        ("U_decode_bitstring", lambda: {a.kind for a in bts_r.mem} == {"any"} and {a.kind for a in bt_r.mem} == {"any"}
         and {a.kind for a in bts_i.mem} == {"ptr"},
         "the audit of round 8: bt, bts, btr and btc on memory with a register bit offset may reach any byte; with "
         "an immediate one, only their operand"),
        ("U_decode_read_first", lambda: [a.write for a in add_m.mem] == [False, True],
         "the audit of round 8: a read-modify-write lists its read before its write (frame_walk takes them in "
         "that order: R8_rmw_saved_slot)"),
        ("U_dead_push_stores", lambda: all(dead_ok) and not any(dead_no),
         "round 8, B, after its audit: dead_push takes mov and the x87 stores of [esp]'s four bytes, not movbe, "
         "xsave, a masked store (`{k1}`, vmaskmov) or a read-modify-write"),
        ("U_decode_avx", lambda: all(i.barrier for i in xs) and ymm.barrier and kst.barrier
         and all(i.barrier and i.why_barrier.startswith("SSE code") for i in (mask, gather, vcom)),
         "the audit of round 8: xsave and xrstor are barriers, an instruction naming a ymm or k register is one "
         "(AVX code); since 2026-12-29 also every instruction naming an xmm register (SSE code: vmaskmovps, a "
         "VSIB gather, vcomiss), so the masked-store read and the VSIB access anywhere no longer reach the walk"),
        ("U_flags_after_call_dec", lambda: loop_zf is None and loop_cf == (0, 2) and movs is None,
         "after a call, `dec; jne` reads only ZF, which dec writes; `dec; jb` reads the call's CF (rejected); "
         "rep movs reads only DF"),
        ("U_jcc_reads_flags", lambda: "flags" in jl.r and jl.flow == "jcc", "a conditional jump reads EFLAGS"),
        ("U_loop_branch", lambda: loop.flow == "jcc" and loop.targets == [0x401000] and "ecx" in loop.r
         and "ecx" in loop.w, "loop is a conditional jump to its target that counts ecx down"),
        ("U_jecxz_ecx", lambda: jecxz.flow == "jcc" and "ecx" in jecxz.r, "jecxz reads ecx"),
        ("U_cmov_bsf_dest", lambda: "eax" in cmov.r and cmov.reg_ops[0] == (True, True) and ("eax", 2) in cmov.pr
         and "eax" in bsf.r and bsf.reg_ops[0] == (True, True), "cmovne and bsf read their destination"),
        ("U_xlatb", lambda: {"eax", "ebx"} <= xlat.r and "eax" in xlat.w
         and any(not a.write and a.base == "ebx" and a.hi - a.lo == 256 for a in xlat.mem),
         "xlatb reads al and ebx, writes al, loads from [ebx, ebx + 256)"),
    ]


def audit_fix_cases():
    """The audit of chk2's fixes after the audit of round 8 (aud2): dead_push's list on its own. The
    stores the audit found (xsave, a writemasked store) are barriers in decode() now, so the B tests
    stop there; here each next line is given decode()'s old answer (one plain write of [esp]'s four
    bytes, no barrier) and dead_push must still refuse it, while fstp so given passes."""
    import relocsafe

    def dead_plain(text, hexbytes):
        code = b"\x51" + bytes.fromhex(hexbytes)
        side = relocsafe.Side([(0x401000, "push ecx"), (0x401001, text)],
                              lambda a, n: code[a - 0x401000:].ljust(n, b"\0"))
        nxt = side.insns[1]
        nxt.barrier, nxt.why_barrier = False, ""
        nxt.mem = [relocsafe.Acc("frame", True, "esp", None, 1, 0, 4)]
        return relocsafe.dead_push(side, 0)
    no = [dead_plain("xsave ptr [esp]", "0fae2424"), dead_plain("xsaveopt ptr [esp]", "0fae3424"),
          dead_plain("vpmovdb dword ptr [esp] {k1}, xmm1", "62f27e09310c24")]
    yes = dead_plain("fstp dword ptr [esp]", "d91c24")
    # The check of SSE code as a barrier (aud2, after Chris's decision of 2026-12-29): the forms that
    # name no xmm register, or name only a ymm, k or mm one, are barriers too. A sweep of every
    # legacy 0F/0F38/0F3A, VEX, EVEX and XOP form (build/scratch, not kept) found only integer and
    # system instructions left (BMI, TBM, movbe, movdiri, prefetch and prefetchw, the cache hints).
    def dec(hexbytes):
        code = bytes.fromhex(hexbytes)
        return relocsafe.decode(0x401000, "x", lambda a, n: code[a - 0x401000:].ljust(n, b"\0"))
    simd = {name: dec(h) for name, h in (
        ("ldmxcsr", "0fae1424"), ("vldmxcsr", "c5f8ae542404"), ("stmxcsr", "0fae1c24"), ("emms", "0f77"),
        ("movq mm0, [esp]", "0f6f0424"), ("cvtpi2ps", "0f2a0424"), ("cvtps2pi", "0f2d0424"),
        ("maskmovq", "0ff7c1"), ("prefetchnta", "0f180424"), ("kmovw k1, eax", "c5f892c8"),
        ("movntps", "0f2b0424"), ("vbroadcastss ymm0, [esp]", "c4e27d180424"), ("vzeroupper", "c5f877"),
        ("movnti", "0fc30424"), ("pfadd mm0, [esp]", "0f0f04249e"), ("femms", "0f0e"), ("fxsave", "0fae0424"),
        ("cvttss2si eax, [esp]", "f30f2c0424"), ("vcvttss2usi eax, [esp + 8]", "62f17e0878442402"))}
    return [("U_AUDB8F_dead_push_list", lambda: yes and not any(no),
             "the audit of chk2's fixes: with decode()'s barriers taken away, dead_push's list alone still refuses "
             "xsave, xsaveopt and a writemasked store after the push, and takes fstp"),
            ("U_AUDB8H_simd_barriers", lambda: all(i.barrier and i.flow is None for i in simd.values()),
             "the check of SSE code as a barrier: MXCSR's loads and stores, MMX and 3DNow!, cvtpi2ps/cvtps2pi, "
             "maskmovq, prefetchnta, a k-register move, movntps, a ymm-only broadcast, vzeroupper, movnti, fxsave "
             "and the conversions to a general register are all barriers")]


_round8_decode_cases = decode_cases


def decode_cases():  # noqa: F811 (the audit's cases appended)
    return _round8_decode_cases() + audit_fix_cases()


def main():
    import relocsafe
    failed = 0
    xfailed = 0
    assumed = 0
    for name, test, what in decode_cases() + site_cases():
        ok = bool(test())
        if name in ASSUMES:
            print(f"ASSUMES {name} ({ASSUMES[name]}): "
                  + ("holds even without the assumption" if ok else "wrong only where the assumption excludes")
                  + f": {what}")
            assumed += 1
            continue
        if name in XFAIL:
            print(f"{'XPASS' if ok else 'XFAIL'} {name}: {what}")
            xfailed += not ok
            continue
        print(f"{'ok  ' if ok else 'FAIL'} {name}: {what}")
        failed += not ok
    for name, (safe, phrase) in EXPECT.items():
        (eff, moved), v = run(CASES[name], name in STUB_CALLEES, RET_LIVE.get(name), CALLEE_CODE.get(name))
        why = []
        if not eff or moved != (name not in NO_RELOC):
            why.append(f"precondition: reccmp's effective flag {eff}, relocations {moved}")
        if v.safe != safe:
            why.append(f"verdict {'safe' if v.safe else 'rejected'}, expected {'safe' if safe else 'rejected'}")
        if phrase and not any(phrase in x for x in v.rejects):
            why.append(f"no rejection says {phrase!r}")
        if name in HOIST_VARIANTS:
            rows = CASES[name][0]
            side = relocsafe.Side([(a, t) for a, t, _ in rows], lambda a, n, m={a: bytes.fromhex(b) for a, _, b in rows}:
                                  (m[a] + bytes(16))[:n])
            got = len(relocsafe.hoist_variants(side, [(a, t) for a, t, _ in rows], side.read, None))
            if got != HOIST_VARIANTS[name]:
                why.append(f"hoist_variants gives {got} variants, expected {HOIST_VARIANTS[name]}")
        tag = ('XPASS' if not why else 'XFAIL') if name in XFAIL else ('ok  ' if not why else 'FAIL')
        print(f"{tag} {name}: {'safe' if v.safe else 'rejected'}"
              + (f" ({v.rejects[0][:150]})" if v.rejects else "") + ("; " + "; ".join(why) if why else ""))
        if name in XFAIL:
            xfailed += bool(why)
        else:
            failed += bool(why)
    total = len(EXPECT) + len(site_cases()) + len(decode_cases()) - assumed
    print(f"{total - failed - xfailed}/{total} passed" + (f", {xfailed} expected failures (XFAIL)" if xfailed else "")
          + (f"; {assumed} case{'s' if assumed > 1 else ''} showing an assumption (ASSUMES, not counted)"
             if assumed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
