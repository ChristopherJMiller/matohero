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
  FL_ret_writers_swapped     (unit fx4) a ret reads the flags (its caller may): `xor eax, eax` and `cmp ecx, 1`
                             before it may not change order; FL0_ret_writers_rewritten (a `test` after both: safe)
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
Round 9 (unit cs1, 2026-12-29; relocsafe.py's round 9): CS_movsx_slot_swap (a store moved past a movsx
that loads its slot: safe before, as decode() took movsx for a string instruction; rejected) and
CS_movsx_slot_control (the store to another slot: safe); frame_walk's S: CS_sse_callee (a callee with SSE
code keeps its saved register: rejected before, as the walk gave up at the barrier; safe) and its controls
CS_sse_writes_reg, CS_sse_store_saved_slot, CS_sse_movsd_saved_slot (rejected); F: CS_aligned_after_sub
(an aligned frame that allocates before the `and`, as _ftol2: rejected before; safe) and its mutant
CS_aligned_after_sub_reaches_save (a store above the aligned origin that reaches the saved esi: rejected),
CS_aligned8_callee (`and esp, -8`: rejected before; safe);
R: CS_string_copy_out (`rep movsd` from a frame buffer through a pointer in edi kept the saved registers:
rejected before; safe); C: CS_callee_args_by_cleanup (a caller-cleans callee whose arguments its walk
cannot bound reads only what the `add esp` right after the call removes: rejected before; safe) and
CS_callee_args_no_cleanup (no add right after: rejected); O: CS_aligned_indexed, CS_aligned_lea_indexed,
CS_aligned_string_read (an indexed or string access or an indexed lea below the aligned origin reaches no
argument: rejected before; safe) and CS_aligned_indexed_above_origin, CS_aligned_lea_indexed_above_origin
(at or above the origin: rejected).
The sixth audit (aud6b, 2026-12-30) of round 9: expected failures (XFAIL), on worker/cs1 fe54e1be and on
int1's f3aca473 too. AUD6_merge_lost_frame_ptr and AUD6_merge_lost_frame_ptr_saved (H1: frame_walk's
merge drops a register holding a frame address without escaping it, so a store through it after the join
is unseen; the callee clobbers its saved ecx or esi on one path); AUD6_cld_past_call and
AUD6_std_before_call (H2: DF set at a call; the callee's `rep movsd` copies the other way);
AUD6_ret_flags_through_call (flag writers before `call G; ret` exchanged, G keeping the flags to F's caller: safe
here and with unit fx4's FLAGS_AT_RET, whose claim is that the flags at every ret are the same computation). And the
tests a mutant of round 9 passed: AUD6_aligned_mask_reaches_save (F's placement without the mask) with
AUD6_aligned_mask_control, AUD6_string_store_local (R's string access taken for no frame access) with
AUD6_string_store_control.
Unit rs1's fixes (2026-12-30, relocsafe.py's round 10) took them off: AUD6_merge_lost_frame_ptr (H1) is rejected,
AUD6_merge_lost_frame_ptr_saved is reported as ASSUMES (C's object model: no pointer reaches a saved register's
slot), AUD6_cld_past_call and AUD6_std_before_call (H2) and AUD6_ret_flags_through_call (FL, FLAGS_CALL; an
expected failure again with RELOCSAFE_NO_FLAGS_CALL=1) are rejected. New: CS_rs1_* (H1's other places: a call that
may leave the address, a part written, a value computed from it, loop, esp copied while lost; a control),
RS1_std_cld_swapped and RS1_cld_past_load (H2), RS1_fl_* (a callee reading CF, defining every flag, a call through
a pointer), RS1_swapped_cmp_* (FR: a verified compare swap whose flags reach a ret), RS1_cycle_order (CY: two
functions calling each other, B's FrameInfo the same whichever is asked first) and RS1_escape_below* (EB: a store
through a pointer into the middle of a frame object, indexed back).
The audit of round 10 (unit aud8b, 2026-12-30, on worker/rs1 52791503): expected failures (XFAIL), each with a control.
A8B_merge_escape_below (EB at a join: _frame_merge escapes a dropped frame address at its offset, not the whole
frame, so a store below it reaches a pushed ecx's slot unseen), A8B_xchg_esp and A8B_xchg_esp_nested (H1 through
`xchg eax, esp`: the old esp left in eax does not escape, and a store through it at the callee's first argument's
place, a save slot of its caller, is unseen; through dfequiv's CALLEE_SAVED too, dfequiv_audit_test.py's
CS_a8b_xchg_esp_nested; A8B_xchg_esp_direct_control, the direct store, rejected), A8B_sub16_sp
(H1 by a 16-bit name: `mov dx, sp` no escape; outside compiled code, the maintainer's to rule under C's object model),
A8B_flags_lock_adc and A8B_flags_into (FR's family: flags_dead_after_jcc counts no barrier as a flags read; a `lock
adc` or `into` after a verified compare swap reads the other compare's CF or OF), A8B_flags_af_test_lahf and
A8B_flags_af_and_pushfd (FR's family: test, and, or and xor taken to write AF, which they leave undefined; `lahf` or
`pushfd` after them reads the other compare's AF; A8B_flags_af_reorder: the same after two flag writers exchanged).
And tests for round 10's checks no
case pinned (a mutant passed every case): A8B_merge_arg_address (the merge's params None), A8B_esp_pushed_while_lost
(push esp while esp is lost), A8B_fl_nested_reads, A8B_fl_nested_keeps, A8B_fl_callee_jmp_eax (callee_flags' walk of
a nested call and of an undecoded jump), A8B_fl_nested_defines_control, A8B_write_memo_order (callee_must_write's
memo by depth; an expected failure with RELOCSAFE_ORDER_DEPENDENT=1) and A8B_live_memo_order (callee_live_in's: its
mutant passes this one too, as finfo asks D at depth 0 before A's walk reaches it, in either order; both answers are
sound, the memo by depth only keeps them independent of the order).
Unit rs2 (2026-12-30) closed them (relocsafe.py's docstring, "Round 10's audit"): each A8B_ case above passes, with its
family, each safe before its fix: RS2_xe_* and CS_rs2_cmpxchg8b_base (XE: an xchg with esp, a register read unnamed,
cmpxchg8b's base, a frame address left in a register at a ret), RS2_sub16_* (SUB16), RS2_fb_* and RS2_fl_callee_int3
(FB: one definition of a flags read and kill, flag by flag; RS2_fb_into_trap pins the trap rule), RS2_fa_* (FA, strict
flags: expected failures with RELOCSAFE_FLAGS_LAX=1, with the three A8B_flags_af ones), and CS_rs2_partial_write_lahf,
CS_rs2_derived_write_mul_mem, CS_rs2_string_lods (H1's rules where SUB16 and XE do not catch the address first). The
cases FLAGS_AT_RET decides are expected failures with RELOCSAFE_NO_FLAGS_RET=1 (docs/matching.md, round 12: the
mutants run on the fixes).
The audit of rs2's fixes (unit aud9b, 2026-12-30, on worker/int2 c3c7ab48): expected failures (XFAIL), each with a
control. AUD9B_bcd_daa_reorder, AUD9B_bcd_daa_renamed, AUD9B_bcd_aam_walk and AUD9B_bcd_aam_live_in (XE's family:
capstone gives the BCD ops no register access, so decode() has daa, das, aaa, aas, aam and aad touch no general
register; they read and write al or ax: a reorder past a load of eax, a renaming across daa, a frame address in eax kept
across `aam`, which writes ah, and a callee reading its caller's al, each unseen), AUD9B_bound_kept (C's family:
capstone marks bound's register written, not read; line_sem takes it for a result, so a renamed load before it passes),
AUD9B_zero_xor_af (FA's family: a renamed zero idiom reads nothing for the renaming check, but the AF xor leaves
undefined comes from operands that differ; the maintainer's to rule). And a pin: AUD9B_loop_pop_pin (rs1's loop rule:
its pop is needed, its escape is not).
Unit rs3 (2026-12-31) closed them (relocsafe.py's docstring, "Unit rs2's fixes' audit"): each AUD9B_ case passes, each
case below safe before its fix. IT, the instruction table: U_table_capstone (every kind of disagreement with capstone's
access lists a sweep of both images found), U_table_off (the instructions off the table: barriers of unknown flow),
U_table_no_phantom_pop, U_table_flags (the table's flags column against dfequiv's ins_flags over the opcode maps, every
row reached), and aud9b's untested list as cases: RS3_arpl_kept, RS3_lar_kept, RS3_lsl_kept, RS3_lzcnt_kept,
RS3_adox_reads, RS3_rdpmc_writes, RS3_lfs_segment, RS3_si_alias (controls RS3_mov_kept_control, RS3_si_esi_control).
RS3_leave_keeps_ebp_control pins frame_walk's leave with the table's ebp write. ZI: RS3_zero_same_text, RS3_zero_byte
(RS3_zero_af_defined_control); expected failures with RELOCSAFE_FLAGS_LAX=1, with AUD9B_zero_xor_af. XS:
RS3_fld_swap_fnstsw (RS3_fld_swap_compare_control). DL: RS3_dead_left_passed, RS3_dead_left_callee_reads,
RS3_dead_left_join, RS3_dead_left_ret_push, RS3_dead_left_wild (RS3_dead_left_global_control,
RS3_dead_left_unread_control), expected failures with RELOCSAFE_NO_DEAD_LEFT=1; RS3_dead_left_arg_cell shows the
assumption left (an address stored in memory: ASSUMES); RS2_xe_ret_frame rejected by DEAD_LEFT first,
RS3_xe_ret_frame_live pins unit rs2's rule.
The audit of rs3's fixes (unit aud11b, 2026-12-31, on worker/rs3 499eeef9): expected failures (XFAIL), each with a
control. AUD11B_pushal_escape and AUD11B_sp_part_escape (the function checked's own escape analysis,
Side._frame_escapes, reads the text: pushal stores esp's value unnamed, `mov ax, sp` names a part; controls
AUD11B_pushal_lea_control, AUD11B_sp_esp_control), AUD11B_dead_left_wild_ret_slot (DL's threshold at a wild exit, 0,
misses the callee's return address slot, which the caller's esp after the call bounds; RS3_dead_left_ret_push is its
control), AUD11B_dead_left_failed_walk (a direct callee whose own walk fails leaves no dead_left; controls
AUD11B_dead_left_walked_control, AUD11B_dead_left_failed_global_control), AUD11B_dead_left_two_levels (the same
where the middle callee's walk fails on DEAD_LEFT's own read of the mark; control
AUD11B_dead_left_two_levels_control), AUD11B_dead_left_derived (the walk drops
a frame address on a derived write, inc/dec/or/and, and marks nothing; control AUD11B_dead_left_lea_control),
AUD11B_x87_undef_cc (XS's family in
x87_block_same, under the strict reading XS takes; the maintainer's to rule; ok with RELOCSAFE_FLAGS_LAX=1; control
AUD11B_x87_compare_after_control), AUD11B_x87_fsin_c2 (fsin defines C2, which X87.step does not model: no reading
needed; control AUD11B_x87_fsin_compare_control). Pins: AUD11B_xe_ret_rule_pin (unit rs2's ret rule, which RS3_xe_ret_frame_live
does not pin: its lea escapes first) and AUD11B_dead_left_arg_push (DEAD_LEFT's argument cells, by a push).
Unit rs4's fixes of aud11b's holes (2026-12-31; relocsafe.py "Unit rs3's fixes' audit"). TE: AUD11B_pushal_escape and
AUD11B_sp_part_escape pass, RS4_enter_escape (an instruction off the table escapes). DF: AUD11B_dead_left_wild_ret_slot,
AUD11B_dead_left_two_levels and AUD11B_dead_left_derived pass; pins RS4_dead_left_pending_strict (the strict last
pass), RS4_dead_left_stored (a store of a mark), RS4_dead_left_join_fd (FD at a join), RS4_dead_left_failed_side_used
(a side whose walk fails; RS4_dead_left_failed_side_unused its control, safe); expected failures with
RELOCSAFE_NO_DEAD_LEFT=1. Three parts rs4 built behind switches, on since the maintainer's decision 161 (unit rs5;
each an expected failure under its off switch): AUD11B_dead_left_failed_walk (RELOCSAFE_NO_DEAD_FAILED=1;
AUD11B_dead_left_failed_global_control rejected while on, RS4_dead_left_failed_noaddr its control; four old cases
whose callees have no code get a `ret` there, STUB_CALLEES); RS4_dead_left_call_fd (RELOCSAFE_NO_DEAD_KEPT=1);
RS4_dead_unread_indirect (RELOCSAFE_NO_DEAD_UNREAD=1; while on, rename is rejected by DEAD_LEFT first). XC: AUD11B_x87_undef_cc
and AUD11B_x87_fsin_c2 pass, T_fnstsw_cc is rejected now, RS4_x87_fnstcw_undef (fnstcw leaves C0..C3 undefined);
controls RS4_x87_msvc_idiom (MSVC's `fcomp; fld; fnstsw ax; test ah, 1`) and RS4_x87_block_ret (a block ending in
its ret).
"""
import os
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
            (0x429f20, 'ret', 'c3'),  # (unit rs11: the cut listing ends here, as a call at its end now leaves it, A)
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
            (0x44c010, 'ret', 'c3'),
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
_L = (0xffc, 'lea edx, [esp + 0x10]', '8d542410')  # ((unit rs9) at 0xffc: before, at 0xff0, 0xff4-0xfff no line's)
CASES["frame_after_escape"] = ([_L] + _F, relaid([_L, _F[1], _F[0], _F[2]], 0x1ffc))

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
# (unit fx4) a ret reads the flags: two flag writers before it may not change order (xor's flags at the ret on one
# side, cmp's on the other); the control rewrites them whole (test) before the ret
CASES['FL_ret_writers_swapped'] = (
    [(0x401000, 'xor eax, eax', '31c0'), (0x401002, 'cmp ecx, 1', '83f901'), (0x401005, 'ret', 'c3')],
    [(0x501000, 'cmp ecx, 1', '83f901'), (0x501003, 'xor eax, eax', '31c0'), (0x501005, 'ret', 'c3')])
CASES['FL0_ret_writers_rewritten'] = (
    [(0x401000, 'xor eax, eax', '31c0'), (0x401002, 'cmp ecx, 1', '83f901'), (0x401005, 'test eax, eax', '85c0'),
     (0x401007, 'ret', 'c3')],
    [(0x501000, 'cmp ecx, 1', '83f901'), (0x501003, 'xor eax, eax', '31c0'), (0x501005, 'test eax, eax', '85c0'),
     (0x501007, 'ret', 'c3')])
FL_RET_CASES = ("FL_ret_writers_swapped",)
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
    "FL_ret_writers_swapped": (False, "flags"),
    "FL0_ret_writers_rewritten": (True, None),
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
    # since 2026-12-29 vmaskmovps is SSE code, a barrier, so its read no longer decided: the barrier needs
    # every register in place, and the renamed saves failed first; since round 9's S frame_walk decodes it
    # again (decode(sse=True)), its read marks the pushes used, and their exchange is rejected
    'R8_masked_saved_slot': (False, "change order"),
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
    'AUDB8F_unlisted_store': (False, "change order"),  # (unit rs3: movbe is on no row: unknown flow, no line moves)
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
    'RS14_rs_ret_esp_unread': "a direct callee neither walk follows returns through its return address, and its "
                              "caller's ret past it is taken for one at the entry esp (RELOCSAFE_NO_RET_UNREAD=1)",
}

# (unit rs11, after the audit aud17b) the stand-in images' sections: the section checks (offsetmatch.in_code and
# read_only, relocsafe.code_ok) refuse an image with no section list now, so each case's read carries one (_rd): code
# below 0x600000 (orig's cases at 0x401000, their callees at 0x401800, ours at 0x501000, a few at 0x1000) read and
# execute, data from 0x600000 read and write
TEST_SECTIONS = [(".text", 0x0, 0x600000, 0x60000020), (".data", 0x600000, 0x700000, 0xC0000040)]


def _rd(read, sections=None):
    """read (a stand-in image's read(a, n)) with a section list (TEST_SECTIONS by default), as code_ok finds it."""
    read.sections = TEST_SECTIONS if sections is None else sections
    return read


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



# Unit cs1 (2026-12-29): cases laid out from (text, hex) rows at 0x401000 and 0x501000.
def _cs(orig, ours):
    out = []
    for rows, a in ((orig, 0x401000), (ours, 0x501000)):
        side = []
        for t, h in rows:
            side.append((a, t, h))
            a += len(bytes.fromhex(h))
        out.append(side)
    return tuple(out)


# decode(): movsx is no string instruction (STRING_OP ended in `\w*`): its operand was a "str" access
# through esi and edi, no frame access, so a store to the slot it reads moved past it (safe until cs1;
# the original's edx is the new low word, ours the old one). The control: the store to another slot.
_MOVSX = ('movsx edx, word ptr [esp + 4]', '0fbf542404')
CASES['CS_movsx_slot_swap'] = _cs(
    [('mov eax, dword ptr [ecx]', '8b01'), ('mov dword ptr [esp + 4], eax', '89442404'), _MOVSX,
     ('mov eax, edx', '89d0'), ('ret', 'c3')],
    [('mov eax, dword ptr [ecx]', '8b01'), _MOVSX, ('mov dword ptr [esp + 4], eax', '89442404'),
     ('mov eax, edx', '89d0'), ('ret', 'c3')])
CASES['CS_movsx_slot_control'] = _cs(
    [('mov eax, dword ptr [ecx]', '8b01'), ('mov dword ptr [esp + 8], eax', '89442408'), _MOVSX,
     ('mov eax, edx', '89d0'), ('ret', 'c3')],
    [('mov eax, dword ptr [ecx]', '8b01'), _MOVSX, ('mov dword ptr [esp + 8], eax', '89442408'),
     ('mov eax, edx', '89d0'), ('ret', 'c3')])
RET_LIVE.update({'CS_movsx_slot_swap': {'eax'}, 'CS_movsx_slot_control': {'eax'}})
EXPECT.update({
    'CS_movsx_slot_swap': (False, 'memory: store frame[esp + 0x4:4] against load frame[esp + 0x4:2]'),
    'CS_movsx_slot_control': (True, None),
})

# frame_walk, round 9's S: an SSE instruction is a barrier to the reordering check, and the walk gave
# up at any barrier it did not know, so a callee with SSE code (G: a `movaps xmm0, [eax]`, as the
# callees at 0x4074b0 and 0x425f80) kept no register: F (A1_control's) holding [ecx] in esi (orig) and
# edi (ours) across the call was rejected. The walk now decodes SSE code with its general registers
# and memory operands: safe. The controls: G writes esi with an SSE conversion (cvttss2si), stores an
# xmm register over its saved esi (movss), or over it with SSE's movsd (8 bytes, no string
# instruction, though STRING_OP's pattern matches the mnemonic): rejected.
CASES['CS_sse_callee'] = _F7
CALLEE_CODE['CS_sse_callee'] = _g([(0, '56'), (1, '0f2800'), (4, '8b742408'), (8, '893500016000'), (14, '5e'),
                                  (15, 'c3')])
CASES['CS_sse_writes_reg'] = _F7
CALLEE_CODE['CS_sse_writes_reg'] = _g([(0, '0f2800'), (3, 'f30f2c30'), (7, '893500016000'), (13, 'c3')])
CASES['CS_sse_store_saved_slot'] = _F7
CALLEE_CODE['CS_sse_store_saved_slot'] = _g([(0, '56'), (1, '0f2800'), (4, 'f30f110424'), (9, '5e'), (10, 'c3')])
CASES['CS_sse_movsd_saved_slot'] = _F7
CALLEE_CODE['CS_sse_movsd_saved_slot'] = _g([(0, '56'), (1, '0f2800'), (4, 'f20f110424'), (9, '5e'), (10, 'c3')])
_CSS = ('CS_sse_callee', 'CS_sse_writes_reg', 'CS_sse_store_saved_slot', 'CS_sse_movsd_saved_slot')
NO_RELOC |= set(_CSS)
RET_LIVE.update({n: {'eax'} for n in _CSS})
EXPECT.update({
    'CS_sse_callee': (True, None),
    'CS_sse_writes_reg': (False, None),
    'CS_sse_store_saved_slot': (False, None),
    'CS_sse_movsd_saved_slot': (False, None),
})

# frame_walk, round 9's F: an aligned frame that allocates before it aligns, as _ftol2 (0x5b4d0c: `push
# ebp; mov ebp, esp; sub esp, 0x20; and esp, -16`, its stores at [esp] .. [esp + 0x1f], then leave):
# the walk knew an aligned frame only with ebp at esp, so here it lost esp at the and, and its slots.
# G: push esi; push ebp; mov ebp, esp; sub esp, 0x20; and esp, -16 (A, at most 15 bytes below
# esp0 - 0x28); mov dword ptr [esp + 0x1c], 0 (A + 0x1c .. A + 0x1f: at most esp0 - 9, below both
# saves); mov esi, [0x600100]; leave; pop esi; ret: esi kept (rejected before; safe). The mutant stores
# at [esp + 0x24], A + 0x24 .. A + 0x27, which is esi's slot when esp0 - 0x28 is 16-aligned: rejected.
_ALG = [(0, '56'), (1, '55'), (2, '8bec'), (4, '83ec20'), (7, '83e4f0'), (10, 'c744241c00000000'),
        (18, '8b3500016000'), (24, 'c9'), (25, '5e'), (26, 'c3')]
CASES['CS_aligned_after_sub'] = _F7
CALLEE_CODE['CS_aligned_after_sub'] = _g(_ALG)
CASES['CS_aligned_after_sub_reaches_save'] = _F7
CALLEE_CODE['CS_aligned_after_sub_reaches_save'] = _g([(o, 'c744242400000000' if o == 10 else b) for o, b in _ALG])
# The same as A7_aligned_callee with `and esp, -8` (0x553070), which the walk did not take for an
# aligned frame (its pattern wanted a mask ending in hex 0): rejected before; safe.
CASES['CS_aligned8_callee'] = _F7
CALLEE_CODE['CS_aligned8_callee'] = _g([(0, '55'), (1, '8bec'), (3, '83e4f8'), (6, '83ec10'), (9, '56'), (10, '8b7508'),
                                       (13, '893500016000'), (19, '5e'), (20, '8be5'), (22, '5d'), (23, 'c3')])
_CSA = ('CS_aligned_after_sub', 'CS_aligned_after_sub_reaches_save', 'CS_aligned8_callee')
NO_RELOC |= set(_CSA)
RET_LIVE.update({n: {'eax'} for n in _CSA})
EXPECT.update({
    'CS_aligned_after_sub': (True, None),
    'CS_aligned_after_sub_reaches_save': (False, None),
    'CS_aligned8_callee': (True, None),
})

# frame_walk, round 9's R: a string instruction's access through its own register. G (as 0x497520 and
# 0x5aafe0) copies a frame buffer out through a pointer: push esi; push edi; sub esp, 0x10; mov esi,
# esp; mov edi, [0x600100]; mov ecx, 4; rep movsd; add esp, 0x10; pop edi; pop esi; ret 4. The walk took
# the write through edi (no frame address) for an access of no known place, as esi held one, and
# clobbered the saved slots: esi and edi not kept (rejected before; safe). G pops its argument (`ret 4`;
# F is A7_callee_pops_args'): its walk cannot bound the buffer read, so only the bytes it pops keep
# F's own saves.
CASES['CS_string_copy_out'] = CASES['A7_callee_pops_args']
CALLEE_CODE['CS_string_copy_out'] = _g([(0, '56'), (1, '57'), (2, '83ec10'), (5, '8bf4'), (7, '8b3d00016000'),
                                       (13, 'b904000000'), (18, 'f3a5'), (20, '83c410'), (23, '5f'), (24, '5e'),
                                       (25, 'c20400')])
_CSR = ('CS_string_copy_out',)
NO_RELOC |= set(_CSR)
RET_LIVE.update({n: {'eax'} for n in _CSR})
EXPECT.update({
    'CS_string_copy_out': (True, None),
})

# frame_walk, round 9's C: a caller-cleans callee whose walk cannot bound its arguments (G reads
# [esp + ecx*4 + 4], an indexed access: params unknown; it pops nothing), as 0x53b090 and 0x4c8650
# (callers 0x46faa0, 0x4975c0): the caller took it to reach every slot above esp, F's saved esi (orig)
# and edi (ours) too, so F's pushes were no saves and read different registers (rejected before). The
# `add esp, 4` right after the call bounds them (the assumption's caller-cleans rule): safe. Without
# the add right after (F cleans after its `mov eax, esi`): rejected.
_GIX = _g([(0, '8b448c04'), (4, 'a300016000'), (9, 'c3')])
CASES['CS_callee_args_by_cleanup'] = _F7
CALLEE_CODE['CS_callee_args_by_cleanup'] = _GIX
CASES['CS_callee_args_no_cleanup'] = _cs(
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('push 5', '6a05'), ('call G (FUNCTION)', 'e8f6070000'),
     ('mov eax, esi', '89f0'), ('add esp, 4', '83c404'), ('pop esi', '5e'), ('ret', 'c3')],
    [('push edi', '57'), ('mov edi, dword ptr [ecx]', '8b39'), ('push 5', '6a05'), ('call G (FUNCTION)', 'e8f6070000'),
     ('mov eax, edi', '89f8'), ('add esp, 4', '83c404'), ('pop edi', '5f'), ('ret', 'c3')])
CALLEE_CODE['CS_callee_args_no_cleanup'] = _GIX
_CSC = ('CS_callee_args_by_cleanup', 'CS_callee_args_no_cleanup')
NO_RELOC |= set(_CSC)
RET_LIVE.update({n: {'eax'} for n in _CSC})
EXPECT.update({
    'CS_callee_args_by_cleanup': (True, None),
    'CS_callee_args_no_cleanup': (False, "orig's esi is not in our edi"),
})


# frame_walk, round 9's O: an indexed or string access, or an indexed lea, through an address below the
# aligned origin A (at index 0) is in an object of the aligned region, so it reaches no argument (C's
# object model). G aligns (push ebp; mov ebp, esp; and esp, -16; sub esp, 0x10) and reads
# [esp + ecx*4] (as 0x5a1200's callee 0x5aafe0 its `rep movsd` from [esp + 0x10], 0x4a3ca0 its `lea
# esi, [esp + edx*4 + 0x40]`): its arguments were unknown, so F (CS_callee_args_no_cleanup's, no `add
# esp` right after the call) took G to reach its saved esi (orig) and edi (ours): rejected before;
# safe. The same through `lea eax, [esp + ecx*4]` and with `rep movsd` from `lea esi, [esp + 8]`. The
# mutants read at [esp + ecx*4 + 0x10] and take `lea eax, [esp + ecx*4 + 0x10]`: at index 0 at or above
# A, where the entry frame and the arguments are: rejected.
_ALO = [(0, '55'), (1, '8bec'), (3, '83e4f0'), (6, '83ec10')]
_ALE = ['a300016000', '8be5', '5d', 'c3']


def _alg(*body):
    out, o = list(_ALO), 9
    for b in list(body) + _ALE:
        out.append((o, b))
        o += len(bytes.fromhex(b))
    return _g(out)


_F_NOCL = CASES['CS_callee_args_no_cleanup']
for _n, _body in (('CS_aligned_indexed', ('8b048c',)), ('CS_aligned_indexed_above_origin', ('8b448c10',)),
                  ('CS_aligned_lea_indexed', ('8d048c', '8b00')),
                  ('CS_aligned_lea_indexed_above_origin', ('8d448c10', '8b00'))):
    CASES[_n] = _F_NOCL
    CALLEE_CODE[_n] = _alg(*_body)
CASES['CS_aligned_string_read'] = _F_NOCL
CALLEE_CODE['CS_aligned_string_read'] = _g(_ALO + [(9, '56'), (10, '57'), (11, '8d742408'), (15, '8b3d00016000'),
                                                   (21, 'b904000000'), (26, 'f3a5'), (28, '5f'), (29, '5e'),
                                                   (30, '8be5'), (32, '5d'), (33, 'c3')])
_CSO = ('CS_aligned_indexed', 'CS_aligned_indexed_above_origin', 'CS_aligned_lea_indexed',
        'CS_aligned_lea_indexed_above_origin', 'CS_aligned_string_read')
NO_RELOC |= set(_CSO)
RET_LIVE.update({n: {'eax'} for n in _CSO})
EXPECT.update({
    'CS_aligned_indexed': (True, None),
    'CS_aligned_indexed_above_origin': (False, "orig's esi is not in our edi"),
    'CS_aligned_lea_indexed': (True, None),
    'CS_aligned_lea_indexed_above_origin': (False, "orig's esi is not in our edi"),
    'CS_aligned_string_read': (True, None),
})

# The sixth audit (aud6b, 2026-12-30) of round 9, its expected failures first. H1: frame_walk's merge
# drops a register holding a frame address when the paths into a join disagree, and escapes nothing, so
# a later store through it is seen nowhere. G: push ecx; cmp dword ptr [esp + 8], 5; je L2; mov eax,
# 0x600200; jmp L; L2: mov eax, esp; L: mov dword ptr [eax], 0; pop ecx; ret. On the je path the store
# overwrites the saved ecx, so G returns ecx 0 when its argument is 5; the walk keeps ecx. F holds [ecx]
# in ecx (orig) and edx (ours) across `push 5; call G; add esp, 4`: safe, but orig returns 0 and ours
# [ecx]. The same with esi saved and restored (A1_control's F): safe, orig returns 0. (The worklist
# reaches the join from the constant arm first; a plain `mov eax, esp` escapes nothing.)
_FA6_ecx = _cs(
    [('push 5', '6a05'), ('mov ecx, dword ptr [ecx]', '8b09'), ('call G (FUNCTION)', 'e8f7070000'),
     ('add esp, 4', '83c404'), ('mov eax, ecx', '89c8'), ('ret', 'c3')],
    [('push 5', '6a05'), ('mov edx, dword ptr [ecx]', '8b11'), ('call G (FUNCTION)', 'e8f7070000'),
     ('add esp, 4', '83c404'), ('mov eax, edx', '89d0'), ('ret', 'c3')],
)
_GA6_lost = _g([(0, '51'), (1, '837c240805'), (6, '7407'), (8, 'b800026000'), (13, 'eb02'), (15, '89e0'),
                (17, 'c70000000000'), (23, '59'), (24, 'c3')])
_GA6_lost_saved = _g([(0, '56'), (1, '837c240805'), (6, '7407'), (8, 'b800026000'), (13, 'eb02'), (15, '89e0'),
                      (17, 'c70000000000'), (23, '8b3500016000'), (29, '5e'), (30, 'c3')])
CASES['AUD6_merge_lost_frame_ptr'] = _FA6_ecx
CALLEE_CODE['AUD6_merge_lost_frame_ptr'] = _GA6_lost
CASES['AUD6_merge_lost_frame_ptr_saved'] = _F7
CALLEE_CODE['AUD6_merge_lost_frame_ptr_saved'] = _GA6_lost_saved
# H2: the direction flag at a call. G copies four dwords with `rep movsd`; F's cld moves past the call
# (ours calls G with DF set), or F's std moves before it: safe, but G copies the other way. The ABI's
# DF clear at a call (status_read's docstring) is enforced nowhere, and the assumptions say no callee
# reads the flags at its entry, which is wrong for DF.
_GA6_movsd = _g([(0, '56'), (1, '57'), (2, '8b74240c'), (6, 'bf00016000'), (11, 'b904000000'), (16, 'f3a5'), (18, '5f'),
                 (19, '5e'), (20, 'c3')])
_FA6_cld_past_call = _cs(
    [('std', 'fd'), ('mov ecx, 4', 'b904000000'), ('rep movsd dword ptr es:[edi], dword ptr [esi]', 'f3a5'),
     ('cld', 'fc'), ('push eax', '50'), ('call G (FUNCTION)', 'e8f1070000'), ('add esp, 4', '83c404'), ('ret', 'c3')],
    [('std', 'fd'), ('mov ecx, 4', 'b904000000'), ('rep movsd dword ptr es:[edi], dword ptr [esi]', 'f3a5'),
     ('push eax', '50'), ('call G (FUNCTION)', 'e8f2070000'), ('cld', 'fc'), ('add esp, 4', '83c404'), ('ret', 'c3')],
)
_FA6_std_before_call = _cs(
    [('push eax', '50'), ('call G (FUNCTION)', 'e8fa070000'), ('std', 'fd'), ('add esp, 4', '83c404'),
     ('rep movsd dword ptr es:[edi], dword ptr [esi]', 'f3a5'), ('cld', 'fc'), ('ret', 'c3')],
    [('push eax', '50'), ('std', 'fd'), ('call G (FUNCTION)', 'e8f9070000'), ('add esp, 4', '83c404'),
     ('rep movsd dword ptr es:[edi], dword ptr [esi]', 'f3a5'), ('cld', 'fc'), ('ret', 'c3')],
)
for _n, _f in (('AUD6_cld_past_call', _FA6_cld_past_call), ('AUD6_std_before_call', _FA6_std_before_call)):
    CASES[_n] = _f
    CALLEE_CODE[_n] = _GA6_movsd
    RET_LIVE[_n] = set()
_A6X = ('AUD6_merge_lost_frame_ptr', 'AUD6_merge_lost_frame_ptr_saved')
NO_RELOC |= set(_A6X)
RET_LIVE.update({n: {'eax'} for n in _A6X})
EXPECT.update({
    'AUD6_merge_lost_frame_ptr': (False, None),
    'AUD6_merge_lost_frame_ptr_saved': (False, None),
    'AUD6_cld_past_call': (False, None),
    'AUD6_std_before_call': (False, None),
})
# (unit rs1) H2 closed: the direction flag is a resource of its own, which every call reads and writes, so cld and
# std keep their place against a call (AUD6_cld_past_call, AUD6_std_before_call: rejected) and against each other:
# RS1_std_cld_swapped (`std; cld` exchanged, the flags rewritten before the ret: safe before, as two writes of
# EFLAGS, but DF differs after them); RS1_cld_past_load (a cld moved past a load: safe, the control).
CASES['RS1_std_cld_swapped'] = _cs([('std', 'fd'), ('cld', 'fc'), ('xor eax, eax', '31c0'), ('ret', 'c3')],
                                   [('cld', 'fc'), ('std', 'fd'), ('xor eax, eax', '31c0'), ('ret', 'c3')])
CASES['RS1_cld_past_load'] = _cs([('cld', 'fc'), ('mov eax, dword ptr [ecx]', '8b01'), ('ret', 'c3')],
                                 [('mov eax, dword ptr [ecx]', '8b01'), ('cld', 'fc'), ('ret', 'c3')])
for _n in ('RS1_std_cld_swapped', 'RS1_cld_past_load'):
    RET_LIVE[_n] = {'eax'}
EXPECT['RS1_std_cld_swapped'] = (False, 'register df')
EXPECT['RS1_cld_past_load'] = (True, None)
# (unit rs1) H1 closed: the frame address the join drops escapes (_frame_merge), so the store through it reaches the
# escaped frame's objects: AUD6_merge_lost_frame_ptr is rejected. AUD6_merge_lost_frame_ptr_saved's store is through
# a pointer to the saved esi's slot itself, which no C object is: excluded by C's object model for frames (the
# maintainer's decision of 2026-12-30), the assumption the saved-slot exemption rests on.
ASSUMES['AUD6_merge_lost_frame_ptr_saved'] = ("C's object model: no pointer reaches a saved register's slot (a "
                                              "compiler's slot, no C object)")
# (unit rs1) H1's other places where frame_walk stopped following a frame address with no escape, each called safe
# before (F holds [ecx] in ecx (orig) and ebx (ours) across `push 5; call G; add esp, 4`; G overwrites the ecx it
# pushed through the lost address and pops it, so it returns ecx 0 or another value): CS_rs1_lost_at_call (G: `mov
# eax, esp; call H` with H writing eax on one path only, so it may leave the address there; then `mov [eax], 0`),
# with CS_rs1_lost_at_call_control (the store after the call to a static: safe; the address escapes, nothing gives
# up); CS_rs1_esp_copied_while_lost (`mov eax, esp` where the walk had lost esp at a join, esp then set from ebp
# again and ecx pushed below the copy); CS_rs1_partial_write (`mov al, 0` on the address: its other bits kept);
# CS_rs1_derived_write (`mul edx` by 1: computed from it); CS_rs1_loop_counted (`loop` counting the address down).
_FR1 = _cs(
    [('push ebx', '53'), ('mov ecx, dword ptr [ecx]', '8b09'), ('push 5', '6a05'), ('call G (FUNCTION)', 'e8f6070000'),
     ('add esp, 4', '83c404'), ('mov eax, ecx', '89c8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('push 5', '6a05'), ('call G (FUNCTION)', 'e8f6070000'),
     ('add esp, 4', '83c404'), ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
)
_HR1 = [(64, '85d2'), (66, '7402'), (68, '31c0'), (70, 'c3')]
_GR1 = {
    'CS_rs1_lost_at_call': [(0, '51'), (1, '89e0'), (3, '8b542408'), (7, 'e834000000'), (12, 'c70000000000'), (18, '59'),
                            (19, 'c3')] + _HR1,
    'CS_rs1_lost_at_call_control': [(0, '51'), (1, '89e0'), (3, '8b542408'), (7, 'e834000000'),
                                    (12, 'c7050002600000000000'), (22, '59'), (23, 'c3')] + _HR1,
    'CS_rs1_esp_copied_while_lost': [(0, '55'), (1, '89e5'), (3, '837d0805'), (7, '7401'), (9, '50'), (10, '89e0'),
                                     (12, '89ec'), (14, '51'), (15, 'c740fc00000000'), (22, '59'), (23, '5d'), (24, 'c3')],
    'CS_rs1_partial_write': [(0, '51'), (1, '89e0'), (3, 'b000'), (5, 'c70000000000'), (11, '59'), (12, 'c3')],
    'CS_rs1_derived_write': [(0, '51'), (1, '89e0'), (3, 'ba01000000'), (8, 'f7e2'), (10, 'c70000000000'), (16, '59'),
                             (17, 'c3')],
    'CS_rs1_loop_counted': [(0, '51'), (1, '89e1'), (3, 'e200'), (5, 'c7410100000000'), (12, '59'), (13, 'c3')],
    # (unit rs2) SUB16 and XE's implicit reads now catch the three above first (`mov al, 0` names a part of the
    # address, `mul edx` and `loop` read it unnamed); pins of H1's partial and derived writes where nothing else does:
    # `lahf` writes ah, unnamed and unread; `mul dword ptr [eax]` (by the 1 pushed) reads eax, the multiplicand,
    # only as its operand's base too; `lodsd` steps esi (caught by round 9's R, a string access through it)
    'CS_rs2_partial_write_lahf': [(0, '51'), (1, '89e0'), (3, '9f'), (4, 'c70000000000'), (10, '59'), (11, 'c3')],
    'CS_rs2_derived_write_mul_mem': [(0, '51'), (1, '6a01'), (3, '89e0'), (5, 'f720'), (7, 'c7400400000000'),
                                     (14, '83c404'), (17, '59'), (18, 'c3')],
    'CS_rs2_string_lods': [(0, '51'), (1, '89e6'), (3, 'ad'), (4, 'c746fc00000000'), (11, '59'), (12, 'c3')],
    # (unit rs2, XE) `cmpxchg8b [ecx]` with edx:eax read from [ecx] (so it stores) stores ecx, a frame address (a
    # copy of esp, followed) named only as its base, in G's local, read back into eax: the store at [eax + 0xc]
    # reaches G's push of ecx (an object, not a save). Safe before (a base read as a value too was taken for an
    # access only); G clears ebx first, which cmpxchg8b reads, and saves it
    'CS_rs2_cmpxchg8b_base': [(0, '51'), (1, '53'), (2, '83ec08'), (5, '31db'), (7, '89e1'), (9, '8b01'), (11, '8b5104'),
                              (14, '0fc709'), (17, '8b0424'), (20, 'c7400c00000000'), (27, '83c408'), (30, '5b'),
                              (31, '59'), (32, 'c3')],
}
for _n, _code in _GR1.items():
    CASES[_n] = _FR1
    CALLEE_CODE[_n] = _g(_code)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (True, None) if _n.endswith('_control') else (False, "a call sees orig's ecx")
# (unit rs1, round 10's EB) an escape at an offset reached only the frame at or above it, so a pointer into the
# middle of a frame object indexed back was not seen. G allocates `int a[2]` by `push eax; push ecx` (MSVC's idiom,
# `pop ecx` to free), takes &a[1] (`lea eax, [esp + 4]`) on one arm and a static's address on the other, and stores
# through it at [-1] after the join: a[0]'s slot, which `pop ecx` reads back, so G returns ecx 0 and F's orig
# returns 0 (ours [ecx]); taken to keep ecx: safe before (RS1_escape_below; an expected failure with
# RELOCSAFE_ESCAPE_ABOVE=1). The control stores to the static itself after the same join: safe.
for _n, _st in (('RS1_escape_below', [(20, 'c740fc00000000'), (27, '59'), (28, '5a'), (29, 'c3')]),
                ('RS1_escape_below_control', [(20, 'c7050402600000000000'), (30, '59'), (31, '5a'), (32, 'c3')])):
    CASES[_n] = _FR1
    CALLEE_CODE[_n] = _g([(0, '50'), (1, '51'), (2, '837c240c05'), (7, '7407'), (9, 'b804026000'), (14, 'eb04'),
                          (16, '8d442404')] + _st)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
EXPECT['RS1_escape_below'] = (False, None)
EXPECT['RS1_escape_below_control'] = (True, None)
import relocsafe as _rs  # noqa: E402
if not _rs.ESCAPE_WHOLE:
    XFAIL.add('RS1_escape_below')
# The flags a callee keeps to its caller's ret (unit fx4's FLAGS_AT_RET, b505bb39 on worker/fx4, not on this branch:
# a ret reads EFLAGS, so that the flags at every ret are the same computation on both sides, as tools/dfequiv.py's
# FLAGS_CALL takes a callee's flags for its result). A call still counts as writing them whole, so two flag writers
# before `call G; ret` may change order, and G (`mov eax, 1; ret`) hands either one's flags to F's caller: safe here
# and with FLAGS_AT_RET (orig's flags cmp's, ours xor's).
_FA6_flags_call_ret = _cs(
    [('xor edx, edx', '31d2'), ('cmp ecx, 1', '83f901'), ('call G (FUNCTION)', 'e8f6070000'), ('ret', 'c3')],
    [('cmp ecx, 1', '83f901'), ('xor edx, edx', '31d2'), ('call G (FUNCTION)', 'e8f6070000'), ('ret', 'c3')],
)
CASES['AUD6_ret_flags_through_call'] = _FA6_flags_call_ret
CALLEE_CODE['AUD6_ret_flags_through_call'] = _g([(0, 'b801000000'), (5, 'c3')])
RET_LIVE['AUD6_ret_flags_through_call'] = set()
EXPECT['AUD6_ret_flags_through_call'] = (False, 'register flags')
# (unit rs1, round 10) closed by FLAGS_CALL: a call keeps the flags its callee may keep (G keeps them all), so it is
# no whole write before the ret. With the same F: RS1_fl_callee_reads_cf (G reads the CF it is given, `adc eax, 0`:
# the call reads the flags, rejected; aud6b's fl_callee_reads_cf, safe before), RS1_fl_callee_defines (G defines
# every flag but AF, `xor eax, eax`, before its ret: a whole write, safe: the control), RS1_fl_indirect (`call eax`:
# reads and keeps every flag but AF, rejected). And FLAGS_AT_RET's swapped compare: RS1_swapped_cmp_to_ret (`cmp ecx,
# edx; jl` for `cmp edx, ecx; jg`, the fall-through to a ret: the flags it hands on differ; flags_dead_after_jcc took
# the ret for a rewrite; safe before), RS1_swapped_cmp_control (an xor before each ret: safe).
for _n, _code in (('RS1_fl_callee_reads_cf', [(0, 'b800000000'), (5, '83d000'), (8, 'c3')]),
                  ('RS1_fl_callee_defines', [(0, '31c0'), (2, 'c3')])):
    CASES[_n] = _FA6_flags_call_ret
    CALLEE_CODE[_n] = _g(_code)
    RET_LIVE[_n] = set()
CASES['RS1_fl_indirect'] = _cs([('xor edx, edx', '31d2'), ('cmp ecx, 1', '83f901'), ('call eax', 'ffd0'), ('ret', 'c3')],
                               [('cmp ecx, 1', '83f901'), ('xor edx, edx', '31d2'), ('call eax', 'ffd0'), ('ret', 'c3')])
RET_LIVE['RS1_fl_indirect'] = set()
CASES['RS1_swapped_cmp_to_ret'] = _cs(
    [('cmp ecx, edx', '39d1'), ('jl L1', '7c01'), ('ret', 'c3'), ('mov eax, 1', 'b801000000'), ('ret', 'c3')],
    [('cmp edx, ecx', '39ca'), ('jg L1', '7f01'), ('ret', 'c3'), ('mov eax, 1', 'b801000000'), ('ret', 'c3')])
CASES['RS1_swapped_cmp_control'] = _cs(
    [('cmp ecx, edx', '39d1'), ('jl L1', '7c03'), ('xor eax, eax', '31c0'), ('ret', 'c3'), ('xor eax, eax', '31c0'),
     ('inc eax', '40'), ('ret', 'c3')],
    [('cmp edx, ecx', '39ca'), ('jg L1', '7f03'), ('xor eax, eax', '31c0'), ('ret', 'c3'), ('xor eax, eax', '31c0'),
     ('inc eax', '40'), ('ret', 'c3')])
for _n in ('RS1_swapped_cmp_to_ret', 'RS1_swapped_cmp_control'):
    RET_LIVE[_n] = {'eax'}
    NO_RELOC.add(_n)
# With RELOCSAFE_NO_FLAGS_CALL=1 (the assumption before: a call writes the flags whole, no callee reads them) the three
# rejected are expected failures, and `rename` (MtxMul4, whose code the case does not give, keeps every flag, and
# `call dword ptr [edx + 0xc]` after it reads every flag but AF) is safe as before; with FLAGS_CALL it is rejected.
_FLX = ('AUD6_ret_flags_through_call', 'RS1_fl_callee_reads_cf', 'RS1_fl_indirect')
if not _rs.FLAGS_CALL:
    XFAIL |= set(_FLX)
else:
    EXPECT['rename'] = (False, 'register flags')
EXPECT.update({
    'RS1_fl_callee_reads_cf': (False, 'register flags'),
    'RS1_fl_callee_defines': (True, None),
    'RS1_fl_indirect': (False, 'register flags'),
    'RS1_swapped_cmp_to_ret': (False, None),
    'RS1_swapped_cmp_control': (True, None),
})
# Round 9's tests that a mutant passed (aud6b's rmut.py): F's placement without the mask (A + c taken
# for esp0 + a + c) and R's string access taken for no frame access passed every case. F: G pushes esi
# and edi, aligns (`and esp, -16`, A at most 15 bytes below esp0 - 12) and stores at [esp + 4], which is
# edi's slot when esp0 is 16-aligned; F holds [ecx] in edi (orig) and ebx (ours): rejected (without the
# mask the store reaches only esi's slot: safe). The control stores below A (`sub esp, 16` first): safe.
# R: G (`push ecx; mov edi, esp; mov ecx, 1; xor eax, eax; rep stosd; pop ecx; ret`) zeroes the slot
# its push of ecx made, so it returns ecx 0; F (AUD6_merge_lost_frame_ptr's) holds [ecx] in ecx (orig)
# and edx (ours): rejected (taken for no frame access, the slot kept ecx: safe). The control stores
# through a constant pointer: safe.
_FA6_edi_ebx = _cs(
    [('push edi', '57'), ('mov edi, dword ptr [ecx]', '8b39'), ('push 5', '6a05'), ('call G (FUNCTION)', 'e8f6070000'),
     ('add esp, 4', '83c404'), ('mov eax, edi', '89f8'), ('pop edi', '5f'), ('ret', 'c3')],
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('push 5', '6a05'), ('call G (FUNCTION)', 'e8f6070000'),
     ('add esp, 4', '83c404'), ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
)
_GA6_mask = _g([(0, '55'), (1, '89e5'), (3, '56'), (4, '57'), (5, '83e4f0'), (8, 'c744240400000000'), (16, '8d65f8'),
                (19, '5f'), (20, '5e'), (21, '5d'), (22, 'c3')])
_GA6_mask_sub = _g([(0, '55'), (1, '89e5'), (3, '56'), (4, '57'), (5, '83e4f0'), (8, '83ec10'),
                    (11, 'c744240400000000'), (19, '8d65f8'), (22, '5f'), (23, '5e'), (24, '5d'), (25, 'c3')])
_GA6_str_local = _g([(0, '51'), (1, '89e7'), (3, 'b901000000'), (8, '31c0'), (10, 'f3ab'), (12, '59'), (13, 'c3')])
_GA6_str_local_control = _g([(0, '51'), (1, 'bf00026000'), (6, 'b901000000'), (11, '31c0'), (13, 'f3ab'), (15, '59'),
                             (16, 'c3')])
CASES['AUD6_aligned_mask_reaches_save'] = _FA6_edi_ebx
CALLEE_CODE['AUD6_aligned_mask_reaches_save'] = _GA6_mask
CASES['AUD6_aligned_mask_control'] = _FA6_edi_ebx
CALLEE_CODE['AUD6_aligned_mask_control'] = _GA6_mask_sub
CASES['AUD6_string_store_local'] = _FA6_ecx
CALLEE_CODE['AUD6_string_store_local'] = _GA6_str_local
CASES['AUD6_string_store_control'] = _FA6_ecx
CALLEE_CODE['AUD6_string_store_control'] = _GA6_str_local_control
_A6G = ('AUD6_aligned_mask_reaches_save', 'AUD6_aligned_mask_control', 'AUD6_string_store_local',
        'AUD6_string_store_control')
NO_RELOC |= set(_A6G)
RET_LIVE.update({n: {'eax'} for n in _A6G})
EXPECT.update({
    'AUD6_aligned_mask_reaches_save': (False, "a call sees orig's edi"),
    'AUD6_aligned_mask_control': (True, None),
    'AUD6_string_store_local': (False, "a call sees orig's ecx"),
    'AUD6_string_store_control': (True, None),
})

# The audit of round 10 (unit aud8b, 2026-12-30, on worker/rs1 52791503): expected failures (XFAIL), each a pair the
# check calls safe whose two sides differ, with a control the check gets right.
# EBM (EB at a join): _frame_merge escapes a frame address the join drops at its offset (esc = min(esc, off)), not the
# whole frame as EB's escape() does, so a store below it is unseen (EB's own case, RS1_escape_below, with the address
# in a plain copy, which escapes only at the join). G allocates `int a[2]` by `push eax` (a[1]) and `push ecx` (a[0],
# MSVC's way of allocating a local), taking &a[1] by a plain copy (`mov edx, esp`) on the je arm (a static's address
# on the other) between them; after the join it stores 0 through edx at [edx - 4], a[0], the slot `pop ecx` reads
# back: taken to keep ecx (safe), but with its argument 5 G returns ecx 0, so F's orig returns 0, ours [ecx] (_FR1).
# A8B_merge_escape_below_control stores to the static instead: safe.
_GA8_merge = [(0, '837c240405'), (5, '7408'), (7, '50'), (8, 'ba00026000'), (13, 'eb03'), (15, '50'), (16, '89e2'),
              (18, '51')]
for _n, _st in (('A8B_merge_escape_below', [(19, 'c742fc00000000'), (26, '59'), (27, '58'), (28, 'c3')]),
                ('A8B_merge_escape_below_control', [(19, 'c7050002600000000000'), (29, '59'), (30, '58'), (31, 'c3')])):
    CASES[_n] = _FR1
    CALLEE_CODE[_n] = _g(_GA8_merge + _st)
# XE (H1 through xchg): `xchg eax, esp` leaves the old esp, a frame address, in eax with no escape (the walk's branch
# for esp loaded from a value; its copy of xchg excludes esp). G: `xchg eax, esp; mov esp, eax` (esp back, eax its
# copy), then a store of 0 at [eax + 4], its first argument's place. F calls G with no argument pushed, right after
# its save of ebx (orig; ours esi), and no `add esp` after the call, so what G reaches of F's frame comes from G's
# walk alone, which says nothing (params 0): F's save is taken as restored on both sides: safe, but at F's ret orig's
# ebx is 0, ours' esi is not. The slot is F's save and G's first argument's place at once: the same G with a direct
# `mov dword ptr [esp + 4], 0` is rejected (A8B_xchg_esp_direct_control), so the check does not take C's object model
# (a saved register's slot is no C object) to exclude it there. A8B_xchg_esp_nested: the shape of
# tools/dfequiv_audit_test.py's CS_a8b_xchg_esp_nested, G `push ebx; call H; pop ebx; ret` (ebx passed to H as its
# argument and popped back) and H the store through its xchg copy: H writes its own parameter, G returns ebx 0.
# (The same G storing to a static instead is safe today; a fix that escapes the frame at the xchg rejects it too, as
# a sound check may, so it is no control here.)
_FA8_saved = _cs(
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')],
)
_XA8 = [(0, '94'), (1, '89c4'), (3, 'c7400400000000'), (10, 'c3')]
for _n, _gc in (('A8B_xchg_esp', _XA8),
                ('A8B_xchg_esp_direct_control', [(0, 'c744240400000000'), (8, 'c3')]),
                ('A8B_xchg_esp_nested', [(0, '53'), (1, 'e83a000000'), (6, '5b'), (7, 'c3')]
                 + [(0x40 + o, h) for o, h in _XA8])):
    CASES[_n] = _FA8_saved
    CALLEE_CODE[_n] = _g(_gc)
# SUB16 (H1, minor): a read of a frame address by a 16-bit name is no escape (framed_reg knows the 32-bit names only).
# F passes its own esp (`push esp`); G pushes ecx, makes that slot's address from the argument's upper half and `mov
# dx, sp` (the same address unless the stack crosses a 64 KB boundary between the two), and stores 0 there: taken to
# keep ecx (safe), but F's orig returns 0. Not compiled code, and C's object model may be read to exclude it (an
# address made from the bits of two pointers): the maintainer's to rule. A8B_sub16_control: the same G storing to a
# static instead: safe.
_FA8_pass_esp = _cs(
    [('push ebx', '53'), ('mov ecx, dword ptr [ecx]', '8b09'), ('push esp', '54'), ('call G (FUNCTION)', 'e8f7070000'),
     ('add esp, 4', '83c404'), ('mov eax, ecx', '89c8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('push esp', '54'), ('call G (FUNCTION)', 'e8f7070000'),
     ('add esp, 4', '83c404'), ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
)
for _n, _st in (('A8B_sub16_sp', [(8, 'c70200000000'), (14, '59'), (15, 'c3')]),
                ('A8B_sub16_control', [(8, 'c7050002600000000000'), (18, '59'), (19, 'c3')])):
    CASES[_n] = _FA8_pass_esp
    CALLEE_CODE[_n] = _g([(0, '51'), (1, '8b542408'), (5, '6689e2')] + _st)
# FB (FR's family): flags_dead_after_jcc counts no barrier as a read (flags_dead_after does), so a barrier that reads
# the flags after a verified compare swap is not seen: `cmp ecx, edx; jb L1` for `cmp edx, ecx; ja L1`, then on the
# fall-through `lock adc dword ptr [0x600000], 0` (the lock prefix makes it a barrier), where CF is 0 in orig and
# edx < ecx in ours: safe, but ours adds 1 where ecx > edx. A8B_flags_into: `into` after `cmp ecx, edx; jl` for `cmp
# edx, ecx; jg` (OF of ecx - edx against edx - ecx: ours traps where orig does not). Controls: A8B_flags_adc_control
# (`adc` without the prefix: rejected, the swap not verified) and A8B_flags_swap_control (no reader: safe).
_TA8 = [('xor eax, eax', '31c0'), ('ret', 'c3'), ('xor eax, eax', '31c0'), ('inc eax', '40'), ('ret', 'c3')]


def _fa8_swap(mid, jo, jr):
    n = sum(len(bytes.fromhex(h)) for _, h in mid) + 3
    op = {'ja': '77', 'jb': '72', 'jl': '7c', 'jg': '7f'}
    return _cs([('cmp ecx, edx', '39d1'), (f'{jo} L1', op[jo] + f'{n:02x}')] + mid + _TA8,
               [('cmp edx, ecx', '39ca'), (f'{jr} L1', op[jr] + f'{n:02x}')] + mid + _TA8)


# ((unit rs9) the adc's 7 bytes, `83 15 disp32 imm8`: before, an eighth 00 that no line showed, listing_why; so in
# RS2_fb_call_lock_adc)
CASES['A8B_flags_lock_adc'] = _fa8_swap([('lock adc dword ptr [0x600000], 0', 'f083150000600000')], 'jb', 'ja')
CASES['A8B_flags_into'] = _fa8_swap([('into', 'ce')], 'jl', 'jg')
CASES['A8B_flags_adc_control'] = _fa8_swap([('adc dword ptr [0x600000], 0', '83150000600000')], 'jb', 'ja')
CASES['A8B_flags_swap_control'] = _fa8_swap([], 'jb', 'ja')
# FA (FR's family: an instruction taken as writing a flag it only may write): FULL_FLAG_WRITERS, flags_whole's kills,
# has test, and, or and xor, which leave AF undefined (the SDM; keeping it is one behaviour it allows, as
# tools/dfequiv_audit_test.py's Emu takes with undef="keep"), so after the compare swap above a `test eax, eax` is
# taken to kill the flags and `lahf` (A8B_flags_af_test_lahf) or `pushfd` after an `and` (A8B_flags_af_and_pushfd)
# reads the other compare's AF: with ecx 0x10 and edx 1 orig's AF is 1 (0x10 - 1), ours' 0 (1 - 0x10), and AH or the
# pushed EFLAGS stored differ. (The stated AF assumptions are about a call and a ret only.) A8B_flags_af_add_control:
# `add eax, 0`, which defines AF: safe.
CASES['A8B_flags_af_test_lahf'] = _fa8_swap([('test eax, eax', '85c0'), ('lahf', '9f'),
                                              ('mov dword ptr [0x600000], eax', 'a300006000')], 'jb', 'ja')
CASES['A8B_flags_af_and_pushfd'] = _fa8_swap([('and eax, 1', '83e001'), ('pushfd', '9c'),
                                               ('pop dword ptr [0x600000]', '8f0500006000')], 'jb', 'ja')
CASES['A8B_flags_af_add_control'] = _fa8_swap([('add eax, 0', '83c000'), ('lahf', '9f'),
                                                ('mov dword ptr [0x600000], eax', 'a300006000')], 'jb', 'ja')
# The same in a reorder of two flag writers (flags_dead_after's kills): `inc ecx; add edx, 1` exchanged, then `test
# eax, eax; lahf`: with ecx 0xf and edx 0 orig's AF after the test is add's 0, ours' inc's 1 (A8B_flags_af_reorder).
# Controls: A8B_flags_af_reorder_add_control (`add eax, 0` for the test: safe), A8B_flags_af_reorder_nokill_control
# (no test: rejected).
_RA8 = [('test eax, eax', '85c0'), ('lahf', '9f'), ('mov dword ptr [0x600000], eax', 'a300006000'), ('ret', 'c3')]
for _n, _k in (('A8B_flags_af_reorder', _RA8),
               ('A8B_flags_af_reorder_add_control', [('add eax, 0', '83c000')] + _RA8[1:]),
               ('A8B_flags_af_reorder_nokill_control', _RA8[1:])):
    CASES[_n] = _cs([('inc ecx', '41'), ('add edx, 1', '83c201')] + _k,
                    [('add edx, 1', '83c201'), ('inc ecx', '41')] + _k)
    RET_LIVE[_n] = {'ecx', 'edx'}
EXPECT.update({'A8B_flags_af_reorder': (False, None), 'A8B_flags_af_reorder_add_control': (True, None),
               'A8B_flags_af_reorder_nokill_control': (False, 'register flags')})
_A8 = ('A8B_merge_escape_below', 'A8B_xchg_esp', 'A8B_xchg_esp_nested', 'A8B_sub16_sp', 'A8B_flags_lock_adc',
       'A8B_flags_into', 'A8B_flags_af_test_lahf', 'A8B_flags_af_and_pushfd')
_A8C = ('A8B_merge_escape_below_control', 'A8B_sub16_control', 'A8B_flags_swap_control',
        'A8B_flags_af_add_control')
NO_RELOC |= set(_A8) | set(_A8C) | {'A8B_flags_adc_control'}
RET_LIVE.update({n: {'eax'} for n in _A8 + _A8C + ('A8B_flags_adc_control',)})
EXPECT.update({n: (False, None) for n in _A8})
EXPECT.update({n: (True, None) for n in _A8C})
EXPECT['A8B_flags_adc_control'] = (False, 'not a renaming of registers')
NO_RELOC.add('A8B_xchg_esp_direct_control')
RET_LIVE['A8B_xchg_esp_direct_control'] = {'eax'}
EXPECT['A8B_xchg_esp_direct_control'] = (False, "orig's ebx is not in our esi")
XFAIL |= set(_A8)
# (unit rs2, test hygiene) the cases FLAGS_AT_RET decides, expected failures with RELOCSAFE_NO_FLAGS_RET=1 (a ret reads
# no flags then): FL_ret_writers_swapped, AUD6_ret_flags_through_call (the call keeps the flags to the ret),
# RS1_swapped_cmp_to_ret; they failed under that switch, unmarked
if not _rs.FLAGS_AT_RET:
    XFAIL |= {'FL_ret_writers_swapped', 'AUD6_ret_flags_through_call', 'RS1_swapped_cmp_to_ret'}
# (unit rs2) closed: EBM (_frame_merge escapes through _escaped, the one escape rule: the whole frame); XE (`xchg
# esp, eax` reads esp as a value); SUB16 (a part of a framed register read: bits of the address)
XFAIL -= {'A8B_merge_escape_below', 'A8B_xchg_esp', 'A8B_xchg_esp_nested', 'A8B_sub16_sp'}
XFAIL -= {'A8B_flags_lock_adc', 'A8B_flags_into'}  # FB: one definition of a flags read, a barrier's too
XFAIL -= {'A8B_flags_af_test_lahf', 'A8B_flags_af_and_pushfd'}  # FA: AF undefined after test, and, or, xor (below)
if not _rs.ESCAPE_WHOLE:
    XFAIL.add('A8B_merge_escape_below')
# (unit aud8b) round 10's checks no case pinned (a mutant of relocsafe.py that drops each passed every case; passing
# here): A8B_merge_arg_address (_frame_merge's params None: G copies esp on one arm, d 0, and after the join stores
# at [eax + 4], above its return address; F calls it with no argument and no `add esp`, so its saved register's slot
# there is reached: rejected; with the merge's params kept G's walk bounds them at 0, safe);
# A8B_esp_pushed_while_lost (CS_rs1_esp_copied_while_lost with `push esp; pop eax` for `mov eax, esp`: the H1 escape
# of a push of esp while the walk has lost it); FL in callee_flags' walk: A8B_fl_nested_reads (G is `call H; ret`, H
# reads the CF it is given: a nested callee's reads), A8B_fl_nested_keeps (H keeps every flag: G keeps them to F's
# ret), A8B_fl_callee_jmp_eax (G is `jmp eax`: an undecoded jump, every flag but AF), each with F of
# AUD6_ret_flags_through_call (rejected), and A8B_fl_nested_defines_control (H defines every flag but AF: safe).
CASES['A8B_merge_arg_address'] = _FA8_saved
CALLEE_CODE['A8B_merge_arg_address'] = _g([(0, '85d2'), (2, '7407'), (4, 'b800026000'), (9, 'eb02'), (11, '89e0'),
                                           (13, 'c7400400000000'), (20, 'c3')])
CASES['A8B_esp_pushed_while_lost'] = _FR1
CALLEE_CODE['A8B_esp_pushed_while_lost'] = _g([(0, '55'), (1, '89e5'), (3, '837d0805'), (7, '7401'), (9, '50'),
                                               (10, '54'), (11, '58'), (12, '89ec'), (14, '51'), (15, 'c740fc00000000'),
                                               (22, '59'), (23, '5d'), (24, 'c3')])
for _n, _h in (('A8B_fl_nested_reads', [(0x40, 'b800000000'), (0x45, '83d000'), (0x48, 'c3')]),
               ('A8B_fl_nested_keeps', [(0x40, 'b801000000'), (0x45, 'c3')]),
               ('A8B_fl_nested_defines_control', [(0x40, '31c0'), (0x42, 'c3')])):
    CASES[_n] = _FA6_flags_call_ret
    CALLEE_CODE[_n] = _g([(0, 'e83b000000'), (5, 'c3')] + _h)
    RET_LIVE[_n] = set()
CASES['A8B_fl_callee_jmp_eax'] = _FA6_flags_call_ret
CALLEE_CODE['A8B_fl_callee_jmp_eax'] = _g([(0, 'ffe0')])
RET_LIVE['A8B_fl_callee_jmp_eax'] = set()
NO_RELOC |= {'A8B_merge_arg_address', 'A8B_esp_pushed_while_lost'}
RET_LIVE.update({'A8B_merge_arg_address': {'eax'}, 'A8B_esp_pushed_while_lost': {'eax'}})
EXPECT.update({
    'A8B_merge_arg_address': (False, "orig's ebx is not in our esi"),
    'A8B_esp_pushed_while_lost': (False, "a call sees orig's ecx"),
    'A8B_fl_nested_reads': (False, 'register flags'),
    'A8B_fl_nested_keeps': (False, 'register flags'),
    'A8B_fl_callee_jmp_eax': (False, 'register flags'),
    'A8B_fl_nested_defines_control': (True, None),
})
if not _rs.FLAGS_CALL:
    XFAIL |= {'A8B_fl_nested_reads', 'A8B_fl_nested_keeps', 'A8B_fl_callee_jmp_eax'}
if not _rs.FLAGS_AT_RET:  # H keeps the flags to F's ret: FLAGS_AT_RET's read
    XFAIL.add('A8B_fl_nested_keeps')

# (unit rs2, 2026-12-30) XE closed: `xchg esp, eax` reads esp as a value (the walk follows an xchg of two registers but
# esp), so the old esp in eax escapes (A8B_xchg_esp, A8B_xchg_esp_nested pass). Its family, with aud8b's F
# (_FA8_saved: G called right after F's save, its first argument's place that save) and G storing 0 at [r + 4] through
# a copy of its entry esp in r the walk does not follow: RS2_xe_xchg_order (`xchg eax, esp`, the other operand
# order), RS2_xe_cmpxchg8b (`mov ecx, esp`, a copy the walk follows, then cmpxchg8b stores ecx:ebx, which its text does
# not name, to a static, read back into eax: a register read as a value without being named; safe before, the walk
# took only the named ones; F saves edi, ours esi, as cmpxchg8b reads ebx; G sets ecx to 0 by a mov before its ret, as
# a frame address left in a register at a ret is an escape too), and as pins of the rules that caught them
# before: RS2_xe_xadd (`xor eax, eax; xadd eax, esp`), RS2_xe_cmpxchg (`cmpxchg ecx, esp` with eax = ecx = 0),
# RS2_xe_bswap (a copy byte-swapped twice), RS2_xe_xchg_mem (a copy exchanged with a static, read back). Each:
# rejected (F's save reached).
_FRS2_saved_edi = _cs(
    [('push edi', '57'), ('mov edi, dword ptr [ecx]', '8b39'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, edi', '89f8'), ('pop edi', '5f'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')],
)
_GXE = {
    'RS2_xe_xchg_order': [(0, '87e0'), (2, '89c4'), (4, 'c7400400000000'), (11, 'c3')],
    'RS2_xe_cmpxchg8b': [(0, '89e1'), (2, '31c0'), (4, '31d2'), (6, '0fc70d00026000'), (13, 'a104026000'),
                         (18, 'c7400400000000'), (25, 'b900000000'), (30, 'c3')],
    'RS2_xe_xadd': [(0, '31c0'), (2, '0fc1e0'), (5, '89c4'), (7, 'c7400400000000'), (14, 'c3')],
    'RS2_xe_cmpxchg': [(0, '31c0'), (2, '31c9'), (4, '0fb1e1'), (7, 'c7410400000000'), (14, 'c3')],
    'RS2_xe_bswap': [(0, '89e0'), (2, '0fc8'), (4, '0fc8'), (6, 'c7400400000000'), (13, 'c3')],
    'RS2_xe_xchg_mem': [(0, '89e1'), (2, '870d00026000'), (8, 'a100026000'), (13, 'c7400400000000'), (20, 'c3')],
}
# RS2_xe_ret_frame: G is `mov eax, esp; ret` (a plain copy, followed, and no escape inside G), and F stores 0 at
# [eax + 4] after the call, its own save's slot, through the pointer G handed back: safe before (G's walk ended with
# the address in eax unseen, and F's walk does not follow a callee's result); now a frame address at or above G's
# entry esp in a register at its ret makes G's arguments not known, so F's call reaches its save.
CASES['RS2_xe_ret_frame'] = _cs(
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov dword ptr [eax + 4], 0', 'c7400400000000'), ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov dword ptr [eax + 4], 0', 'c7400400000000'), ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')],
)
CALLEE_CODE['RS2_xe_ret_frame'] = _g([(0, '89e0'), (2, 'c3')])
NO_RELOC.add('RS2_xe_ret_frame')
RET_LIVE['RS2_xe_ret_frame'] = {'eax'}
EXPECT['RS2_xe_ret_frame'] = (False, "orig's ebx is not in our esi")
# (unit rs3) G's eax there is its return address's slot, dead after the ret, so DEAD_LEFT rejects F's read of it first;
# RS3_xe_ret_frame_live hands back a slot above it (`lea eax, [esp + 4]`: F's save itself), which only unit rs2's rule
# rejects
CASES['RS3_xe_ret_frame_live'] = _cs(
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov dword ptr [eax], 0', 'c70000000000'), ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov dword ptr [eax], 0', 'c70000000000'), ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')],
)
CALLEE_CODE['RS3_xe_ret_frame_live'] = _g([(0, '8d442404'), (4, 'c3')])
NO_RELOC.add('RS3_xe_ret_frame_live')
RET_LIVE['RS3_xe_ret_frame_live'] = {'eax'}
EXPECT['RS3_xe_ret_frame_live'] = (False, "orig's ebx is not in our esi")
for _n, _gc in _GXE.items():
    CASES[_n] = _FRS2_saved_edi if _n == 'RS2_xe_cmpxchg8b' else _FA8_saved
    CALLEE_CODE[_n] = _g(_gc)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, "orig's edi is not in our esi" if _n == 'RS2_xe_cmpxchg8b' else "orig's ebx is not in our esi")
# (unit rs2) SUB16 closed: a register read by any of its names reads its frame address, a part of it bits of the
# address (the whole frame and every argument), so `mov dx, sp` escapes (A8B_sub16_sp passes). Its family, with
# aud8b's F (_FA8_pass_esp: F passes its own esp, G makes the address of its pushed ecx's slot from that argument's
# upper bits and its own esp's lower ones, stores 0 there): RS2_sub16_lea (`lea dx, [esp]`), RS2_sub16_mov_mem (`mov
# word ptr [0x600200], sp`, read back into dx), RS2_sub16_byte (`mov eax, esp; mov dl, al`: a byte of a copy the
# walk follows). Each safe before; rejected now (G is taken to keep ecx no longer).
_GS16 = {
    'RS2_sub16_lea': [(0, '51'), (1, '8b542408'), (5, '668d1424'), (9, 'c70200000000'), (15, '59'), (16, 'c3')],
    'RS2_sub16_mov_mem': [(0, '51'), (1, '8b542408'), (5, '66892500026000'), (12, '668b1500026000'),
                          (19, 'c70200000000'), (25, '59'), (26, 'c3')],
    'RS2_sub16_byte': [(0, '51'), (1, '8b542408'), (5, '89e0'), (7, '88c2'), (9, 'c70200000000'), (15, '59'),
                       (16, 'c3')],
}
for _n, _gc in _GS16.items():
    CASES[_n] = _FA8_pass_esp
    CALLEE_CODE[_n] = _g(_gc)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, "orig's ecx")
# (unit rs3) `lea dx, [esp]` is on no row of the instruction table (lea takes a 32-bit destination): G is a barrier with
# unknown flow, which every register reads, so F is rejected at the call before SUB16's rule is reached
EXPECT['RS2_sub16_lea'] = (False, None)
# (unit rs2) FB closed: one definition of what a line reads and defines, flag by flag (insn_status: dfequiv's
# ins_flags for every decoded instruction, a barrier's too; a trap reads every flag; a call by its callee; a ret by
# FLAGS_AT_RET), for flags_dead_after_jcc, flags_dead_after, flags_dead_seq, flags_read_after_call, dependence() and
# callee_flags alike (A8B_flags_lock_adc, A8B_flags_into pass). Its family: RS2_fb_daa_reorder (`inc ecx` moved past
# `daa`, which reads AF and CF but which capstone gives no read of EFLAGS, so dependence() let the two flag writers
# pass with the flags dead after: daa adjusts al by inc's AF in one order, cmp's in the other; safe before),
# RS2_fb_call_lock_adc (the compare swap, then `call G; lock adc`, G keeping every flag: with FLAGS_CALL the adc
# reads the swapped CF through the call, flags_dead_after_jcc's barrier read; with it off flags_read_after_call's,
# which counted no barrier either), RS2_fl_callee_int3 (G is `int3`: a trap, which reads every flag, so F's call reads
# them and its two flag writers keep their order; safe before, callee_flags took a trap for no read), and
# RS2_fb_seq_jcc_target (two adds exchanged, `dec eax` defines all but CF, `jne` reads only ZF: the block's jump
# target, a ret, reads CF, which the per-flag walk must follow; a pin) with its control RS2_fb_partial_kill_control
# (`dec eax; clc` define every flag between them: safe; rejected before, as neither was a whole write).
CASES['RS2_fb_daa_reorder'] = _cs(
    [('cmp eax, 0x99', '3d99000000'), ('inc ecx', '41'), ('daa', '27'), ('xor edx, edx', '31d2'), ('ret', 'c3')],
    [('cmp eax, 0x99', '3d99000000'), ('daa', '27'), ('inc ecx', '41'), ('xor edx, edx', '31d2'), ('ret', 'c3')])
RET_LIVE['RS2_fb_daa_reorder'] = {'eax', 'ecx'}
EXPECT['RS2_fb_daa_reorder'] = (False, 'register flags')
CASES['RS2_fb_call_lock_adc'] = _fa8_swap([('call G (FUNCTION)', 'e8f7070000'),
                                           ('lock adc dword ptr [0x600000], 0', 'f083150000600000')], 'jb', 'ja')
CALLEE_CODE['RS2_fb_call_lock_adc'] = _g([(0, 'c3')])
NO_RELOC.add('RS2_fb_call_lock_adc')
RET_LIVE['RS2_fb_call_lock_adc'] = {'eax'}
EXPECT['RS2_fb_call_lock_adc'] = (False, None)
CASES['RS2_fl_callee_int3'] = _FA6_flags_call_ret
CALLEE_CODE['RS2_fl_callee_int3'] = _g([(0, 'cc')])
RET_LIVE['RS2_fl_callee_int3'] = set()
EXPECT['RS2_fl_callee_int3'] = (False, 'register flags')
for _n, _tail in (('RS2_fb_seq_jcc_target', [('dec eax', '48'), ('jne L1', '7502'), ('clc', 'f8'), ('ret', 'c3'),
                                             ('ret', 'c3')]),
                  ('RS2_fb_partial_kill_control', [('dec eax', '48'), ('clc', 'f8'), ('ret', 'c3')])):
    CASES[_n] = _cs([('add ecx, 1', '83c101'), ('add edx, 1', '83c201')] + _tail,
                    [('add edx, 1', '83c201'), ('add ecx, 1', '83c101')] + _tail)
    RET_LIVE[_n] = {'eax', 'ecx', 'edx'}
EXPECT['RS2_fb_seq_jcc_target'] = (False, 'register flags')
EXPECT['RS2_fb_partial_kill_control'] = (True, None)
if not _rs.FLAGS_CALL:
    XFAIL.add('RS2_fl_callee_int3')  # (a call defines every flag, its callee reads none)
# RS2_fb_into_trap: `stc; clc` exchanged (CF differs), `inc eax` defines every flag but CF, `into` (which traps on OF,
# the same on both sides, to a handler that sees EFLAGS: a trap reads every flag), then `clc`: rejected; with into
# read as OF alone the CF it hands a trap's handler went unseen (a pin of the trap rule, rmut_rs2's mutant 29).
CASES['RS2_fb_into_trap'] = _cs([('stc', 'f9'), ('clc', 'f8'), ('inc eax', '40'), ('into', 'ce'), ('clc', 'f8'),
                                 ('ret', 'c3')],
                                [('clc', 'f8'), ('stc', 'f9'), ('inc eax', '40'), ('into', 'ce'), ('clc', 'f8'),
                                 ('ret', 'c3')])
RET_LIVE['RS2_fb_into_trap'] = {'eax'}
EXPECT['RS2_fb_into_trap'] = (False, 'register flags')
if not _rs.FLAGS_AT_RET:
    XFAIL.add('RS2_fb_seq_jcc_target')  # (the target's ret reads CF only with FLAGS_AT_RET)
# (unit rs2) FA closed (FLAGS_STRICT): an instruction defines only the flags the SDM's table (tools/dfequiv.py's
# ins_flags) says it defines, so test, and, or and xor leave AF live (A8B_flags_af_test_lahf, A8B_flags_af_and_pushfd,
# A8B_flags_af_reorder pass; A8B_flags_af_add_control stays safe: add defines AF), and a flag the two sides may
# compute otherwise is read nowhere. Its family: RS2_fa_comm_and_lahf (`mov eax, ecx; and eax, edx` for `mov eax, edx;
# and eax, ecx`, verify_pattern's commutative swap: the result and the defined flags agree, AF comes from operands in
# exchanged roles; `lahf` reads it), RS2_fa_comm_test_lahf (`test eax, ecx` for `test ecx, eax`, line_sem's
# commutative pair taken the other way round), RS2_fa_comm_imul_ret (`imul eax, edx` for `imul eax, ecx` after the
# movs: SF, ZF and PF undefined, which the ret hands the caller with FLAGS_AT_RET), RS2_fa_x87_test_ah_pushfd (two
# flds exchanged before `fcompp; fnstsw ax; test ah, 0x44`, which hides the compare's order from ZF, SF and PF but not
# from AF, which `pushfd` stores; the block ends at a jmp, as x87_block_same takes the status word at a block that
# ends the listing for read), RS2_fa_call_test_lahf (`call G; test eax, eax; lahf`, G keeping every flag: the
# AF lahf reads is the one the call left, flags_read_after_call's enforcement; a pin), each safe before; controls
# RS2_fa_comm_add_lahf (add defines AF: safe), RS2_fa_x87_test_ah_jp_control (`jp` reads PF only: safe). Expected
# failures with RELOCSAFE_FLAGS_LAX=1.
_A8LAHF = [('lahf', '9f'), ('mov dword ptr [0x600000], eax', 'a300006000'), ('ret', 'c3')]
for _n, _op in (('RS2_fa_comm_and_lahf', ('and', '21')), ('RS2_fa_comm_add_lahf', ('add', '01'))):
    CASES[_n] = _cs([('mov eax, ecx', '89c8'), (f'{_op[0]} eax, edx', _op[1] + 'd0')] + _A8LAHF,
                    [('mov eax, edx', '89d0'), (f'{_op[0]} eax, ecx', _op[1] + 'c8')] + _A8LAHF)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
CASES['RS2_fa_comm_test_lahf'] = _cs([('test eax, ecx', '85c8')] + _A8LAHF, [('test ecx, eax', '85c1')] + _A8LAHF)
NO_RELOC.add('RS2_fa_comm_test_lahf')
RET_LIVE['RS2_fa_comm_test_lahf'] = {'eax'}
CASES['RS2_fa_comm_imul_ret'] = _cs([('mov eax, ecx', '89c8'), ('imul eax, edx', '0fafc2'), ('ret', 'c3')],
                                    [('mov eax, edx', '89d0'), ('imul eax, ecx', '0fafc1'), ('ret', 'c3')])
NO_RELOC.add('RS2_fa_comm_imul_ret')
RET_LIVE['RS2_fa_comm_imul_ret'] = {'eax'}
_X87AH = [('fcompp', 'ded9'), ('fnstsw ax', 'dfe0'), ('test ah, 0x44', 'f6c444')]
_FLDS = [('fld dword ptr [0x600010]', 'd90510006000'), ('fld dword ptr [0x600014]', 'd90514006000')]
for _n, _tail in (('RS2_fa_x87_test_ah_pushfd', [('pushfd', '9c'), ('pop dword ptr [0x600008]', '8f0508006000'),
                                                 ('jmp L1', 'eb00'), ('xor eax, eax', '31c0'), ('ret', 'c3')]),
                  ('RS2_fa_x87_test_ah_jp_control', [('jp L1', '7a03'), ('xor eax, eax', '31c0'), ('ret', 'c3'),
                                                     ('xor eax, eax', '31c0'), ('inc eax', '40'), ('ret', 'c3')])):
    CASES[_n] = _cs(_FLDS + _X87AH + _tail, _FLDS[::-1] + _X87AH + _tail)
    RET_LIVE[_n] = {'eax'}
CASES['RS2_fa_call_test_lahf'] = _cs(
    [('call G (FUNCTION)', 'e8fb070000'), ('test eax, eax', '85c0')] + _A8LAHF,
    [('call G (FUNCTION)', 'e8fb070000'), ('test eax, eax', '85c0')] + _A8LAHF)
CALLEE_CODE['RS2_fa_call_test_lahf'] = _g([(0, 'c3')])
NO_RELOC.add('RS2_fa_call_test_lahf')
RET_LIVE['RS2_fa_call_test_lahf'] = {'eax'}
_FA_RS2 = ('RS2_fa_comm_and_lahf', 'RS2_fa_comm_test_lahf', 'RS2_fa_comm_imul_ret', 'RS2_fa_x87_test_ah_pushfd',
           'RS2_fa_call_test_lahf')
EXPECT.update({n: (False, None) for n in _FA_RS2})
EXPECT.update({'RS2_fa_comm_add_lahf': (True, None), 'RS2_fa_x87_test_ah_jp_control': (True, None)})
if not _rs.FLAGS_STRICT:
    XFAIL |= set(_FA_RS2) | {'A8B_flags_af_test_lahf', 'A8B_flags_af_and_pushfd', 'A8B_flags_af_reorder'}
if not _rs.FLAGS_AT_RET:
    XFAIL.add('RS2_fa_comm_imul_ret')  # (the ret reads the flags only with FLAGS_AT_RET)

# The audit of rs2's fixes (unit aud9b, 2026-12-30, on worker/int2 c3c7ab48): expected failures (XFAIL), each a pair
# the check calls safe whose two sides differ, with a control the check gets right.
# BCD (XE's family: a register an instruction reads or writes without naming it, by decode()): capstone 5 gives daa,
# das, aaa, aas, aam and aad no register access at all, so decode() has them read and write no general register, though
# each reads al (aaa, aas and aad: ax) and writes al (aam, aaa, aas, aad: ax) (the SDM). Four places take that on
# trust: dependence() lets `daa` pass `mov eax, [ecx]` (AUD9B_bcd_daa_reorder: with [ecx] 0x0a and AF and CF clear, orig
# returns 0x10, ours 0x0a; AUD9B_bcd_daa_reorder_control, the load into ecx, which daa does not touch: safe, and the
# same code); the renaming check (part_access: no part of al read or written) takes orig's eax for ours' edx across
# `daa`, so the stores after it agree for it (AUD9B_bcd_daa_renamed: orig stores daa([ecx]), ours [ecx];
# AUD9B_bcd_renamed_control, a nop for the daa: safe, and the same code); frame_walk keeps a frame address in eax across
# `aam 1`, which moves al into ah (H1's partial write unseen: AUD9B_bcd_aam_walk, G `mov eax, esp; aam 1; mov dword ptr
# [eax - 0x100], 0; mov eax, 0; ret`, F _FA8_saved: the walk puts the store 0x100 below G's entry esp, dead stack, but
# with G entered at esp 0x0012fafc eax is 0x0012fc00 after the aam and the store lands on 0x0012fb00, F's save: orig's
# ebx is 0 at F's ret, ours' esi is; AUD9B_bcd_aam_walk_control, the same G with two nops for the aam: safe, and the
# same code); and callee_live_in misses aam's read of al (AUD9B_bcd_aam_live_in: G `aam 0xa; mov eax, 0; sete al; ret`
# returns whether its caller's al is a multiple of 10; F loads [ecx] into eax (orig) or edx (ours) before the call, so G
# sees [ecx] in orig and F's entry eax in ours; AUD9B_bcd_live_in_control, G testing al by `cmp al, 0`, which names it:
# rejected). dfequiv refuses the pairs that run a BCD op in the function it proves (an instruction it does not model),
# but its CALLEE_SAVED takes a callee's kept registers from frame_walk, so the walk's hole reaches it: F
# (dfequiv_audit_test.py's CS_a8b_xchg_esp_nested's) calling G = `push ebx; call K; pop ebx; ret`, with K
# AUD9B_bcd_aam_walk's G, is PROVEN (with K entered at esp 0x0012fafc the store lands on G's save of ebx;
# build/scratch/aud9b/py/dfq2.py in worker aud9b's workspace, worked by hand: that harness's interpreter has no aam). A
# fix shape (the BCD ops read and write eax in decode(); bound, arpl, lar, lsl and adox in KEEPS_DEST; a renamed xor
# zero idiom needs AF dead after it) makes every case below pass and dfequiv refuse that F, and costs nothing on today's
# images: progress.py 6516, its lists unchanged (aud9b's measurement).
_FBCD_arg = _cs([('mov eax, dword ptr [ecx]', '8b01'), ('call G (FUNCTION)', 'e8f9070000'), ('ret', 'c3')],
                [('mov edx, dword ptr [ecx]', '8b11'), ('call G (FUNCTION)', 'e8f9070000'), ('ret', 'c3')])
for _n, _r in (('AUD9B_bcd_daa_reorder', 'eax'), ('AUD9B_bcd_daa_reorder_control', 'ecx')):
    _ld = (f'mov {_r}, dword ptr [ecx]', '8b01' if _r == 'eax' else '8b09')
    CASES[_n] = _cs([_ld, ('daa', '27'), ('ret', 'c3')], [('daa', '27'), _ld, ('ret', 'c3')])
    RET_LIVE[_n] = {_r}
for _n, _op in (('AUD9B_bcd_daa_renamed', ('daa', '27')), ('AUD9B_bcd_renamed_control', ('nop', '90'))):
    CASES[_n] = _cs([('mov eax, dword ptr [ecx]', '8b01'), _op, ('mov dword ptr [0x600000], eax', 'a300006000'),
                     ('ret', 'c3')],
                    [('mov edx, dword ptr [ecx]', '8b11'), _op, ('mov dword ptr [0x600000], edx', '891500006000'),
                     ('ret', 'c3')])
    RET_LIVE[_n] = set()
for _n, _mid in (('AUD9B_bcd_aam_walk', [(2, 'd401')]), ('AUD9B_bcd_aam_walk_control', [(2, '90'), (3, '90')])):
    CASES[_n] = _FA8_saved
    CALLEE_CODE[_n] = _g([(0, '89e0')] + _mid + [(4, 'c78000ffffff00000000'), (14, 'b800000000'), (19, 'c3')])
for _n, _test in (('AUD9B_bcd_aam_live_in', 'd40a'), ('AUD9B_bcd_live_in_control', '3c00')):
    CASES[_n] = _FBCD_arg
    CALLEE_CODE[_n] = _g([(0, _test), (2, 'b800000000'), (7, '0f94c0'), (10, 'c3')])
# BOUND (C's family, KEEPS_DEST: a destination capstone calls written that keeps its value): capstone 5 marks
# bound's register operand written and not read; bound reads it (the index it checks, #BR if outside) and writes
# nothing. line_sem takes eax after `bound eax, [esi]` for a result both sides compute alike, so the renamed load
# before it (orig eax, ours edx) passes, but orig returns [ecx] and ours its entry eax (AUD9B_bound_kept, with bounds
# at [esi] that let any index through). AUD9B_bound_mov_control: `mov eax, [esi]` instead, which does write eax:
# safe. (arpl, lar and lsl keep their destination on a condition and adox reads its own; capstone marks each written
# and not read too.)
for _n, _op in (('AUD9B_bound_kept', ('bound eax, qword ptr [esi]', '6206')),
                ('AUD9B_bound_mov_control', ('mov eax, dword ptr [esi]', '8b06'))):
    CASES[_n] = _cs([('mov eax, dword ptr [ecx]', '8b01'), _op, ('ret', 'c3')],
                    [('mov edx, dword ptr [ecx]', '8b11'), _op, ('ret', 'c3')])
    RET_LIVE[_n] = {'eax'}
# ZERO (FA's family, under FA's own reading: a flag an instruction leaves undefined may differ where the values it
# is computed from differ): a zero idiom reads nothing for the renaming check (line_sem, part_access), so `xor eax,
# eax` for `xor ecx, ecx` passes with the two registers holding different dead values; the result and the defined
# flags agree, but AF, which xor leaves undefined, is a function of operands that differ (orig's entry eax, ours'
# entry ecx), and pushfd stores it (AUD9B_zero_xor_af). The maintainer's to rule: whether an undefined flag may depend
# on the operands' values when both operands are one register. AUD9B_zero_sub_af_control: `sub r, r`, which defines
# AF (0): safe.
for _n, _m in (('AUD9B_zero_xor_af', ('xor', '31')), ('AUD9B_zero_sub_af_control', ('sub', '29'))):
    _tail = [('pushfd', '9c'), ('pop dword ptr [0x600000]', '8f0500006000'), ('ret', 'c3')]
    CASES[_n] = _cs([(f'{_m[0]} eax, eax', _m[1] + 'c0')] + _tail, [(f'{_m[0]} ecx, ecx', _m[1] + 'c9')] + _tail)
    RET_LIVE[_n] = set()
# The loop rule (rs1's H1 `loop`; rs2: no case of its own once the implicit-read rule escapes loop's ecx first): its
# escape is redundant (the implicit-read rule's, at the offset, is the whole frame under ESCAPE_WHOLE too, and an
# address below the entry esp reaches no argument by C's object model), but its pop is not: the generic register
# write at _frame_insn's end is not reached for a jump, so without it the walk keeps the old frame address in ecx
# after loop counts it down. AUD9B_loop_pop_pin: G `push edx; mov ecx, esp; loop L; L: lea esp, [ecx]; pop edx; lea
# esp, [esp + 1]; ret` pops edx from one byte below where it pushed it (edx changed) and returns at its entry esp; F
# loads [ecx] into edx (orig) or eax (ours) before the call and stores it after. With the pop removed (rmut9's mutant
# 12, the escape kept) or the whole rule (13) the walk puts esp at the pushed slot and takes G to keep edx: safe.
# Rejected now (a pin; with only the escape removed, rs2's mutant 3, still rejected). AUD9B_loop_pop_control: two
# nops for the loop, four for the second lea: safe, and the same code.
_FLP = _cs([('mov edx, dword ptr [ecx]', '8b11'), ('call G (FUNCTION)', 'e8f9070000'),
            ('mov dword ptr [0x600000], edx', '891500006000'), ('ret', 'c3')],
           [('mov eax, dword ptr [ecx]', '8b01'), ('call G (FUNCTION)', 'e8f9070000'),
            ('mov dword ptr [0x600000], eax', 'a300006000'), ('ret', 'c3')])
for _n, _gl in (('AUD9B_loop_pop_pin', [(3, 'e200'), (5, '8d21'), (7, '5a'), (8, '8d642401')]),
                ('AUD9B_loop_pop_control', [(3, '90'), (4, '90'), (5, '8d21'), (7, '5a'), (8, '90'), (9, '90'),
                                            (10, '90'), (11, '90')])):
    CASES[_n] = _FLP
    CALLEE_CODE[_n] = _g([(0, '52'), (1, '89e1')] + _gl + [(12, 'c3')])
_A9 = ('AUD9B_bcd_daa_reorder', 'AUD9B_bcd_daa_renamed', 'AUD9B_bcd_aam_walk', 'AUD9B_bcd_aam_live_in',
       'AUD9B_bound_kept', 'AUD9B_zero_xor_af')
_A9C = ('AUD9B_bcd_daa_reorder_control', 'AUD9B_bcd_renamed_control', 'AUD9B_bcd_aam_walk_control',
        'AUD9B_bound_mov_control', 'AUD9B_zero_sub_af_control', 'AUD9B_loop_pop_control')
NO_RELOC |= set(_A9 + _A9C) - {'AUD9B_bcd_daa_reorder', 'AUD9B_bcd_daa_reorder_control'}
NO_RELOC |= {'AUD9B_bcd_live_in_control', 'AUD9B_loop_pop_pin'}
for _n in ('AUD9B_bcd_aam_walk', 'AUD9B_bcd_aam_walk_control', 'AUD9B_bcd_aam_live_in', 'AUD9B_bcd_live_in_control'):
    RET_LIVE[_n] = {'eax'}
RET_LIVE.update({'AUD9B_loop_pop_pin': set(), 'AUD9B_loop_pop_control': set()})
EXPECT.update({n: (False, None) for n in _A9})
EXPECT.update({n: (True, None) for n in _A9C})
EXPECT['AUD9B_bcd_live_in_control'] = (False, 'a call sees')
EXPECT['AUD9B_loop_pop_pin'] = (False, 'a call sees')
if _rs.DEAD_LEFT and _rs.TAINT_LOADS:
    # (unit rs6, TD) G's `pop edx` with esp lost loads from memory after its frame address escaped: FD (the summary
    # cell), left at its ret, so DEAD_LEFT rejects F's store of edx first; the loop mutant (the pop removed) keeps esp
    # and the slot, so the pin still catches it
    EXPECT['AUD9B_loop_pop_pin'] = (False, 'DEAD_LEFT')
# (unit rs3) the BCD and bound cases pass with the instruction table, AUD9B_zero_xor_af with the zero idiom's AF rule
# (check_texts), which FLAGS_STRICT gives: an expected failure with RELOCSAFE_FLAGS_LAX=1
if not _rs.FLAGS_STRICT:
    XFAIL.add('AUD9B_zero_xor_af')


# (unit rs3, 2026-12-31) The instruction table (relocsafe.py's TABLE_ROWS): decode() takes every register and memory
# operand from it, and an instruction in no form it lists is a barrier with unknown flow. The BCD and bound cases above
# pass with it. aud9b's untested list, each a pair the code before the table called safe though the two sides differ:
# arpl, lar and lsl keep their destination on a condition (an RPL already at least the source's; an invalid selector),
# lzcnt runs as bsr on a CPU without it (a zero source keeps the destination), and adox reads its destination, where
# capstone 5 has each write it without reading it: the same line after a renamed load passes (as AUD9B_bound_kept),
# but orig stores [ecx]'s bits where ours stores its entry eax's (RS3_arpl_kept, RS3_lar_kept, RS3_lsl_kept,
# RS3_lzcnt_kept, RS3_adox_reads); rdpmc writes eax and edx, which capstone 5 names rax and rdx, so the renaming took
# orig's eax for ours' edx across it (RS3_rdpmc_writes); lfs loads fs, which nothing modelled, so a load through fs
# moved past it (RS3_lfs_segment); `[si]` is a 16-bit address, which decode() took for [esi]: `mov byte ptr [si], 1`
# and a load of [esi + 0x10000] were disjoint, though with esi 0xffff0000 both are address 0 (RS3_si_alias). Each is
# rejected now: the instruction is on no row (U_table_off). Controls: RS3_mov_kept_control (a mov in arpl's place:
# safe) and RS3_si_esi_control (`[esi]` for `[si]`: safe, the two accesses disjoint).
for _n, _op, _st in (('RS3_arpl_kept', ('arpl ax, bx', '63d8'), ('mov word ptr [0x600000], ax', '66a300006000')),
                     ('RS3_lar_kept', ('lar eax, ebx', '0f02c3'), ('mov dword ptr [0x600000], eax', 'a300006000')),
                     ('RS3_lsl_kept', ('lsl eax, ebx', '0f03c3'), ('mov dword ptr [0x600000], eax', 'a300006000')),
                     ('RS3_lzcnt_kept', ('lzcnt eax, ebx', 'f30fbdc3'), ('mov dword ptr [0x600000], eax', 'a300006000')),
                     ('RS3_adox_reads', ('adox eax, ebx', 'f30f38f6c3'),
                      ('mov dword ptr [0x600000], eax', 'a300006000')),
                     ('RS3_mov_kept_control', ('mov eax, ebx', '89d8'), ('mov dword ptr [0x600000], eax', 'a300006000'))):
    CASES[_n] = _cs([('mov eax, dword ptr [ecx]', '8b01'), _op, _st, ('ret', 'c3')],
                    [('mov edx, dword ptr [ecx]', '8b11'), _op, _st, ('ret', 'c3')])
    RET_LIVE[_n] = set()
    NO_RELOC.add(_n)
CASES['RS3_rdpmc_writes'] = _cs([('mov eax, dword ptr [ecx]', '8b01'), ('rdpmc', '0f33'),
                                 ('mov dword ptr [0x600000], eax', 'a300006000'), ('ret', 'c3')],
                                [('mov edx, dword ptr [ecx]', '8b11'), ('rdpmc', '0f33'),
                                 ('mov dword ptr [0x600000], edx', '891500006000'), ('ret', 'c3')])
RET_LIVE['RS3_rdpmc_writes'] = set()
NO_RELOC.add('RS3_rdpmc_writes')
_FS0 = ('mov eax, dword ptr fs:[0]', '64a100000000')
CASES['RS3_lfs_segment'] = _cs([_FS0, ('lfs ecx, ptr [edx]', '0fb40a'), ('ret', 'c3')],
                               [('lfs ecx, ptr [edx]', '0fb40a'), _FS0, ('ret', 'c3')])
RET_LIVE['RS3_lfs_segment'] = {'eax', 'ecx'}
for _n, _st in (('RS3_si_alias', ('mov byte ptr [si], 1', '67c60401')),
                ('RS3_si_esi_control', ('mov byte ptr [esi], 1', 'c60601'))):
    _ld = ('mov eax, dword ptr [esi + 0x10000]', '8b8600000100')
    CASES[_n] = _cs([_st, _ld, ('ret', 'c3')], [_ld, _st, ('ret', 'c3')])
    RET_LIVE[_n] = {'eax'}
_RS3 = ('RS3_arpl_kept', 'RS3_lar_kept', 'RS3_lsl_kept', 'RS3_lzcnt_kept', 'RS3_adox_reads', 'RS3_rdpmc_writes',
        'RS3_lfs_segment', 'RS3_si_alias')
EXPECT.update({n: (False, None) for n in _RS3})
EXPECT.update({'RS3_mov_kept_control': (True, None), 'RS3_si_esi_control': (True, None)})


# (unit rs3) leave restores ebp in frame_walk itself: the ebp write the table gives leave must not forget it (before
# that fix five counted functions were lost, _ftol2's callers among them). RS3_leave_keeps_ebp_control: F keeps a
# value in ebp (orig) or esi (ours) across G = `push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp - 4], 0; leave;
# ret`, which keeps both: safe
CASES['RS3_leave_keeps_ebp_control'] = _cs(
    [('push ebp', '55'), ('mov ebp, dword ptr [ecx]', '8b29'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, ebp', '89e8'), ('pop ebp', '5d'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')])
CALLEE_CODE['RS3_leave_keeps_ebp_control'] = _g([(0, '55'), (1, '89e5'), (3, '83ec08'), (6, 'c745fc00000000'),
                                                 (13, 'c9'), (14, 'c3')])
NO_RELOC.add('RS3_leave_keeps_ebp_control')
RET_LIVE['RS3_leave_keeps_ebp_control'] = {'eax'}
EXPECT['RS3_leave_keeps_ebp_control'] = (True, None)

# (unit rs3) the zero idiom's AF (check_texts, FLAGS_STRICT): AUD9B_zero_xor_af passes. Its family: the same text on
# both sides over registers holding different values (RS3_zero_same_text: orig's eax holds [ecx], ours' its entry
# value, the load renamed into edx; `xor eax, eax` on both), and a byte register (RS3_zero_byte: `xor al, al` for `xor
# cl, cl`): each safe before, rejected now. RS3_zero_af_defined_control: an `add` defines AF before pushfd reads it:
# safe. (The other places where the two sides compute an instruction from operands not proven equal leave no flag
# undefined that is read: a compare swap needs every flag dead, verify_pattern's mov swap and a commutative pair
# exchanged need FL_UNDEF's flags dead (rs2's FA), the x87 swap's condition codes below.)
_ZT = [('pushfd', '9c'), ('pop dword ptr [0x600000]', '8f0500006000'), ('ret', 'c3')]
CASES['RS3_zero_same_text'] = _cs([('mov eax, dword ptr [ecx]', '8b01'), ('xor eax, eax', '31c0')] + _ZT,
                                  [('mov edx, dword ptr [ecx]', '8b11'), ('xor eax, eax', '31c0')] + _ZT)
CASES['RS3_zero_byte'] = _cs([('xor al, al', '30c0')] + _ZT, [('xor cl, cl', '30c9')] + _ZT)
CASES['RS3_zero_af_defined_control'] = _cs([('xor eax, eax', '31c0'), ('add ebx, 1', '83c301')] + _ZT,
                                           [('xor ecx, ecx', '31c9'), ('add ebx, 1', '83c301')] + _ZT)
for _n in ('RS3_zero_same_text', 'RS3_zero_byte', 'RS3_zero_af_defined_control'):
    RET_LIVE[_n] = set()
    NO_RELOC.add(_n)
EXPECT.update({'RS3_zero_same_text': (False, 'a zero idiom'), 'RS3_zero_byte': (False, 'a zero idiom'),
               'RS3_zero_af_defined_control': (True, None)})
if not _rs.FLAGS_STRICT:
    XFAIL |= {'RS3_zero_same_text', 'RS3_zero_byte'}


# (unit rs3) the x87 operand swap (verify_fld_pattern: `fld a; fmul b` for `fld b; fmul a`): the same product, but fld and
# fmul leave C0, C2 and C3 undefined, from operands in exchanged roles, which only the written assumption "x87 condition
# codes are read only through fnstsw after a compare" covered: now they must be dead after the pair (as at the end of an
# x87 block). RS3_fld_swap_fnstsw: fnstsw reads them right after the swap (safe before; rejected);
# RS3_fld_swap_compare_control: an fcomp rewrites them first (safe).
_FLD_A, _FLD_B = ('fld dword ptr [eax]', 'd900'), ('fld dword ptr [ecx]', 'd901')
_FMUL_A, _FMUL_B = ('fmul dword ptr [eax]', 'd808'), ('fmul dword ptr [ecx]', 'd809')
for _n, _mid in (('RS3_fld_swap_fnstsw', []), ('RS3_fld_swap_compare_control', [('fcomp dword ptr [edx]', 'd81a')])):
    _tl = _mid + [('fnstsw ax', 'dfe0'), ('fstp dword ptr [0x600000]', 'd91d00006000'), ('ret', 'c3')] if not _mid \
        else _mid + [('fnstsw ax', 'dfe0'), ('ret', 'c3')]
    CASES[_n] = _cs([_FLD_A, _FMUL_B] + _tl, [_FLD_B, _FMUL_A] + _tl)
    RET_LIVE[_n] = {'eax'}
    NO_RELOC.add(_n)
EXPECT.update({'RS3_fld_swap_fnstsw': (False, None), 'RS3_fld_swap_compare_control': (True, None)})


# (unit rs3, after the audit aud9b's note on XE's ret rule) DEAD_LEFT: G (`lea eax, [esp - 8]; ret`) hands back an
# address of its own dead frame, which is where F's next callee H (`push esi; push ebx; ...; pop ebx; pop esi; ret`)
# saves esi; F passes it to H, which stores 0 through its argument: orig's value in ebx survives, ours in esi is
# overwritten. Safe before (only C's object model excluded the dangling pointer: H's walk keeps esi); now G's
# FrameInfo.dead_left holds eax, and F's `push eax` reads it: rejected (RS3_dead_left_passed). Controls: G returns a
# global's address (RS3_dead_left_global_control) or F never reads eax after the call (RS3_dead_left_unread_control):
# safe.
_DL_H = [(0x40, '56'), (0x41, '53'), (0x42, '8b44240c'), (0x46, 'c70000000000'), (0x4c, '5b'), (0x4d, '5e'),
         (0x4e, 'c3')]
_DL_F = lambda r, ld, mv, pp: [(f'push {r}', pp[0]), (f'mov {r}, dword ptr [ecx]', ld), ('call G (FUNCTION)', 'e8f8070000'),
                               ('push eax', '50'), ('call H (FUNCTION)', 'e832080000'), ('add esp, 4', '83c404'),
                               (f'mov eax, {r}', mv), (f'pop {r}', pp[1]), ('ret', 'c3')]
for _n, _gc in (('RS3_dead_left_passed', [(0, '8d4424f8'), (4, 'c3')]),
                ('RS3_dead_left_global_control', [(0, 'b800016000'), (5, 'c3')])):
    CASES[_n] = _cs(_DL_F('ebx', '8b19', '89d8', ('53', '5b')), _DL_F('esi', '8b31', '89f0', ('56', '5e')))
    CALLEE_CODE[_n] = _g(_gc + _DL_H)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
CASES['RS3_dead_left_unread_control'] = _cs(
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')])
CALLEE_CODE['RS3_dead_left_unread_control'] = _g([(0, '8d4424f8'), (4, 'c3')])
NO_RELOC.add('RS3_dead_left_unread_control')
RET_LIVE['RS3_dead_left_unread_control'] = {'eax'}
# RS3_dead_left_callee_reads: the same G, then H2 (`push esi; push ebx; mov dword ptr [eax], 0; pop ebx; pop esi; ret`)
# takes it in eax and stores onto its own saved ebx (orig's register): the call reads it (H2's live-in eax)
CASES['RS3_dead_left_callee_reads'] = _cs(
    [('push ebx', '53'), ('mov ebx, dword ptr [ecx]', '8b19'), ('call G (FUNCTION)', 'e8f8070000'),
     ('call H (FUNCTION)', 'e833080000'), ('mov eax, ebx', '89d8'), ('pop ebx', '5b'), ('ret', 'c3')],
    [('push esi', '56'), ('mov esi, dword ptr [ecx]', '8b31'), ('call G (FUNCTION)', 'e8f8070000'),
     ('call H (FUNCTION)', 'e833080000'), ('mov eax, esi', '89f0'), ('pop esi', '5e'), ('ret', 'c3')])
CALLEE_CODE['RS3_dead_left_callee_reads'] = _g([(0, '8d4424f8'), (4, 'c3'), (0x40, '56'), (0x41, '53'),
                                                (0x42, 'c70000000000'), (0x48, '5b'), (0x49, '5e'), (0x4a, 'c3')])
NO_RELOC.add('RS3_dead_left_callee_reads')
RET_LIVE['RS3_dead_left_callee_reads'] = {'eax'}
# RS3_dead_left_ret_push: G (`lea eax, [esp]; ret`) hands back the address of its return address, dead after the ret,
# which F's `push ebx` right after the call reuses; F stores 0 through eax onto its own saved register: orig returns
# with ebx 0, ours with esi 0. (rs2's ret rule escapes the frame above the call, not a slot pushed after it)
_DL_RP = lambda r, ld, mv, pp: [('call G (FUNCTION)', 'e8fb070000'), (f'push {r}', pp[0]),
                                (f'mov {r}, dword ptr [ecx]', ld), ('mov dword ptr [eax], 0', 'c70000000000'),
                                (f'mov eax, {r}', mv), (f'pop {r}', pp[1]), ('ret', 'c3')]
CASES['RS3_dead_left_ret_push'] = _cs(_DL_RP('ebx', '8b19', '89d8', ('53', '5b')),
                                      _DL_RP('esi', '8b31', '89f0', ('56', '5e')))
CALLEE_CODE['RS3_dead_left_ret_push'] = _g([(0, '8d0424'), (3, 'c3')])
NO_RELOC.add('RS3_dead_left_ret_push')
RET_LIVE['RS3_dead_left_ret_push'] = {'eax'}
EXPECT['RS3_dead_left_ret_push'] = (False, 'DEAD_LEFT')
# RS3_dead_left_arg_cell: G (`lea eax, [esp - 0xc]; mov [esp + 4], eax; ret`) leaves the address in its argument
# cell; F, saving its register after the call, passes it from there to H, onto whose saved esi it points. A `mov`
# store of a frame address is one stored in memory, which the walk escapes but does not follow (only a push's
# value it keeps): C's object model excludes a dangling one (ASSUMES); DEAD_LEFT's argument cells are pushed values
_DL_AC = lambda r, ld, mv, pp: [('push 0', '6a00'), ('call G (FUNCTION)', 'e8f9070000'), (f'push {r}', pp[0]),
                                (f'mov {r}, dword ptr [ecx]', ld), ('mov eax, dword ptr [esp + 4]', '8b442404'),
                                ('push eax', '50'), ('call H (FUNCTION)', 'e82c080000'), ('add esp, 4', '83c404'),
                                (f'mov eax, {r}', mv), (f'pop {r}', pp[1]), ('add esp, 4', '83c404'), ('ret', 'c3')]
CASES['RS3_dead_left_arg_cell'] = _cs(_DL_AC('ebx', '8b19', '89d8', ('53', '5b')),
                                      _DL_AC('esi', '8b31', '89f0', ('56', '5e')))
CALLEE_CODE['RS3_dead_left_arg_cell'] = _g([(0, '8d4424f4'), (4, '89442404'), (8, 'c3')] + _DL_H)
# RS3_dead_left_wild: G (`lea eax, [esp - 8]; mov edx, esp; mov esp, edx; ret`) loads esp from a value, so its walk
# does not know esp after its ret (ret_n None), and returns as RS3_dead_left_passed's G
CASES['RS3_dead_left_wild'] = _cs(_DL_F('ebx', '8b19', '89d8', ('53', '5b')), _DL_F('esi', '8b31', '89f0', ('56', '5e')))
CALLEE_CODE['RS3_dead_left_wild'] = _g([(0, '8d4424f8'), (4, '89e2'), (6, '89d4'), (8, 'c3')] + _DL_H)
for _n in ('RS3_dead_left_arg_cell', 'RS3_dead_left_wild'):
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, 'DEAD_LEFT')
ASSUMES['RS3_dead_left_arg_cell'] = ("C's object model: no code uses an address of a dead frame a callee stored in "
                                     "memory (its argument cell)")
# RS3_dead_left_join: the same as RS3_dead_left_passed with a join before the push (`test ecx, ecx; je L1; mov eax,
# 0x600100; L1:`): one path brings G's dead address, the other a global's; the mark survives the join
_DL_J = lambda r, ld, mv, pp: [(f'push {r}', pp[0]), (f'mov {r}, dword ptr [ecx]', ld), ('call G (FUNCTION)', 'e8f8070000'),
                               ('test ecx, ecx', '85c9'), ('je L1', '7405'), ('mov eax, 0x600100', 'b800016000'),
                               ('push eax', '50'), ('call H (FUNCTION)', 'e829080000'), ('add esp, 4', '83c404'),
                               (f'mov eax, {r}', mv), (f'pop {r}', pp[1]), ('ret', 'c3')]
CASES['RS3_dead_left_join'] = _cs(_DL_J('ebx', '8b19', '89d8', ('53', '5b')), _DL_J('esi', '8b31', '89f0', ('56', '5e')))
CALLEE_CODE['RS3_dead_left_join'] = _g([(0, '8d4424f8'), (4, 'c3')] + _DL_H)
NO_RELOC.add('RS3_dead_left_join')
RET_LIVE['RS3_dead_left_join'] = {'eax'}
EXPECT['RS3_dead_left_join'] = (False, 'DEAD_LEFT')
EXPECT.update({'RS3_dead_left_passed': (False, 'DEAD_LEFT'), 'RS3_dead_left_global_control': (True, None),
               'RS3_dead_left_unread_control': (True, None), 'RS3_dead_left_callee_reads': (False, 'DEAD_LEFT')})
if not _rs.DEAD_LEFT:
    XFAIL |= {'RS3_dead_left_passed', 'RS3_dead_left_callee_reads', 'RS3_dead_left_join', 'RS3_dead_left_ret_push',
              'RS3_dead_left_wild'}
else:
    EXPECT['RS2_xe_ret_frame'] = (False, 'DEAD_LEFT')


# (unit aud11b, 2026-12-31: the audit of rs3's fixes on worker/rs3 499eeef9) Expected failures (XFAIL): pairs the check
# calls safe whose two sides differ, each with a control; and two pins for rules no case caught a mutant of.
# AUD11B_pushal_escape: pushal stores esp's value (its fifth slot) without naming esp, and Side._frame_escapes (the
# escape analysis of the function checked, which dependence's may_alias asks) reads the text: no escape. eax loads the
# stored esp from the pushal block, so `mov [eax], edx` and `mov [esp + 0x20], ecx` write the same cell (the 8 bytes
# below the entry esp the sub made); the two orders leave edx or ecx there, which eax returns. Control
# AUD11B_pushal_lea_control: the same address by `lea eax, [esp + 0x20]`: rejected.
_AP = lambda second: [('sub esp, 8', '83ec08'), ('pushal', '60'), second, ('mov dword ptr [esp + 0x20], ecx', '894c2420'),
                      ('mov dword ptr [eax], edx', '8910'), ('popal', '61'), ('mov eax, dword ptr [esp]', '8b0424'),
                      ('add esp, 8', '83c408'), ('ret', 'c3')]
for _n, _sec in (('AUD11B_pushal_escape', ('mov eax, dword ptr [esp + 0xc]', '8b44240c')),
                 ('AUD11B_pushal_lea_control', ('lea eax, [esp + 0x20]', '8d442420'))):
    _o = _AP(_sec)
    CASES[_n] = _cs(_o, [_o[k] for k in (0, 1, 2, 4, 3, 5, 6, 7, 8)])
# AUD11B_sp_part_escape: SUB16's family in the same text analysis: `mov ax, sp` copies esp's low half (\besp\b does not
# match `sp`). With an argument pointer whose upper half is esp's (any pointer into the same 64 KiB of the stack), eax
# is esp, and `mov [esp + 8], ecx` / `mov [eax + 8], edx` write the same argument cell, read back into eax. Control
# AUD11B_sp_esp_control: `mov eax, esp`: rejected. (frame_walk has SUB16's rule; the function checked's own escape
# analysis does not)
_SP = lambda second: [('mov eax, dword ptr [esp + 4]', '8b442404'), second, ('mov dword ptr [esp + 8], ecx', '894c2408'),
                      ('mov dword ptr [eax + 8], edx', '895008'), ('mov eax, dword ptr [esp + 8]', '8b442408'),
                      ('ret', 'c3')]
for _n, _sec in (('AUD11B_sp_part_escape', ('mov ax, sp', '6689e0')), ('AUD11B_sp_esp_control', ('mov eax, esp', '89e0'))):
    _o = _SP(_sec)
    CASES[_n] = _cs(_o, [_o[k] for k in (0, 1, 3, 2, 4, 5)])
    RET_LIVE[_n] = {'eax'}
# AUD11B_dead_left_wild_ret_slot: RS3_dead_left_ret_push with a G that loads esp from a value (`lea eax, [esp]; mov
# edx, esp; mov esp, edx; ret`): its exit is wild, so DEAD_LEFT's threshold is 0, below the entry esp only, and eax
# (offset 0, its return address's slot, which F's push right after the call reuses) is not marked; F stores through it
# onto its own save. With G `lea eax, [esp]; ret` (RS3_dead_left_ret_push itself) rejected. The caller's esp after the
# call, which F's walk infers from its own rets, bounds G's dead addresses here (offset < 4), not the entry esp; rs3's
# docstring names that rule as a precision gain only (__SEH_prolog's callers).
CASES['AUD11B_dead_left_wild_ret_slot'] = CASES['RS3_dead_left_ret_push']
CALLEE_CODE['AUD11B_dead_left_wild_ret_slot'] = _g([(0, '8d0424'), (3, '89e2'), (5, '89d4'), (7, 'c3')])
# AUD11B_dead_left_failed_walk: a direct callee outside any cycle whose own frame walk fails (pushal: _frame_insn knows
# no pushal) has FrameInfo.dead_left empty, so its caller marks nothing: G (`pushal; popal; lea eax, [esp - 0xc];
# ret`) hands back where H (`push ecx; push edx; mov eax, [esp + 0xc]; mov dword ptr [eax], 0; pop edx; pop ecx; ret`)
# saves edx; F passes it to H, which stores 0 there: orig's value in ecx survives, ours in edx is 0. The docstring's
# assumptions say this is checked for any direct callee outside a cycle; it is not where the callee's walk fails (an
# indirect jump, a pushal, an instruction off the table, 40000 steps: the same as an indirect callee's).
# Controls: AUD11B_dead_left_walked_control (G with two nops for pushal, popal: rejected, DEAD_LEFT) and
# AUD11B_dead_left_failed_global_control (the failing G hands back a global's address: safe).
_FW = lambda r, ld, mv: [('call G (FUNCTION)', 'e8fb070000'), (f'mov {r}, dword ptr [esi]', ld), ('push eax', '50'),
                         ('call H (FUNCTION)', 'e833080000'), ('add esp, 4', '83c404'), (f'mov eax, {r}', mv),
                         ('ret', 'c3')]
_FWH = [(0x40, '51'), (0x41, '52'), (0x42, '8b44240c'), (0x46, 'c70000000000'), (0x4c, '5a'), (0x4d, '59'), (0x4e, 'c3')]
for _n, _gc in (('AUD11B_dead_left_failed_walk', [(0, '60'), (1, '61'), (2, '8d4424f4'), (6, 'c3')]),
                ('AUD11B_dead_left_walked_control', [(0, '90'), (1, '90'), (2, '8d4424f4'), (6, 'c3')]),
                ('AUD11B_dead_left_failed_global_control', [(0, '60'), (1, '61'), (2, 'b800016000'), (7, 'c3')])):
    CASES[_n] = _cs(_FW('ecx', '8b0e', '89c8'), _FW('edx', '8b16', '89d0'))
    CALLEE_CODE[_n] = _g(_gc + _FWH)
# AUD11B_dead_left_two_levels: the same through two levels, DEAD_LEFT's own rule making the walk fail: G (`call G2;
# test eax, eax; ret`) reads the mark G2 (`lea eax, [esp - 8]; ret`) leaves in eax, so G's walk fails (dead_read),
# and a failed walk's FrameInfo has no dead_left: F (AUD11B_dead_left_failed_walk's) passes the address on to H.
# Control AUD11B_dead_left_two_levels_control: G (`call G2; ret`) only hands it on: rejected (DEAD_LEFT).
for _n, _gc in (('AUD11B_dead_left_two_levels', [(0, 'e81b000000'), (5, '85c0'), (7, 'c3')]),
                ('AUD11B_dead_left_two_levels_control', [(0, 'e81b000000'), (5, 'c3')])):
    CASES[_n] = _cs(_FW('ecx', '8b0e', '89c8'), _FW('edx', '8b16', '89d0'))
    CALLEE_CODE[_n] = _g(_gc + [(0x20, '8d4424f8'), (0x24, 'c3')] + _FWH)
# AUD11B_dead_left_derived: DEAD_LEFT follows an address of the callee's frame only while the walk knows its offset
# (mov, lea, add or sub of an immediate, xchg); any other write of it (inc, dec, or, and, neg: H1's derived write)
# drops the value from the walk's registers, escaping the callee's frame but marking nothing at its ret. G (`lea eax,
# [esp - 0xc]; inc eax; dec eax; ret`) hands back where H (_DL_H) saves esi, as `lea eax, [esp - 0xc]; ret` does
# (AUD11B_dead_left_lea_control: rejected, DEAD_LEFT); F (after the call: `push r; mov r, [ecx]; push eax; call H`)
# passes it to H, which stores 0 there: orig's ebx survives, ours in esi is 0. The docstring's assumptions say an
# address of its dead frame a direct callee leaves in a register is checked.
_DD = lambda r, ld, mv, pp: [('call G (FUNCTION)', 'e8fb070000'), (f'push {r}', pp[0]), (f'mov {r}, dword ptr [ecx]', ld),
                             ('push eax', '50'), ('call H (FUNCTION)', 'e832080000'), ('add esp, 4', '83c404'),
                             (f'mov eax, {r}', mv), (f'pop {r}', pp[1]), ('ret', 'c3')]
for _n, _gc in (('AUD11B_dead_left_derived', [(0, '8d4424f4'), (4, '40'), (5, '48'), (6, 'c3')]),
                ('AUD11B_dead_left_lea_control', [(0, '8d4424f4'), (4, 'c3')])):
    CASES[_n] = _cs(_DD('ebx', '8b19', '89d8', ('53', '5b')), _DD('esi', '8b31', '89f0', ('56', '5e')))
    CALLEE_CODE[_n] = _g(_gc + _DL_H)
# AUD11B_x87_undef_cc: XS's family in x87_block_same. Two x87 load-store pairs exchanged between `fcom [ecx]` and
# `fnstsw ax; test ah, 0x41; jne`: X87.step keeps the compare's condition codes through fld and fstp, but the SDM
# leaves C0, C2 and C3 undefined after them, which is the reading rs3's XS takes for verify_fld_pattern's swap (fld and
# fmul there); read so, the last line before fnstsw (a store of a different value in each order) sets them. Read as
# the hardware and MSVC do (`fcomp; fld; fnstsw ax; test ah, 1`: 55 such fnstsw in each image), the pair is the same,
# and XS's rule is not needed: the maintainer's to rule; the two rules must read alike. Control
# AUD11B_x87_compare_after_control: a compare after the exchanged pairs: safe.
_XA = [('fld dword ptr [0x600000]', 'd90500006000'), ('fstp dword ptr [0x600010]', 'd91d10006000')]
_XB = [('fld dword ptr [0x600004]', 'd90504006000'), ('fstp dword ptr [0x600014]', 'd91d14006000')]
_XT = [('fnstsw ax', 'dfe0'), ('test ah, 0x41', 'f6c441'), ('jne L', '7506'), ('mov eax, 1', 'b801000000'), ('ret', 'c3'),
       ('xor eax, eax', '31c0'), ('ret', 'c3')]
for _n, _mid in (('AUD11B_x87_undef_cc', []), ('AUD11B_x87_compare_after_control', [('fcom dword ptr [edx]', 'd812')])):
    CASES[_n] = _cs([('fcom dword ptr [ecx]', 'd811')] + _XA + _XB + _mid + _XT,
                    [('fcom dword ptr [ecx]', 'd811')] + _XB + _XA + _mid + _XT)
    RET_LIVE[_n] = {'eax'}
# AUD11B_x87_fsin_c2: the same block check where no reading of "undefined" is needed: fsin defines C2 (the SDM: 1 if
# its operand is out of range, |x| >= 2^63, else 0), which X87.step does not model (X87_UNARY's lines keep the
# condition codes). `fld a; fsin` and `fld b; fsin` exchanged after `fcom [ecx]`, then `fnstsw ax` (before `faddp`
# sums them, the same either way) and `test ah, 4`: orig reads C2 of fsin(b), ours of fsin(a). Only the written
# assumption "the condition codes are read only through fnstsw after a compare" covers it, which XS took as
# unenforced. Control AUD11B_x87_fsin_compare_control: the sum stored and a compare before fnstsw: safe.
_FA_ = [('fld dword ptr [0x600000]', 'd90500006000'), ('fsin', 'd9fe')]
_FB_ = [('fld dword ptr [0x600004]', 'd90504006000'), ('fsin', 'd9fe')]
_FS = [('faddp st(1)', 'dec1'), ('fstp dword ptr [0x600010]', 'd91d10006000')]
_FT = [('test ah, 4', 'f6c404'), ('jne L', '7506'), ('mov eax, 1', 'b801000000'), ('ret', 'c3'), ('xor eax, eax', '31c0'),
       ('ret', 'c3')]
for _n, _tail in (('AUD11B_x87_fsin_c2', [('fnstsw ax', 'dfe0')] + _FS + _FT),
                  ('AUD11B_x87_fsin_compare_control', _FS + [('fcom dword ptr [edx]', 'd812'), ('fnstsw ax', 'dfe0')] + _FT)):
    CASES[_n] = _cs([('fcom dword ptr [ecx]', 'd811')] + _FA_ + _FB_ + _tail,
                    [('fcom dword ptr [ecx]', 'd811')] + _FB_ + _FA_ + _tail)
    RET_LIVE[_n] = {'eax'}
# Pins. AUD11B_xe_ret_rule_pin: unit rs2's ret rule (XE: an address at or above the entry esp left in a register at a
# ret escapes the arguments) was pinned by no case (RS3_xe_ret_frame_live's `lea` escapes at the offset itself: the
# mutant with the rule off passed every case): G (`pop ecx; mov eax, esp; push ecx; ret`) hands back F's save slot by a
# copy of esp. AUD11B_dead_left_arg_push: DEAD_LEFT's argument cells (a pushed address of the callee's dead frame in
# its argument cell at a ret: the caller's walk fails) were pinned by no case: G (`lea eax, [esp - 0xc]; pop ecx; pop
# edx; push eax; push ecx; ret`) puts it there by a push, which RS3_dead_left_arg_cell's F passes to H (with a `mov`
# store it is RS3_dead_left_arg_cell, ASSUMES).
CASES['AUD11B_xe_ret_rule_pin'] = CASES['RS3_xe_ret_frame_live']
CALLEE_CODE['AUD11B_xe_ret_rule_pin'] = _g([(0, '59'), (1, '89e0'), (3, '51'), (4, 'c3')])
CASES['AUD11B_dead_left_arg_push'] = CASES['RS3_dead_left_arg_cell']
CALLEE_CODE['AUD11B_dead_left_arg_push'] = _g([(0, '8d4424f4'), (4, '59'), (5, '5a'), (6, '50'), (7, '51'), (8, 'c3')]
                                              + _DL_H)
_A11 = ('AUD11B_pushal_escape', 'AUD11B_sp_part_escape', 'AUD11B_dead_left_wild_ret_slot',
        'AUD11B_dead_left_failed_walk', 'AUD11B_dead_left_two_levels', 'AUD11B_dead_left_derived',
        'AUD11B_x87_undef_cc', 'AUD11B_x87_fsin_c2')
NO_RELOC |= {'AUD11B_dead_left_wild_ret_slot', 'AUD11B_dead_left_failed_walk', 'AUD11B_dead_left_walked_control',
             'AUD11B_dead_left_failed_global_control', 'AUD11B_xe_ret_rule_pin', 'AUD11B_dead_left_arg_push',
             'AUD11B_dead_left_derived', 'AUD11B_dead_left_lea_control', 'AUD11B_dead_left_two_levels',
             'AUD11B_dead_left_two_levels_control'}
RET_LIVE.update({n: {'eax'} for n in ('AUD11B_dead_left_wild_ret_slot', 'AUD11B_dead_left_failed_walk',
                                      'AUD11B_dead_left_walked_control', 'AUD11B_dead_left_failed_global_control',
                                      'AUD11B_xe_ret_rule_pin', 'AUD11B_dead_left_arg_push',
                                      'AUD11B_dead_left_derived', 'AUD11B_dead_left_lea_control',
                                      'AUD11B_dead_left_two_levels', 'AUD11B_dead_left_two_levels_control')})
EXPECT.update({n: (False, None) for n in _A11})
EXPECT.update({'AUD11B_pushal_lea_control': (False, 'change order'), 'AUD11B_sp_esp_control': (False, 'change order'),
               'AUD11B_dead_left_walked_control': (False, 'DEAD_LEFT'),
               'AUD11B_dead_left_failed_global_control': (True, None),
               'AUD11B_x87_compare_after_control': (True, None),
               'AUD11B_x87_fsin_compare_control': (True, None),
               'AUD11B_xe_ret_rule_pin': (False, "orig's ebx is not in our esi"),
               'AUD11B_dead_left_arg_push': (False, 'DEAD_LEFT'), 'AUD11B_dead_left_lea_control': (False, 'DEAD_LEFT'),
               'AUD11B_dead_left_two_levels_control': (False, 'DEAD_LEFT')})
XFAIL |= set(_A11)
if not _rs.DEAD_LEFT:
    XFAIL |= {'AUD11B_dead_left_walked_control', 'AUD11B_dead_left_arg_push', 'AUD11B_dead_left_lea_control',
              'AUD11B_dead_left_two_levels_control'}


# (unit rs4, 2026-12-31: aud11b's holes closed) Side._frame_escapes reads the table's operands (decode()'s xops, ximp,
# spval), by register family: AUD11B_pushal_escape and AUD11B_sp_part_escape pass. RS4_enter_escape: an instruction off
# the table may read esp without naming it: `enter 0, 0` sets ebp to esp after its push (ebp no frame pointer: the
# prologue is not `push ebp; mov ebp, esp`), so `mov [esp], ecx` and `mov [ebp], edx` write the same cell, read back
# into eax; the text names no esp (safe before). Now any line off the table, or not decodable, escapes.
_EN = [('enter 0, 0', 'c8000000'), ('mov dword ptr [esp], ecx', '890c24'), ('mov dword ptr [ebp], edx', '895500'),
       ('mov eax, dword ptr [esp]', '8b0424'), ('leave', 'c9'), ('ret', 'c3')]
CASES['RS4_enter_escape'] = _cs(_EN, [_EN[k] for k in (0, 2, 1, 3, 4, 5)])
RET_LIVE['RS4_enter_escape'] = {'eax'}
EXPECT['RS4_enter_escape'] = (False, None)
XFAIL.discard('AUD11B_pushal_escape')
XFAIL.discard('AUD11B_sp_part_escape')
EXPECT['AUD11B_pushal_escape'] = (False, 'change order')
EXPECT['AUD11B_sp_part_escape'] = (False, 'change order')
# DEAD_LEFT's family (unit rs4): the wild threshold by the caller's esp after the call (dead_wild); a callee whose walk
# fails, by callee_dead_regs (the registers it may write, where its code reads esp as a value or a callee of it may
# leave one); a use of a mark that may reach memory fails the walk, a value read does not, so a callee that tests the
# mark passes it on (AUD11B_dead_left_two_levels); a frame address the walk drops (inc, dec, a join, a call) is FD,
# which a ret marks (AUD11B_dead_left_derived). Four expected failures pass.
for _n in ('AUD11B_dead_left_wild_ret_slot', 'AUD11B_dead_left_failed_walk', 'AUD11B_dead_left_two_levels',
           'AUD11B_dead_left_derived'):
    XFAIL.discard(_n)
    EXPECT[_n] = (False, 'DEAD_LEFT')
# AUD11B_dead_left_failed_global_control's G (`pushal; popal; mov eax, 0x600100; ret`) reads esp as a value (pushal
# stores it), and callee_dead_regs does not follow what it stores: every register popal writes may hold a dead-frame
# address, so F's `mov ecx, [esi]` is refused (a precision the scan gives up, not a hole). RS4_dead_left_failed_noaddr
# is the control the scan proves: G's walk fails at popfd (a barrier frame_walk does not model) and no line of it reads
# esp as a value: safe.
if _rs.DEAD_FAILED:
    EXPECT['AUD11B_dead_left_failed_global_control'] = (False, 'DEAD_LEFT')
else:
    # RELOCSAFE_NO_DEAD_FAILED=1 (on by default since decision 161, unit rs5): a failed walk's callee leaves no mark,
    # as before, so AUD11B_dead_left_failed_walk is an expected failure again and aud11b's control is safe
    XFAIL.add('AUD11B_dead_left_failed_walk')
CASES['RS4_dead_left_failed_noaddr'] = CASES['AUD11B_dead_left_failed_walk']
CALLEE_CODE['RS4_dead_left_failed_noaddr'] = _g([(0, '9c'), (1, '9d'), (2, 'b800016000'), (7, 'c3')] + _FWH)
NO_RELOC.add('RS4_dead_left_failed_noaddr')
RET_LIVE['RS4_dead_left_failed_noaddr'] = {'eax'}
EXPECT['RS4_dead_left_failed_noaddr'] = (True, None)
# Four old cases whose callees have no code (an unknown callee: it may now leave a dead-frame address in any register,
# so DEAD_LEFT refuses the first use of one) get a `ret` there (STUB_CALLEES): each still shows its own rule.
STUB_CALLEES |= {'rename', 'stack_slots', 'push_past_load', 'x87_equality_ordered'}
if not _rs.DEAD_LEFT:
    for _n in ('AUD11B_dead_left_wild_ret_slot', 'AUD11B_dead_left_failed_walk', 'AUD11B_dead_left_two_levels',
               'AUD11B_dead_left_derived') + (('AUD11B_dead_left_failed_global_control',) if _rs.DEAD_FAILED else ()):
        XFAIL.add(_n)
# The x87 condition codes (unit rs4): C0, C2 and C3 by the table's cc code (the SDM's "FPU Flags Affected"), read
# strictly: an instruction that leaves them undefined, or defines them from its operands (fsin's C2), sets them to a
# function of itself, its operands and the word before (X87.step). AUD11B_x87_undef_cc and AUD11B_x87_fsin_c2 pass.
# T_fnstsw_cc (round 3: an fld moved past fnstsw, whose reader tests C3 and C2) is rejected now: the fld leaves them
# undefined. RS4_x87_msvc_idiom, the control of the strict reading: MSVC's `fcomp; fld; fnstsw ax; test ah, 1` (55 such
# fnstsw in each image) after two exchanged load-store pairs: the fld is the last line before fnstsw in both orders,
# after the same compare, so its C0 is the same function of the same operands: safe.
for _n in ('AUD11B_x87_undef_cc', 'AUD11B_x87_fsin_c2'):
    XFAIL.discard(_n)
    EXPECT[_n] = (False, 'the status word fnstsw reads')
EXPECT['T_fnstsw_cc'] = (False, 'the status word fnstsw reads')
_MI = [('fcomp dword ptr [edx]', 'd81a'), ('fld dword ptr [0x600008]', 'd90508006000'), ('fnstsw ax', 'dfe0'),
       ('test ah, 1', 'f6c401'), ('jne L', '7503'), ('fstp dword ptr [esi]', 'd91e'), ('ret', 'c3'),
       ('fstp dword ptr [edi]', 'd91f'), ('ret', 'c3')]
# ((unit rs15) the jne's bytes jump to L, the second fstp: before, 7507 jumped past the listing's end, which the end
# checks never read while Side.dead_after took the line after a jump for its successor, the audit aud20b's X)
CASES['RS4_x87_msvc_idiom'] = _cs([('fld dword ptr [ecx]', 'd901')] + _XA + _XB + _MI,
                                  [('fld dword ptr [ecx]', 'd901')] + _XB + _XA + _MI)
EXPECT['RS4_x87_msvc_idiom'] = (True, None)
# RS4_x87_block_ret: two load-store pairs exchanged, then the function's ret: under the strict reading each fld and fstp
# leaves C0..C3 undefined, so the two orders end with different condition codes, which the ret ends (FSW_KILLS): safe.
# (The block-end check followed the code after its last line, here none, so it took them for read: MeshGeom::RayCast.)
CASES['RS4_x87_block_ret'] = _cs(_XA + _XB + [('ret', 'c3')], _XB + _XA + [('ret', 'c3')])
EXPECT['RS4_x87_block_ret'] = (True, None)
# Pins (unit rs4) for rules of the above no case reached. RS4_dead_left_join_fd: G (`test ecx, ecx; je L; lea eax,
# [esp - 0xc]; L: ret`) leaves its frame's address in eax on one path into the join, which the walk drops: FD, which
# the ret marks (rejected, DEAD_LEFT; safe before). RS4_dead_left_call_fd: G (`mov eax, esp; call K; ret`), K
# (`test ecx, ecx; je L; mov eax, 0; L: ret`: it keeps eax on one path, so neither preserves nor must write it)
# may leave G's frame address in eax: FD after the call, marked at G's ret (rejected; safe before: dropped there).
# (Unit rs5: `mov eax, esp` for rs4's `lea eax, [esp - 0xc]`, which escapes the frame, and `mov eax, 0` for its `xor
# eax, eax`, which reads eax by the table: either gives K a frame address, so decision 163's CD made eax FD there
# anyway and the case no longer pinned DEAD_KEPT's rule. eax holds the address of G's return address's slot.)
# RS4_x87_fnstcw_undef: fnstcw moved past fnstsw after a compare: the SDM leaves C0..C3 undefined after fnstcw, so
# the status word fnstsw reads differs; fnstcw writes the status word now (its row's cc=u), so the two conflict and
# the x87 block check refuses (fnstcw is not modelled there): rejected (safe before: no resource in common).
for _n, _gc in (('RS4_dead_left_join_fd', [(0, '85c9'), (2, '7404'), (4, '8d4424f4'), (8, 'c3')]),
                ('RS4_dead_left_call_fd', [(0, '89e0'), (2, 'e819000000'), (7, 'c3'), (0x20, '85c9'), (0x22, '7405'),
                                           (0x24, 'b800000000'), (0x29, 'c3')])):
    CASES[_n] = CASES['AUD11B_dead_left_derived']
    CALLEE_CODE[_n] = _g(_gc + _DL_H)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, 'DEAD_LEFT')
    if not _rs.DEAD_LEFT:
        XFAIL.add(_n)
if not _rs.DEAD_KEPT:
    XFAIL.add('RS4_dead_left_call_fd')  # RELOCSAFE_NO_DEAD_KEPT=1 (on by default since decision 161, unit rs5)
_FC = [('fcom dword ptr [ecx]', 'd811'), ('fnstcw word ptr [esp + 4]', 'd97c2404'), ('fnstsw ax', 'dfe0')]
CASES['RS4_x87_fnstcw_undef'] = _cs(_FC + _XT, [_FC[0], _FC[2], _FC[1]] + _XT)
RET_LIVE['RS4_x87_fnstcw_undef'] = {'eax'}
EXPECT['RS4_x87_fnstcw_undef'] = (False, None)
# RS4_dead_left_pending_strict: G loads esp from a value (`lea ebx, [esp - 0xc]; mov eax, esp; mov esp, eax; ret`), and
# F's esp after the call is not known (an indirect call follows, whose effect on esp is not known either: _infer_esp
# gives none), so the last, strict pass takes G's dead_wild ebx as dead; F pushes it for H (_FWH), which stores 0 onto
# its own save of edx: rejected (DEAD_LEFT; unit rs5: the call reached H's entry - 1 before, whose bytes decode to
# nothing H holds, which since decision 161 failed the first pass on DEAD_UNREAD's marks and hid this rule).
# RS4_dead_left_stored: F stores G's mark (`lea eax, [esp - 8]; ret`) in a
# global, which H (`push ecx; push edx; mov eax, [0x600100]; mov dword ptr [eax], 0; pop edx; pop ecx; ret`) loads and
# stores through onto its save of edx: a store of a mark fails F's walk (rejected; safe before).
_PS = lambda r, ld, mv: [('call G (FUNCTION)', 'e8fb070000'), ('call dword ptr [0x600000]', 'ff1500006000'),
                         (f'mov {r}, dword ptr [esi]', ld), ('push ebx', '53'), ('call H (FUNCTION)', 'e82d080000'),
                         ('add esp, 4', '83c404'), (f'mov eax, {r}', mv), ('ret', 'c3')]
CASES['RS4_dead_left_pending_strict'] = _cs(_PS('ecx', '8b0e', '89c8'), _PS('edx', '8b16', '89d0'))
CALLEE_CODE['RS4_dead_left_pending_strict'] = _g([(0, '8d5c24f4'), (4, '89e0'), (6, '89c4'), (8, 'c3')] + _FWH)
_ST = lambda r, ld, mv: [('call G (FUNCTION)', 'e8fb070000'), (f'mov {r}, dword ptr [esi]', ld),
                         ('mov dword ptr [0x600100], eax', 'a300016000'), ('call H (FUNCTION)', 'e82f080000'),
                         (f'mov eax, {r}', mv), ('ret', 'c3')]
CASES['RS4_dead_left_stored'] = _cs(_ST('ecx', '8b0e', '89c8'), _ST('edx', '8b16', '89d0'))
CALLEE_CODE['RS4_dead_left_stored'] = _g([(0, '8d4424f8'), (4, 'c3'), (0x40, '51'), (0x41, '52'), (0x42, 'a100016000'),
                                          (0x47, 'c70000000000'), (0x4d, '5a'), (0x4e, '59'), (0x4f, 'c3')])
for _n in ('RS4_dead_left_pending_strict', 'RS4_dead_left_stored'):
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, 'DEAD_LEFT')
    if not _rs.DEAD_LEFT:
        XFAIL.add(_n)
# RS4_dead_unread_indirect: what DEAD_UNREAD checks (the assumption before). F calls through a pointer, then passes eax to H
# (_FWH), which stores through its argument: an indirect callee that returned an address of its own dead frame (where
# H saves edx) would make the two sides differ. Since decision 161 (unit rs5: on by default) eax, ecx and edx after the
# call are marks: rejected (DEAD_LEFT), and `rename`, whose indirect call's result is used the same way, is rejected so
# first. With RELOCSAFE_NO_DEAD_UNREAD=1 the check takes an indirect callee, and a cycle member, as leaving none, as
# before (an expected failure: the assumption it rested on is no longer written).
_IU = lambda r, ld, mv: [('call dword ptr [0x600000]', 'ff1500006000'), (f'mov {r}, dword ptr [esi]', ld), ('push eax', '50'),
                         ('call H (FUNCTION)', 'e832080000'), ('add esp, 4', '83c404'), (f'mov eax, {r}', mv), ('ret', 'c3')]
CASES['RS4_dead_unread_indirect'] = _cs(_IU('ecx', '8b0e', '89c8'), _IU('edx', '8b16', '89d0'))
CALLEE_CODE['RS4_dead_unread_indirect'] = _g(_FWH)
NO_RELOC.add('RS4_dead_unread_indirect')
RET_LIVE['RS4_dead_unread_indirect'] = {'eax'}
EXPECT['RS4_dead_unread_indirect'] = (False, 'DEAD_LEFT')
if _rs.DEAD_UNREAD and _rs.DEAD_LEFT:
    EXPECT['rename'] = (False, 'DEAD_LEFT')
else:
    XFAIL.add('RS4_dead_unread_indirect')  # RELOCSAFE_NO_DEAD_UNREAD=1 (or RELOCSAFE_NO_DEAD_LEFT=1)
# A side whose own frame walk fails (unit rs4): dead_left_reject took any call whose callee may leave a mark as a use of
# it; now only where the register it leaves may be read before a whole write of it, on a path after the call
# (mark_used_after, one register at a time, a callee's reads by its callee_live_in). F's walk fails at popfd (a barrier
# it does not model); G (`lea eax, [esp - 0xc]; ret`) leaves a mark in eax. RS4_dead_left_failed_side_used: F pushes
# eax for H (_FWH), which stores through it onto its save of edx: rejected (DEAD_LEFT). RS4_dead_left_failed_side_unused:
# F writes eax (`mov eax, ecx`) before any read of it: safe (rejected before, as TerrainCharacter::ProcessFrame was).
_FU = lambda r, ld, mv: [('pushfd', '9c'), ('popfd', '9d'), ('call G (FUNCTION)', 'e8f9070000'),
                         (f'mov {r}, dword ptr [esi]', ld), ('push eax', '50'), ('call H (FUNCTION)', 'e831080000'),
                         ('add esp, 4', '83c404'), (f'mov eax, {r}', mv), ('ret', 'c3')]
_FN = lambda r, ld, mv: [('pushfd', '9c'), ('popfd', '9d'), ('call G (FUNCTION)', 'e8f9070000'),
                         (f'mov {r}, dword ptr [esi]', ld), (f'mov eax, {r}', mv), ('ret', 'c3')]
CASES['RS4_dead_left_failed_side_used'] = _cs(_FU('ecx', '8b0e', '89c8'), _FU('edx', '8b16', '89d0'))
CASES['RS4_dead_left_failed_side_unused'] = _cs(_FN('ecx', '8b0e', '89c8'), _FN('edx', '8b16', '89d0'))
for _n, _e in (('RS4_dead_left_failed_side_used', (False, 'DEAD_LEFT')), ('RS4_dead_left_failed_side_unused', (True, None))):
    CALLEE_CODE[_n] = _g([(0, '8d4424f4'), (4, 'c3')] + _FWH)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = _e
if not _rs.DEAD_LEFT:
    XFAIL.add('RS4_dead_left_failed_side_used')

def run(case, stub_callees=False, ret_live=None, callee_code=None, iat=None, funcs=None):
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
        # (unit rs11, after the audit aud17b's A) the cases are listings cut from functions: the byte after each is a
        # trap (int3, as after GameSystem::ExitGame's `call exit`) unless the case gives it, so a fall past the end is
        # well formed (listing_why: fall_to) and check() takes it for a path not known, as before
        last = max((a for a, _, b in side if a is not None and b), default=None)
        if last is not None:
            mem.setdefault(last + len(mem[last]), b"\xcc")
        reads.append(_rd(lambda a, n, mem=mem: (mem[a] + bytes(16))[:n]))
        reads[-1].iat = iat  # (unit rs5) the import table, [lo, hi) (relocsafe.import_slots); None: none
        reads[-1].funcs = funcs[n] if funcs else None  # (unit rs12) reccmp's pairing (relocsafe.fn_pair); None: none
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


def order_cases():
    """(unit rs1, round 10's CY) RS1_cycle_order: A (`push 0; call B; add esp, 4; ret`) and B (`push ebx; push 0;
    call A; add esp, 4; pop ebx; ret`) call each other. Before, finfo put its placeholder on the member a walk entered
    first: asked after A, B's call of A was the placeholder (its pop not known, so B's saved ebx slot may be
    clobbered: B keeps nothing); asked first, A's own walk stood there (it pops nothing, `add esp, 4` bounds what it
    reads: B keeps ebx). With ORDER_FREE each walk takes a call into its own cycle as unknown: B keeps nothing in
    either order. An expected failure with RELOCSAFE_ORDER_DEPENDENT=1."""
    import relocsafe
    code = {0x401000: '6a00e8f900000083c404c3', 0x401100: '536a00e8f8feffff83c4045bc3'}
    mem = {a + i: b for a, h in code.items() for i, b in enumerate(bytes.fromhex(h))}

    def image():
        return _rd(lambda a, n: bytes(mem.get(a + i, 0) for i in range(n)))

    def facts(order):
        read = image()  # a new image: no entry of the other order's walks
        got = {a: relocsafe.finfo(read, a) for a in order}
        return {a: (fi.ok, sorted(fi.preserved), fi.params, fi.ret_n) for a, fi in got.items()}
    one, two = facts((0x401000, 0x401100)), facts((0x401100, 0x401000))
    return [('RS1_cycle_order', lambda: one == two,
             f"B asked after A: {one[0x401100]}, B asked first: {two[0x401100]}")] + memo_order_cases()


def memo_order_cases():
    """(unit aud8b) CY's depth-keyed memos, which no case pinned (a mutant that keys either by function alone passed
    every case): a chain A -> B -> C -> D -> E (`call next; ret`, E `mov eax, ecx; ret`). Asked from A, D's call of E
    is three levels deep, past callee_live_in's and callee_must_write's cut (every register live, none written); asked
    by itself, it is not (ecx live, eax written). A8B_live_memo_order and A8B_write_memo_order: each fact of A and of
    D the same whichever is asked first."""
    import relocsafe
    code = {0x401000 + i * 0x100: 'e8fb000000c3' for i in range(4)}
    code[0x401400] = '89c8c3'
    mem = {a + i: b for a, h in code.items() for i, b in enumerate(bytes.fromhex(h))}
    A, D = 0x401000, 0x401300

    def facts(order, f):
        read = _rd(lambda a, n: bytes(mem.get(a + i, 0) for i in range(n)))  # (a new image per order)
        return {a: sorted(f(read, a)) for a in order}
    out = []
    for name, f in (('A8B_live_memo_order', relocsafe.callee_live_in),
                    ('A8B_write_memo_order', relocsafe.callee_must_write)):
        one, two = facts((A, D), f), facts((D, A), f)
        out.append((name, lambda one=one, two=two: one == two,
                    f"A first: A {one[A]}, D {one[D]}; D first: A {two[A]}, D {two[D]}"))
    return out


if os.environ.get("RELOCSAFE_ORDER_DEPENDENT"):
    XFAIL.add('RS1_cycle_order')
    XFAIL.add('A8B_write_memo_order')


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
        m = {a: bytes.fromhex(b) for a, _, b in rows}
        side = relocsafe.Side([(a, t) for a, t, _ in rows], _rd(lambda a, n, m=m: (m[a] + bytes(16))[:n]))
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
        return (ins.barrier and ins.flow in (None, "unknown"),  # (unit rs3: off the table, flow unknown)
                relocsafe.table_bound(img.read, 0x401000, jmp, "jmp dword ptr [eax*4 + 0x401020]", 2, preds))
    # every kind decode() makes a barrier with no flow: BARRIER_MNEMONICS, an int, a lock prefix,
    # X87_BARRIERS, SSE_BARRIERS and MMX (unit rs3: the instruction table's barrier rows, and enter, int,
    # into, emms, sfence, ldmxcsr and MMX, which are on no row: barriers with unknown flow)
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
        return relocsafe.decode(at, text, _rd(lambda a, n: code[a - at:].ljust(n, b"\0")))
    jl, loop, jecxz = dec("7c05", "jl 0x5"), dec("e2fe", "loop 0x401000"), dec("e305", "jecxz 0x5")
    cmov, bsf, xlat = dec("0f45c1", "cmovne eax, ecx"), dec("0fbcc1", "bsf eax, ecx"), dec("d7", "xlatb")

    def after_call(rows):
        """flags_read_after_call on a listing at 0x401000 [(text, bytes)] whose call targets a ret at 0x401040."""
        mem, lines, a = {0x401040: b"\xc3"}, [], 0x401000
        for t, b in rows:
            mem[a] = bytes.fromhex(b)
            lines.append((a, t))
            a += len(mem[a])
        side = relocsafe.Side(lines, _rd(lambda x, n: (mem.get(x, b"") + bytes(16))[:n]))
        return relocsafe.flags_read_after_call(side)
    call = ("call 0x401040", "e83b000000")
    loop_zf = after_call([call, ("dec esi", "4e"), ("jne 0x401000", "75f8"), ("ret", "c3")])
    loop_cf = after_call([call, ("dec esi", "4e"), ("jb 0x401000", "72f8"), ("ret", "c3")])
    movs = after_call([call, ("rep movsd dword ptr es:[edi], dword ptr [esi]", "f3a5"), ("ret", "c3")])

    def dead(text, hexbytes):
        """dead_push on `push ecx` followed by the line (text, bytes)."""
        code = b"\x51" + bytes.fromhex(hexbytes)
        side = relocsafe.Side([(0x401000, "push ecx"), (0x401001, text)],
                              _rd(lambda a, n: code[a - 0x401000:].ljust(n, b"\0")))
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
        ("U_decode_mx_convert", lambda: all(i.barrier and (i.why_barrier.startswith("SSE code") or i.flow == "unknown")
                                            for i in cvts + [stm]),  # (unit rs3: the VEX and EVEX forms: no row)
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
         and all(i.barrier and (i.why_barrier.startswith("SSE code") or i.flow == "unknown")
                 for i in (mask, gather, vcom)),  # (unit rs3: AVX code is on no row of the table)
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
                              _rd(lambda a, n: code[a - 0x401000:].ljust(n, b"\0")))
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
        return relocsafe.decode(0x401000, "x", _rd(lambda a, n: code[a - 0x401000:].ljust(n, b"\0")))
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
            ("U_AUDB8H_simd_barriers", lambda: all(i.barrier and i.flow in (None, "unknown") for i in simd.values()),
             "the check of SSE code as a barrier: MXCSR's loads and stores, MMX and 3DNow!, cvtpi2ps/cvtps2pi, "
             "maskmovq, prefetchnta, a k-register move, movntps, a ymm-only broadcast, vzeroupper, movnti, fxsave "
             "and the conversions to a general register are all barriers")]


_round8_decode_cases = decode_cases


def table_cases():
    """(unit rs3) The instruction table (relocsafe.py's TABLE_ROWS), decode() by decode(). Each disagreement with capstone
    5.0.7's access lists that a sweep of both images found (build/scratch/rs3/cmpcap_sweep.txt in unit rs3's workspace:
    every instruction of either .text, a linear sweep, on the table) is a case here, the table's answer the SDM's;
    the instructions off the table are barriers with unknown flow; and the flags column agrees with tools/dfequiv.py's
    ins_flags over an enumeration of the one- and two-byte opcode maps."""
    import relocsafe
    from dfequiv import ins_flags
    import dfequiv as dfequiv_mod
    md = relocsafe.disassembler()

    def dec(hexbytes, sse=False):
        code = bytes.fromhex(hexbytes)
        cs = next(md.disasm(code + bytes(16), 0x401000), None)  # (None: capstone decodes nothing, not decodable)
        return relocsafe.decode(0x401000, f"{cs.mnemonic} {cs.op_str}".strip() if cs else "",
                                _rd(lambda a, n: (code[a - 0x401000:] + bytes(16))[:n]), sse)

    def parts(*names):
        out = set()
        for n in names:
            fam, k = relocsafe.REG_PART[n]
            out |= {(fam, q) for q in relocsafe.PARTS[k]}
        return out

    def gpr(ins):
        return ins.r & relocsafe.GPRSET, ins.w & relocsafe.GPRSET

    def mem(ins):
        return [(a.write, a.hi - a.lo) for a in ins.mem if a.kind not in ("fresh", "callee")]
    bcd = {"daa": ("27", "al", "al"), "das": ("2f", "al", "al"), "aaa": ("37", "ax", "ax"), "aas": ("3f", "ax", "ax"),
           "aam 0xa": ("d40a", "al", "ax"), "aad 0xa": ("d50a", "ax", "ax")}

    def bcd_ok(h, rd, wr):
        i = dec(h)
        return not i.barrier and i.pr == parts(rd) and i.pw == parts(wr) and gpr(i) == ({"eax"}, {"eax"})
    bound = dec("6206")  # bound eax, qword ptr [esi]
    # capstone 5.0.7 against the SDM, each kind the sweep found: (encoding, the table's answer, what capstone says)
    stores = ["d91c24", "dd1c24", "d9142424", "db1424", "db1c24", "df3c24", "dd0c24", "d93c24"]
    sse_stores = ["0fae1c24", "0f131424", "660f131424", "660fd61424"]
    kinds = [
        ("x87 and SSE stores (fstp, fst, fist, fistp, fisttp, fnstcw; stmxcsr, movlps, movlpd and movq to memory) "
         "write their operand; capstone: read", all(mem(dec(h)) and all(w for w, _ in mem(dec(h))) for h in stores)
         and all(mem(dec(h, True)) == [(True, n)] for h, n in zip(sse_stores, (4, 8, 8, 8)))),
        ("lea computes an address and accesses no memory; capstone: a read", mem(dec("8d4424 08".replace(" ", ""))) == []
         and "esp" in dec("8d442408").r),
        ("test reads both operands and writes the flags, a memory operand read; capstone: no flags, no access, the "
         "register unread, and `test eax, imm` writes eax", gpr(dec("8510")) == ({"eax", "edx"}, set())
         and "flags" in dec("8510").w and mem(dec("8510")) == [(False, 4)] and gpr(dec("a901000000")) == ({"eax"}, set())),
        ("a string instruction reads DF, a resource of its own, and no status flag; capstone: EFLAGS read",
         all("df" in dec(h).r and "flags" not in dec(h).r for h in ("f3a5", "f3ab", "a4", "ac", "aa"))
         and "flags" in dec("a6").w),
        ("cmpsd reads both its memory operands; capstone: no access", mem(dec("a7")) == [(False, 4), (False, 4)]),
        ("cdq reads eax and writes edx only; capstone: writes eax too", gpr(dec("99")) == ({"eax"}, {"edx"})
         and dec("99").pw == parts("edx")),
        ("xlatb reads al and ebx and writes al, loading a byte of [ebx, ebx + 256); capstone: nothing",
         dec("d7").pr == parts("al", "ebx") and dec("d7").pw == parts("al") and mem(dec("d7")) == [(False, 256)]),
        ("rol, ror, rcl and rcr to memory read and write it; capstone: read only",
         all(mem(dec(h)) == [(False, 4), (True, 4)] for h in ("d100", "d108", "d110", "d118", "c10001"))),
        ("rcl, rcr, cmc and fcmovcc read the flags; capstone: no read",
         all("flags" in dec(h).r for h in ("d1d0", "d1d8", "f5", "dac1", "dbd1"))),
        ("cld and std write DF, no status flag; capstone: EFLAGS written",
         all("df" in dec(h).w and "flags" not in dec(h).w for h in ("fc", "fd"))),
        ("fnsave and frstor access 108 bytes, frstor reading them; capstone: 4 bytes, frstor a write",
         mem(dec("dd3424")) == [(True, 108)] and mem(dec("dd2424")) == [(False, 108)] and dec("dd3424").barrier),
        ("bound reads its register and its bounds and writes nothing; capstone: the register written, not read",
         gpr(bound) == ({"eax", "esi"}, set()) and bound.reg_ops == [(True, False)] and mem(bound) == [(False, 8)]),
        ("cmpxchg reads the accumulator and may load it (a kept destination: read too), and writes its memory "
         "operand back either way; capstone: no eax write, memory read only",
         {"eax", "ecx"} <= dec("0fb10e").r and "eax" in dec("0fb10e").w and mem(dec("0fb10e")) == [(False, 4), (True, 4)]
         and dec("0fb1c8").reg_ops[0] == (True, True)),
        ("the BCD instructions read and write al or ax (daa, das: al; aaa, aas, aad: ax; aam: al, writing ax); "
         "capstone: no register", all(bcd_ok(*v) for v in bcd.values())),
    ]
    # off the table: barriers with unknown flow (aud9b's untested list among them)
    off = {"arpl ax, cx": "63c8", "lar": "0f02c1", "lsl": "0f03c1", "lds": "c506", "les": "c406", "lss": "0fb206",
           "lfs": "0fb406", "lgs": "0fb506", "in al, dx": "ec", "out dx, al": "ee", "insb": "6c", "outsb": "6e",
           "int 0x2e": "cd2e", "into": "ce", "iretd": "cf", "retf": "cb", "enter": "c8040000", "cli": "fa", "sti": "fb",
           "sldt": "0f0000", "salc": "d6", "rdpmc": "0f33", "popcnt": "f30fb8c1", "lzcnt": "f30fbdc1",
           "tzcnt": "f30fbcc1", "adox": "f30f38f6c1", "adcx": "660f38f6c1", "movbe": "0f38f106", "pause": "f390",
           "rep ret": "f3c3", "ret with 0x66": "66c3", "call with 0x66": "66e80000", "jmp with 0x66": "66eb00",
           "mov byte ptr [si], 1": "67c60401", "jcxz": "67e300", "a register move with 0x67": "6789c8",
           "lea ax, [esp]": "668d0424", "push ax": "6650",
           "push es": "06", "mov ds, ax": "8ed8", "mov eax, cr0": "0f20c0", "movq mm0, mm1": "0f6fc1",
           "vaddps ymm0": "c5fc58c1", "ldmxcsr": "0fae1424", "push eax with fs:": "6450", "rep mov": "f389c8",
           "lock mov": "f08906", "a repeated 0x66": "666601c8", "movsd with ds:": "3ea5", "xsave": "0fae2424",
           "fxsave": "0fae0424", "emms": "0f77", "lea with fs:": "648d0424"}
    off_dec = {k: dec(h) for k, h in off.items()}
    bad_off = [k for k, i in off_dec.items() if not (i.barrier and i.flow == "unknown")]
    # popcnt's phantom pop is gone with it; pop, popfd and popal by name (no startswith("pop") anywhere in decode)
    pops = [dec("58"), dec("9d"), dec("61")]

    def flag_samples():
        tails = [bytes([0xc1 + 8 * r]) for r in range(8)] + [bytes([0x04 + 8 * r, 0x24]) for r in range(8)] \
            + [b"\x44\x24\x08", b"\x01", b"\x00", b"\x30"]
        skip = {0x0f, 0x66, 0x67, 0xf0, 0xf2, 0xf3, 0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65}
        for pre in (b"", b"\x66", b"\xf3", b"\xf2"):
            for op in range(256):
                if op not in skip:
                    for t in tails + [b""]:
                        yield pre + bytes([op]) + t + b"\x01\x00\x00\x00"
                for t in tails:
                    yield pre + b"\x0f" + bytes([op]) + t + b"\x01\x00\x00\x00"
        for op in range(0xd8, 0xe0):
            for mrm in range(0xc0, 0x100):
                yield bytes([op, mrm])
        for pre in (b"", b"\x66"):
            for imm in range(8):
                yield pre + bytes([0x0f, 0xc2, 0xc1, imm])  # cmpps, cmppd: the predicate in the immediate

    def flags_agree():
        """(the rows reached, disagreements): ins_flags' defined flags need the column's w, its column's r a read in
        ins_flags (ins_flags may read more: an instruction in none of its tables reads every flag)."""
        seen, reached, bad = set(), set(), []
        for code in flag_samples():
            try:
                cs = next(md.disasm(code + bytes(8), 0x401000))
            except StopIteration:
                continue
            key = bytes(cs.bytes)
            if key in seen:
                continue
            seen.add(key)
            i = relocsafe.decode(0x401000, cs.mnemonic, _rd(lambda a, n, key=key: (key + bytes(16))[:n]), True)
            if i.flow == "unknown":
                continue
            reached.add(cs.mnemonic.replace("lock ", ""))
            if i.call or i.flow == "ret":
                continue  # (a call's flags are its callee's, a ret's FLAGS_AT_RET's: insn_status)
            try:
                r, d = ins_flags(cs)
            except dfequiv_mod.Unproven:
                continue  # (the integrator, at the merge of the two lines: dfequiv refuses the instruction, as its
                # kind tables since unit fx11 refuse a trap kind such as bound: stricter, so no disagreement)
            if cs.mnemonic in ("loop", "jecxz") and not d and "flags" in i.r and not r:
                continue  # (the integrator, at the merge: dfequiv's ins_flags since unit fx11 reads no flag at a
                # plain loop or jecxz, as the SDM has it; relocsafe's rows read them, which is strict; for the next unit)
            if (d and "flags" not in i.w) or ("flags" in i.r and not r):
                bad.append(f"{key.hex()} {cs.mnemonic}")
        return reached, bad
    reached, flag_bad = flags_agree()
    unreached = set(relocsafe.TABLE) - reached - {"rep movsw", "rep stosw"}  # (two prefixes: not enumerated)
    return [("U_table_capstone", lambda: all(ok for _, ok in kinds),
             "the table against capstone 5.0.7, each kind of disagreement a sweep of both images found: "
             + "; ".join(w for w, ok in kinds) + (" (failing: " + "; ".join(w for w, ok in kinds if not ok) + ")"
                                                   if not all(ok for _, ok in kinds) else "")),
            ("U_table_off", lambda: not bad_off,
             "off the table, so barriers with unknown flow: " + ", ".join(off)
             + (f" (not so: {', '.join(bad_off)})" if bad_off else "")),
            ("U_table_no_phantom_pop", lambda: off_dec["popcnt"].mem == [] and all(
                any(a.base == "esp" and not a.write for a in i.mem) and "esp" in i.w for i in pops),
             "popcnt has no pop's stack access (it is off the table: before, startswith(\"pop\") gave it one); pop, "
             "popfd and popal load from esp by their rows"),
            ("U_table_flags", lambda: not flag_bad and not unreached,
             "the flags column against tools/dfequiv.py's ins_flags over the opcode maps (a flag ins_flags defines is "
             "written, a read the column gives is one ins_flags gives), every row reached"
             + (f" (disagreeing: {', '.join(flag_bad[:8])})" if flag_bad else "")
             + (f" (unreached: {' '.join(sorted(unreached))})" if unreached else ""))]


def decode_cases():  # noqa: F811 (the audit's cases appended)
    return _round8_decode_cases() + audit_fix_cases() + table_cases()

# Unit rs5 (2026-12-31): the precise rules after decision 161 (relocsafe.py "Unit rs5").
# LF, a lenient walk for a failed callee (DEAD_FAILED): G (`push esi; call K; mov ecx, [eax]; pop esi; ret`) reads
# through K's mark (`lea eax, [esp - 8]; ret`), so its own walk fails, and rs4's scan took every register it writes for
# marked, esi too (restored); F (two moves exchanged before the call) loads through esi after it. The lenient
# walk goes on past the load (ecx, what it loads, a mark; eax still K's) and shows esi restored: G leaves marks in eax
# and ecx only, so F is safe (RS5_lenient_restored; rejected by DEAD_LEFT before, and with RELOCSAFE_NO_LENIENT_FAILED=1).
# Controls: RS5_lenient_load (G loads through the mark into eax, which F passes to H: rejected, the load's register is
# a mark); RS5_lenient_store (G stores through the mark, on a path to its ret: the lenient walk gives up, rs4's scan
# stands, F rejected); RS5_lenient_noret (the store is on a path that reaches no ret, int3: it leaves nothing at a ret,
# F safe; rejected before).
_L1, _L2 = ('mov ecx, 1', 'b901000000'), ('mov edx, 2', 'ba02000000')
_LR = lambda a, b: [a, b, ('call G (FUNCTION)', 'e8f1070000'), ('mov eax, dword ptr [esi]', '8b06'), ('ret', 'c3')]
_LK = [(0x20, '8d4424f8'), (0x24, 'c3')]
for _n, _gc in (('RS5_lenient_restored', [(0, '56'), (1, 'e81a000000'), (6, '8b08'), (8, '5e'), (9, 'c3')]),
                ('RS5_lenient_store', [(0, '56'), (1, 'e81a000000'), (6, 'c70000000000'), (0xc, '5e'), (0xd, 'c3')]),
                ('RS5_lenient_noret', [(0, '56'), (1, 'e81a000000'), (6, '85c9'), (8, '7407'), (0xa, 'c70000000000'),
                                       (0x10, 'cc'), (0x11, '5e'), (0x12, 'c3')])):
    CASES[_n] = _cs(_LR(_L1, _L2), _LR(_L2, _L1))
    CALLEE_CODE[_n] = _g(_gc + _LK)
    RET_LIVE[_n] = {'eax'}
EXPECT['RS5_lenient_restored'] = (True, None)
EXPECT['RS5_lenient_store'] = (False, 'DEAD_LEFT')
EXPECT['RS5_lenient_noret'] = (True, None)
CASES['RS5_lenient_load'] = CASES['AUD11B_dead_left_derived']
CALLEE_CODE['RS5_lenient_load'] = _g([(0, '56'), (1, 'e81a000000'), (6, '8b00'), (8, '5e'), (9, 'c3')] + _LK + _DL_H)
NO_RELOC.add('RS5_lenient_load')
RET_LIVE['RS5_lenient_load'] = {'eax'}
EXPECT['RS5_lenient_load'] = (False, 'DEAD_LEFT')
if not _rs.DEAD_LEFT or not _rs.DEAD_FAILED:
    XFAIL.add('RS5_lenient_load')
if not _rs.DEAD_LEFT or not _rs.DEAD_FAILED:
    XFAIL.add('RS5_lenient_store')
if _rs.DEAD_LEFT and _rs.DEAD_FAILED and not _rs.LENIENT_FAILED:
    XFAIL.update(('RS5_lenient_restored', 'RS5_lenient_noret'))
# (unit rs12, rmut_port12's rs5 #0a: LF's cut at a call whose callee leaves a mark in its argument cells, which no case
# reached) RS5_lenient_noret_args: G (`push esi; call K; test ecx, ecx; je L; call M; int3; L: mov ecx, [eax]; pop
# esi; ret`, M `lea eax, [esp - 0xc]; pop ecx; pop edx; push eax; push ecx; ret`: a mark in its argument cell by a
# push, AUD11B_dead_left_arg_push's) on a path that reaches no ret: the lenient walk cuts it there and shows esi
# restored: safe (with the cut dropped, no lenient result: rejected)
CASES['RS5_lenient_noret_args'] = CASES['RS5_lenient_noret']
CALLEE_CODE['RS5_lenient_noret_args'] = _g([(0, '56'), (1, 'e81a000000'), (6, '85c9'), (8, '7406'), (0xa, 'e821000000'),
                                            (0xf, 'cc'), (0x10, '8b08'), (0x12, '5e'), (0x13, 'c3')] + _LK
                                           + [(0x30, '8d4424f4'), (0x34, '59'), (0x35, '5a'), (0x36, '50'), (0x37, '51'),
                                              (0x38, 'c3')])
RET_LIVE['RS5_lenient_noret_args'] = {'eax'}
EXPECT['RS5_lenient_noret_args'] = (True, None)
if _rs.DEAD_LEFT and _rs.DEAD_FAILED and not _rs.LENIENT_FAILED:
    XFAIL.add('RS5_lenient_noret_args')
# PK, what a callee overwrites from its own walk (DEAD_KEPT): F keeps a value in ebx or esi across G (`lea ecx, [esp -
# 8]; ret`: a mark in ecx), J (`push 1; call L; pop ecx; ret`, L `ret`) and H (`push esi; push ebx; mov dword ptr
# [ecx], 0; pop ebx; pop esi; ret`, whose live-in holds ecx). callee_must_write takes J's cleanup pop out (it may
# restore), so the mark stayed in ecx across J (DEAD_KEPT) and F failed at `call H`; J's walk shows the pop no restore
# (its slot holds the 1 pushed): J overwrites ecx, safe (RS5_kept_cleanup_pop; rejected with
# RELOCSAFE_NO_PRECISE_KEPT=1). Control RS5_kept_restore_pop: J (`push ecx; call L; pop ecx; ret`) restores ecx: the
# mark stays (J keeps ecx), rejected.
_KP = lambda r, pu, ld, mv, po: [(f'push {r}', pu), (f'mov {r}, dword ptr [ecx]', ld), ('call G (FUNCTION)', 'e8f8070000'),
                                 ('call J (FUNCTION)', 'e803080000'), ('call H (FUNCTION)', 'e82e080000'),
                                 (f'mov eax, {r}', mv), (f'pop {r}', po), ('ret', 'c3')]
_KH = [(0, '8d4c24f8'), (4, 'c3'), (0x30, 'c3'), (0x40, '56'), (0x41, '53'), (0x42, 'c70100000000'), (0x48, '5b'),
       (0x49, '5e'), (0x4a, 'c3')]
for _n, _jc in (('RS5_kept_cleanup_pop', [(0x10, '6a01'), (0x12, 'e819000000'), (0x17, '59'), (0x18, 'c3')]),
                ('RS5_kept_restore_pop', [(0x10, '51'), (0x11, 'e81a000000'), (0x16, '59'), (0x17, 'c3')])):
    CASES[_n] = _cs(_KP('ebx', '53', '8b19', '89d8', '5b'), _KP('esi', '56', '8b31', '89f0', '5e'))
    CALLEE_CODE[_n] = _g(_KH + _jc)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
EXPECT['RS5_kept_cleanup_pop'] = (True, None)
EXPECT['RS5_kept_restore_pop'] = (False, 'DEAD_LEFT')
# Control RS5_kept_restore_path: J (`push ecx; test eax, eax; je L; pop ecx; ret; L: add esp, 4; mov ecx, 0; ret`)
# restores ecx on one path and writes it on the other: it does not preserve ecx, and its pop is a restore, no write,
# so it need not write ecx: the mark stays, rejected (a restore pop taken for a write would clear it).
CASES['RS5_kept_restore_path'] = CASES['RS5_kept_restore_pop']
CALLEE_CODE['RS5_kept_restore_path'] = _g(_KH + [(0x10, '51'), (0x11, '85c0'), (0x13, '7402'), (0x15, '59'),
                                                 (0x16, 'c3'), (0x17, '83c404'), (0x1a, 'b900000000'), (0x1f, 'c3')])
NO_RELOC.add('RS5_kept_restore_path')
RET_LIVE['RS5_kept_restore_path'] = {'eax'}
EXPECT['RS5_kept_restore_path'] = (False, 'DEAD_LEFT')
if not _rs.DEAD_LEFT or not _rs.DEAD_KEPT:
    XFAIL.add('RS5_kept_restore_path')
if not _rs.DEAD_LEFT:
    XFAIL.add('RS5_kept_restore_pop')
if _rs.DEAD_LEFT and _rs.DEAD_KEPT and not _rs.PRECISE_KEPT:
    XFAIL.add('RS5_kept_cleanup_pop')


# CD (decision 163), a callee's result derived from the frame address it was given: G (`lea ecx, [esp - 0xc]; call K;
# mov ecx, 0; ret`) hands K its own frame address in ecx, K (`mov eax, ecx; ret`) hands it back in eax, and G returns
# it: F pushes it to H, which stores through it (H's saved esi there: F's esi in ours, its ebx in orig). Before, G's
# walk dropped eax at `call K` (K does not preserve it) and its ret marked nothing: safe, wrongly. Now a call given a
# frame address leaves FD in every register it does not preserve: rejected (an expected failure with
# RELOCSAFE_NO_CALLEE_DERIVED=1).
CASES['RS5_dead_left_callee_result'] = CASES['AUD11B_dead_left_derived']
CALLEE_CODE['RS5_dead_left_callee_result'] = _g([(0, '8d4c24f4'), (4, 'e817000000'), (9, 'b900000000'), (0xe, 'c3'),
                                                 (0x20, '89c8'), (0x22, 'c3')] + _DL_H)
NO_RELOC.add('RS5_dead_left_callee_result')
RET_LIVE['RS5_dead_left_callee_result'] = {'eax'}
EXPECT['RS5_dead_left_callee_result'] = (False, 'DEAD_LEFT')
# Through memory: G (`lea eax, [esp - 0xc]; mov dword ptr [0x402000], eax; call K; ret`) stores its frame address in a
# global, and K (`mov eax, dword ptr [0x402000]; ret`), given nothing in a register or an argument, loads it and returns
# it: a call after an escape may hand back an escaped frame address (RS5_dead_left_callee_loaded, rejected).
CASES['RS5_dead_left_callee_loaded'] = CASES['AUD11B_dead_left_derived']
CALLEE_CODE['RS5_dead_left_callee_loaded'] = _g([(0, '8d4424f4'), (4, 'a300204000'), (9, 'e812000000'), (0xe, 'c3'),
                                                 (0x20, 'a100204000'), (0x25, 'c3')] + _DL_H)
NO_RELOC.add('RS5_dead_left_callee_loaded')
RET_LIVE['RS5_dead_left_callee_loaded'] = {'eax'}
EXPECT['RS5_dead_left_callee_loaded'] = (False, 'DEAD_LEFT')
# By a register alone, nothing escaped: G (`mov ecx, esp; call K; mov ecx, 0; ret`; a move of esp escapes nothing, a
# lea or an add would) hands K the address of its return address's slot in ecx, which K (`mov eax, ecx; ret`) hands
# back (RS5_dead_left_callee_mov, rejected: the part of CD's test that counts the registers the callee reads).
CASES['RS5_dead_left_callee_mov'] = CASES['AUD11B_dead_left_derived']
CALLEE_CODE['RS5_dead_left_callee_mov'] = _g([(0, '89e1'), (2, 'e819000000'), (7, 'b900000000'), (0xc, 'c3'),
                                              (0x20, '89c8'), (0x22, 'c3')] + _DL_H)
NO_RELOC.add('RS5_dead_left_callee_mov')
RET_LIVE['RS5_dead_left_callee_mov'] = {'eax'}
EXPECT['RS5_dead_left_callee_mov'] = (False, 'DEAD_LEFT')
# (unit rs12, rmut_port12's rs5 #9: CD's stack arguments, which no case reached) by a stack argument alone, nothing
# escaped: G (`test ecx, ecx; je L; mov eax, 0; jmp M; L: lea eax, [esp - 8]; M: push eax; call K; add esp, 4;
# ret`: the walk reaches M first with 0 in eax, then with a frame address, and their join holds a frame address of
# unknown offset, FD, whose push escapes nothing) hands K its frame address as its argument alone, which K (`mov eax,
# dword ptr [esp + 4]; ret`) hands back (RS5_dead_left_callee_arg, rejected). (The join escapes G's frame, so the
# escape clause gives it too: the mutant stays uncaught, and no form found puts a frame address in a slot unescaped)
CASES['RS5_dead_left_callee_arg'] = CASES['AUD11B_dead_left_derived']
CALLEE_CODE['RS5_dead_left_callee_arg'] = _g([(0, '85c9'), (2, '7407'), (4, 'b800000000'), (9, 'eb04'), (0xb, '8d4424f8'),
                                              (0xf, '50'), (0x10, 'e81b000000'), (0x15, '83c404'), (0x18, 'c3'),
                                              (0x30, '8b442404'), (0x34, 'c3')] + _DL_H)
NO_RELOC.add('RS5_dead_left_callee_arg')
RET_LIVE['RS5_dead_left_callee_arg'] = {'eax'}
EXPECT['RS5_dead_left_callee_arg'] = (False, 'DEAD_LEFT')
if not _rs.DEAD_LEFT or not _rs.CALLEE_DERIVED:
    XFAIL.update(('RS5_dead_left_callee_result', 'RS5_dead_left_callee_loaded', 'RS5_dead_left_callee_mov',
                  'RS5_dead_left_callee_arg'))
# CL, decision 163's precise form: F as RS5_lenient_* (two moves exchanged, `call G`, `mov eax, dword ptr [esi]`). G
# (`lea ecx, [esp - 8]; call C; ret`) gives C its frame address in ecx; C (`test ecx, ecx; push ebx; call M; mov ebx,
# dword ptr [eax]; pop ebx; ret`, M `lea eax, [esp - 8]; ret`) fails its walk on the load through M's mark, and its
# lenient walk shows every register but eax preserved. Without the lenient walk's facts every register C's failed walk
# does not preserve (all) is FD after the call, esi too, which G returns: F's load through esi rejected. With them
# (lenient_preserved), safe (RS5_derived_lenient_pres; rejected with RELOCSAFE_NO_DERIVED_LENIENT=1).
CASES['RS5_derived_lenient_pres'] = _cs(_LR(_L1, _L2), _LR(_L2, _L1))
CALLEE_CODE['RS5_derived_lenient_pres'] = _g([(0, '8d4c24f8'), (4, 'e817000000'), (9, 'c3'), (0x20, '85c9'), (0x22, '53'),
                                              (0x23, 'e818000000'), (0x28, '8b18'), (0x2a, '5b'), (0x2b, 'c3'),
                                              (0x40, '8d4424f8'), (0x44, 'c3')])
RET_LIVE['RS5_derived_lenient_pres'] = {'eax'}
EXPECT['RS5_derived_lenient_pres'] = (True, None)
if _rs.DEAD_LEFT and _rs.DEAD_FAILED and _rs.CALLEE_DERIVED and not _rs.DERIVED_LENIENT:
    XFAIL.add('RS5_derived_lenient_pres')
if _rs.DEAD_LEFT and _rs.DEAD_FAILED and _rs.FAILED_CELLS and not _rs.LENIENT_FAILED:
    XFAIL.add('RS5_derived_lenient_pres')  # (unit rs6, F5: without the lenient walk, rs4's scan says C may leave a mark
    # in its argument cells: G's call of C refused)
# Control RS5_derived_lenient_written: C as above but `mov esi, ecx` before its ret, so its lenient walk shows esi
# written (with G's frame address, which G returns): esi FD after the call, F's load through it rejected (CL keeps only
# what the lenient walk shows preserved).
CASES['RS5_derived_lenient_written'] = CASES['RS5_derived_lenient_pres']
CALLEE_CODE['RS5_derived_lenient_written'] = _g([(0, '8d4c24f8'), (4, 'e817000000'), (9, 'c3'), (0x20, '85c9'),
                                                 (0x22, '53'), (0x23, 'e818000000'), (0x28, '8b18'), (0x2a, '5b'),
                                                 (0x2b, '89ce'), (0x2d, 'c3'), (0x40, '8d4424f8'), (0x44, 'c3')])
RET_LIVE['RS5_derived_lenient_written'] = {'eax'}
EXPECT['RS5_derived_lenient_written'] = (False, 'DEAD_LEFT')
if not _rs.DEAD_LEFT or not _rs.CALLEE_DERIVED:
    XFAIL.add('RS5_derived_lenient_written')


# LV (rule C: DEAD_UNREAD's caller side), a mark's check at a call by mark_live_in. F as RS5_lenient_*: two moves
# exchanged, `call G`, `mov eax, dword ptr [esi]`. G (`push esi; call M; call K; pop esi; ret`) gets a mark in edx
# from M (`lea edx, [esp - 8]; ret`), then calls K, which reads no edx. Where the check took K for a reader of edx, G's
# walk failed and rs4's scan took esi, which G writes (its pop), for marked: F's load through esi rejected. Cases:
# RS5_live_depth, K a chain of five `call next; ret` (callee_live_in: every register past three levels);
# RS5_live_cycle, K calls itself (`test eax, eax; je; call K; ret`: callee_live_in's recursion placeholder, every
# register; mark_live_in's least fixpoint: eax); each safe, rejected with RELOCSAFE_NO_PRECISE_LIVE=1.
# RS5_live_import, K calls an import (`call dword ptr [slot]`, the slot in the case's import table, IAT), and
# RS5_live_import_call, G calls the import itself: each safe by decision 164's assumption (an import reads no
# register), rejected with RELOCSAFE_NO_IMPORT_ASSUME=1. Control RS5_live_pointer_call: the slot outside the import
# table, a call through a pointer, which reads ecx and edx: rejected.
IAT = {}
FUNCS = {}  # (unit rs12) per case: (orig's, ours' {entry: (key, size)}), the pairing relocsafe.fn_pair reads
_LG = [(0, '56'), (1, 'e81a000000'), (6, 'e835000000'), (0xb, '5e'), (0xc, 'c3'), (0x20, '8d5424f8'), (0x24, 'c3')]
for _n, _kc in (('RS5_live_depth', [(0x40 + 0x10 * k, 'e80b000000') for k in range(5)]
                 + [(0x45 + 0x10 * k, 'c3') for k in range(5)] + [(0x90, 'c3')]),
                ('RS5_live_cycle', [(0x40, '85c0'), (0x42, '7405'), (0x44, 'e8f7ffffff'), (0x49, 'c3')]),
                ('RS5_live_import', [(0x40, 'ff1500204000'), (0x46, 'c3')]),
                ('RS5_live_import_call', None), ('RS5_live_pointer_call', None)):
    CASES[_n] = _cs(_LR(_L1, _L2), _LR(_L2, _L1))
    CALLEE_CODE[_n] = _g(_LG + _kc) if _kc else _g([(0, '56'), (1, 'e81a000000'), (6, 'ff15' + (
        '00204000' if _n == 'RS5_live_import_call' else '00304000')), (0xc, '5e'), (0xd, 'c3'), (0x20, '8d5424f8'),
        (0x24, 'c3')])
    IAT[_n] = (0x402000, 0x402100)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (_n != 'RS5_live_pointer_call', None if _n != 'RS5_live_pointer_call' else 'DEAD_LEFT')
if _rs.DEAD_LEFT and _rs.DEAD_FAILED:
    if not _rs.PRECISE_LIVE:
        XFAIL.update(('RS5_live_depth', 'RS5_live_cycle', 'RS5_live_import'))
    if not _rs.IMPORT_NO_REGS:
        XFAIL.update(('RS5_live_import', 'RS5_live_import_call'))
    if _rs.FAILED_CELLS and not _rs.ORDER_FREE:
        XFAIL.add('RS5_live_cycle')  # (unit rs6, F5: in the order-dependent walk the recursive call is a failed callee
        # whose scan meets its own cycle, so it may leave a mark in its argument cells)
else:
    XFAIL.add('RS5_live_pointer_call')

# Controls of LV: RS5_live_cycle_read, K (`test eax, eax; je; call K2; ret`) and K2 (`test edx, edx; call K; ret`) on
# one cycle, K2 reading edx: K reads edx through its call of K2, so G's mark in edx is read (rejected);
# RS5_live_pointer_nested, K calls through a pointer outside the import table (`call dword ptr [0x403000]`), which
# reads ecx and edx (rejected); RS5_live_restore, K (`push edx; mov edx, 5; pop edx; mov eax, dword ptr [edx]; ret`)
# reads edx's entry value after its restore (rejected). RS5_live_import_thunk: K is a thunk (`jmp dword ptr [slot]`,
# the slot in the import table): by decision 164 it reads no register (safe; rejected with
# RELOCSAFE_NO_IMPORT_ASSUME=1 or RELOCSAFE_NO_PRECISE_LIVE=1).
for _n, _kc in (('RS5_live_cycle_read', [(0x40, '85c0'), (0x42, '7405'), (0x44, 'e807000000'), (0x49, 'c3'),
                                         (0x50, '85d2'), (0x52, 'e8e9ffffff'), (0x57, 'c3')]),
                ('RS5_live_pointer_nested', [(0x40, 'ff1500304000'), (0x46, 'c3')]),
                ('RS5_live_restore', [(0x40, '52'), (0x41, 'ba05000000'), (0x46, '5a'), (0x47, '8b02'), (0x49, 'c3')]),
                ('RS5_live_import_thunk', [(0x40, 'ff2500204000')])):
    CASES[_n] = _cs(_LR(_L1, _L2), _LR(_L2, _L1))
    CALLEE_CODE[_n] = _g(_LG + _kc)
    IAT[_n] = (0x402000, 0x402100)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (True, None) if _n == 'RS5_live_import_thunk' else (False, 'DEAD_LEFT')
if _rs.DEAD_LEFT and _rs.DEAD_FAILED:
    if not _rs.IMPORT_NO_REGS or not _rs.PRECISE_LIVE:  # (callee_live_in does not follow a thunk's jump)
        XFAIL.add('RS5_live_import_thunk')
else:
    XFAIL.update(('RS5_live_cycle_read', 'RS5_live_pointer_nested', 'RS5_live_restore'))

# PM, a mark per register part: F as RS5_lenient_* (two moves exchanged, `call G`, `mov eax, dword ptr [esi]`). G
# (`push esi; call M; mov ax, word ptr [ecx]; mov word ptr [ecx + 2], ax; pop esi; ret`, M `lea eax, [esp - 8]; ret`)
# gets M's mark in eax, overwrites ax and stores it: no bit of the mark, which stays in eax's upper half. With a mark
# per register, the store failed G's walk and rs4's scan took esi for marked: F rejected; now safe
# (RS5_part_store; rejected with RELOCSAFE_NO_PART_MARKS=1). Controls: RS5_part_store_dead, G overwrites al only and
# stores ax, whose ah holds the mark (rejected); RS5_part_join_framed, a path where eax holds G's own frame address
# (`lea eax, [esp + 4]`) joins the one with the partial mark before the store: the parts not marked may hold a frame
# address there, so the whole register is marked (rejected).
for _n, _gc in (('RS5_part_store', [(6, '668b01'), (9, '66894102'), (0xd, '5e'), (0xe, 'c3')]),
                ('RS5_part_store_dead', [(6, '8a01'), (8, '66894102'), (0xc, '5e'), (0xd, 'c3')]),
                ('RS5_part_join_framed', [(6, '668b01'), (9, '85d2'), (0xb, '7404'), (0xd, '8d442404'),
                                          (0x11, '66894102'), (0x15, '5e'), (0x16, 'c3')])):
    CASES[_n] = _cs(_LR(_L1, _L2), _LR(_L2, _L1))
    CALLEE_CODE[_n] = _g([(0, '56'), (1, 'e81a000000')] + _gc + [(0x20, '8d4424f8'), (0x24, 'c3')])
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (True, None) if _n == 'RS5_part_store' else (False, 'DEAD_LEFT')
    if _n != 'RS5_part_store' and _rs.DEAD_LEFT and _rs.DEAD_FAILED and _rs.LENIENT_FAILED and _rs.TAINT_LOADS \
            and _rs.FAILED_CELLS:
        # (unit rs6, F5) G's walk still fails on the store (PM: RS6_part_store_fails pins it), but its lenient walk goes
        # on past a store of a mark (an address of a dead frame left in memory: decision 156's) and shows esi
        # restored: G leaves marks in eax only, and F, which loads through esi, is safe (its two moves are independent)
        EXPECT[_n] = (True, None)
if _rs.DEAD_LEFT and _rs.DEAD_FAILED:
    if not _rs.PART_MARKS and not (_rs.LENIENT_FAILED and _rs.TAINT_LOADS and _rs.FAILED_CELLS):
        XFAIL.add('RS5_part_store')  # (unit rs6: with F5's lenient walk past G's store F is safe without PM too; PM's
        # own pin is RS6_part_store_walks)
else:
    XFAIL.update(('RS5_part_store_dead', 'RS5_part_join_framed'))

# The audit of unit rs4's and rs5's changes (unit aud13b, 2026-12-31): counterexamples, expected failures (XFAIL), each
# a pair the check calls safe whose sides differ (build/scratch/aud13b/py/emu.py runs both sides of each).
# AUD13B_dead_left_self_loaded (CD's family, in the function's own walk): G (`lea eax, [esp - 0xc]; mov dword ptr
# [0x402000], eax; mov eax, dword ptr [0x402000]; ret`) loads back the frame address it stored, which the walk takes for
# unknown, not FD: RS5_dead_left_callee_loaded with the load in G instead of its callee K (rejected there by CD's "through
# memory"). AUD13B_dead_left_slot_reload: the same through G's own pushed slot (`lea ecx, [esp - 0xc]; push ecx; mov ecx,
# 0; mov eax, dword ptr [esp]; add esp, 4; ret`): the walk keeps a pushed slot's value for a pop only. F as
# AUD11B_dead_left_derived's: it passes eax to H, which stores onto its save of esi (orig's ebx survives, ours's esi 0).
for _n, _gc in (('AUD13B_dead_left_self_loaded', [(0x0, '8d4424f4'), (0x4, 'a300204000'), (0x9, 'a100204000'),
                                                  (0xe, 'c3')]),
                ('AUD13B_dead_left_slot_reload', [(0x0, '8d4c24f4'), (0x4, '51'), (0x5, 'b900000000'), (0xa, '8b0424'),
                                                  (0xd, '83c404'), (0x10, 'c3')]),
                # AUD13B_dead_left_esp_given (CD's "given" misses esp): M (`call G2; ret`) gives G2 nothing, and G2
                # (`lea eax, [esp + 4]; ret`) hands back M's esp at the call, an address of M's frame computed from its
                # own esp (its first argument's slot, M's return address's): M drops eax (G2 does not preserve it and
                # was given no frame address), and its ret marks nothing. Unit rs2's XE ret rule only makes G2's
                # arguments unknown. Control AUD13B_dead_left_esp_given_control: G2 `lea eax, [esp]; ret` (its own
                # return address's slot, its dead_left): rejected.
                ('AUD13B_dead_left_esp_given', [(0x0, 'e81b000000'), (0x5, 'c3'), (0x20, '8d442404'), (0x24, 'c3')]),
                ('AUD13B_dead_left_esp_given_control', [(0x0, 'e81b000000'), (0x5, 'c3'), (0x20, '8d0424'),
                                                        (0x23, 'c3')]),
                # AUD13B_dead_left_sse_mark (DF (2): "a computation in registers carries the mark"): G (`call K; movd
                # xmm0, eax; mov eax, 0; movd eax, xmm0; ret`, K `lea eax, [esp - 8]; ret`) copies K's mark through
                # xmm0: frame_walk decodes the SSE lines (sse=True) as a read of eax and a write of eax it does not
                # follow, so the mark is lost (the frame-address form: `lea eax, [esp - 0xc]; movd xmm0, eax; ...`).
                ('AUD13B_dead_left_sse_mark', [(0x0, 'e81b000000'), (0x5, '660f6ec0'), (0x9, 'b800000000'),
                                               (0xe, '660f7ec0'), (0x12, 'c3'), (0x20, '8d4424f8'), (0x24, 'c3')])):
    CASES[_n] = CASES['AUD11B_dead_left_derived']
    CALLEE_CODE[_n] = _g(_gc + _DL_H)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, 'DEAD_LEFT')
    # (unit rs6) closed: the loads by TD's TAINT_LOADS (F1), the xmm copy by TAINT_SSE (F4), G2's esp by ESP_GIVEN (F2)
    _fix = {'AUD13B_dead_left_self_loaded': _rs.TAINT_LOADS, 'AUD13B_dead_left_slot_reload': _rs.TAINT_LOADS,
            'AUD13B_dead_left_sse_mark': _rs.TAINT_SSE, 'AUD13B_dead_left_esp_given': _rs.ESP_GIVEN,
            'AUD13B_dead_left_esp_given_control': True}[_n]
    if not (_rs.DEAD_LEFT and _fix):
        XFAIL.add(_n)
# AUD13B_dead_left_esp_given_lenient (LF): M (`call K; mov ecx, dword ptr [eax]; mov ecx, 0; sub esp, 0x10; call G2;
# add esp, 0x10; ret`, K `lea eax, [esp - 8]; ret`, G2 `lea eax, [esp + 8]; ret`) fails its walk on the load through
# K's mark; rs4's scan gives eax (M's G2 reads esp as a value), its lenient walk none (AUD13B_dead_left_esp_given's
# blind spot), and failed_dead_regs, the two intersected, none: F (AUD11B_dead_left_failed_walk's, r ecx or edx) passes
# eax to H, which stores onto its save of edx. Rejected with RELOCSAFE_NO_LENIENT_FAILED=1 (the scan alone): the
# intersection turns the walk's blind spots (this one, AUD13B_dead_left_self_loaded's, AUD13B_dead_left_sse_mark's) into
# holes the scan did not have.
CASES['AUD13B_dead_left_esp_given_lenient'] = CASES['AUD11B_dead_left_failed_walk']
CALLEE_CODE['AUD13B_dead_left_esp_given_lenient'] = _g([(0x0, 'e81b000000'), (0x5, '8b08'), (0x7, 'b900000000'),
                                                        (0xc, '83ec10'), (0xf, 'e81c000000'), (0x14, '83c410'),
                                                        (0x17, 'c3'), (0x20, '8d4424f8'), (0x24, 'c3'), (0x30, '8d442408'),
                                                        (0x34, 'c3')] + _FWH)
NO_RELOC.add('AUD13B_dead_left_esp_given_lenient')
RET_LIVE['AUD13B_dead_left_esp_given_lenient'] = {'eax'}
EXPECT['AUD13B_dead_left_esp_given_lenient'] = (False, 'DEAD_LEFT')
if not (_rs.DEAD_LEFT and _rs.DEAD_FAILED) or _rs.LENIENT_FAILED and not _rs.ESP_GIVEN:
    XFAIL.add('AUD13B_dead_left_esp_given_lenient')  # (unit rs6: closed by ESP_GIVEN, in the lenient walk too)
# AUD13B_dead_content_renamed (the dead region's contents; for the maintainer: see below): F renames ecx and edx
# (`mov ecx, dword ptr [esi]; mov dword ptr [0x600000], ecx; call G; ret`, ours edx), so at the call orig's ecx holds
# [esi] and ours's the entry ecx. G (`call K; mov eax, dword ptr [eax]; ret`) loads through K's mark, and K (`push ecx;
# lea eax, [esp]; pop ecx; ret`, MSVC's push of ecx for a local) left it at the slot that holds ecx: G returns orig's
# [esi] in one, the entry ecx in the other. G's walk fails (dead_read), but F's renaming check takes what G reads from
# callee_live_in(G), which has no ecx (K's push is a save); LF's taint and rs4's scan call the loaded value a mark,
# which DEAD_LEFT lets F read as a value, as "the address is the same on both sides": a dead frame's contents are not,
# they hold the caller's renamed registers. The load is below G's esp: if the assumption "the stack below esp is dead:
# nothing reads below esp" covers a read through a callee's dangling pointer, this is ASSUMES; if DEAD_LEFT checks it,
# a hole (with every switch). Control AUD13B_dead_content_unread: G (`call K; mov eax, 0; ret`) reads nothing: safe.
_DC = lambda r, ld, st: [(f'mov {r}, dword ptr [esi]', ld), (f'mov dword ptr [0x600000], {r}', st),
                         ('call G (FUNCTION)', 'e8f3070000'), ('ret', 'c3')]
for _n, _gc in (('AUD13B_dead_content_renamed', [(0x0, 'e81b000000'), (0x5, '8b00'), (0x7, 'c3')]),
                ('AUD13B_dead_content_unread', [(0x0, 'e81b000000'), (0x5, 'b800000000'), (0xa, 'c3')])):
    CASES[_n] = _cs(_DC('ecx', '8b0e', '890d00006000'), _DC('edx', '8b16', '891500006000'))
    CALLEE_CODE[_n] = _g(_gc + [(0x20, '51'), (0x21, '8d0424'), (0x24, '59'), (0x25, 'c3')])
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (_n == 'AUD13B_dead_content_unread', None)
# (unit rs6, F3: closed by MARK_READ_LIVE: G reads through K's mark, so its live-in has eax, ecx and edx, what a dead
# frame's saves of them hold; the control's G reads none and keeps its live-in)
if not (_rs.DEAD_LEFT and _rs.MARK_READ_LIVE):
    XFAIL.add('AUD13B_dead_content_renamed')

# AUD13B_dead_left_failed_arg_cell (DEAD_FAILED: decision 161's "a direct callee whose own walk fails" covers registers
# only): G (`call K; mov ecx, dword ptr [eax]; lea eax, [esp - 0xc]; pop ecx; pop edx; push eax; push ecx; ret`, K `lea
# eax, [esp - 0x20]; ret`) fails its walk on the load through K's mark and then pushes an address of its dead frame into
# its argument cell, as AUD11B_dead_left_arg_push's G does with a walk that succeeds (rejected: the call's callee leaves
# one in its argument cells). Its lenient walk sees the cell and gives no answer, rs4's scan gives registers only (eax,
# ecx, edx), so F (`push 0; call G; mov r, dword ptr [esi]; mov eax, dword ptr [esp]; push eax; call H; ...`, r ecx or
# edx, H as AUD11B_dead_left_failed_walk's) loads the cell and passes it to H, which stores onto its save of edx.
_FAC = lambda r, ld, mv: [('push 0', '6a00'), ('call G (FUNCTION)', 'e8f9070000'), (f'mov {r}, dword ptr [esi]', ld),
                          ('mov eax, dword ptr [esp]', '8b0424'), ('push eax', '50'), ('call H (FUNCTION)', 'e82e080000'),
                          ('add esp, 4', '83c404'), (f'mov eax, {r}', mv), ('add esp, 4', '83c404'), ('ret', 'c3')]
CASES['AUD13B_dead_left_failed_arg_cell'] = _cs(_FAC('ecx', '8b0e', '89c8'), _FAC('edx', '8b16', '89d0'))
CALLEE_CODE['AUD13B_dead_left_failed_arg_cell'] = _g([(0x0, 'e82b000000'), (0x5, '8b08'), (0x7, '8d4424f4'), (0xb, '59'),
                                                      (0xc, '5a'), (0xd, '50'), (0xe, '51'), (0xf, 'c3'),
                                                      (0x30, '8d4424e0'), (0x34, 'c3')] + _FWH)
NO_RELOC.add('AUD13B_dead_left_failed_arg_cell')
RET_LIVE['AUD13B_dead_left_failed_arg_cell'] = {'eax'}
EXPECT['AUD13B_dead_left_failed_arg_cell'] = (False, 'DEAD_LEFT')
if not (_rs.DEAD_LEFT and _rs.DEAD_FAILED and _rs.FAILED_CELLS):
    XFAIL.add('AUD13B_dead_left_failed_arg_cell')  # (unit rs6, F5: closed by FAILED_CELLS: failed_arg_cells)
# Pins for two rules no case caught a mutant of (build/scratch/aud13b/py/rmut_aud13b.py, 9 and 13): rejected, each a
# pair whose sides differ. AUD13B_lenient_wild_pin: LF's answer takes the lenient walk's dead_wild registers: G (`call
# K; mov ecx, dword ptr [eax]; mov ecx, 0; lea eax, [esp - 0xc]; mov edx, esp; mov esp, edx; ret`, K `lea eax, [esp -
# 8]; ret`) fails on the load, and its lenient walk ends at a wild exit with its frame address in eax (F as
# AUD11B_dead_left_failed_walk's). AUD13B_given_mark_pin: CD leaves a mark a mark: F (`call K; lea ecx, [esp - 4];
# call G; push r; mov r, dword ptr [esi]; push eax; call H; ...`) gets K's mark (`lea eax, [esp - 0xc]; ret`) in eax and
# gives G (`test ecx, ecx; jne L; mov eax, 1; L: ret`) its frame address; G writes eax on one path only, so eax stays
# K's mark, which F pushes to H (_DL_H): as FD it would pass.
CASES['AUD13B_lenient_wild_pin'] = CASES['AUD11B_dead_left_failed_walk']
CALLEE_CODE['AUD13B_lenient_wild_pin'] = _g([(0x0, 'e81b000000'), (0x5, '8b08'), (0x7, 'b900000000'), (0xc, '8d4424f4'),
                                             (0x10, '89e2'), (0x12, '89d4'), (0x14, 'c3'), (0x20, '8d4424f8'),
                                             (0x24, 'c3')] + _FWH)
_GMP = lambda r, ld, mv, pp: [('call K (FUNCTION)', 'e8fb070000'), ('lea ecx, [esp - 4]', '8d4c24fc'),
                              ('call G (FUNCTION)', 'e812080000'), (f'push {r}', pp[0]), (f'mov {r}, dword ptr [esi]', ld),
                              ('push eax', '50'), ('call H (FUNCTION)', 'e829080000'), ('add esp, 4', '83c404'),
                              (f'mov eax, {r}', mv), (f'pop {r}', pp[1]), ('ret', 'c3')]
CASES['AUD13B_given_mark_pin'] = _cs(_GMP('ebx', '8b1e', '89d8', ('53', '5b')), _GMP('esi', '8b36', '89f0', ('56', '5e')))
CALLEE_CODE['AUD13B_given_mark_pin'] = _g([(0x0, '8d4424f4'), (0x4, 'c3'), (0x20, '85c9'), (0x22, '7505'),
                                           (0x24, 'b801000000'), (0x29, 'c3')] + _DL_H)
for _n in ('AUD13B_lenient_wild_pin', 'AUD13B_given_mark_pin'):
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, 'DEAD_LEFT')
if not (_rs.DEAD_LEFT and _rs.DEAD_FAILED):
    XFAIL.add('AUD13B_lenient_wild_pin')
if not (_rs.DEAD_LEFT and _rs.DEAD_KEPT):  # (G need not write eax: DEAD_KEPT keeps K's mark across it)
    XFAIL.add('AUD13B_given_mark_pin')

# AUD13B_given_fd_pin (CD: a frame address handed on through a callee that does not preserve its register): G (`lea
# ecx, [esp - 0xc]; call K1; call K2; mov ecx, 0; ret`, K1 `add ecx, 0; ret`, K2 `mov eax, ecx; ret`) gives K1 an
# address of its frame in ecx, which K1 does not preserve (FD after it, by CD), and K2 returns it; G leaves it in eax,
# which F (AUD11B_dead_left_derived's) pushes to H, onto whose saved esi it points. Rejected; without CD it passes.
# (rmut_aud13b 12, FD not counted as given, stays NO TEST: an sp value a callee reads escapes the frame, and a joined
# or derived FD escapes it too, so every FD comes with esc < INF, which CD counts.)
CASES['AUD13B_given_fd_pin'] = CASES['AUD11B_dead_left_derived']
CALLEE_CODE['AUD13B_given_fd_pin'] = _g([(0x0, '8d4c24f4'), (0x4, 'e817000000'), (0x9, 'e822000000'),
                                         (0xe, 'b900000000'), (0x13, 'c3'), (0x20, '83c100'), (0x23, 'c3'),
                                         (0x30, '89c8'), (0x32, 'c3')] + _DL_H)
NO_RELOC.add('AUD13B_given_fd_pin')
RET_LIVE['AUD13B_given_fd_pin'] = {'eax'}
EXPECT['AUD13B_given_fd_pin'] = (False, 'DEAD_LEFT')
if not (_rs.DEAD_LEFT and _rs.CALLEE_DERIVED):
    XFAIL.add('AUD13B_given_fd_pin')

# AUD13B_hidden_rep_moved and AUD13B_hidden_lock_moved (prefixes capstone's text does not show; the integrator's note
# after aud13a's dfequiv finding): F (`mov ecx, dword ptr [esp + 4]; xor eax, eax; movsd; add eax, ecx; ret`) and
# ours, its first two lines swapped, a reccmp-effective pair whose paired texts are all equal. Ours' movsd is `f3 f2
# a5` (two repeat prefixes: a repeated copy, ecx dwords, where the SDM gives two group-1 prefixes no meaning) or `f0 f2
# a5` (lock on a movs: #UD); capstone prints both as `movsd dword ptr es:[edi], dword ptr [esi]`, orig's `a5`.
# decode() reads the raw prefix bytes and puts ours' line off the table, but check_texts compares only the lines
# whose texts differ (none here: the swap is check_moves'), so nothing compares the two lines' instructions. With a
# renaming elsewhere (a line whose text differs) line_sem meets them and rejects. AUD13B_hidden_prefix_control: the
# same pair with orig's `a5`, safe.
_HP = lambda mv: [('xor eax, eax', '31c0'), ('mov ecx, dword ptr [esp + 4]', '8b4c2404'),
                  ('movsd dword ptr es:[edi], dword ptr [esi]', mv), ('add eax, ecx', '01c8'), ('ret', 'c3')]
_HPO = [('mov ecx, dword ptr [esp + 4]', '8b4c2404'), ('xor eax, eax', '31c0'),
        ('movsd dword ptr es:[edi], dword ptr [esi]', 'a5'), ('add eax, ecx', '01c8'), ('ret', 'c3')]
for _n, _mv, _ok in (('AUD13B_hidden_rep_moved', 'f3f2a5', False), ('AUD13B_hidden_lock_moved', 'f0f2a5', False),
                     ('AUD13B_hidden_prefix_control', 'a5', True)):
    CASES[_n] = _cs(_HPO, _HP(_mv))  # (reccmp relocates the swapped line: no NO_RELOC)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (_ok, None if _ok else 'other bytes')
    if not _ok and not _rs.HIDDEN_PREFIX:  # (unit rs6: closed by HIDDEN_PREFIX, check_texts' compare of Insn.enc)
        XFAIL.add(_n)
# (unit rs6) RS6_hidden_prefix_bytes: both sides' movsd off the table for the same reason (two prefixes), orig `f3 f2
# a5`, ours `f0 f2 a5`: the same text and no row, only the prefix bytes differ (a pin of their compare)
CASES['RS6_hidden_prefix_bytes'] = _cs([_HPO[0], _HPO[1], (_HPO[2][0], 'f3f2a5')] + _HPO[3:], _HP('f0f2a5'))
RET_LIVE['RS6_hidden_prefix_bytes'] = {'eax'}
EXPECT['RS6_hidden_prefix_bytes'] = (False, 'other bytes')
if not _rs.HIDDEN_PREFIX:
    XFAIL.add('RS6_hidden_prefix_bytes')



# Unit rs6's F3 (the dead region's contents, in the function checked): where a side leaves an address of its own dead
# frame at its ret (eax: `lea eax, [esp]`), the caller may read through it what the frame's save pushes hold.
# RS6_exposed_own_save: orig `push ecx; lea eax, [esp]; pop ecx; ret`, ours `push edx; ...; pop edx`: [eax] holds
# orig's ecx, ours's edx; check_texts paired the two pushes as saves, which read nothing: safe before, rejected now (a
# save of eax, ecx or edx where the side exposes its frame is a push of its value). RS6_exposed_callee_save: F (`mov
# ecx, dword ptr [esi]; call G; lea eax, [esp - 8]; ret`, ours edx for ecx) leaves the address of G's (`push ecx; pop
# ecx; ret`) saved ecx: orig's [esi], ours's entry ecx: G's live-in takes its save for a read where F exposes it
# (callee_live_in's exposed): rejected. RS6_exposed_saved_reg_control: orig `push esi; ...; pop esi`, ours edi: the
# saved-slot exemption (C's object model: no pointer reaches a callee-saved register's slot) keeps them saves: safe,
# though the two dead frames differ (an ASSUMES case).
# RS6_mark_reader_branch (reads_marks): F (`mov ecx, dword ptr [esi]; mov dword ptr [0x600000], ecx; call G; cmp eax,
# 5; mov eax, 0; je L; mov dword ptr [0x600008], 1; L: ret`, ours edx) leaves no mark at its ret, so nothing is exposed,
# but G (AUD13B_dead_content_renamed's: `call K; mov eax, dword ptr [eax]; ret`) reads through K's mark the slot K's
# push of ecx wrote: orig's [esi], ours's entry ecx, and F branches on it. G's live-in has eax, ecx and edx: rejected.
_MR = lambda r, ld, st: [(f'mov {r}, dword ptr [esi]', ld), (f'mov dword ptr [0x600000], {r}', st),
                         ('call G (FUNCTION)', 'e8f3070000'), ('cmp eax, 5', '83f805'), ('mov eax, 0', 'b800000000'),
                         ('je L7', '740a'), ('mov dword ptr [0x600008], 1', 'c7050800600001000000'), ('ret', 'c3')]
CASES['RS6_mark_reader_branch'] = _cs(_MR('ecx', '8b0e', '890d00006000'), _MR('edx', '8b16', '891500006000'))
CALLEE_CODE['RS6_mark_reader_branch'] = _g([(0x0, 'e81b000000'), (0x5, '8b00'), (0x7, 'c3'), (0x20, '51'),
                                            (0x21, '8d0424'), (0x24, '59'), (0x25, 'c3')])
NO_RELOC.add('RS6_mark_reader_branch')
RET_LIVE['RS6_mark_reader_branch'] = {'eax'}
EXPECT['RS6_mark_reader_branch'] = (False, None)
if not (_rs.DEAD_LEFT and _rs.MARK_READ_LIVE):
    XFAIL.add('RS6_mark_reader_branch')
_XO = lambda r, pu, po: [(f'push {r}', pu), ('lea eax, [esp]', '8d0424'), (f'pop {r}', po), ('ret', 'c3')]
CASES['RS6_exposed_own_save'] = _cs(_XO('ecx', '51', '59'), _XO('edx', '52', '5a'))
CASES['RS6_exposed_saved_reg_control'] = _cs(_XO('esi', '56', '5e'), _XO('edi', '57', '5f'))
_XC = lambda r, ld: [(f'mov {r}, dword ptr [esi]', ld), ('call G (FUNCTION)', 'e8f9070000'),
                     ('lea eax, [esp - 8]', '8d4424f8'), ('ret', 'c3')]
CASES['RS6_exposed_callee_save'] = _cs(_XC('ecx', '8b0e'), _XC('edx', '8b16'))
CALLEE_CODE['RS6_exposed_callee_save'] = _g([(0x0, '51'), (0x1, '59'), (0x2, 'c3')])
for _n in ('RS6_exposed_own_save', 'RS6_exposed_saved_reg_control', 'RS6_exposed_callee_save'):
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (_n == 'RS6_exposed_saved_reg_control', None)
    if _n != 'RS6_exposed_saved_reg_control' and not (_rs.DEAD_LEFT and _rs.MARK_READ_LIVE):
        XFAIL.add(_n)
ASSUMES['RS6_exposed_saved_reg_control'] = ("C's object model: no pointer reaches a saved register's slot (its dead "
                                            "frame's save of esi, ours of edi, through the address it leaves in eax)")


# (unit rs6, F5) a failed callee whose code is not known (an instruction off the table, a flow not known, no code at
# all) may leave a mark in its argument cells (failed_arg_cells: rs4's scan says it may), so its caller is refused
# before any other check: these cases test another rule each, which they keep testing with FAILED_CELLS off for their
# own run (CASE_SWITCHES: the module's switch set for that case alone), and RS6_cells_unknown_code (R8_xrstor_param's
# pair) pins the refusal itself.
CASE_SWITCHES = {}
CASE_SWITCHES['RS2_fb_into_trap'] = {'LISTING_CHECK': False}  # ((unit rs9) else listing_why refuses `into` first)
for _n in ('D_call_esi', 'U4_handler_escaped_frame', 'R8_vsib_param', 'R8_kmask_param', 'R8_xrstor_param',
           'R8_vldmxcsr_param', 'A8B_fl_callee_jmp_eax'):
    CASE_SWITCHES[_n] = {'FAILED_CELLS': False}
CASES['RS6_cells_unknown_code'] = CASES['R8_xrstor_param']
CALLEE_CODE['RS6_cells_unknown_code'] = CALLEE_CODE['R8_xrstor_param']
RET_LIVE['RS6_cells_unknown_code'] = RET_LIVE['R8_xrstor_param']
NO_RELOC.add('RS6_cells_unknown_code')
EXPECT['RS6_cells_unknown_code'] = (False, 'argument cells' if _rs.DEAD_LEFT and _rs.DEAD_FAILED and _rs.FAILED_CELLS
                                    else "orig's ecx is not in our edx")


# Unit rs6, after the audit aud13b's point 2: reccmp's exact compares texts only, so tools/progress.py counts an exact
# function only where relocsafe.same_bytes finds its bytes the original's up to relocations. RS6_exact_hidden_lock
# (`f0 f3 31 c0` for `31 c0`: both print `xor eax, eax`) and RS6_exact_hidden_rep (`f3 f2 a5` for `a5`): rejected;
# RS6_exact_relocated (a call's and a global's addresses differ, every other byte equal) and RS6_exact_table (a jump
# table's entries, data from reccmp's first `start + n` line on): the same code.
def rs6_cases():
    import relocsafe

    def lines(rows, base):
        out, mem, a = [], {}, base
        for t, h in rows:
            out.append((a, t))
            mem[a] = bytes.fromhex(h)
            a += len(h) // 2
        return out, _rd(lambda x, n: (mem.get(x, b'') + bytes(16))[:n])

    def same(o_rows, r_rows):
        (o, ro), (r, rr) = lines(o_rows, 0x401000), lines(r_rows, 0x501000)
        return relocsafe.same_bytes(o, r, ro, rr)
    _x = [('xor eax, eax', '31c0'), ('ret', 'c3')]
    _tf = [('mov eax, 1', 'b801000000'), ('xor ecx, ecx', '31c9'), ('nop', '90')]  # (RS6_exact_table: 8 bytes)
    _m = [('mov ecx, dword ptr [esp + 4]', '8b4c2404'), ('movsd dword ptr es:[edi], dword ptr [esi]', 'a5'),
          ('ret', 'c3')]
    def walk(code, at=0x401000):
        """FrameInfo of the function at `at`, code {address: hex} (a fresh image each time: finfo keys on it)."""
        mem = {a + i: b for a, h in code.items() for i, b in enumerate(bytes.fromhex(h))}
        img = _rd(lambda a, n: bytes(mem.get(a + i, 0xcc) for i in range(n)))
        return relocsafe.finfo(img, at), img
    # TD's cells, each a pin of its switch (an expected failure with it off): a frame address carried through the x87
    # stack (fild from its pushed slot) to the ret; through the flags (`add eax, 0` sets them from the address, `adc
    # eax, 0` reads them); kept by a write of part of an xmm register (movss of two registers writes the low lane);
    # dropped by a whole write (movd: the precision control); F2: a callee's esp-made address above its entry esp at a wild exit
    # (`lea eax, [esp + 8]; mov edx, esp; mov esp, edx; ret`) is FD in its caller M (`call G2; ret`), marked at M's ret
    # (before: taken for nothing); two offsets at two rets: live_left None (FD for the caller)
    lea = '8d4424f4'
    x87 = lambda: 'st0' in walk({0x401000: lea + '50' + 'db0424' + '58' + '31c0' + 'c3'})[0].dead_left
    flags = lambda: 'eax' in walk({0x401000: lea + '83c000' + 'b800000000' + '83d000' + 'c3'})[0].dead_left
    xmm_part = lambda: 'xmm0' in walk({0x401000: lea + '660f6ec0' + '660f70c000' + 'b800000000' + 'f30f10c1'
                                       + 'c3'})[0].dead_left
    xmm_whole = lambda: 'xmm0' not in walk({0x401000: lea + '660f6ec0' + 'b800000000' + '660f6ec0' + 'c3'})[0].dead_left
    def wild():  # ((unit rs9) with ESP_SCOPE off: with it, M's walk infers no esp after G, which takes eax for FD
        # anyway and hides F2's rule: the mutant runner rmut_rs6's #15)
        old = relocsafe.ESP_SCOPE
        relocsafe.ESP_SCOPE = False
        try:
            return 'eax' in walk({0x401000: 'e81b000000c3', 0x401020: '8d442408' + '89e2' + '89d4' + 'c3'})[0].dead_left
        finally:
            relocsafe.ESP_SCOPE = old
    two = lambda: walk({0x401000: '85c9' + '7405' + '8d442404' + 'c3' + '8d442408' + 'c3'})[0].live_left == {'eax': None}
    cells = lambda: (lambda fi_img: {'xmm1', 'flags'} <= relocsafe.callee_cell_writes(fi_img[1], 0x401000)
                     and 'xmm2' not in relocsafe.callee_cell_writes(fi_img[1], 0x401000))(
        walk({0x401000: '660f6ec8' + '31c0' + 'c3'}))
    # F5's lenient walk past a call whose callee pushes its frame address into its argument cell (K: `lea eax, [esp -
    # 0xc]; pop ecx; pop edx; push eax; push ecx; ret`): G2 (`push 0; call K; add esp, 4; mov eax, 0; ret`) fails its
    # walk there, and its lenient walk goes on: it leaves no mark in its own cells, so its callers are not refused (before:
    # the lenient walk gave up, rs4's scan said it may, and every caller up the call graph failed in turn). Control: G3
    # (`push 0; call K; mov eax, dword ptr [esp]; add esp, 4; ret`) loads the cell: a mark in eax (failed_dead_regs)
    kc = '8d4424f4' + '59' + '5a' + '50' + '51' + 'c3'
    g2 = lambda: not relocsafe.failed_arg_cells(walk({0x401000: '6a00' + 'e839000000' + '83c404' + 'b800000000' + 'c3',
                                                      0x401040: kc})[1], 0x401000)
    g3 = lambda: 'eax' in relocsafe.failed_dead_regs(walk({0x401000: '6a00' + 'e839000000' + '8b0424' + '83c404' + 'c3',
                                                           0x401040: kc})[1], 0x401000)
    # PM's two controls' G, walked alone: its walk fails on the store of the marked part (RS5_part_store_dead: `mov al,
    # [ecx]; mov word ptr [ecx + 2], ax`, ah marked), and where a path holding its own frame address joins
    # (RS5_part_join_framed)
    def g_fails(gc):
        code = {0x401000 + off: h for off, h in [(0, '56'), (1, 'e81a000000')] + gc + [(0x20, '8d4424f8'), (0x24, 'c3')]}
        return 'mov word ptr [ecx + 2], ax' in str(walk(code)[0].dead_read)
    # F5's lenient walk past a store of a mark (G4: `call K; mov dword ptr [0x402000], eax; mov eax, 0; mov ecx, dword
    # ptr [0x402004]; ret`): it goes on, and what it loads from memory after the store is a mark (ecx); before, it
    # gave up and rs4's scan stood (ecx too)
    g4 = lambda: 'ecx' in relocsafe.failed_dead_regs(walk({0x401000: 'e81b000000' + 'a300204000' + 'b800000000'
                                                                    + '8b0d04204000' + 'c3', 0x401020: '8d4424f8c3'})[1],
                                                     0x401000)
    def g_walks(gc):
        code = {0x401000 + off: h for off, h in [(0, '56'), (1, 'e81a000000')] + gc + [(0x20, '8d4424f8'), (0x24, 'c3')]}
        return walk(code)[0].ok
    # G5 (`call K; pop ecx; pop edx; push eax; push ecx; ret`) pushes K's mark into its argument cell: its walk fails
    # on the push, its lenient walk goes on (F5) and sees the cell, so it may leave one there (decision 161's cells)
    g5 = lambda: relocsafe.failed_arg_cells(walk({0x401000: 'e81b000000' + '59' + '5a' + '50' + '51' + 'c3',
                                                  0x401020: '8d4424f8c3'})[1], 0x401000)
    # G6, a loop (`L: mov ecx, dword ptr [0x402000]; call K; mov dword ptr [0x402000], eax; test edx, edx; jne L; mov
    # eax, ecx; ret`): the load before the store reads the mark the last turn stored; the lenient pass that met the
    # load first runs again with mem_dead set from its start (_frame_pass), so ecx is a mark at the ret
    g6 = lambda: 'ecx' in (relocsafe.lenient_dead_regs(walk({
        0x401000: '8b0d00204000' + 'e835000000' + 'a300204000' + '85d2' + '75ec' + '89c8' + 'c3',
        0x401040: '8d4424f8c3'})[1], 0x401000) or ())
    # The calling convention for cells (CELL_CONVENTION): M (`call dword ptr [0x402000]; mov ecx, 0; mov edx, 0; call
    # dword ptr [0x402004]; ret`): the first indirect callee may leave a mark in every cell (DEAD_UNREAD), the second
    # reads none of them (only ecx and edx, written since), so M's walk succeeds; with the switch off it reads every
    # cell and fails. x87 depth after a direct call: G (`call F; fld st(1); fstp st(0); fstp st(0); ret`, F `fld1;
    # ret`) reads its caller's st0 (st(1) after F's push), not st1
    conv = lambda: walk({0x401000: 'ff1500204000' + 'b900000000' + 'ba00000000' + 'ff1504204000' + 'c3'})[0].ok
    net = lambda: relocsafe.callee_cell_reads(walk({0x401000: 'e81b000000' + 'd9c1' + 'ddd8' + 'ddd8' + 'c3',
                                                    0x401020: 'd9e8c3'})[1], 0x401000) & set(relocsafe.ST_CELLS)
    # M2 (`call dword ptr [0x402000]; mov ecx, 0; mov edx, 0; call G; ret`, G `fld st(1); fstp st(0); ret`, which
    # reads its caller's st1): after the indirect call st1 is empty by the convention, so M2's walk succeeds
    conv2 = lambda: walk({0x401000: 'ff1500204000' + 'b900000000' + 'ba00000000' + 'e82b000000' + 'c3',
                          0x401040: 'd9c1ddd8c3'})[0].ok
    # G7, a join (`call K; test edx, edx; je T; jmp S; T: mov dword ptr [0x402000], eax; S: mov ecx, dword ptr
    # [0x402000]; mov eax, 0; ret`): the worklist meets the load on the path that skips the store first, and the path
    # through the store reaches S with the same state, so only the rerun pass gives the load the mark (ecx)
    g7 = lambda: 'ecx' in (relocsafe.lenient_dead_regs(walk({
        0x401000: 'e83b000000' + '85d2' + '7402' + 'eb05' + 'a300204000' + '8b0d00204000' + 'b800000000' + 'c3',
        0x401040: '8d4424f8c3'})[1], 0x401000) or ())
    _rs6_td = [
        ('RS6_cells_lenient_join', g7, relocsafe.DEAD_LEFT and relocsafe.TAINT_LOADS and relocsafe.FAILED_CELLS,
         'G7 loads, after a join, the global one path stored K\'s mark in: a mark in ecx at its ret'),
        ('RS6_cells_convention_st', conv2, not relocsafe.DEAD_LEFT or not relocsafe.DEAD_UNREAD
         or (not relocsafe.TAINT_X87 or relocsafe.CELL_CONVENTION and relocsafe.CELL_READS)
         and (not relocsafe.TAINT_CONTROL or relocsafe.CONTROL_CONVENTION),  # ((unit rs7) TAINT_CONTROL: G's x87
        # arithmetic reads fcw, which M2's indirect call may leave marked; (unit rs8) not with decision 170's
        # convention)
         'after M2\'s indirect call st1 is empty: G\'s read of it meets no mark'),
        # ((unit rs7) the walk fails where the first call's marks reach a cell the second reads: with the convention
        # off, any cell on; with the flags cells, the flags an indirect callee reads, FL_CALL's. (Unit rs8) Decision
        # 169: with the convention an indirect callee reads no status flag either, which was this case's expected
        # failure: it passes now, a pin of 169; the control words with decision 170's convention marked by neither)
        ('RS6_cells_convention', conv, not (relocsafe.DEAD_LEFT and relocsafe.DEAD_UNREAD and (
            not relocsafe.CELL_CONVENTION and (relocsafe.TAINT_SSE or relocsafe.TAINT_X87 or relocsafe.TAINT_FLAGS
                                               or relocsafe.TAINT_CONTROL and not relocsafe.CONTROL_CONVENTION))),
         'M\'s second indirect call reads no cell the first may have marked: its walk succeeds'),
        # (unit rs7) with the flags cells (decision 166) the second call reads the flags the first may have marked
        # (FL_CALL: a call through a pointer reads every flag but AF); M with `test ecx, ecx` before it, which defines
        # them from ecx (FLAGS_DEFINED): the convention's case again
        ('RS7_cells_convention_flags', lambda: walk({0x401000: 'ff1500204000' + 'b900000000' + 'ba00000000' + '85c9'
                                                    + 'ff1504204000' + 'c3'})[0].ok,
         not (relocsafe.DEAD_LEFT and relocsafe.DEAD_UNREAD and (
             not relocsafe.CELL_CONVENTION and (relocsafe.TAINT_SSE or relocsafe.TAINT_X87 or relocsafe.TAINT_FLAGS
                                                or relocsafe.TAINT_CONTROL and not relocsafe.CONTROL_CONVENTION))),
         'M with `test ecx, ecx` before its second indirect call: no flag it reads holds the first\'s mark'),
        ('RS6_cells_net_depth', lambda: net() == {'st0'}, True,
         'G reads st(1) after its callee F pushed one: its caller\'s st0'),
        ('RS6_cells_lenient_loop', g6, relocsafe.DEAD_LEFT and relocsafe.TAINT_LOADS and relocsafe.FAILED_CELLS,
         'G6 loads, in a loop, the global it stores K\'s mark in after: a mark in ecx at its ret'),
        ('RS6_cells_lenient_push', g5, relocsafe.DEAD_LEFT and relocsafe.DEAD_FAILED and relocsafe.FAILED_CELLS,
         'G5 pushes K\'s mark into its argument cell: failed_arg_cells'),
        ('RS6_part_store_walks', lambda: g_walks([(6, '668b01'), (9, '66894102'), (0xd, '5e'), (0xe, 'c3')]),
         not relocsafe.DEAD_LEFT or relocsafe.PART_MARKS, "RS5_part_store's G (`mov ax, [ecx]; mov word ptr [ecx + "
         "2], ax`, eax's upper half marked): its walk succeeds (PM)"),
        ('RS6_cells_lenient_store', g4, True, 'G4 stores K\'s mark and loads ecx from memory: a mark '
         'in ecx'),
        ('RS6_part_store_fails', lambda: g_fails([(6, '8a01'), (8, '66894102'), (0xc, '5e'), (0xd, 'c3')]),
         relocsafe.DEAD_LEFT, "RS5_part_store_dead's G: its walk fails on `mov word ptr [ecx + 2], ax`"),
        ('RS6_part_join_fails', lambda: g_fails([(6, '668b01'), (9, '85d2'), (0xb, '7404'), (0xd, '8d442404'),
                                                 (0x11, '66894102'), (0x15, '5e'), (0x16, 'c3')]), relocsafe.DEAD_LEFT,
         "RS5_part_join_framed's G: its walk fails on the store after the join"),
        ('RS6_cells_lenient_on', g2, not (relocsafe.DEAD_LEFT and relocsafe.DEAD_FAILED and relocsafe.FAILED_CELLS)
         or relocsafe.LENIENT_FAILED and relocsafe.TAINT_LOADS, 'G2 calls K, which leaves its frame address in its argument cell, and drops it: '
         'no mark in its own cells'),
        ('RS6_cells_lenient_load', g3, True, 'G3 loads the cell K wrote after the call: a mark in eax'),
        ('RS6_td_x87_carry', x87, relocsafe.DEAD_LEFT and relocsafe.TAINT_LOADS and relocsafe.TAINT_X87,
         '`lea eax, [esp - 0xc]; push eax; fild dword ptr [esp]; pop eax; xor eax, eax; ret`: st0 holds the address'),
        ('RS6_td_flags_carry', flags, relocsafe.DEAD_LEFT and relocsafe.TAINT_FLAGS,
         '`lea eax, [esp - 0xc]; add eax, 0; mov eax, 0; adc eax, 0; ret`: eax from the flags, from the address'),
        ('RS6_td_xmm_partial', xmm_part, relocsafe.DEAD_LEFT and relocsafe.TAINT_SSE,
         '`lea eax, [esp - 0xc]; movd xmm0, eax; pshufd xmm0, xmm0, 0; mov eax, 0; movss xmm0, xmm1; ret`: movss '
         'writes the low lane only, the others keep the address'),
        ('RS6_td_xmm_whole_control', xmm_whole, True,
         '`...; movd xmm0, eax; mov eax, 0; movd xmm0, eax; ret`: xmm0 written whole from 0'),
        ('RS6_td_wild_above', wild, relocsafe.DEAD_LEFT and relocsafe.ESP_GIVEN,
         'M `call G2; ret`, G2 `lea eax, [esp + 8]; mov edx, esp; mov esp, edx; ret`: FD in M, marked at its ret'),
        ('RS6_td_live_two_offsets', two, relocsafe.DEAD_LEFT and relocsafe.ESP_GIVEN,
         '`test ecx, ecx; je L; lea eax, [esp + 4]; ret; L: lea eax, [esp + 8]; ret`: live_left None'),
        ('RS6_td_cell_reads', lambda: {'st0', 'st1'} <= relocsafe.callee_cell_reads(
            walk({0x401000: 'd9e8' + 'dec2' + 'dec1' + 'c3'})[1], 0x401000), True,
         '`fld1; faddp st(2); faddp st(1); ret` reads its caller\'s st0 and st1 (at depth 1, st(2) is the caller\'s '
         'st1)'),
        ('RS6_td_cell_reads_own', lambda: not relocsafe.callee_cell_reads(
            walk({0x401000: 'd9e8' + 'd9ee' + 'dec1' + 'ddd8' + '660f6ec0' + '660f7ec0' + 'c3'})[1], 0x401000)
         & set(relocsafe.ST_CELLS + relocsafe.XMM_CELLS), True,
         '`fld1; fldz; faddp st(1); fstp st(0); movd xmm0, eax; movd eax, xmm0; ret` reads only what it pushed and '
         'wrote'),
        ('RS6_td_cell_writes', cells, True,
         '`movd xmm1, eax; xor eax, eax; ret` may write xmm1 and the flags, not xmm2 (callee_cell_writes)'),
    ]
    for name, _, on, _ in _rs6_td:
        if not on:
            XFAIL.add(name)
    return [(n, t, w) for n, t, _, w in _rs6_td] + [
        ('RS6_exact_hidden_lock', lambda: same(_x, [('xor eax, eax', 'f0f331c0'), ('ret', 'c3')]) is not None,
         'f0 f3 31 c0 for 31 c0 (the same text): not the same bytes'),
        ('RS6_exact_hidden_rep', lambda: same(_m, [_m[0], ('movsd dword ptr es:[edi], dword ptr [esi]', 'f3f2a5'),
                                                   _m[2]]) is not None,
         'f3 f2 a5 for a5 (the same text): not the same bytes'),
        ('RS6_exact_relocated', lambda: same([('call F (FUNCTION)', 'e8fb0f0000'), ('mov eax, dword ptr [G (DATA)]',
                                               'a100204000'), ('ret', 'c3')],
                                              [('call F (FUNCTION)', 'e8fb1f0000'), ('mov eax, dword ptr [G (DATA)]',
                                               'a100306000'), ('ret', 'c3')]) is None,
         'only a call\'s and a load\'s addresses differ: the same bytes up to relocations'),
        ('RS6_exact_table', lambda: same([('jmp dword ptr [eax*4 + T (DATA)]', 'ff248510104000')] + _tf
                                         + [('ret', 'c3'), ('start + 0xf', '0f104000')],
                                         [('jmp dword ptr [eax*4 + T (DATA)]', 'ff248510105000')] + _tf
                                         + [('ret', 'c3'), ('start + 0xf', '0f105000')]) is None,
         'a jump table\'s entries (data from the first start + n line on; decoded, 0f 10 40 00 and 0f 10 50 00, two '
         'movups, differ in a modrm byte): the same code (unit rs9: its entry the ret\'s line, listing_why, at 0xf so '
         'that decoding it as code differs: the mutant runner rmut_port7\'s #1)'),
        ('RS6_exact_other_encoding', lambda: same([('mov eax, ecx', '89c8'), ('ret', 'c3')],
                                                  [('mov eax, ecx', '8bc1'), ('ret', 'c3')]) is not None,
         '89 c8 for 8b c1 (both `mov eax, ecx`, the same size, no field): not the same bytes'),
    ]


_rs5_decode_cases = decode_cases


def decode_cases():  # noqa: F811 (unit rs6's cases appended)
    return _rs5_decode_cases() + rs6_cases()



# ----------------------------------------------------------------------------------------------------------------------
# The audit aud14b (2026-12-31) of unit rs6's TD, F2, F3, F5, F6 and the exact count's byte check, on worker/rs6
# 6e113e64. Three counterexamples, each an expected failure (XFAIL): relocsafe accepts the pair, and a concrete run of
# both sides (build/scratch/aud14b/py/emu.py, x86-32 with the few x87 instructions they use) returns other values.
#
# AUD14B_cells_fnsave_read (TD's callee_cell_reads: the table's fnsave row has no read of the x87 registers, and
# fnsave stores every one of them): K (`push ecx; lea eax, [esp]; push 0; push 0; push eax; fld tbyte ptr [esp]; add
# esp, 0xc; pop ecx; mov eax, 0; ret`) leaves the address of its save of ecx in st0 (a denormal whose significand is the
# address: fld m80 loads it unconverted; `pop eax` x 3, not `add esp, 0xc`, so that the flags hold no frame address with
# RELOCSAFE_TAINT_FLAGS=1), K's walk shows it (dead_left {st0}). G (`fnsave [0x602000]; mov eax, dword
# ptr [0x60201c]; mov eax, dword ptr [eax]; ret`) stores the x87 state, takes st0's significand and loads through it:
# the slot K saved F's ecx in. G's walk fails on fnsave, and callee_cell_reads(G) is empty, so F's call of G reads no
# cell; reads_marks(G) is false (no callee of G leaves a mark), so G's live-in has no ecx. F (`mov ecx, dword ptr
# [esi]; mov dword ptr [0x600000], ecx; call K; call G; fstp st(0) x 8; ret`, ours edx) returns [esi] in orig, its entry
# ecx in ours. Control AUD14B_cells_fnsave_unread: G loads nothing through it (`mov eax, 0`): safe. The same rows miss
# frstor's, fldenv's and fninit's writes of the x87 stack (callee_cell_writes, _cell_writes in callee_dead_regs's scan;
# probe_frstor.py, rejected today by F5's argument-cell rule) and fnstenv's and fnsave's read of the status word.
_A14_FN = [('call K (FUNCTION)', 'e813080000'), ('call G (FUNCTION)', 'e8ee070000')] + [('fstp st(0)', 'ddd8')] * 8 \
    + [('ret', 'c3')]
_A14_K = [(32, '51'), (33, '8d0424'), (36, '6a00'), (38, '6a00'), (40, '50'), (41, 'db2c24'), (44, '58'), (45, '58'),
          (46, '58'), (47, '59'), (48, 'b800000000'), (53, 'c3')]  # (pops, not `add esp, 0xc`: no flags marked)
for _n, _gr in (('AUD14B_cells_fnsave_read', '8b00'), ('AUD14B_cells_fnsave_unread', 'b800000000')):
    CASES[_n] = _cs([('mov ecx, dword ptr [esi]', '8b0e'), ('mov dword ptr [0x600000], ecx', '890d00006000')] + _A14_FN,
                    [('mov edx, dword ptr [esi]', '8b16'), ('mov dword ptr [0x600000], edx', '891500006000')] + _A14_FN)
    CALLEE_CODE[_n] = _g([(0, 'dd3500206000'), (6, 'a11c206000'), (11, _gr), (11 + len(_gr) // 2, 'c3')] + _A14_K)
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (_n == 'AUD14B_cells_fnsave_unread', None)
_A14_CR = _rs.DEAD_LEFT and _rs.TAINT_X87 and _rs.TAINT_LOADS  # (K's mark in st0, loaded from its slots)
# ((unit rs7) G reads K's marks in st0, in the data pointer (K's fld through esp) or, with the flags cells, in the status
# word (K's fld of a loaded mark): rejected where any is on)
_A14_CR2 = _rs.DEAD_LEFT and (_rs.TAINT_X87 or _rs.TAINT_FLAGS and _rs.TAINT_LOADS)
# (unit rs7) fnsave's row reads every x87 register now (insn_cells), so G reads K's mark in st0 in both: the control is
# rejected too, as a callee that stores a marked general register is (mark_live_in: any read of it), whether or not it
# loads through it; RS7_cells_fnsave_clean is the control the rule leaves safe (no mark on F's x87 stack)
# (unit rs11, F) and G's fnsave stores the x87 instruction pointer K's fld left, a callee's x87 code fip_why does not
# compare: both rejected where FIP_CHECK is on, whatever the marks
EXPECT['AUD14B_cells_fnsave_unread'] = (not _A14_CR2 and not _rs.FIP_CHECK, None)
if not _A14_CR2 and not _rs.FIP_CHECK:
    XFAIL.add('AUD14B_cells_fnsave_read')

# AUD14B_dead_left_fdp (rs4's scan, callee_dead_regs: "none when no instruction of its code reads esp as a value"; TD's
# "every place a value lives is a cell" has no cell for the x87 data pointer): an x87 instruction with a memory operand
# leaves that operand's offset in the FPU data pointer (FDP), and fnstenv and fnsave store it (the SDM, vol. 1, 8.1.8;
# on a processor with CPUID.(EAX=07H,ECX=0):EBX[6] set only an unmasked exception updates it, on the others every such
# instruction). K (`push ecx; fld dword ptr [esp]; fstp st(0); fnstenv [0x602000]; mov eax, dword ptr [0x602014]; pop
# ecx; ret`) hands back the address of its save slot in eax, reading esp only as a base; its walk fails on fnstenv and
# the scan says it leaves none. F (`call K; mov ecx, dword ptr [esi]; mov dword ptr [0x600000], ecx; call J; mov eax,
# dword ptr [eax]; ret`, J `push ecx; pop ecx; ret`, ours edx) loads, through K's address, J's save of ecx at the same
# slot: [esi] in orig, the entry ecx in ours. Control AUD14B_dead_left_fdp_unread: F loads nothing through it.
for _n, _ld in (('AUD14B_dead_left_fdp', ('mov eax, dword ptr [eax]', '8b00')),
                ('AUD14B_dead_left_fdp_unread', ('mov eax, 0', 'b800000000'))):
    _tail = [('call J (FUNCTION)', 'e84e080000'), _ld, ('ret', 'c3')]
    CASES[_n] = _cs([('call K (FUNCTION)', 'e81b080000'), ('mov ecx, dword ptr [esi]', '8b0e'),
                     ('mov dword ptr [0x600000], ecx', '890d00006000')] + _tail,
                    [('call K (FUNCTION)', 'e81b080000'), ('mov edx, dword ptr [esi]', '8b16'),
                     ('mov dword ptr [0x600000], edx', '891500006000')] + _tail)
    CALLEE_CODE[_n] = _g([(32, '51'), (33, 'd90424'), (36, 'ddd8'), (38, 'd93500206000'), (44, 'a114206000'),
                          (49, '59'), (50, 'c3'), (96, '51'), (97, '59'), (98, 'c3')])
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (_n == 'AUD14B_dead_left_fdp_unread', None)
# (unit rs7) the data pointer is a cell now (insn_cells' fdp): K's walk models fnstenv (it stores the data pointer, K's
# frame address, which escapes, and loads it back: eax a frame address at its ret), so F's load through eax is refused.
# The control is rejected too: F leaves K's dead frame address in the data pointer at its ret, which its callers can
# read through (fnstenv), so J's save of ecx there is a read of ecx (F3), and F renames it; RS7_dead_left_fdp_clean is
# the control the rule leaves safe (F's own x87 load through esi overwrites the data pointer first)
_A14_FDP = _rs.DEAD_LEFT and _rs.TAINT_X87
# ((unit rs7) without the data pointer cell K's walk fails on fnstenv, and rs4's scan takes (an x87 operand's frame
# address and a store of the data pointer), so F5 rejects the call of K (FAILED_CELLS), or DEAD_FAILED marks eax;
# with it, F loads through eax (TAINT_LOADS) or F3 exposes the data pointer at F's ret (DEAD_KEPT keeps K's mark there
# across J); with every cell read (no CELL_READS) J reads it)
_A14_FDP_SCAN = _rs.DEAD_LEFT and not _rs.TAINT_X87 and _rs.FAILED_CELLS
_A14_FDP_F3 = _A14_FDP and _rs.MARK_READ_LIVE and _rs.DEAD_KEPT
if not (_A14_FDP and (_rs.TAINT_LOADS or _A14_FDP_F3) or _rs.DEAD_LEFT and not _rs.TAINT_X87
        and (_rs.FAILED_CELLS or _rs.DEAD_FAILED)):
    XFAIL.add('AUD14B_dead_left_fdp')
EXPECT['AUD14B_dead_left_fdp_unread'] = (not (_A14_FDP_F3 or _A14_FDP and not _rs.CELL_READS or _A14_FDP_SCAN), None)
_n = 'RS7_dead_left_fdp_clean'
CASES[_n] = _cs([('call K (FUNCTION)', 'e81b080000'), ('mov ecx, dword ptr [esi]', '8b0e'),
                 ('mov dword ptr [0x600000], ecx', '890d00006000'), ('call J (FUNCTION)', 'e84e080000'),
                 ('fld dword ptr [esi]', 'd906'), ('fstp st(0)', 'ddd8'), ('mov eax, 0', 'b800000000'), ('ret', 'c3')],
                [('call K (FUNCTION)', 'e81b080000'), ('mov edx, dword ptr [esi]', '8b16'),
                 ('mov dword ptr [0x600000], edx', '891500006000'), ('call J (FUNCTION)', 'e84e080000'),
                 ('fld dword ptr [esi]', 'd906'), ('fstp st(0)', 'ddd8'), ('mov eax, 0', 'b800000000'), ('ret', 'c3')])
CALLEE_CODE[_n] = CALLEE_CODE['AUD14B_dead_left_fdp_unread']
NO_RELOC.add(_n)
RET_LIVE[_n] = {'eax'}
# ((unit rs8) with the control cells, on since decision 170: K leaves a mark in fcw, which F's fld reads after J,
# kept across J by DEAD_KEPT and checked at the read by MARK_READ_LIVE; without either, J's call clears it: safe)
EXPECT[_n] = (not (_A14_FDP and (not _rs.CELL_READS or _rs.TAINT_CONTROL and _rs.DEAD_KEPT and _rs.MARK_READ_LIVE)
                   or _A14_FDP_SCAN), None)
# RS7_cells_fnsave_clean: AUD14B_cells_fnsave_unread's F and G, K with no x87 code (`push ecx; pop ecx; mov eax, 0;
# ret`): nothing on F's x87 stack, so G's fnsave reads no mark: safe
_n = 'RS7_cells_fnsave_clean'
CASES[_n] = CASES['AUD14B_cells_fnsave_unread']
CALLEE_CODE[_n] = _g([(0, 'dd3500206000'), (6, 'a11c206000'), (11, 'b800000000'), (16, 'c3'),
                      (32, '51'), (33, '59'), (34, 'b800000000'), (39, 'c3')])
NO_RELOC.add(_n)
RET_LIVE[_n] = {'eax'}
EXPECT[_n] = (True, None)

# AUD14B_cells_convention_below (CELL_CONVENTION's "leaves the x87 stack empty but for st0" applied whatever the
# caller's own x87 stack holds at the call; for the maintainer: decision 167's reading): F (`mov ecx, dword ptr [esi];
# mov dword ptr [0x600000], ecx; push 0 x 3; call K; fld1; mov ecx, 0; mov edx, 0; call dword ptr [0x602000]; mov
# eax, 0; movd xmm0..7, eax; fstp st(0); fstp xword ptr [esp]; mov eax, dword ptr [esp]; mov eax, dword ptr [eax]; pop
# ecx x 3; ret`; pushes and pops, no esp arithmetic, so that the flags hold no frame address with RELOCSAFE_TAINT_FLAGS=1, ours edx; K AUD14B_cells_fnsave_read's) has K's mark in st1 at the indirect call: the walk drops
# st1..st7 there, so after `fstp st(0)` it takes st0 for empty; an indirect callee that leaves the stack as it found it
# (`ret`: no callee can pop what its caller pushed and still follow the convention) leaves the mark there, and F loads
# K's save of its ecx through it. Rejected with RELOCSAFE_NO_CELL_CONVENTION=1 (the call reads st1..st7). The docstring
# justifies the rule by "the x87 stack is empty at a call", a property of F's own code, which the check can read but
# does not check. If decision 167 is read as covering it, this is ASSUMES; else a hole (fix direction: drop st1..st7
# only where the walk knows the caller's x87 stack empty at the call, or keep each position's join).
_A14_CV = lambda r, ld: [(f'mov {r}, dword ptr [esi]', ld), (f'mov dword ptr [0x600000], {r}',
                                                             {'ecx': '890d00006000', 'edx': '891500006000'}[r]),
                         ('push 0', '6a00'), ('push 0', '6a00'), ('push 0', '6a00'), ('call K (FUNCTION)', 'e80d080000'),
                         ('fld1', 'd9e8'),
                         ('mov ecx, 0', 'b900000000'), ('mov edx, 0', 'ba00000000'),
                         ('call dword ptr [0x602000]', 'ff1500206000'), ('mov eax, 0', 'b800000000')] \
    + [(f'movd xmm{i}, eax', f'660f6e{0xc0 + 8 * i:02x}') for i in range(8)] \
    + [('fstp st(0)', 'ddd8'), ('fstp xword ptr [esp]', 'db3c24'), ('mov eax, dword ptr [esp]', '8b0424'),
       ('mov eax, dword ptr [eax]', '8b00'), ('pop ecx', '59'), ('pop ecx', '59'), ('pop ecx', '59'), ('ret', 'c3')]
CASES['AUD14B_cells_convention_below'] = _cs(_A14_CV('ecx', '8b0e'), _A14_CV('edx', '8b16'))
# (unit rs7) F3 off for this case: with the free registers and the data pointer cells (insn_cells), F leaves K's mark at
# its ret (a popped st0, an x87 operand's frame address), so F3 rejects its renaming at `call K` first; the case tests
# the convention's caller half alone
CASE_SWITCHES['AUD14B_cells_convention_below'] = {'MARK_READ_LIVE': False}
CALLEE_CODE['AUD14B_cells_convention_below'] = _g(_A14_K)
NO_RELOC.add('AUD14B_cells_convention_below')
RET_LIVE['AUD14B_cells_convention_below'] = {'eax'}
EXPECT['AUD14B_cells_convention_below'] = (False, None)
# (unit rs7) the convention's caller half checked (CONVENTION_CALLER): st1 holds K's mark at the indirect call, so the
# call keeps the positions' marks, and F's `fstp xword ptr [esp]` stores one
if _rs.CELL_CONVENTION and not _rs.CONVENTION_CALLER or not _A14_CR:
    XFAIL.add('AUD14B_cells_convention_below')


def aud14b_cases():
    """(the audit aud14b) The exact count's byte check (same_bytes). AUD14B_exact_code_after_table (XFAIL): reccmp's
    listing can go on with code after a table (instgen's "a jump table in between code sections"; parse_asm lists the
    sections in order), and same_bytes stops at the first table line, so a hidden prefix there (`f0 f3 31 c0` for `31
    c0`) passes; no listing of either image has code after a table today (build/scratch/aud14b/aftertab.py: 0).
    AUD14B_exact_placeholder (ASSUMES): reccmp names an address it knows no name for `<OFFSETn>`, numbered by first
    use, so two unnamed addresses, each the first, print the same, and same_bytes skips the field: the check takes
    them for the same place. In the 6298 exact functions every placeholder pair was checked by hand (165 lines in 129
    functions, aud14b's phscan.py and phrel.py: the 19 in .rdata hold the same bytes, the 146 in .text, jump and byte
    tables, lie at the same offset from their function's start); the check does not do it."""
    import relocsafe

    def lines(rows, base):
        out, mem, a = [], {}, base
        for t, h in rows:
            if h is None:
                out.append((None, t))
                continue
            out.append((a, t))
            mem[a] = bytes.fromhex(h)
            a += len(h) // 2
        return out, _rd(lambda x, n: (mem.get(x, b'') + bytes(16))[:n])

    def same(o_rows, r_rows, data_o=None, data_r=None, sections=True):
        # (unit rs7) each side's data too ({address: hex}), and its sections: .text from the function's page, .rdata
        # at 0x602000 and 0x61f000, .data at 0x603000 and 0x620000
        (o, ro), (r, rr) = lines(o_rows, 0x401000), lines(r_rows, 0x501000)

        def with_data(rd, data):
            mem = {a + i: b for a, h in (data or {}).items() for i, b in enumerate(bytes.fromhex(h))}
            return _rd(lambda x, n: bytes(mem.get(x + i, c) for i, c in enumerate(rd(x, n))))
        so = lambda a: '.text' if 0x401000 <= a < 0x402000 else '.rdata' if 0x602000 <= a < 0x603000 else \
            '.data' if 0x603000 <= a < 0x604000 else None
        sr = lambda a: '.text' if 0x501000 <= a < 0x502000 else '.rdata' if 0x61f000 <= a < 0x620000 else \
            '.data' if 0x620000 <= a < 0x621000 else None
        return relocsafe.same_bytes(o, r, with_data(ro, data_o), with_data(rr, data_r),
                                    *((so, sr) if sections else (None, None)))
    # (unit rs7) the dispatch's placeholder is the table's address (its first entry's line), as reccmp lists it
    tab = lambda last: [('jmp dword ptr [eax*4 + <OFFSET1>]', 'ff2485' + ('08104000' if last == '31c0' else
                                                                           '08105000')),
                        ('ret', 'c3'), ('Jump table:', None), ('start + 0xc', '0c104000'),
                        ('xor eax, eax', last), ('ret', 'c3')]
    tab_o = tab('31c0')
    tab_r = [r if r[0] != 'start + 0xc' else ('start + 0xc', '0c105000') for r in tab('f0f331c0')]
    tab_r_same = [r if r[0] != 'start + 0xc' else ('start + 0xc', '0c105000') for r in tab('31c0x')]
    tab_r_same = [r if r[1] != '31c0x' else (r[0], '31c0') for r in tab_r_same]
    ph_o = [('mov eax, dword ptr [<OFFSET1>]', 'a110206000'), ('ret', 'c3')]
    ph_r = [('mov eax, dword ptr [<OFFSET1>]', 'a1f0ff6100'), ('ret', 'c3')]
    # TD's rules no case pinned (build/scratch/aud14b/py/rmut_aud14b.py: each of these mutants passed every case): K's
    # frame address in st0 (`lea eax, [esp - 8]; push eax; fild dword ptr [esp]; pop eax; mov eax, 0`, KF below), then
    # `fstp st(1)` (st1 takes it, the pop makes it st0), `fxch st(1); fstp st(0)` after `fldz` (exchanged, then popped
    # into st0), `fld1; ffree st(0); fstp st(0)` (only st(0) freed); after an indirect call, a mark in st0 and xmm0
    # (DEAD_UNREAD's cells) and none in st1 (CELL_CONVENTION); a failed walk's indirect call (rs4's scan) may leave one
    # in a cell; F3's exposure by an x87 cell at the ret; `movss xmm0, xmm1` keeps xmm0's upper lanes, so a callee that
    # stores xmm0 whole reads its caller's xmm0; a nested direct callee's cell reads are its caller's
    def walk(h, at=0x401000):
        mem = {at + i: b for i, b in enumerate(bytes.fromhex(h))}
        img = _rd(lambda a, n: bytes(mem.get(a + i, 0xcc) for i in range(n)))
        return relocsafe.finfo(img, at), img
    kf = '8d4424f850db042458b800000000'
    left = lambda h: walk(h)[0].dead_left
    ind = lambda: (lambda d: {'st0', 'xmm0'} <= d and ('st1' not in d or not relocsafe.CELL_CONVENTION))(
        left('ff1500204000c3'))
    expo = lambda: relocsafe._exposes(type('FI', (), {'dead_left': {'st0'}, 'dead_wild': {}})(), {'eax'})
    scan = lambda: (lambda w: 'xmm0' in relocsafe.callee_dead_regs(w[1], 0x401000))(walk('ff1500204000dbe3c3'))
    pins = [
        ('AUD14B_td_fstp_sti', lambda: 'st0' in left('d9ee' + kf + 'ddd9c3'), 'fldz; K; fstp st(1): the address in st0'),
        ('AUD14B_td_fxch', lambda: 'st0' in left('d9ee' + kf + 'd9c9ddd8c3'),
         'fldz; K; fxch st(1); fstp st(0): the address in st0'),
        ('AUD14B_td_ffree_one', lambda: 'st0' in left(kf + 'd9e8ddc0ddd8c3'),
         'K; fld1; ffree st(0); fstp st(0): the address in st0'),
        ('AUD14B_td_indirect_cells', ind, 'after `call dword ptr [0x402000]`: a mark in st0 and xmm0, none in st1'),
        ('AUD14B_td_failed_scan_cells', scan, 'a failed walk with an indirect call may leave a mark in xmm0'),
        ('AUD14B_td_exposed_by_cell', expo, 'a mark in st0 at the ret exposes'),
        ('AUD14B_td_movss_reads', lambda: 'xmm0' in relocsafe.callee_cell_reads(walk('f30f10c10f290500204000c3')[1],
                                                                                0x401000),
         '`movss xmm0, xmm1; movaps [0x402000], xmm0`: reads its caller\'s xmm0'),
        ('AUD14B_td_nested_reads', lambda: 'xmm3' in relocsafe.callee_cell_reads(
            walk('e81b000000c3' + 'cc' * 26 + '660f7ed8c3')[1], 0x401000), '`call H; ret`, H `movd eax, xmm3`: reads xmm3'),
    ]
    for name, _, _ in pins:
        need = {'AUD14B_td_indirect_cells': relocsafe.DEAD_LEFT and relocsafe.DEAD_UNREAD and relocsafe.TAINT_SSE
                and relocsafe.TAINT_X87,
                'AUD14B_td_failed_scan_cells': relocsafe.DEAD_LEFT and relocsafe.DEAD_UNREAD and relocsafe.TAINT_SSE}.get(
            name, relocsafe.DEAD_LEFT and relocsafe.TAINT_X87 and relocsafe.TAINT_LOADS if name in (
                'AUD14B_td_fstp_sti', 'AUD14B_td_fxch', 'AUD14B_td_ffree_one') else True)
        if not need:
            XFAIL.add(name)
    return pins + [
        ('AUD14B_exact_code_after_table', lambda: same(tab_o, tab_r) is not None,
         'code after a jump table, f0 f3 31 c0 for 31 c0: not the same bytes'),
        ('AUD14B_exact_placeholder', lambda: same(ph_o, ph_r, {0x602010: '01000000'}, {0x61fff0: '02000000'})
         is not None, '`mov eax, dword ptr [<OFFSET1>]` at 0x602010 and at 0x61fff0, other bytes there: not shown the '
         'same place'),
        # (unit rs7) same_bytes's placeholder rule and code after a table, each way
        ('RS7_exact_after_table_control', lambda: same(tab_o, tab_r_same) is None,
         'the same listing, 31 c0 on both sides after the table: the same bytes'),
        ('RS7_exact_placeholder_rdata', lambda: same(ph_o, ph_r, {0x602010: '01020304'}, {0x61fff0: '01020304'})
         is None, 'the same, the same bytes at both .rdata addresses: one place'),
        ('RS7_exact_placeholder_nosect', lambda: same(ph_o, ph_r, {0x602010: '01020304'}, {0x61fff0: '01020304'},
                                                       sections=False) is not None,
         'the same with no sections given: not known'),
        ('RS7_exact_placeholder_data', lambda: same([('mov eax, dword ptr [<OFFSET1>]', 'a110306000'), ('ret', 'c3')],
                                                    [('mov eax, dword ptr [<OFFSET1>]', 'a110006200'), ('ret', 'c3')])
         is not None, 'a placeholder in writable .data: its contents not known'),
        ('RS7_exact_placeholder_text_offset', lambda: same(tab_o, [r if r[0] != 'jmp dword ptr [eax*4 + <OFFSET1>]'
                                                                    else (r[0], 'ff24850c105000') for r in tab_r_same])
         is not None, 'the dispatch\'s table at another offset from the start in ours: not one place'),
        ('RS7_exact_placeholder_same_value', lambda: same([('or edx, <OFFSET1>', '81ca00804200'), ('ret', 'c3')],
                                                          [('or edx, <OFFSET1>', '81ca00804200'), ('ret', 'c3')]) is None,
         '`or edx, 0x428000` on both sides (a constant reccmp took for an address): the same bytes'),
        ('RS7_exact_placeholder_reuse', lambda: same(
            [('mov eax, dword ptr [<OFFSET1>]', 'a110206000'), ('mov ecx, dword ptr [<OFFSET1>]', '8b0d10206000'),
             ('ret', 'c3')],
            [('mov eax, dword ptr [<OFFSET1>]', 'a1f0ff6100'), ('mov ecx, dword ptr [<OFFSET1>]', '8b0df4ff6100'),
             ('ret', 'c3')]) is not None, '<OFFSET1> for two addresses in ours: not one place'),
    ]


_rs6_decode_cases = decode_cases


def decode_cases():  # noqa: F811 (the audit aud14b's cases appended)
    return _rs6_decode_cases() + aud14b_cases()


def rs7_cases():
    """(unit rs7, after the audit aud14b) Pins for the cells insn_cells gives (each fails without its rule): a register
    the stack no longer holds keeps its contents (stfree: a pop, ffree), fnsave reads and frstor, fldenv and fninit write
    the whole x87 state, the data pointer takes an x87 memory operand's address (written whole: a later operand through
    a pointer overwrites it), is read by fnstenv, makes rs4's scan take where it is read, and escapes the frame at a
    call that may read it; the walk models the x87-state rows."""
    import relocsafe

    def walk(code):
        mem = {}
        for at, h in code.items():
            mem.update({at + i: b for i, b in enumerate(bytes.fromhex(h))})
        img = _rd(lambda a, n: bytes(mem.get(a + i, 0xcc) for i in range(n)))
        return relocsafe.finfo(img, 0x401000), img
    kf = '8d4424f850db042458b800000000'  # (aud14b's K: its frame address in st0)
    left = lambda h: walk({0x401000: h})[0].dead_left
    st = set(relocsafe.ST_CELLS)
    reads = lambda h: relocsafe.callee_cell_reads(walk({0x401000: h})[1], 0x401000)
    writes = lambda h: relocsafe.callee_cell_writes(walk({0x401000: h})[1], 0x401000)
    scan = lambda h: relocsafe.callee_dead_regs(walk({0x401000: h})[1], 0x401000)
    x87 = relocsafe.DEAD_LEFT and relocsafe.TAINT_X87
    # F: `push ecx; push ecx; fld dword ptr [esp]; fstp st(0); call G; pop ecx; pop ecx; ret`, G `fnstenv [0x402000];
    # ret`: the data pointer holds F's frame address at the call, and G may store it: the frame escapes, so the first
    # push (no x87 operand touched its slot) is no save
    esc = lambda g: 0x401000 not in walk({0x401000: '5151' + 'd90424' + 'ddd8' + 'e834000000' + '5959' + 'c3',
                                          0x401040: g})[0].saves
    pins = [
        ('RS7_td_stfree_pop', lambda: 'stfree' in left(kf + 'ddd8c3'), x87 and relocsafe.TAINT_LOADS,
         'K; fstp st(0): the popped register keeps the address (stfree)'),
        ('RS7_td_stfree_ffree', lambda: (lambda d: 'stfree' in d and 'st0' not in d)(left(kf + 'ddc0c3')),
         x87 and relocsafe.TAINT_LOADS, 'K; ffree st(0): st0 empty, its register keeps the address (stfree)'),
        ('RS7_td_fnsave_reads', lambda: st | {'stfree', 'fdp'} <= reads('dd3500204000c3'), True,
         '`fnsave [0x402000]; ret` reads every x87 register, the freed ones and the data pointer'),
        ('RS7_td_frstor_writes', lambda: st | {'stfree', 'fdp'} <= writes('dd2500204000c3'), True,
         '`frstor [0x402000]; ret` writes every x87 register and the data pointer'),
        ('RS7_td_fldenv_writes', lambda: st | {'stfree', 'fdp'} <= writes('d92500204000c3'), True,
         '`fldenv [0x402000]; ret` writes every position (its tag word), the data pointer'),
        ('RS7_td_fninit_writes', lambda: st | {'fdp'} <= writes('dbe3c3'), True,
         '`fninit; ret` writes every position and the data pointer'),
        ('RS7_td_fnstenv_reads', lambda: st | {'fdp'} <= reads('d93500204000c3'), True,
         '`fnstenv [0x402000]; ret` reads every position (its tag word) and the data pointer'),
        ('RS7_td_fdp_frame', lambda: 'fdp' in left('d9442404ddd8c3'), x87,
         '`fld dword ptr [esp + 4]; fstp st(0); ret`: a frame address in the data pointer'),
        ('RS7_td_fdp_overwritten', lambda: 'fdp' not in left('d9442404d901ddd8ddd8c3'), True,
         '`fld dword ptr [esp + 4]; fld dword ptr [ecx]; ...; ret`: the second operand\'s address replaces it'),
        ('RS7_td_fdp_own_read', lambda: 'fdp' not in reads('d901ddd8d93500204000c3'), True,
         '`fld dword ptr [ecx]; fstp st(0); fnstenv [0x402000]; ret` reads its own data pointer, not its caller\'s'),
        ('RS7_scan_fdp_left', lambda: set(scan('d9442404ddd8c3')) == ({'fdp'} if x87 else set()), True,
         'rs4\'s scan of `fld dword ptr [esp + 4]; fstp st(0); ret`: it may leave its frame address in the data '
         'pointer only'),
        ('RS7_scan_fdp_read', lambda: 'eax' in scan('d9442404ddd8d93500204000a114204000c3'), True,
         'rs4\'s scan with fnstenv after it, eax loaded from the stored environment: it may leave one in eax'),
        ('RS7_walk_fnsave', lambda: walk({0x401000: 'dd3500204000dd2500204000c3'})[0].ok, x87,
         'the walk models `fnsave [0x402000]; frstor [0x402000]; ret`'),
        # (without the data pointer cell the frame escapes too: G's walk fails on fnstenv; with every cell read, at
        # any call: the control escapes)
        ('RS7_fdp_escape', lambda: esc('d93500204000c3') and not esc('c3'), relocsafe.CELL_READS or not x87,
         'a call whose callee may store the data pointer (fnstenv) while it holds a frame address: an escape'),
        # aud14b's two gaps no case pinned: a frame address as an index (a value read through a table indexed by its
        # bits: `mov eax, esp` copies it with no escape, so only the index rule marks ecx), and a string instruction
        # through a frame address (lodsd through esi = esp loads the pushed slot, which holds the flags `add esp, 4`
        # left: a frame address). The second marks eax by two rules: the slot's taint (_mem_taint's string rule) and
        # lodsd's read of esi as a value (the table's implicit registers, value_reads), so aud14b's mutant of the
        # first alone is equivalent (a mark, not a frame address, in a slot comes only with a lenient walk's
        # mem_dead, which marks every load)
        ('RS7_td_index_frame', lambda: 'ecx' in left('89e0' + '8b0c4500204000' + 'b800000000' + 'c3'),
         relocsafe.DEAD_LEFT and relocsafe.TAINT_LOADS,
         '`mov eax, esp; mov ecx, dword ptr [eax*2 + 0x402000]; mov eax, 0; ret`: ecx read by a frame address\'s bits'),
        ('RS7_td_string_frame', lambda: 'eax' in left('51' + '83c404' + '9c' + '89e6' + 'ad' + '59' + 'b900000000'
                                                      + 'c3'),
         relocsafe.DEAD_LEFT,
         '`push ecx; add esp, 4; pushfd; mov esi, esp; lodsd; pop ecx; mov ecx, 0; ret`: lodsd loads the pushed flags'),
        # the zero idiom (ZERO_CLEARS): `xor eax, eax` writes 0, a frame address or a callee's mark there is gone
        ('RS7_zero_clears_frame', lambda: 'eax' not in left('8d4424f8' + '31c0' + 'c3'), relocsafe.ZERO_CLEARS,
         '`lea eax, [esp - 8]; xor eax, eax; ret`: no frame address left in eax'),
        ('RS7_zero_clears_mark', lambda: 'eax' not in walk({0x401000: 'e81b000000' + '29c0' + 'c3',
                                                            0x401020: '8d4424f8c3'})[0].dead_left,
         relocsafe.ZERO_CLEARS or not relocsafe.DEAD_LEFT, '`call K; sub eax, eax; ret`, K leaving its frame address in '
         'eax: none left'),
        ('RS7_zero_part_keeps', lambda: 'eax' in walk({0x401000: 'e81b000000' + '30c0' + 'c3',
                                                       0x401020: '8d4424f8c3'})[0].dead_left,
         relocsafe.DEAD_LEFT, '`call K; xor al, al; ret`: the rest of eax keeps the mark'),
        ('RS7_zero_other_keeps', lambda: 'eax' in left('8d4424f8' + '31c8' + 'c3')
         and 'eax' in left('8d4424f8' + '83e804' + 'c3'), relocsafe.DEAD_LEFT,
         '`lea eax, [esp - 8]; xor eax, ecx; ret` and `...; sub eax, 4; ret`: no zero idiom, the frame address stays'),
        ('RS7_td_fdp_framed_reg', lambda: 'fdp' in left('89e6' + 'd906' + 'ddd8' + 'c3'),
         relocsafe.DEAD_LEFT and relocsafe.TAINT_X87,
         '`mov esi, esp; fld dword ptr [esi]; fstp st(0); ret`: a frame address through esi in the data pointer'),
        ('RS7_scan_stfree_positions', lambda: 'st7' in relocsafe.callee_cell_reads(walk({
            0x401000: 'd9e8' + 'e819000000' + 'c3', 0x401020: 'dd3500204000' + 'c3'})[1], 0x401000),
         True,
         'M `fld1; call K; ret`, K `fnsave [0x402000]; ret`: K stores the free registers, which may be any its '
         'caller\'s stack held: M reads st7 too'),
        # FLAGS_DEFINED (decision 166's precise rule): an instruction that defines every flag of a cell writes it from
        # what it reads alone; one that leaves a flag of it (inc: CF; test: AF undefined) keeps the old taint
        ('RS7_flags_defined_clears', lambda: 'eax' not in left('8d4424f4' + '83c000' + '85c9' + 'b800000000' + '83d000'
                                                               + 'c3'),
         relocsafe.FLAGS_DEFINED or not (relocsafe.DEAD_LEFT and relocsafe.TAINT_FLAGS),
         '`lea eax, [esp - 0xc]; add eax, 0; test ecx, ecx; mov eax, 0; adc eax, 0; ret`: CF from test, not the address'),
        ('RS7_flags_inc_keeps', lambda: 'eax' in left('8d4424f4' + '83c000' + '41' + 'b800000000' + '83d000' + 'c3'),
         relocsafe.DEAD_LEFT and relocsafe.TAINT_FLAGS,
         '`lea eax, [esp - 0xc]; add eax, 0; inc ecx; mov eax, 0; adc eax, 0; ret`: inc leaves CF, the address\'s'),
        ('RS7_flags_af_kept', lambda: 'eax' in left('8d4c24f4' + '83c100' + '31c0' + '85d2' + '9f' + 'b900000000'
                                                    + 'c3'),
         relocsafe.DEAD_LEFT and relocsafe.TAINT_FLAGS and relocsafe.FLAGS_STRICT,
         '`lea ecx, [esp - 0xc]; add ecx, 0; xor eax, eax; test edx, edx; lahf; mov ecx, 0; ret`: AF, undefined after '
         'xor and test, the address\'s: in ah'),
        ('RS7_flags_af_defined', lambda: 'eax' not in left('8d4c24f4' + '83c100' + '31c0' + '01d2' + '9f'
                                                           + 'b900000000' + 'c3'),
         relocsafe.FLAGS_DEFINED or not (relocsafe.DEAD_LEFT and relocsafe.TAINT_FLAGS),
         '`lea ecx, [esp - 0xc]; add ecx, 0; xor eax, eax; add edx, edx; lahf; mov ecx, 0; ret`: add defines every '
         'flag, AF too: ah clean'),
    ]
    out = []
    for name, test, need, what in pins:
        if not need:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


_aud14b_decode_cases = decode_cases


_OM_IMAGES = []  # (the test images live to the end: offsetmatch.callee_pop caches by id)


def relocsafe_decode(h, at=0x401000):
    import relocsafe
    b = bytes.fromhex(h) + b"\xcc" * 16
    return relocsafe.decode(at, "?", _rd(lambda a, n: b[a - at:a - at + n]))


def rs7_om_cases():
    """(unit rs7, after unit fx11's finding in dfequiv) tools/progress.py counts offsetmatch.find's functions, whose
    R4-R6 (aligned_rules) walk the code by capstone's names: Aligned's successors, is_branch and depths, and
    callee_pop's `ret N`. capstone reads some prefixes into the name (`bnd jmp`, `repz ret`) and names the 16-bit and
    far transfers as near ones; offsetmatch.kind_why refuses each from its bytes. OM_kind_names: each form refused,
    the plain ones not; OM_callee_pop_repz_ret (`f3 c3` then `ret 8`: walked past, 8 for a callee that pops 0),
    OM_callee_pop_bnd_jmp (`bnd jmp` to a `ret 8` over a `ret 4`: 4 read) and OM_callee_pop_16bit (`66 c2 04 00`
    pops 2 + 4 bytes: 4 read) give None; OM_aligned_bnd_jmp: Aligned not ok over a `bnd jmp`; their controls."""
    import offsetmatch as om
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True

    class Img:
        def __init__(self, code, base=0x401000):
            self.mem = {base + i: b for i, b in enumerate(bytes.fromhex(code))}
            self.sections = TEST_SECTIONS  # (unit rs11: in_code refuses an image with none)
            _OM_IMAGES.append(self)

        def read(self, va, n):
            return bytes(self.mem.get(va + i, 0xcc) for i in range(n))

    def why(h):
        return om.kind_why(next(md.disasm(bytes.fromhex(h), 0x401000)))
    refused = ["f2eb02", "f27402", "3eeb02", "f3c3", "f2c3", "f2e8fbffffff", "3ee8fbffffff", "66e80000", "66e90000",
               "66c3", "66c20400", "67e302", "67e2fe", "ff1d00104000", "ff2d00104000", "9a000000001000",
               "ea000000001000", "cb", "ca0400", "cf", "66ff2500104000", "66ff1500104000"]
    plain = ["eb02", "7402", "2e7402", "c3", "c20400", "e8fbffffff", "e9fbffffff", "ff1500104000", "ff2500104000",
             "ff24850c104000", "e2fe", "e302", "f3a5", "f3ae", "f00100", "31c0", "6650", "66b80100"]

    def pop(code):
        return om.callee_pop(Img(code), 0x401000)

    def aligned(code, addrs):
        return om.Aligned(Img(code), [(a, "") for a in addrs]).ok
    return [
        ('OM_kind_names', lambda: all(why(h) for h in refused) and not any(why(h) for h in plain),
         'kind_why refuses `bnd jmp`, `bnd je`, `notrack jmp`, `repz ret`, `bnd ret`, `bnd call`, the 16-bit and far '
         'transfers, and none of the plain forms'),
        ('OM_callee_pop_repz_ret', lambda: pop('f3c3' + 'c20800') is None,
         '`repz ret; ret 8`: no `ret N` read (the callee pops 0, a walk past it reads 8)'),
        ('OM_callee_pop_bnd_jmp', lambda: pop('f2eb03' + 'c20400' + 'c20800') is None,
         '`bnd jmp L; ret 4; L: ret 8`: no `ret N` read (a walk past the jump reads 4)'),
        ('OM_callee_pop_16bit', lambda: pop('66c20400') is None,
         '`66 c2 04 00` (pops a 2-byte return address and 4): no `ret N` read'),
        ('OM_callee_pop_control', lambda: pop('eb03' + 'c20400' + 'c20800') == 8 and pop('c3') == 0,
         '`jmp L; ret 4; L: ret 8`: 8; `ret`: 0'),
        ('OM_aligned_bnd_jmp', lambda: not aligned('f2eb03' + 'c20400' + 'c20800', [0x401000, 0x401003, 0x401006]),
         'Aligned over `bnd jmp L; ret 4; L: ret 8`: not ok'),
        ('OM_aligned_control', lambda: aligned('eb03' + 'c20400' + 'c20800', [0x401000, 0x401002, 0x401005]),
         'Aligned over `jmp L; ret 4; L: ret 8`: ok'),
        # relocsafe's own table takes a row by capstone's name: `ff /3` (a far call through memory) is named `call`
        # with a 4-byte operand, the near form's (transfer_why)
        ('RS7_far_call_refused', lambda: all(relocsafe_decode(h).barrier for h in ('ff1d00104000', 'ff18', 'ff5d08'))
         and not any(relocsafe_decode(h).barrier for h in ('ff1500104000', 'ff10', 'e8fbffffff')),
         '`call ptr [0x401000]` (ff 1d), `call ptr [eax]`, `call ptr [ebp + 8]`: barriers; the near forms calls'),
    ]


def decode_cases():  # noqa: F811 (unit rs7's cases appended)
    return _aud14b_decode_cases() + rs7_cases() + rs7_om_cases()


_rs7_decode_cases = decode_cases


def _image_walk(code):
    """finfo of the code at 0x401000 in an image of the given {address: hex bytes} (int3 elsewhere), and its read."""
    import relocsafe
    mem = {}
    for at, h in code.items():
        mem.update({at + i: b for i, b in enumerate(bytes.fromhex(h))})
    img = _rd(lambda a, n: bytes(mem.get(a + i, 0xcc) for i in range(n)))
    return relocsafe.finfo(img, 0x401000), img


class _Sections:
    """A stand-in for offsetmatch.Image's sections: (name, characteristics) each."""
    def __init__(self, *secs):
        self.sections = [(n, 0x401000 + 0x1000 * k, 0x402000 + 0x1000 * k, ch) for k, (n, ch) in enumerate(secs)]


def rs8_cases():
    """(unit rs8) Pins of the maintainer's decisions 168 and 170 (169's pin is RS6_cells_convention, an expected failure
    until now). 168: tools/progress.py refuses to count where an executable section of either image is writable
    (writable_code): a section of code or execute with write is named, one without either is not; both images have
    none. 170: the control words are cells by default (TAINT_CONTROL): K2 (`lea eax, [esp - 8]; push eax; fldcw word ptr
    [esp]; pop eax; mov eax, 0; ret`) leaves its frame address in fcw; a direct callee's mark there reaches the caller's
    x87 store (its code is read: F `call K2; fld1; fstp dword ptr [0x402010]; ret` fails); an indirect callee leaves
    none with the convention (M4 `call dword ptr [0x402000]; fld1; fstp dword ptr [0x402010]; ret` walks; it fails
    without it). And 169's other half: a direct callee still reads the flags its code reads (F2 `call K; call G; ret`, K
    leaving its frame address in the flags, G `adc eax, 0; mov dword ptr [0x402000], eax; ret`: F2's walk fails)."""
    import relocsafe
    import progress
    import offsetmatch
    rs = relocsafe
    left = lambda h: _image_walk({0x401000: h})[0].dead_left
    ok = lambda code: _image_walk(code)[0].ok
    k2 = '8d4424f8' + '50' + 'd92c24' + '58' + 'b800000000' + 'c3'
    k = '8d4424f8' + '83c000' + 'b800000000' + 'c3'  # (lea eax, [esp - 8]; add eax, 0; mov eax, 0; ret: flags FD)
    wc = progress.writable_code
    # (the two images: by the tools' own root, else by the working folder, where a copy of tools/ runs, a mutant's)
    images = [x if x.exists() else Path.cwd() / x.relative_to(offsetmatch.ROOT)
              for x in (offsetmatch.ORIG, offsetmatch.RECOMP)]
    images = [x for x in images if x.exists()]
    pins = [
        ('RS8_writable_code', lambda: wc(_Sections(('.text', 0xE0000020), ('.data', 0xC0000040))) == ['.text']
         and wc(_Sections(('.text', 0x60000020), ('.x', 0xA0000000), ('.y', 0x80000020))) == ['.x', '.y']
         and wc(_Sections(('.text', 0x60000020), ('.data', 0xC0000040), ('.shr', 0xD0000040))) == [], True,
         'writable_code names a writable section of code or execute, and no other'),
        ('RS8_writable_code_images', lambda: bool(images) and not any(wc(offsetmatch.Image(x)) for x in images), True,
         'neither image has a writable executable section (their .text is read and execute only)'),
        ('RS8_control_default', lambda: rs.TAINT_CONTROL and rs.CONTROL_CONVENTION,
         not os.environ.get('RELOCSAFE_NO_TAINT_CONTROL') and not os.environ.get('RELOCSAFE_NO_CONTROL_CONVENTION'),
         'TAINT_CONTROL and its convention on by default (decision 170)'),
        ('RS8_control_tracked', lambda: 'fcw' in left(k2), rs.DEAD_LEFT and rs.TAINT_CONTROL and rs.TAINT_LOADS,
         'K2 loads its own frame address into fcw (fldcw from the slot it pushed): fcw in its dead_left'),
        ('RS8_control_direct', lambda: not ok({0x401000: 'e81b000000' + 'd9e8' + 'd91d10204000' + 'c3', 0x401020: k2}),
         rs.DEAD_LEFT and rs.TAINT_CONTROL and rs.TAINT_LOADS,
         'F: K2 leaves a mark in fcw, which F\'s fld1 and fstp read, and the fstp stores: F\'s walk fails'),
        ('RS8_control_convention', lambda: ok({0x401000: 'ff1500204000' + 'd9e8' + 'd91d10204000' + 'c3'}),
         not (rs.DEAD_LEFT and rs.DEAD_UNREAD and rs.TAINT_CONTROL and not rs.CONTROL_CONVENTION),
         'M4: its indirect callee leaves no mark in fcw (decision 170\'s convention): its walk succeeds'),
        ('RS8_flags_direct_read', lambda: not ok({0x401000: 'e81b000000' + 'e836000000' + 'c3', 0x401020: k,
                                                 0x401040: '83d000' + 'a300204000' + 'c3'}),
         rs.DEAD_LEFT and rs.TAINT_FLAGS and rs.FLAGS_CALL and rs.CELL_READS or rs.DEAD_LEFT and rs.TAINT_FLAGS
         and not rs.CELL_READS,
         'F2: K leaves a mark in the flags, G (direct) reads CF: F2\'s walk fails (decision 169 is an indirect '
         'callee\'s only)'),
    ]
    out = []
    for name, test, need, what in pins:
        if not need:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


class _OmImg:
    """A stand-in for offsetmatch.Image: code (hex) at each address of code (int3 elsewhere), and sections [(name, lo,
    hi, characteristics)]."""
    def __init__(self, code, sections=((".text", 0x401000, 0x402000, 0x60000020), (".rdata", 0x402000, 0x403000,
                                                                                    0x40000040),
                                       (".data", 0x403000, 0x404000, 0xC0000040))):
        self.mem = {}
        for at, h in code.items():
            self.mem.update({at + i: b for i, b in enumerate(bytes.fromhex(h))})
        self.sections = list(sections)
        _OM_IMAGES.append(self)

    def read(self, va, n):
        return bytes(self.mem.get(va + i, 0xcc) for i in range(n))

    def section(self, va):
        return next((x for x in self.sections if x[1] <= va < x[2]), None)


def _om_listing(rows, base=0x401000):
    """[(address, text)] and the code {base: hex} of rows [(text, hex)], laid out from base."""
    lines, code, a = [], {}, base
    for t, h in rows:
        lines.append((a, t))
        code[a] = h
        a += len(h) // 2
    return lines, code


def rs8_om_cases():
    """(unit rs8, after unit rs7's open point 5) offsetmatch's byte check of every paired line (listing_bytes_why): a
    pair of lines of equal text whose bytes differ outside the displacement and immediate fields (OM_bytes_hidden:
    `3e 31 c0` and `f3 31 c0`, both `xor eax, eax`; by the diff's pairing and by index), one whose placeholder is no
    one place (OM_bytes_placeholder: `<OFFSET1>` in .data, other addresses), and a pair of differing texts with other
    prefixes (OM_bytes_prefix: `f3 a1` and `f2 a1`, which print without them) are refused; the same bytes, and a
    placeholder in .rdata over the same bytes, are not (OM_bytes_control)."""
    import offsetmatch as om

    def why(o_rows, r_rows, by_index=False, data_o=None, data_r=None):
        (ol, oc), (rl, rc) = _om_listing(o_rows), _om_listing(r_rows, 0x401100)
        oc.update(data_o or {})
        rc.update(data_r or {})
        import difflib
        codes = difflib.SequenceMatcher(None, [t for _, t in ol], [t for _, t in rl], autojunk=False).get_opcodes()
        return om.listing_bytes_why(ol, rl, codes, by_index, _OmImg(oc), _OmImg(rc))
    xo = [('push esi', '56'), ('xor eax, eax', '3e31c0'), ('pop esi', '5e'), ('ret', 'c3')]
    xr = [('push esi', '56'), ('xor eax, eax', 'f331c0'), ('pop esi', '5e'), ('ret', 'c3')]
    ph = lambda a: [('mov eax, dword ptr [<OFFSET1>]', 'a1' + a), ('ret', 'c3')]
    po = [('mov eax, dword ptr [0x402000]', 'f3a100204000'), ('ret', 'c3')]
    pr = [('mov eax, dword ptr [0x402100]', 'f2a100214000'), ('ret', 'c3')]
    return [
        ('OM_bytes_hidden', lambda: why(xo, xr) is not None and why(xo, xr, True) is not None,
         '`3e 31 c0` and `f3 31 c0` (both `xor eax, eax`), paired by the diff or by index: other bytes'),
        ('OM_bytes_placeholder', lambda: why(ph('10304000'), ph('20304000')) is not None,
         '`mov eax, dword ptr [<OFFSET1>]` in .data at two addresses: no one place'),
        ('OM_bytes_prefix', lambda: why(po, pr, True) is not None and why(po, pr) is not None,
         '`f3 a1 ...` and `f2 a1 ...`, texts differing in the address only (by index, by the diff\'s replace '
         'block): other prefixes'),
        ('OM_bytes_control', lambda: why(xo, xo) is None and why(ph('10204000'), ph('20204000'), False,
                                                                {0x402010: '01020304'}, {0x402020: '01020304'}) is None,
         'the same bytes; a placeholder in .rdata over the same four bytes: none refused'),
    ]


def rs8_om_kind_cases():
    """(unit rs8, after the audit aud15a's family: transfers no walk followed) offsetmatch's walks take every kind from
    om_kind, one dispatch: xbegin, xabort, xend, the system calls and int n, into, int1, the far returns, lcall, ljmp
    and the privileged sysexit and sysret are refused, int3, ud2 and hlt are traps (OM_kind_dispatch); callee_pop gives
    no pop past a refused kind (OM_callee_pop_xbegin: `xbegin L; ret 4; L: ret 8`, read 4 before; OM_callee_pop_syscall:
    `sysenter; ret 4`, `int 0x2e; ret 4`, `into; ret 4`), nor where its cap cut a path (OM_callee_pop_cap: `je LONG; ret
    4; LONG: 500 nops; ret 8`, read 4 before); callee_pop_balanced none where a ret runs below the entry esp
    (OM_callee_pop_pushed_ret: `push dword ptr [esp]; ret 4` pops nothing, callee_pop reads 4); its controls (an ebp
    frame with a stdcall callee, an aligned frame left by leave); Aligned.depths takes that pop (OM_aligned_pushed_ret);
    Aligned is not ok over xbegin (OM_aligned_xbegin), and R8's bounded_extent ends at one (OM_extent_syscall)."""
    import offsetmatch as om
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    kind = lambda h: om.om_kind(next(md.disasm(bytes.fromhex(h) + b"\x90" * 8, 0x401000)))[0]
    refused = ["c7f800000000", "c6f800", "0f01d5", "cd80", "cd2e", "f1", "ce", "0f34", "0f05", "0f35", "0f07", "cf",
               "cb", "ca0400", "9a000000001000", "ea000000001000", "ff1d00104000", "f2eb02", "66c3"]
    plain = {"31c0": "fall", "e8fbffffff": "call", "ff1500104000": "call", "eb02": "jump", "ff24850c104000": "jump",
             "7402": "jcc", "e2fe": "jcc", "e302": "jcc", "c3": "ret", "c20400": "ret", "cc": "trap", "0f0b": "trap",
             "f4": "trap", "f3a5": "fall", "ff3424": "fall"}
    pop = lambda h, extra=None: om.callee_pop(_OmImg({0x401000: h, **(extra or {})}), 0x401000)
    bal = lambda h, extra=None: om.callee_pop_balanced(_OmImg({0x401000: h, **(extra or {})}), 0x401000)
    frame = '55' + '8bec' + '83ec08' + '56' + '6a00' + 'e832000000' + '5e' + '8be5' + '5d' + 'c20800'
    aligned_leave = '55' + '8bec' + '83e4f0' + '83ec04' + 'c9' + 'c3'
    xb = 'c7f803000000' + 'c20400' + 'c20800'

    def depth3(k):
        d = om.Aligned(_OmImg({0x401000: '6a01' + 'e839000000' + 'c3', 0x401040: k}),
                       [(a, "") for a in (0x401000, 0x401002, 0x401007)]).depths()[0]
        return d[2] if d else 'none'

    def extent(h):
        fc = object.__new__(om.FoldedCallees)
        fc.extent_cache, fc.orig_img = {}, _OmImg({0x401000: h})
        return fc.bounded_extent(0x401000)
    return [
        ('OM_kind_dispatch', lambda: all(kind(h) is None for h in refused)
         and all(kind(h) == k for h, k in plain.items()),
         'om_kind refuses xbegin, xabort, xend, int n, int1, into, the system calls, iretd, retf, lcall, ljmp, the '
         'prefixed and far forms; names each plain kind'),
        ('OM_callee_pop_xbegin', lambda: pop(xb) is None,
         '`xbegin L; ret 4; L: ret 8`: no pop (an abort runs the fallback, which pops 8)'),
        ('OM_callee_pop_syscall', lambda: all(pop(h + 'c20400') is None for h in ('0f34', 'cd2e', 'ce', '0f05')),
         '`sysenter; ret 4`, `int 0x2e; ret 4`, `into; ret 4`, `syscall; ret 4`: no pop'),
        ('OM_callee_pop_trap', lambda: all(pop(h + 'c20400') is None for h in ('cc', '0f0b', 'f4')),
         '`int3; ret 4`, `ud2; ret 4`, `hlt; ret 4`: no pop (a trap is no path to a ret; before, ud2 and hlt fell '
         'through)'),
        ('OM_callee_pop_cap', lambda: pop('0f8403000000' + 'c20400' + '90' * 500 + 'c20800') is None,
         '`je LONG; ret 4; LONG: 500 nops; ret 8`: the cap cuts the long path: no pop (4 before)'),
        ('OM_callee_pop_pushed_ret', lambda: pop('ff3424' + 'c20400') == 4 and bal('ff3424' + 'c20400') is None,
         '`push dword ptr [esp]; ret 4` (pops nothing): callee_pop reads 4, callee_pop_balanced none'),
        ('OM_callee_pop_balanced_control', lambda: bal(frame, {0x401040: 'c20400'}) == 8 and bal(aligned_leave) == 0
         and bal('c3') == 0,
         'an ebp frame calling a stdcall callee, then `mov esp, ebp; pop ebp; ret 8`: 8; an aligned frame left by '
         'leave: 0'),
        ('OM_extent_syscall', lambda: extent('0f34' + 'c3') is None and extent('c7f800000000' + 'c3') is None
         and extent('31c0' + 'c3') == 3,
         'R8\'s bounded_extent: none over `sysenter; ret` or `xbegin; ret`; 3 over `xor eax, eax; ret`'),
        ('OM_callee_pop_balanced_unknown', lambda: bal('ff1500204000' + 'c20400') == 4
         and bal('55' + '8bec' + '8be8' + '8be5' + '5d' + 'c20400') is None and bal('2be0' + 'c3') is None,
         '`call dword ptr [0x402000]; ret 4`: 4 (the depth not known: relocsafe\'s assumption); `mov ebp, eax; mov '
         'esp, ebp; pop ebp; ret 4` (esp from a value), `sub esp, eax; ret` (_chkstk\'s kind): none'),
        ('OM_aligned_pushed_ret', lambda: depth3('ff3424c20400') is None and depth3('c20400') == 0,
         'Aligned.depths over `push 1; call K; ret`: K `push dword ptr [esp]; ret 4` (pops nothing): the depth at the '
         'ret not known; K `ret 4`: 0'),
        ('OM_aligned_xbegin', lambda: not om.Aligned(_OmImg({0x401000: xb}), [(a, "") for a in (0x401000, 0x401006,
                                                                                               0x401009)]).ok,
         'Aligned over `xbegin L; ret 4; L: ret 8`: not ok'),
    ]


# (unit rs8, after the audit aud15a's family) instructions of a transfer no walk of relocsafe's models: retf (cb, ca
# 04 00), iretd, xbegin (c7 f8 rel32: a branch to its fallback when the transaction aborts), xabort, xend, sysenter,
# syscall, sysexit, sysret, int n, int1, into, a far jump and call with an absolute address
RS8_KINDS = {"retf": "cb", "retf 4": "ca0400", "iretd": "cf", "xbegin": "c7f800000000", "xabort": "c6f800",
             "xend": "0f01d5", "sysenter": "0f34", "syscall": "0f05", "sysexit": "0f35", "sysret": "0f07",
             "int 0x2e": "cd2e", "int1": "f1", "into": "ce", "ljmp": "ea001040000000", "lcall": "9a001040000000"}


def rs8_flow_cases():
    """(unit rs8, after the audit aud15a's family) Each kind of RS8_KINDS decodes to an unknown flow (a barrier), and
    each walk refuses it: frame_walk (finfo not ok, RS8_kinds_frame_walk), callee_dead_regs's scan (every register,
    RS8_kinds_dead_scan), callee_cell_reads (every cell, RS8_kinds_cell_reads), callee_live_in (every register),
    callee_must_write and callee_overwrites (none) and callee_flags (every flag read, RS8_kinds_must_write),
    CallGraph.body (no body: its sites' caller UNKNOWN, RS8_kinds_body), and check() of the function itself: a line
    of unknown flow may go to any line (UNKNOWN_ANY), so a line moved across xbegin's fallback label is refused
    (RS8_check_xbegin_move: `xbegin L; mov eax, 1; L: mov ecx, 2; ret` and the two movs swapped, which an abort tells
    apart) and so is a renaming that holds on the straight path only (RS8_check_xbegin_rename). A callee that pushes
    its own return address again (`push dword ptr [esp]; ret 4`, which pops nothing): its frame walk gives no pop
    (RS8_pushed_ret; esp is 4 below its entry at the ret). A cap that answers: jump_table cut at 4096 entries gives
    None (RS8_jump_table_cap); code_calls cut at 40000 instructions records the function and finfo refuses it
    (RS8_code_calls_cap). aud14b's mutant #14 pinned (RS8_string_mark_lenient). call_sites lists loop, xbegin and the
    far direct forms as jump sites (RS8_call_sites_odd)."""
    import relocsafe as rs
    left_all = frozenset(rs.GPRSET - {"esp"})
    cells = lambda h: rs.callee_cell_reads(_image_walk({0x401000: h})[1], 0x401000)
    kinds = [(k, h + "c3") for k, h in RS8_KINDS.items()]
    read_of = lambda h: _image_walk({0x401000: h[:-2] + "31c0c3"})[1]

    def body(h):
        img = FakeImage(bytes.fromhex(h))
        return rs.CallGraph(img, {0x401000: ("eax",)}).body(0x401000)

    def xb_case(o, r, ret_live=None):
        # ((unit rs9) with LISTING_CHECK off: listing_why refuses xbegin, a transfer it does not model, which would
        # hide UNKNOWN_ANY's rule, the one these pin: the mutant runner rmut_rs8's "a line of unknown flow reaches no
        # line"; RS9_listing_xbegin pins listing_why's side)
        # ((unit rs11) and with FIP_CHECK off: xbegin, a line of unknown flow, may read the x87 instruction pointer
        # and its own write reaches it, so fip_why refuses first, which would hide the rule too: rmut_rs8's #20)
        old = rs.LISTING_CHECK, rs.FIP_CHECK
        rs.LISTING_CHECK = rs.FIP_CHECK = False
        try:
            pre, v = run((o, r), ret_live=ret_live)
        finally:
            rs.LISTING_CHECK, rs.FIP_CHECK = old
        return pre[0] and v.effective and not v.safe
    xo = [(0x401000, 'xbegin 0x40100b', 'c7f805000000'), (0x401006, 'mov eax, 1', 'b801000000'),
          (0x40100b, 'mov ecx, 2', 'b902000000'), (0x401010, 'ret', 'c3')]
    xr = [(0x501000, 'xbegin 0x40100b', 'c7f805000000'), (0x501006, 'mov ecx, 2', 'b902000000'),
          (0x50100b, 'mov eax, 1', 'b801000000'), (0x501010, 'ret', 'c3')]
    no = [(0x401000, 'xbegin 0x401008', 'c7f802000000'), (0x401006, 'mov eax, dword ptr [esi]', '8b06'),
          (0x401008, 'mov dword ptr [edi], eax', '8907'), (0x40100a, 'ret', 'c3')]
    nr = [(0x501000, 'xbegin 0x401008', 'c7f802000000'), (0x501006, 'mov edx, dword ptr [esi]', '8b16'),
          (0x501008, 'mov dword ptr [edi], edx', '8917'), (0x50100a, 'ret', 'c3')]
    arg_marker = '59' + '58' + '8d4424f4' + '50' + '51' + '31c0' + 'c3'  # (pop ecx; pop eax; lea; push eax; push ecx)
    str_through = '6a00' + 'e839000000' + '89e6' + 'ad' + '8908' + '83c404' + '31c0' + '31f6' + 'c3'
    loop_code = "90" * 16 + "e2ee" + "90" * 14 + "c7f8daffffff" + "90" * 10 + "ea001040000000"
    big = "90" * 39998 + "e8" + (0x401000 - (0x401000 + 39998 + 5) & 0xFFFFFFFF).to_bytes(4, "little").hex() + "c3"

    def calls_cap():
        f, read = _image_walk({0x401000: big})
        return not f.ok and any(k[1] == 0x401000 for k in rs._calls_cut)
    pins = [
        ('RS8_kinds_decode', lambda: all(relocsafe_decode(h).flow == "unknown" for h in RS8_KINDS.values()), True,
         'retf, iretd, xbegin, xabort, xend, the system calls, int n, int1, into, ljmp, lcall: unknown flow'),
        ('RS8_kinds_frame_walk', lambda: not any(_image_walk({0x401000: h})[0].ok for _, h in kinds)
         and _image_walk({0x401000: "31c0c3"})[0].ok, True,
         'each kind, then ret: finfo not ok (`xor eax, eax; ret`: ok)'),
        ('RS8_kinds_dead_scan', lambda: all(rs.callee_dead_regs(_image_walk({0x401000: h})[1], 0x401000) >= left_all
                                            for _, h in kinds), True,
         'each kind, then ret: callee_dead_regs every register'),
        ('RS8_kinds_cell_reads', lambda: all(cells(h) >= set(rs.CELLS) - {"af", "stfree", "fdp"} - set(rs.CONTROL_CELLS)
                                             or cells(h) >= set(rs.XMM_CELLS) for _, h in kinds), True,
         'each kind, then ret: callee_cell_reads every cell'),
        ('RS8_kinds_live_in', lambda: all(rs.callee_live_in(_image_walk({0x401000: h})[1], 0x401000) >= left_all
                                          for _, h in kinds), True,
         'each kind, then ret: callee_live_in every register'),
        ('RS8_kinds_must_write', lambda: all(not rs.callee_must_write(read_of(h), 0x401000)
                                             and not rs.callee_overwrites(read_of(h), 0x401000)
                                             and rs.callee_flags(read_of(h), 0x401000)[0] & rs.FL_FIVE
                                             == rs.FL_FIVE for _, h in kinds), True,
         'each kind, then `xor eax, eax; ret`: callee_must_write and callee_overwrites none, callee_flags reads every '
         'status flag (AF: the stated assumption)'),
        ('RS8_kinds_body', lambda: all(body(h) is None for _, h in kinds) and body("31c0c3") is not None, True,
         'CallGraph.body: none over each kind (its sites\' caller UNKNOWN); one over `xor eax, eax; ret`'),
        ('RS8_check_xbegin_move', lambda: xb_case(xo, xr), rs.UNKNOWN_ANY,
         '`xbegin L; mov eax, 1; L: mov ecx, 2; ret` and the movs swapped: refused (an abort runs L)'),
        ('RS8_check_xbegin_rename', lambda: xb_case(no, nr, set()), rs.UNKNOWN_ANY,
         '`xbegin L; mov eax, [esi]; L: mov [edi], eax; ret` and edx for eax: refused (an abort stores the old eax)'),
        ('RS9_listing_xbegin', lambda: any("not well formed" in w and "do not model" in w
                                           for w in run((xo, xr))[1].rejects), rs.LISTING_CHECK,
         'RS8_check_xbegin_move\'s pair with LISTING_CHECK: refused by listing_why (xbegin, a transfer it does not '
         'model)'),
        ('RS8_pushed_ret', lambda: _image_walk({0x401000: "ff3424c20400"})[0].ret_n is None
         and _image_walk({0x401000: "c20400"})[0].ret_n == 4, True,
         '`push dword ptr [esp]; ret 4` (pops nothing): no pop; `ret 4`: 4'),
        ('RS8_jump_table_cap', lambda: rs.table_dwords(_rd(lambda a, n: (0x401000).to_bytes(4, "little")), 0x401000,
                                                       "jmp dword ptr [eax*4 + 0x402000]") is None
         and rs.table_dwords(_rd(lambda a, n: ((0x401000).to_bytes(4, "little") if a < 0x402008 else bytes(4))),
                             0x401000, "jmp dword ptr [eax*4 + 0x402000]") == [0x401000, 0x401000]
         and rs.jump_table(_rd(lambda a, n: (0x401000).to_bytes(4, "little")), 0x401000,
                           "jmp dword ptr [eax*4 + 0x402000]", 0x401000) is None, True,
         'table_dwords (jump_table\'s reading before unit rs16, CallGraph.body\'s now): a table its cap (4096) cuts is '
         'not known; a table of two entries: both; jump_table of a table with no guard: not known'),
        ('RS8_code_calls_cap', calls_cap, True,
         '39998 nops, a call of itself, ret: the call walk\'s cap cuts it: finfo refuses (its cycle not known)'),
        # (aud14b's mutant #14, which unit rs7 took for equivalent: a string load through a frame address takes no
        # slot's taint) a string instruction reads its pointer as a value, so what it loads is FD at least; the slot's
        # DEAD is what tells them apart: in a lenient walk a mark its callee left in its argument cell, loaded by
        # lodsd, then a store through it refuses the walk (with the mutant, FD: the walk answered {af})
        ('RS8_string_mark_lenient', lambda: rs.lenient_dead_regs(_image_walk({0x401000: str_through,
                                                                              0x401040: arg_marker})[1], 0x401000)
         is None, True,
         'F: `push 0; call K; mov esi, esp; lodsd; mov [eax], ecx; ...`, K pushing its frame address into its argument '
         'cell: F\'s lenient walk refuses (a store through the mark lodsd loads)'),
        ('RS8_call_sites_odd', lambda: {0x401010, 0x401020, 0x401030} <= set(
            rs.call_sites(FakeImage(bytes.fromhex(loop_code)))[1].get(0x401000, ())), rs.ODD_SITES,
         'call_sites: `loop`, `xbegin` and `ljmp` to 0x401000 are jump sites to it'),
    ]
    out = []
    for name, test, need, what in pins:
        if not need:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def decode_cases():  # noqa: F811 (unit rs8's cases appended)
    return _rs7_decode_cases() + rs8_cases() + rs8_om_cases() + rs8_om_kind_cases() + rs8_flow_cases()


# (unit rs7) EXPOSE_FLAGS (F3's exposure by a mark in the flags or the status word at a ret, on by default): these
# controls' sides leave their own frame address in the flags (`add esp, n`, `sub esp, n`) or a callee's mark at the
# ret, so their callees' and their own save pushes are reads, and the renaming is refused. Each stays a control of its
# own rule with EXPOSE_FLAGS off for its run alone (CASE_SWITCHES); its copy RS7_ef_NAME, with the module's switches,
# is refused (a pin of EXPOSE_FLAGS: with it off, or a rule it needs off, safe as the control)
for _n in ('CS_rs1_lost_at_call_control', 'RS1_escape_below_control', 'AUD6_string_store_control',
           'A8B_merge_escape_below_control', 'A8B_sub16_control', 'RS4_dead_left_failed_noaddr',
           'RS7_dead_left_fdp_clean'):
    _c = 'RS7_ef_' + _n
    CASES[_c] = CASES[_n]
    for _t in (CALLEE_CODE, RET_LIVE, IAT):
        if _n in _t:
            _t[_c] = _t[_n]
    for _t in (NO_RELOC, STUB_CALLEES):
        if _n in _t:
            _t.add(_c)
    # (the fdp control's copy is refused through the status word a callee leaves, J's fnstenv: DEAD_KEPT's)
    _ef = _rs.EXPOSE_FLAGS and _rs.DEAD_LEFT and _rs.TAINT_FLAGS and _rs.MARK_READ_LIVE \
        and (_rs.DEAD_KEPT or _n != 'RS7_dead_left_fdp_clean')
    EXPECT[_c] = (False, None) if _ef else EXPECT[_n]
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), EXPOSE_FLAGS=False)
# EF only adds reads (an exposed side's saves of eax, ecx and edx at its calls are reads of them): it can only refuse
# more. A case expected refused, of an older rule, runs with it off for its own run, so it shows its own rule (with
# EF on, many such cases' sides leave the flags FD at the ret and EF refuses them whatever their rule does: the
# earlier units' mutants of those rules went uncaught); a case expected safe runs with the module's switches, EF on,
# but the seven controls above. AUD11B_dead_left_failed_global_control, safe with RELOCSAFE_NO_DEAD_FAILED=1, runs
# with it off too.
for _n, (_safe, _ph) in EXPECT.items():
    if (not _safe and not _n.startswith('RS7_ef_')) or _n == 'AUD11B_dead_left_failed_global_control':
        CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), EXPOSE_FLAGS=False)
# (unit rs8) UNKNOWN_ANY only refuses more (a line of unknown flow may go to any line: no line moves): a case expected
# refused, of an older rule, runs with it off, as with EF above, so it shows its own rule (ten of them have a line off
# the table, an older rule's subject: AUDB8_xsave_store, RS2_fb_into_trap, AUD13B_hidden_rep_moved, ...); a case
# expected safe runs with it on. RS8_check_xbegin_* are UNKNOWN_ANY's own.
for _n, (_safe, _ph) in EXPECT.items():
    if not _safe:
        CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), UNKNOWN_ANY=False)


_rs8_decode_cases = decode_cases


# (the audit aud16b) Counterexamples to units rs7's and rs8's rules, and to two older ones those units' cells made
# reachable; each is an expected failure (XFAIL) until its fix. The check cases run with the module's switches (the
# defaults): each is accepted by them. Their concrete runs (both sides on the same entry state and memory) are the
# audit's scratch interpreter's (aud14b's emu.py, with fptan, fnstenv and the data pointer per the SDM added).
#
# AUD16B_pushed_ret_join: G (`test eax, eax; je L; push dword ptr [esp]; L: ret 4`) pops 4 on the je path and nothing
# on the other (its ret then pops the copy of its return address, and `ret 4` the original's slot): its walk joins the
# two esp depths at L into "not known" (_frame_merge), and the ret's `imm` is then taken under "a function returns
# through its own return address, with esp at its entry value" (frame_walk's `d is None and not wild`), the rule unit
# rs8 refused for one path alone (RS8_pushed_ret, OM_callee_pop_pushed_ret: `push dword ptr [esp]; ret 4`): finfo
# gives ret_n 4, and so do offsetmatch's callee_pop_balanced (whose docstring says a depth is not known only "past a
# call through a pointer"; a join of two known depths makes it not known too) and Aligned.depths. F (an ebp frame,
# `push ebx; mov ebx, ecx; push 0; call G; mov eax, ebx; pop ebx; mov esp, ebp; pop ebp; ret`, ours esi) is judged
# safe; with eax != 0 at entry, G pops nothing, `pop ebx` takes the argument: orig returns ebx 0 and esi kept, ours
# ebx kept and esi 0 (eax 0: the same). Fix direction: refuse a ret whose depth is not known where the walk joined two
# known depths that differ (keep "not known" for a call through a pointer, the case the assumption was written for).
_A16_G = [(0, '85c0'), (2, '7403'), (4, 'ff3424'), (7, 'c20400')]
_A16_PJ = lambda r, mv, mvb, pop: [('push ebp', '55'), ('mov ebp, esp', '8bec'),
                                   (f'push {r}', {'ebx': '53', 'esi': '56'}[r]), (f'mov {r}, ecx', mv),
                                   ('push 0', '6a00'), ('call G (FUNCTION)', 'e8f3070000'),
                                   (f'mov eax, {r}', mvb), (f'pop {r}', pop), ('mov esp, ebp', '8be5'),
                                   ('pop ebp', '5d'), ('ret', 'c3')]
CASES['AUD16B_pushed_ret_join'] = _cs(_A16_PJ('ebx', '8bd9', '8bc3', '5b'), _A16_PJ('esi', '8bf1', '8bc6', '5e'))
CALLEE_CODE['AUD16B_pushed_ret_join'] = _g(_A16_G)
NO_RELOC.add('AUD16B_pushed_ret_join')
RET_LIVE['AUD16B_pushed_ret_join'] = {'eax'}
EXPECT['AUD16B_pushed_ret_join'] = (False, None)
XFAIL.add('AUD16B_pushed_ret_join')
# (its control: G's push a nop, `ret 4` on both paths: safe, the same on both sides)
CASES['AUD16B_pushed_ret_join_control'] = CASES['AUD16B_pushed_ret_join']
CALLEE_CODE['AUD16B_pushed_ret_join_control'] = _g([(0, '85c0'), (2, '7403'), (4, '90'), (5, '90'), (6, '90'),
                                                    (7, 'c20400')])
NO_RELOC.add('AUD16B_pushed_ret_join_control')
RET_LIVE['AUD16B_pushed_ret_join_control'] = {'eax'}
EXPECT['AUD16B_pushed_ret_join_control'] = (True, None)
# AUD16B_sp16: G (`push dword ptr [esp]; add esp, 4; sub sp, 4; ret 4`) runs its ret 4 bytes below its entry esp
# (`sub sp, 4` moves esp by 4 where its low half is 4 or more: any stack not at a 64K boundary), on the copy of its
# return address, and pops nothing; relocsafe's walk loses esp at the 16-bit write and takes the ret's imm (ret_n 4),
# as for a join (AUD16B_pushed_ret_join), and offsetmatch's _esp_step does not see the write at all (capstone gives
# sp, not esp, as written: d stays 0, AUD16B_om_sp16). F as AUD16B_pushed_ret_join's: safe; with any eax at entry,
# orig returns ebx 0 and esi kept, ours ebx kept and esi 0 (G's `sub sp, 4` a nop: the same).
CASES['AUD16B_sp16'] = CASES['AUD16B_pushed_ret_join']
CALLEE_CODE['AUD16B_sp16'] = _g([(0, 'ff3424'), (3, '83c404'), (6, '6683ec04'), (10, 'c20400')])
NO_RELOC.add('AUD16B_sp16')
RET_LIVE['AUD16B_sp16'] = {'eax'}
EXPECT['AUD16B_sp16'] = (False, None)
XFAIL.add('AUD16B_sp16')

# AUD16B_x87_fptan_range: _x87_effect gives fptan (and fsincos) a push always; the SDM's FPTAN and FSINCOS push only
# where |st0| < 2^63 (out of range: C2 set, st0 kept, no push). F renames ecx (orig) to edx (ours) around `call J` (J
# saves ecx deep in its frame: five pushes, then `push ecx`), calls K (aud14b's: its saved ecx's address in st0), loads
# a qword from a static (1e300: out of range), fptan (the walk: a push; the CPU: none), `fst st(2)` (the walk: over
# K's mark; the CPU: a free register), `fstp st(0)`, `fstp xword ptr [esp]` (the walk: tan's value; the CPU: K's
# mark), loads through it 20 bytes below (J's dead slot, holding the renamed ecx) into eax, and ends with frstor from a
# static (no mark left at the ret, so F3 does not refuse). Safe under the defaults; with 1e300 at the static, orig
# returns the value [esi] held and ours its entry ecx (an operand in range: the same). Fix direction: fptan and
# fsincos as a push or none (a join: positions shifted or not), or the positions not known after either.
_A16_J = [(64 + i * 2, '6a00') for i in range(5)] + [(74, '51'), (75, '59')] + [(76 + i, '58') for i in range(5)] \
    + [(81, 'c3')]


def _a16_calls(rows):
    """rows [(text, hex, or the call's target offset from the function's start)] with each call's rel32 filled in."""
    out, off = [], 0
    for t, h in rows:
        if isinstance(h, int):
            h = 'e8' + (h - (off + 5)).to_bytes(4, 'little', signed=True).hex()
        out.append((t, h))
        off += len(h) // 2
    return out


_A16_FT = lambda r, ld, st: _a16_calls([
    (f'mov {r}, dword ptr [esi]', ld), (f'mov dword ptr [0x600000], {r}', st), ('push 0', '6a00'), ('push 0', '6a00'),
    ('push 0', '6a00'), ('call J (FUNCTION)', 0x840), ('mov ecx, 0', 'b900000000'), ('mov edx, 0', 'ba00000000'),
    ('call K (FUNCTION)', 0x820), ('fld qword ptr [0x602000]', 'dd0500206000'), ('fptan', 'd9f2'),
    ('fst st(2)', 'ddd2'), ('fstp st(0)', 'ddd8'), ('fstp xword ptr [esp]', 'db3c24'),
    ('mov eax, dword ptr [esp]', '8b0424'), ('mov eax, dword ptr [eax - 0x14]', '8b40ec'), ('pop ecx', '59'),
    ('pop ecx', '59'), ('pop ecx', '59'), ('frstor dword ptr [0x603000]', 'dd2500306000'), ('ret', 'c3')])
CASES['AUD16B_x87_fptan_range'] = _cs(_A16_FT('ecx', '8b0e', '890d00006000'), _A16_FT('edx', '8b16', '891500006000'))
CALLEE_CODE['AUD16B_x87_fptan_range'] = _g(_A14_K + _A16_J)
NO_RELOC.add('AUD16B_x87_fptan_range')
RET_LIVE['AUD16B_x87_fptan_range'] = {'eax'}
EXPECT['AUD16B_x87_fptan_range'] = (False, None)
XFAIL.add('AUD16B_x87_fptan_range')

# AUD16B_x87_fdp_order: x87_block_same proves two orders of x87 lines the same by their stores, the stack each call
# and fnstsw sees and the stack at the end; not by the data pointer (unit rs7's fdp cell, decision 171's x87 state),
# which every x87 memory operand sets (on a processor without CPUID.7.0:EBX[6], FDP deprecated: the game's). F (`fld
# dword ptr [0x600000]; fstp dword ptr [0x600010]; fld dword ptr [0x600004]; fstp dword ptr [0x600014]; call G; ret`,
# ours the two pairs the other way round) calls G, a direct callee whose code reads it (callee_cell_reads: fdp; seven
# pushes, `fnstenv [esp]`, `mov eax, dword ptr [esp + 0x14]`, seven pops, ret): safe; G returns 0x600014 in orig and
# 0x600010 in ours. Fix direction: x87_block_same compares the last x87 memory operand at each call whose callee may
# read fdp (and at the block's end where the function's ret is next and a caller may read it, if no assumption is
# taken for that).
_A16_XA = [('fld dword ptr [0x600000]', 'd90500006000'), ('fstp dword ptr [0x600010]', 'd91d10006000')]
_A16_XB = [('fld dword ptr [0x600004]', 'd90504006000'), ('fstp dword ptr [0x600014]', 'd91d14006000')]
_A16_FD = lambda first, second: _a16_calls(first + second + [('call G (FUNCTION)', 0x800), ('ret', 'c3')])
CASES['AUD16B_x87_fdp_order'] = _cs(_A16_FD(_A16_XA, _A16_XB), _A16_FD(_A16_XB, _A16_XA))
CALLEE_CODE['AUD16B_x87_fdp_order'] = _g([(i * 2, '6a00') for i in range(7)] + [(14, 'd93424'), (17, '8b442414')]
                                         + [(21 + i, '59') for i in range(7)] + [(28, 'c3')])
RET_LIVE['AUD16B_x87_fdp_order'] = {'eax'}
EXPECT['AUD16B_x87_fdp_order'] = (False, None)
XFAIL.add('AUD16B_x87_fdp_order')
# (its control: G reads no x87 state, `mov eax, 0; ret`: safe)
CASES['AUD16B_x87_fdp_order_control'] = CASES['AUD16B_x87_fdp_order']
CALLEE_CODE['AUD16B_x87_fdp_order_control'] = _g([(0, 'b800000000'), (5, 'c3')])
RET_LIVE['AUD16B_x87_fdp_order_control'] = {'eax'}
EXPECT['AUD16B_x87_fdp_order_control'] = (True, None)


def aud16b_cases():
    """(the audit aud16b) Pins of the counterexamples above that are no check case, each an expected failure (XFAIL).
    AUD16B_pushed_ret_join_pop: G alone: finfo and offsetmatch's callee_pop_balanced give no pop (they give 4).
    AUD16B_om_leave16: offsetmatch's _esp_step reads `66 c9` (leave with a 16-bit operand: esp = ebp, then bp popped,
    esp up by 2) as leave (ebp popped: 4); `push dword ptr [esp]; push ebp; mov ebp, esp; leave16; mov ebp, esp;
    leave16; ret 4` runs its ret 4 bytes below its entry esp, on the pushed copy of its return address (it pops
    nothing), and callee_pop_balanced gives 4 (relocsafe's table has no `66 c9`: finfo gives none).
    AUD16B_om_sp16: _esp_step takes a write of sp or bp (`sub sp, 4`, `mov bp, sp`: capstone gives the 16-bit register
    as written, not esp or ebp) for none: `push dword ptr [esp]; add esp, 4; sub sp, 4; ret 4` (AUD16B_sp16's G) pops
    nothing, and callee_pop_balanced gives 4 (its docstring: "refuse where it moves esp in a way not modelled").
    AUD16B_exact_jump_mid and AUD16B_exact_table_run: same_bytes (the exact count's byte check) and
    offsetmatch.listing_bytes_why compare each line's bytes outside its displacement and immediate fields, and a
    table's entries not at all (reccmp shows them as `start + n`): sound where control enters only at a code line's
    start. A jump into an instruction's immediate (`test eax, eax; jne +2; mov eax, start + 9; ret` at 0x40c200 and
    0x50c200: the jne runs `c2 40 00`, ret 0x40, in orig and `c2 50 00`, ret 0x50, in ours) and a jump onto a table's
    entries (`cmp eax, 1; jb L0; je L1; ja T; jmp dword ptr [eax*4 + T]; T: dd L0, L1; L0: mov eax, 1; ret; L1: mov
    eax, 2; ret`, at 0x401000 and 0x501000: for eax > 1 the ja runs T's bytes, `sbb byte ptr [eax], dl; inc eax` in
    orig and `...; push eax` in ours) give texts reccmp finds equal (its displacements, placeholders and `start + n`)
    and pass. Fix direction: refuse where a branch's target is no code line's start, or where code falls or jumps into
    a table."""
    import relocsafe
    import offsetmatch as om
    import difflib
    from reccmp.compare.asm.parse import ParseAsm
    rs = relocsafe

    def listings(blob, starts):
        out = []
        for s in starts:
            b = blob(s)
            p = ParseAsm(addr_test=lambda v, s=s, n=len(b): s <= v < s + n,
                         name_lookup=lambda a, exact=False, indirect=False: None)
            out.append((s, b, p.parse_asm(b, s)))
        return out

    def refused(blob, starts):
        (so, bo, lo), (sr, br, lr) = listings(blob, starts)
        if [t for _, t in lo] != [t for _, t in lr]:
            raise AssertionError('aud16b_cases: reccmp\'s texts differ (the precondition: its exact)')
        rd = lambda s, b: _rd(lambda a, n: (b[a - s:a - s + n] + bytes(16))[:n])
        sect = lambda a: '.text'
        imgs = [_OmImg({s: b.hex()}, (('.text', s & ~0xfff, (s & ~0xfff) + 0x1000, 0x60000020),))
                for s, b in ((so, bo), (sr, br))]
        codes = difflib.SequenceMatcher(None, [t for _, t in lo], [t for _, t in lr], autojunk=False).get_opcodes()
        return rs.same_bytes(lo, lr, rd(so, bo), rd(sr, br), sect, sect) is not None \
            and om.listing_bytes_why(lo, lr, codes, False, *imgs) is not None \
            and om.listing_bytes_why(lo, lr, codes, True, *imgs) is not None
    mid = lambda s: bytes.fromhex('85c0' '7502' 'b8') + (s + 9).to_bytes(4, 'little') + bytes.fromhex('c3')
    tab = lambda s: bytes.fromhex('83f801' '7213' '7417' '7707' 'ff2485') + (s + 0x10).to_bytes(4, 'little') \
        + (s + 0x18).to_bytes(4, 'little') + (s + 0x1e).to_bytes(4, 'little') \
        + bytes.fromhex('b801000000c3' 'b802000000c3')
    g = '85c07403ff3424c20400'
    leave16 = 'ff3424' + '55' + '8bec' + '66c9' + '8bec' + '66c9' + 'c20400'
    sp16 = 'ff3424' + '83c404' + '6683ec04' + 'c20400'
    pins = [
        ('AUD16B_pushed_ret_join_pop', lambda: _image_walk({0x401000: g})[0].ret_n is None
         and om.callee_pop_balanced(_OmImg({0x401000: g}), 0x401000) is None,
         'G (`test eax, eax; je L; push dword ptr [esp]; L: ret 4`: pops 4 or nothing): finfo and '
         'callee_pop_balanced give no pop'),
        ('AUD16B_om_leave16', lambda: om.callee_pop_balanced(_OmImg({0x401000: leave16}), 0x401000) != 4,
         '`push dword ptr [esp]; push ebp; mov ebp, esp; leave16; mov ebp, esp; leave16; ret 4` pops nothing: '
         'callee_pop_balanced does not give 4'),
        ('AUD16B_om_sp16', lambda: om.callee_pop_balanced(_OmImg({0x401000: sp16}), 0x401000) != 4,
         '`push dword ptr [esp]; add esp, 4; sub sp, 4; ret 4` pops nothing: callee_pop_balanced does not give 4 '
         '(_esp_step reads a write of sp or bp as none: capstone names the 16-bit register)'),
        ('AUD16B_exact_jump_mid', lambda: refused(mid, (0x40c200, 0x50c200)),
         'a jne into a relocated immediate (`ret 0x40` and `ret 0x50` run): same_bytes and listing_bytes_why refuse'),
        ('AUD16B_exact_table_run', lambda: refused(tab, (0x401000, 0x501000)),
         'a ja onto a jump table\'s entries (other bytes run): same_bytes and listing_bytes_why refuse'),
        ('AUD16B_exact_mid_control', lambda: not refused(lambda s: bytes.fromhex('85c0' '7505' 'b8') +
                                                          (s + 9).to_bytes(4, 'little') + bytes.fromhex('c3'),
                                                          (0x40c200, 0x50c200)),
         'the control: the jne to the ret\'s line: neither refuses'),
    ]
    for name, _, _ in pins:
        if name != 'AUD16B_exact_mid_control' and name not in RS9_FIXED:
            XFAIL.add(name)
    # (the audit aud16b's mutants of rules no case pinned, build/scratch/aud16b/py/rmut_aud16b.py: each passed every
    # case before these) FD: an instruction that defines only some of the flags cell's flags keeps the cell's mark
    # (`shl ecx, cl`: none where cl is 0; imul: CF and OF; bsf: ZF), one that defines all clears it (cmp); FP: an x87
    # compare's memory operand (`fld1; fcom dword ptr [esp + 4]; fstp st(0)`: fcom's row
    # is `ro`, fcomp's `stk`) leaves its address in the data pointer, as a load's
    # does (RS7_td_fdp_frame); EF: a mark in AF or the status word at a ret exposes it, as one in the flags does
    k = '8d4424f8' + '83c000'  # (lea eax, [esp - 8]; add eax, 0: the flags cells hold the frame address)
    left = lambda h: _image_walk({0x401000: h + 'b800000000c3'})[0].dead_left

    def exposes(cell):
        fi = rs.FrameInfo()
        fi.dead_left, fi.dead_wild = {cell}, set()
        return rs._exposes(fi, set())
    more = [
        ('AUD16B_fd_partial_kept', lambda: all('flags' in left(k + op) for op in ('d3e1', '0fafc9', '0fbcc9'))
         and 'flags' not in left(k + '39c9'), rs.DEAD_LEFT and rs.TAINT_FLAGS and rs.FLAGS_DEFINED,
         'after the flags hold a frame address, `shl ecx, cl`, `imul ecx, ecx` and `bsf ecx, ecx` leave it there '
         '(each defines some of the flags only), `cmp ecx, ecx` clears it'),
        ('AUD16B_fp_compare_operand', lambda: 'fdp' in left('d9e8' + 'd8542404' + 'ddd8'),
         rs.DEAD_LEFT and rs.TAINT_X87,
         '`fld1; fcom dword ptr [esp + 4]; fstp st(0); ...; ret`: a frame address in the data pointer'),
        ('AUD16B_ef_cells', lambda: all(exposes(c) == bool(rs.EXPOSE_FLAGS) for c in ('flags', 'af', 'fsw')), True,
         'a mark in the flags, in AF or in the status word at a ret exposes it (EXPOSE_FLAGS), each'),
    ]
    for name, _, need, _ in more:
        if not need:
            XFAIL.add(name)
    return pins + [(name, test, what) for name, test, _, what in more]


def decode_cases():  # noqa: F811 (the audit aud16b's cases appended)
    return _rs8_decode_cases() + aud16b_cases()


_aud16b_decode_cases = decode_cases
# (unit rs9) the audit aud16b's expected failures its fixes closed: off XFAIL, each a pin now
RS9_FIXED = {'AUD16B_exact_jump_mid', 'AUD16B_exact_table_run'}
RS9_FIXED |= {'AUD16B_om_leave16', 'AUD16B_om_sp16'}  # (offsetmatch's _esp_step from the bytes)
if _rs.ESP_SCOPE:  # (the assumption's scope: frame_walk's ESP_OPAQUE; offsetmatch's depth sets)
    RS9_FIXED |= {'AUD16B_pushed_ret_join', 'AUD16B_sp16'} \
        | ({'AUD16B_pushed_ret_join_pop'} if not __import__('offsetmatch').OM_ESP_ASSUMED else set())
RS9_FIXED |= ({'AUD16B_x87_fptan_range'} if _rs.DEAD_LEFT and _rs.TAINT_LOADS and _rs.TAINT_X87 else set()) \
    | ({'AUD16B_x87_fdp_order'} if _rs.BLOCK_CELLS or _rs.FIP_CHECK else set())  # (rs11: fip_why refuses it too)
XFAIL.difference_update(RS9_FIXED)
# (unit rs9) block_cells_why's ret reads every cell (RET_CELLS): these cases end their reordered x87 block with the
# data pointer at another operand before the ret, which the caller may read (fnstenv); each tests another rule, which
# it keeps testing with RET_CELLS off; RS9_ret_cells pins the refusal
for _n in ('RS2_fa_x87_test_ah_jp_control', 'AUD11B_x87_compare_after_control', 'RS4_x87_msvc_idiom',
           'RS4_x87_block_ret', 'AUD16B_x87_fdp_order_control', 'RS2_fa_x87_test_ah_pushfd'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RET_CELLS=False, RET_STFREE=False)
# (unit rs9) and these leave other values in the registers their pops free where the listing ends (x87_products: the
# real function goes on after its jp; the case ends there, read as anything) or at their ret with RET_STFREE: each
# tests another rule; RS9_ret_stfree and RS9_stfree_callee pin the freed registers
for _n in ('x87_products', 'x87_equality', 'AUD11B_x87_fsin_compare_control'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RET_STFREE=False)
CASE_SWITCHES['x87_products'] = dict(CASE_SWITCHES['x87_products'], BLOCK_CELLS=False)
CASES['RS9_ret_cells'] = CASES['AUD16B_x87_fdp_order_control']
CALLEE_CODE['RS9_ret_cells'] = CALLEE_CODE['AUD16B_x87_fdp_order_control']
RET_LIVE['RS9_ret_cells'] = {'eax'}
EXPECT['RS9_ret_cells'] = (not (_rs.RET_CELLS and _rs.BLOCK_CELLS), 'the fdp')
if not (_rs.RET_CELLS and _rs.BLOCK_CELLS):
    EXPECT['RS9_ret_cells'] = (True, None)
# (unit rs9, BC) RS9_ret_stfree: `fld dword ptr [0x600010]; fld dword ptr [0x600014]; faddp st(1); fstp dword ptr
# [0x600018]; ret`, ours the loads the other way round: the same sum, the data pointer the store's, but the register
# the faddp freed holds the other load: read at the ret only with RELOCSAFE_RET_STFREE=1 (rejected; else safe).
_R9_SF = lambda a, b: [(f'fld dword ptr [{a}]', 'd905' + a[-2:] + '006000'), (f'fld dword ptr [{b}]', 'd905' + b[-2:]
                                                                              + '006000'),
                       ('faddp st(1)', 'dec1'), ('fstp dword ptr [0x600018]', 'd91d18006000'), ('ret', 'c3')]
# (unit rs9, ES) the xchg cases run with ESP_SCOPE off: with it, frame_walk infers no esp after the xchg's write of
# esp (a write it does not model), so their saves pair with no restore and a renaming refuses them first, which
# hides XE's own rule (the mutant runner rmut9's XE); RS9_fw_mov_esp_ebp_lost pins ESP_SCOPE's side
# (and so the dead_wild cases: G loads esp from a value, and with ESP_SCOPE the walk infers no esp after the call to
# it, which refuses them first and hides DL's dead_wild rule: the mutant runner rmut_rs4's #4 and #5)
for _n in ('A8B_xchg_esp', 'A8B_xchg_esp_nested', 'RS2_xe_xchg_order', 'CS_a8b_xchg_esp_nested',
           'AUD11B_dead_left_wild_ret_slot', 'RS3_dead_left_wild'):
    if _n in CASES:
        CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), ESP_SCOPE=False)
CASES['RS9_ret_stfree'] = _cs(_R9_SF('0x600010', '0x600014'), _R9_SF('0x600014', '0x600010'))
EXPECT['RS9_ret_stfree'] = (False, 'stfree') if _rs.RET_STFREE and _rs.BLOCK_CELLS else (True, None)
# RS9_stfree_callee: the same, then `call G; ret`, G `sub esp, 0x6c; fnsave [esp]; frstor [esp]; mov eax, [esp +
# 0x1c]; add esp, 0x6c; ret` (G stores the eight registers, the freed ones too, and returns a word of them): the same lines pop in the
# same order (the lines that wrote the freed registers equal: the chain safe), the values they free differ: rejected
# by X87's events (block_cells_why's freed registers by value). Its control: G `mov eax, 0; ret`: safe.
_R9_SC = lambda a, b: _a16_calls(_R9_SF(a, b)[:-1] + [('call G (FUNCTION)', 0x800), ('ret', 'c3')])
CASES['RS9_stfree_callee'] = _cs(_R9_SC('0x600010', '0x600014'), _R9_SC('0x600014', '0x600010'))
CALLEE_CODE['RS9_stfree_callee'] = _g([(0, '83ec6c'), (3, 'dd3424'), (6, 'dd2424'), (9, '8b44241c'), (13, '83c46c'),
                                       (16, 'c3')])
RET_LIVE['RS9_stfree_callee'] = {'eax'}
EXPECT['RS9_stfree_callee'] = (False, 'stfree') if _rs.BLOCK_CELLS else (True, None)
CASE_SWITCHES['RS9_stfree_callee_control'] = {'RET_STFREE': False}
# RS9_stfree_after: the same with `jmp L; L:` before the call, which ends the block there: the end check finds the
# freed registers read later, by G (the end's values, not the lines that wrote them, and a call reads its callee's).
_R9_SA = lambda a, b: _a16_calls(_R9_SF(a, b)[:-1] + [('jmp L', 'eb00'), ('call G (FUNCTION)', 0x800), ('ret', 'c3')])
CASES['RS9_stfree_after'] = _cs(_R9_SA('0x600010', '0x600014'), _R9_SA('0x600014', '0x600010'))
CALLEE_CODE['RS9_stfree_after'] = CALLEE_CODE['RS9_stfree_callee']
RET_LIVE['RS9_stfree_after'] = {'eax'}
EXPECT['RS9_stfree_after'] = (False, 'stfree') if _rs.BLOCK_CELLS else (True, None)
CASES['RS9_stfree_callee_control'] = CASES['RS9_stfree_callee']
CALLEE_CODE['RS9_stfree_callee_control'] = CALLEE_CODE['AUD16B_x87_fdp_order_control']
RET_LIVE['RS9_stfree_callee_control'] = {'eax'}
EXPECT['RS9_stfree_callee_control'] = (True, None)
# (unit rs9, LW) check() runs listing_why on both sides (LISTING_CHECK): RS9_check_jump_mid: `test eax, eax; jne
# L + 1; L: mov eax, 0xc3; ret`, the jne into the mov's immediate (`c3`, a ret, runs): rejected (the texts equal, the
# lines in place: safe before). Its control: the jne to the ret's line.
_R9_JM = lambda d: [('test eax, eax', '85c0'), ('jne L', '75' + d), ('mov eax, 0xc3', 'b8c3000000'), ('ret', 'c3')]
CASES['RS9_check_jump_mid'] = _cs(_R9_JM('01'), _R9_JM('01'))
EXPECT['RS9_check_jump_mid'] = (False, 'not well formed')
RET_LIVE['RS9_check_jump_mid'] = {'eax'}
CASES['RS9_check_jump_mid_control'] = _cs(_R9_JM('05'), _R9_JM('05'))
EXPECT['RS9_check_jump_mid_control'] = (True, None)
RET_LIVE['RS9_check_jump_mid_control'] = {'eax'}
NO_RELOC.update(('RS9_check_jump_mid', 'RS9_check_jump_mid_control'))
if not _rs.LISTING_CHECK:
    XFAIL.add('RS9_check_jump_mid')
# (unit rs9, BC) RS9_fdp_read_in_block: `fld1; fst dword ptr [0x600010]; fst dword ptr [0x600014]; call G; fst dword
# ptr [0x600018]; fstp st(0); ret`, ours the first two fst the other way round, G AUD16B_x87_fdp_order's (fnstenv:
# it returns FDP): G reads the data pointer inside the block (0x600014 / 0x600010), which the last fst writes again
# before the block's end: rejected at the call's read (block_cells_why's reads), not at the end.
_R9_FR = lambda a, b: _a16_calls([('fld1', 'd9e8'), (f'fst dword ptr [{a}]', 'd915' + a[-2:] + '006000'),
                                  (f'fst dword ptr [{b}]', 'd915' + b[-2:] + '006000'),
                                  ('call G (FUNCTION)', 0x800), ('fst dword ptr [0x600018]', 'd91518006000'),
                                  ('fstp st(0)', 'ddd8'), ('ret', 'c3')])
CASES['RS9_fdp_read_in_block'] = _cs(_R9_FR('0x600010', '0x600014'), _R9_FR('0x600014', '0x600010'))
CALLEE_CODE['RS9_fdp_read_in_block'] = CALLEE_CODE['AUD16B_x87_fdp_order']
RET_LIVE['RS9_fdp_read_in_block'] = {'eax'}
EXPECT['RS9_fdp_read_in_block'] = (False, 'fdp')
if not _rs.BLOCK_CELLS:
    XFAIL.add('RS9_fdp_read_in_block')
# RS9_fst_fdp_pair: `fld1; fst dword ptr [0x600010]; fst dword ptr [0x600014]; fstp st(0); call G; ret`, ours the two
# fst the other way round, G AUD16B_x87_fdp_order's (fnstenv; it returns FDP): the two fst read the stack only and
# store apart, so dependence took them for independent (no x87 block check): safe, G returning 0x600014 / 0x600010.
# With dep_cells they conflict on the data pointer, and the block check sees G read it: rejected. Its control
# (RS9_fst_fdp_pair_control): G `mov eax, 0; ret`, RET_CELLS off (the ret reads it too): safe.
_R9_FS = lambda a, b: _a16_calls([('fld1', 'd9e8'), (f'fst dword ptr [{a}]', 'd915' + {'0x600010': '10', '0x600014': '14'}[a]
                                                    + '006000'),
                                  (f'fst dword ptr [{b}]', 'd915' + {'0x600010': '10', '0x600014': '14'}[b] + '006000'),
                                  ('fstp st(0)', 'ddd8'), ('call G (FUNCTION)', 0x800), ('ret', 'c3')])
CASES['RS9_fst_fdp_pair'] = _cs(_R9_FS('0x600010', '0x600014'), _R9_FS('0x600014', '0x600010'))
CALLEE_CODE['RS9_fst_fdp_pair'] = CALLEE_CODE['AUD16B_x87_fdp_order']
RET_LIVE['RS9_fst_fdp_pair'] = {'eax'}
EXPECT['RS9_fst_fdp_pair'] = (False, 'fdp')
CASES['RS9_fst_fdp_pair_control'] = CASES['RS9_fst_fdp_pair']
CALLEE_CODE['RS9_fst_fdp_pair_control'] = CALLEE_CODE['AUD16B_x87_fdp_order_control']
RET_LIVE['RS9_fst_fdp_pair_control'] = {'eax'}
EXPECT['RS9_fst_fdp_pair_control'] = (True, None)
CASE_SWITCHES['RS9_fst_fdp_pair_control'] = {'RET_CELLS': False}
if not _rs.BLOCK_CELLS:
    XFAIL.add('RS9_fst_fdp_pair')
# (unit rs9) with RELOCSAFE_NO_CELL_READS=1 a direct callee reads every cell, the data pointer and the freed registers
# too: the controls whose callee reads neither are rejected (block_cells_why takes the call for a reader)
if not _rs.CELL_READS and _rs.BLOCK_CELLS:
    XFAIL |= {'AUD16B_x87_fdp_order_control', 'RS9_fst_fdp_pair_control', 'RS9_stfree_callee_control', 'x87_equality'}


def rs9_cases():
    """(unit rs9, after the audit aud16b) Pins of unit rs9's mechanisms.
    The listing check (listing_why, run by same_bytes and check() on each side's whole listing): a listing is well
    formed where no code line overlaps a line, every direct branch target in its extent and every jump table entry's
    target is a code line's start, and no code line falls into a table's entry or into bytes no line shows.
    RS9_listing_fall_table: `mov eax, 1` falls onto a jump table's entries; RS9_listing_overlap: a code line's bytes
    run into the next line's; RS9_listing_gap_target: a jmp into bytes no line shows (alignment padding the listing
    skips); RS9_listing_data_target: a je onto a data table's byte; RS9_listing_entry_mid: a jump table's entry into
    an instruction; RS9_listing_control: the same listing, each well formed (also with a call out of the function as
    the last line, which falls past the end).
    The section rule (code_ok, offsetmatch.in_code): a walk or decoder reads an instruction only in a section that is
    executable and not writable. RS9_code_data_callee: finfo of `ret 4` in .data (writable, not executable) is not ok,
    in .text it pops 4; RS9_om_code_data: offsetmatch.callee_pop and callee_pop_balanced of it in .data give no pop;
    RS9_code_shared_exec: a section that is executable and writable (.shr, 0xE0000020) too; RS9_listing_in_data: a
    listing whose lines are in .data is refused by same_bytes."""
    import relocsafe as rs
    import offsetmatch as om

    def lines_of(rows, base):
        out, mem, a = [], {}, base
        for t, h in rows:
            if h is None:
                out.append((None, t))
                continue
            out.append((a, t))
            mem.update({a + i: b for i, b in enumerate(bytes.fromhex(h))})
            a += len(h) // 2
        return out, _rd(lambda x, n: bytes(mem.get(x + i, 0xcc) for i in range(n)))

    def why(rows, base=0x401000):
        lines, read = lines_of(rows, base)
        return rs.listing_why(lines, read)

    def refused(rows_o, rows_r):
        (lo, ro), (lr, rr) = lines_of(rows_o, 0x401000), lines_of(rows_r, 0x501000)
        return rs.same_bytes(lo, lr, ro, rr) is not None
    e = lambda a: a.to_bytes(4, 'little').hex()
    # a dispatch: `cmp eax, 1; ja L2; jmp [eax*4 + T]; T: dd L0, L1; L0: mov eax, 1; ret; L1: mov eax, 2; ret; L2: ret`
    disp = lambda s, mid=False: [
        ('cmp eax, 1', '83f801'), ('ja 0x1b', '771b'), ('jmp dword ptr [eax*4 + T]', 'ff2485' + e(s + 0xc)),
        ('Jump table:', None), ('start + 0x14', e(s + 0x14)),
        ('start + 0x1a' if not mid else 'start + 0x1b', e(s + (0x1b if mid else 0x1a))),
        ('mov eax, 1', 'b801000000'), ('ret', 'c3'), ('mov eax, 2', 'b802000000'), ('ret', 'c3'), ('ret', 'c3')]
    fixed = disp

    def pad_t(last, padh):
        # `jmp [eax*4 + T]; <last>; <padding>; T: dd L; L: ret`, laid out from 0x401000 (last: c3 or je +0)
        lead = [('jmp dword ptr [eax*4 + T]', 'ff2485' + e(0x401007 + len(last) // 2 + len(padh) // 2)),
                ('x', last), ('p', padh)]
        n = sum(len(h) // 2 for _, h in lead)
        return lead + [('Jump table:', None), (f'start + {n + 4:#x}', e(0x401000 + n + 4)), ('ret', 'c3')]
    over = [('mov eax, 1', 'b801000000'), ('ret', 'c3')]
    pad = [('test eax, eax', '85c0'), ('jne 0x1', '7501'), ('ret', 'c3')]  # (its target, 0x401005, is the byte after)
    data = [('test eax, eax', '85c0'), ('je 0x1', '7401'), ('ret', 'c3'), ('Data table:', None), ('0x1', '01'),
            ('ret', 'c3')]
    shapes = [
        ('RS9_listing_fall_table', lambda: 'falls into' in (why([('cmp eax, 1', '83f801'), ('mov eax, 1', 'b801000000'),
                                                                 ('Jump table:', None), ('start + 0xc', e(0x40100c)),
                                                                 ('ret', 'c3')]) or ''),
         '`cmp eax, 1; mov eax, 1` then a jump table: control falls into the table\'s entry'),
        ('RS9_listing_overlap', lambda: 'overlaps' in (rs.listing_why(
            [(0x401000, 'mov eax, 1'), (0x401002, 'add byte ptr [eax], al'), (0x401005, 'ret')],
            lines_of(over, 0x401000)[1]) or ''),
         'a 5-byte mov and a line 2 bytes into it: overlaps'),
        ('RS9_listing_gap_target', lambda: 'no code line\'s start' in (rs.listing_why(
            [(0x401000, 'test eax, eax'), (0x401002, 'jne 0x1'), (0x401004, 'ret'), (0x401006, 'ret')],
            lines_of(pad + [('int3', 'cc'), ('ret', 'c3')], 0x401000)[1]) or ''),
         '`jne` onto a byte between two lines (no line shows it): refused'),
        ('RS9_listing_data_target', lambda: 'no code line\'s start' in (why(data) or ''),
         '`je` onto a data table\'s byte: refused'),
        ('RS9_listing_entry_mid', lambda: 'no code line\'s start' in (why(disp(0x401000, mid=True)) or ''),
         'a jump table\'s entry 1 byte into `mov eax, 2`: refused'),
        ('RS9_listing_control', lambda: why(fixed(0x401000)) is None and why(over) is None
         and why([('push 0', '6a00'), ('call 0x1000', 'e8fb0f0000')]) is None
         and not refused(fixed(0x401000), fixed(0x501000)),
         'the dispatch with its entries at the two `mov`s, `mov eax, 1; ret`, `push 0; call` at the end: well formed, '
         'and same_bytes passes the dispatch'),
        ('RS9_listing_same_bytes', lambda: refused(disp(0x401000, mid=True), disp(0x501000, mid=True)),
         'same_bytes refuses a listing listing_why refuses (the entry into an instruction)'),
        ('RS9_listing_pad_table', lambda: why(pad_t('c3', '8bff')) is None and why(pad_t('c3', '90')) is None,
         '`...; ret; mov edi, edi` (or nop) before a jump table, the padding no flow enters: well formed'),
        ('RS9_listing_pad_entered', lambda: 'falls into' in (why(pad_t('7400', '90')) or ''),
         '`je` to the next line, a nop that falls into the table: refused (the padding is entered)'),
        ('RS9_listing_dead_fall', lambda: 'falls into' in (why(pad_t('c3', 'b801000000')) or ''),
         '`ret; mov eax, 1` before a table (no padding: it may be the runtime\'s): refused'),
    ]
    text = ('.text', 0x401000, 0x402000, 0x60000020)
    data_sec = ('.data', 0x403000, 0x404000, 0xC0000040)
    shr = ('.shr', 0x403000, 0x404000, 0xE0000020)
    ret4 = 'c20400'

    def fi(at, secs):
        img = _OmImg({at: ret4}, (text, secs))
        return rs.finfo(img.read, at)

    def om_pops(at, secs):
        img = _OmImg({at: ret4}, (text, secs))
        return om.callee_pop(img, at), om.callee_pop_balanced(img, at)

    def listing_in(secs):
        img = _OmImg({0x403000: '31c0c3'}, (text, secs))
        lines = [(0x403000, 'xor eax, eax'), (0x403002, 'ret')]
        return rs.same_bytes(lines, lines, img.read, img.read)
    sections = [
        ('RS9_code_data_callee', lambda: not fi(0x403000, data_sec).ok and fi(0x401000, data_sec).ret_n == 4,
         '`ret 4` in .data: finfo not ok; in .text: it pops 4'),
        ('RS9_om_code_data', lambda: om_pops(0x403000, data_sec) == (None, None)
         and om_pops(0x401000, data_sec) == (4, 4),
         '`ret 4` in .data: callee_pop and callee_pop_balanced give no pop; in .text: 4'),
        ('RS9_code_shared_exec', lambda: not fi(0x403000, shr).ok and om_pops(0x403000, shr) == (None, None),
         '`ret 4` in an executable, writable section: no pop either way'),
        ('RS9_listing_in_data', lambda: 'read-only executable' in (listing_in(data_sec) or '')
         and listing_in(('.text2', 0x403000, 0x404000, 0x60000020)) is None,
         'a listing in .data: same_bytes refuses it; the same in a read-only executable section passes'),
    ]
    return shapes + sections


def decode_cases():  # noqa: F811 (unit rs9's cases appended)
    return _aud16b_decode_cases() + rs9_cases()


def rs9_esp_cases():
    """(unit rs9, after the audit aud16b: the integrator's ruling on the own-return-address assumption's scope) The
    assumption "a function returns through its own return address, with esp at its entry value" stands where the walk
    lost esp past code it cannot read (a call through a pointer, an import); where it lost esp in code it reads, a ret
    gives no pop. offsetmatch.callee_pop_balanced (depth sets, _esp_step from the bytes) and relocsafe's frame_walk
    (ESP_OPAQUE's depths):
    RS9_om_cond_indirect, RS9_fw_cond_indirect: `push esi; test eax, eax; je L; call dword ptr [eax + 8]; L: pop esi;
    ret 4`: the path past the call joins one with esp known, 4 at the pop: pops 4 (each path checked; a join of the
    two is no loss). RS9_fw_two_indirect: the same with two calls through a pointer (`call [esi + 8]; mov ecx, esi;
    mov edx, esi; call [esi + 0xc]`), whose pops _infer_esp does not find: frame_walk's mark joins the known path's
    depth: pops 4. RS9_fw_two_indirect_push: its known path pushes
    once more (`push dword ptr [esp]` on it): no pop. RS9_om_direct_lost, RS9_fw_direct_lost: `call H; ret 4`, H
    aud16b's G (4 or nothing): no pop (before, H's no pop made esp not known and the ret's 4 was taken).
    RS9_om_aligned_restored: `push ebp; mov ebp, esp; and esp, -8; push eax; mov esp, ebp; pop ebp; ret 4`: 4;
    RS9_om_tail_pointer: `call T; ret 4`, T `test eax, eax; je L; jmp dword ptr [eax + 0x28]; L: ret`: T's tail call
    through a pointer is code not read, so T has no pop and F's depth past it is not known: 4 (the assumption's case;
    OFFSETMATCH_TAIL_LOST=1 with CALLEE_LOST, the default since decision 173: None). RS9_om_table_unfollowed: S a switch
    the walk does not follow (`jmp dword ptr [eax*4 + T]`, T's entries int3 bytes outside S's code): None (decision 173;
    OFFSETMATCH_NO_CALLEE_LOST=1 or OFFSETMATCH_ESP_ASSUMED=1: 4, as before). RS9_om_seh_pop: G registers a
    handler at fs:[0] (aud16a's G_de_seh_pop): no pop for G or its caller (before, G's 0 and F's 4);
    RS9_om_seh_control: fs:[4]: 4.
    RS9_om_aligned_ret: `push ebp; mov ebp, esp; and esp, -8; ret 4`: none (before, 4). RS9_om_loop_push: `L: push
    eax; dec ecx; jne L; ret 4`: none. RS9_om_ud_trap: ud0 and ud1 are traps (om_kind), as ud2. RS9_om_depths_sp16:
    Aligned.depths refuses `sub sp, 4` (before, no change). RS9_fw_mov_esp_ebp_lost: `mov ebp, dword ptr [esp + 4];
    mov esp, ebp; ret 4` (esp from its argument): no pop (before, _infer_esp took esp after the mov from the ret)."""
    import relocsafe as rs
    import offsetmatch as om
    cond = '56' + '85c0' + '7403' + 'ff5008' + '5e' + 'c20400'
    calls2 = 'ff5608' + '8bce' + '8bd6' + 'ff560c'  # (call [esi + 8]; mov ecx, esi; mov edx, esi; call [esi + 0xc])
    two = '56' + '85c0' + '740a' + calls2 + '5e' + 'c20400'
    two_push = '56' + '85c0' + '740c' + calls2 + 'eb03' + 'ff3424' + '5e' + 'c20400'
    h = '85c07403ff3424c20400'
    calls_h = '6a00' + 'e8f9000000' + 'c20400'  # (push 0; call 0x401100; ret 4)
    calls_t = 'e8fb000000' + 'c20400'  # (call 0x401100; ret 4)
    # (test eax, eax; je L; jmp dword ptr [0x402000]; L: ret: unit rs11, after the audit aud17b's C, the tail call
    # through a pointer at an absolute address of the image, an import thunk's form; before, `jmp dword ptr [eax +
    # 0x28]`, which a base register's pointer may make the function's own return address: RS11_om_tail_base)
    tail = '85c0' + '7406' + 'ff2500204000' + 'c3'
    table = '83f801' + '7707' + 'ff248500204000' + 'c3'  # (cmp eax, 1; ja L; jmp dword ptr [eax*4 + 0x402000]; L: ret)
    seh = '6800184000' + '64ff3500000000' + '64892500000000' + '31d2' + 'f7f2' + '8b0c24' + '64890d00000000' \
        + '83c408' + 'c3'  # (aud16a's G_de_seh_pop, with ret for its ret 4)
    seh_reg = '6800184000' + '64ff3500000000' + 'b8fcffffff' + '64896004' + '31d2' + 'f7f2' + '8b0c24' + 'b8fcffffff' \
        + '64894804' + '83c408' + 'c3'  # (the same through eax = -4: mov dword ptr fs:[eax + 4], esp / ecx)

    def forced(flag, value, f):
        old = getattr(om, flag)
        setattr(om, flag, value)
        try:
            return f()
        finally:
            setattr(om, flag, old)
    walk = lambda code: _image_walk(code)[0].ret_n
    pop = lambda code: om.callee_pop_balanced(_OmImg(code), 0x401000)
    fw = rs.ESP_SCOPE
    omn = not om.OM_ESP_ASSUMED
    cases = [
        ('RS9_om_cond_indirect', lambda: pop({0x401000: cond}) == 4, True,
         '`push esi; je L; call [eax + 8]; L: pop esi; ret 4`: callee_pop_balanced 4'),
        ('RS9_fw_cond_indirect', lambda: walk({0x401000: cond}) == 4, True, 'the same: finfo ret_n 4'),
        ('RS9_fw_two_indirect', lambda: walk({0x401000: two}) == 4, rs.CELL_CONVENTION,
         'two calls through a pointer on one path (their pops not inferred), the known path at 4: ret_n 4'),
        ('RS9_fw_two_indirect_push', lambda: walk({0x401000: two_push}) is None, fw,
         'the same, the known path pushing once more: ret_n None'),
        ('RS9_om_direct_lost', lambda: pop({0x401000: calls_h, 0x401100: h}) is None, omn,
         '`push 0; call H; ret 4`, H pops 4 or nothing: callee_pop_balanced None'),
        ('RS9_fw_direct_lost', lambda: walk({0x401000: calls_h, 0x401100: h}) is None, fw,
         'the same: finfo ret_n None'),
        ('RS9_om_aligned_restored', lambda: pop({0x401000: '55' + '8bec' + '83e4f8' + '50' + '8be5' + '5d' + 'c20400'})
         == 4, om.OM_ALIGNED or not om.OM_LOST_ANY or om.OM_ESP_ASSUMED,  # ((unit rs16) AL alone: its push at LOST)
         'an aligned frame restored by `mov esp, ebp`: 4'),
        ('RS9_om_aligned_ret', lambda: pop({0x401000: '55' + '8bec' + '83e4f8' + 'c20400'}) is None, omn,
         '`and esp, -8; ret 4`: None'),
        ('RS9_om_loop_push', lambda: pop({0x401000: '50' + '49' + '75fc' + 'c20400'}) is None, True,
         'a loop that pushes: None'),
        ('RS9_om_ud_trap', lambda: all(om.om_kind(next(rs.disassembler().disasm(bytes.fromhex(x), 0x401000)))[0]
                                       == 'trap' for x in ('0fff00', '0fb900', '0f0b')), True,
         'ud0, ud1 and ud2: traps'),
        ('RS9_fw_mov_esp_ebp_lost', lambda: walk({0x401000: '8b6c2404' + '8be5' + 'c20400'}) is None, fw,
         '`mov ebp, [esp + 4]; mov esp, ebp; ret 4`: ret_n None'),
        ('RS9_om_tail_pointer', lambda: (pop({0x401000: calls_t, 0x401100: tail}),
                                         pop({0x401000: tail})) == (None if om.OM_TAIL_LOST and om.OM_CALLEE_LOST
                                                                    else 4, None), True,
         '`call T; ret 4`, T `jmp dword ptr [0x402000]` (a tail call through a pointer): 4 (T: None)'),
        ('RS11_om_tail_base', lambda: (pop({0x401000: calls_t, 0x401100: '85c0' + '7403' + 'ff6028' + 'c3'}),
                                       pop({0x401000: calls_t, 0x401100: 'ff2500305000'}))
         == ((None, None) if om.OM_CALLEE_LOST else (4, 4)), not om.OM_ESP_ASSUMED,
         '`call T; ret 4`, T `jmp dword ptr [eax + 0x28]` (eax may hold a copy of esp) or `jmp dword ptr [0x503000]` '
         '(outside the image): None (OFFSETMATCH_NO_CALLEE_LOST=1: 4, the assumption\'s case as before)'),
        ('RS9_om_table_unfollowed', lambda: pop({0x401000: calls_t, 0x401100: table})
         == (None if om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED else 4), True,
         '`call S; ret 4`, S a switch the walk does not follow: None (OFFSETMATCH_NO_CALLEE_LOST=1: 4)'),
        ('RS9_om_seh_pop', lambda: (pop({0x401000: calls_t, 0x401100: seh}), pop({0x401000: seh}))
         == (4 if om.OM_ESP_ASSUMED else None, None),
         om.OM_SEH_REFUSED or om.OM_TABLE_ROWS and rs.SEH_REFUSED,
         '`call G; ret 4`, G aud16a\'s G_de_seh_pop (an fs:[0] registration): None (G: None)'),
        ('RS9_om_and_ret', lambda: pop({0x401000: '83e4f8' + 'c20400'}) is None, omn,
         '`and esp, -8; ret 4`: None (esp may be lowered by up to 4 bytes)'),
        ('RS9_om_table_lost', lambda: forced('OM_CALLEE_LOST', True, lambda: pop({0x401000: calls_t, 0x401100: table}))
         is None, omn, 'RS9_om_table_unfollowed with CALLEE_LOST forced on: None'),
        ('RS9_om_tail_callee_lost', lambda: forced('OM_CALLEE_LOST', True, lambda: pop({0x401000: calls_t,
                                                                                  0x401100: tail}))
         == (None if om.OM_TAIL_LOST else 4), True,
         'RS9_om_tail_pointer with CALLEE_LOST forced on: still 4 (a tail call through a pointer is not read)'),
        ('RS9_om_tail_pushed', lambda: all(forced('OM_CALLEE_LOST', True, lambda: pop({0x401000: calls_t,
                                                                                 0x401100: '50' + t})) is None
                                           for t in ('ff6028', 'ff2500204000')),
         omn, 'CALLEE_LOST forced on, T `push eax; jmp dword ptr [eax + 0x28]` or (unit rs11: C refuses the first '
              'whatever the depth) `[0x402000]` (not at its entry depth): None'),
        ('RS9_om_seh_reg', lambda: pop({0x401000: seh_reg}) is None,
         om.OM_SEH_REFUSED or om.OM_TABLE_ROWS and rs.SEH_REFUSED,
         'G registering its handler through a register (`mov dword ptr fs:[eax + 4], esp`, eax -4): None'),
        ('RS9_fw_seh_reg', lambda: not _image_walk({0x401000: seh_reg})[0].ok, rs.SEH_REFUSED,
         'the same: finfo not ok'),
        ('RS9_om_seh_control', lambda: pop({0x401000: calls_t, 0x401100: seh.replace('00000000',
                                                                                       '04000000')}) == 4,
         True, 'the same storing fs:[4]: 4'),
    ]

    def depths_sp16():
        img = _OmImg({0x401000: '6683ec04' + '6683c404' + 'c3'})
        lines = [(0x401000, 'sub sp, 4'), (0x401004, 'add sp, 4'), (0x401008, 'ret')]
        al = om.Aligned(img, [(a, t) for a, t in lines], [])
        return al.depths()[0] is None
    cases.append(('RS9_om_depths_sp16', depths_sp16, True, 'Aligned.depths of `sub sp, 4; add sp, 4; ret`: refused'))
    out = []
    for name, test, need, what in cases:
        if not need:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs9_seh_cases():
    """(unit rs9, after the audit aud16a's G_de_seh_pop: the integrator's ruling) A store to fs:[0] registers an SEH
    handler, which a fault runs and which may resume the function at code no walk follows: decode makes it unknown
    flow (SEH_REFUSED), so every walk refuses or takes the worst. G: `push 0x401800; push dword ptr fs:[0]; mov dword
    ptr fs:[0], esp; xor edx, edx; div edx; mov ecx, dword ptr [esp]; mov dword ptr fs:[0], ecx; add esp, 8; ret 4`
    (its #DE runs the handler).
    RS9_seh_finfo: G's walk is not ok (before, ret_n 4); RS9_seh_live_in: callee_live_in takes every register;
    RS9_seh_control: the same with fs:[4] for fs:[0] (no registration): ok, ret_n 4."""
    import relocsafe as rs
    g = lambda off: '6800184000' + '64ff35' + off + '648925' + off + '31d2' + 'f7f2' + '8b0c24' + '64890d' + off \
        + '83c408' + 'c20400'
    fs0, fs4 = '00000000', '04000000'
    need = rs.SEH_REFUSED
    cases = [
        ('RS9_seh_finfo', lambda: not _image_walk({0x401000: g(fs0)})[0].ok, need,
         'G registers a handler at fs:[0]: finfo not ok'),
        ('RS9_seh_live_in', lambda: rs.callee_live_in(_image_walk({0x401000: g(fs0)})[1], 0x401000) >= rs.ALLREGS - {
            'esp'}, need, 'G: callee_live_in every register'),
        ('RS9_seh_control', lambda: _image_walk({0x401000: g(fs4)})[0].ret_n == 4, True,
         'the same storing fs:[4]: ok, ret_n 4'),
    ]
    # (unit rs11, after the audit aud17b) the registration through the TIB's own linear address: G2 `mov eax, dword
    # ptr fs:[0x18]; push 0x401800; push dword ptr [eax]; mov dword ptr [eax], esp; xor edx, edx; div edx; mov ecx,
    # dword ptr [esp]; mov dword ptr [eax], ecx; add esp, 8; ret 4`. RS11_seh_self, RS11_om_seh_self: finfo not ok,
    # callee_pop_balanced none (before, ret_n 4 and 4); the control loads fs:[0x2c] (the TLS array, no TIB address):
    # ret_n 4, 4
    import offsetmatch as om
    g2 = lambda off: '64a1' + off + '6800184000' + 'ff30' + '8920' + '31d2' + 'f7f2' + '8b0c24' + '8908' + '83c408' \
        + 'c20400'
    pop = lambda code: om.callee_pop_balanced(_OmImg({0x401000: code}), 0x401000)
    cases += [
        ('RS11_seh_self', lambda: not _image_walk({0x401000: g2('18000000')})[0].ok, need,
         'G2 registers a handler through fs:[0x18]: finfo not ok'),
        ('RS11_seh_self_control', lambda: _image_walk({0x401000: g2('2c000000')})[0].ret_n == 4, True,
         'the same loading fs:[0x2c]: ok, ret_n 4'),
        ('RS11_om_seh_self', lambda: pop(g2('18000000')) is None, om.OM_SEH_REFUSED or om.OM_TABLE_ROWS and rs.SEH_REFUSED,
         'G2: callee_pop_balanced none'),
        ('RS11_om_seh_self_control', lambda: pop(g2('2c000000')) == 4, True, 'the same loading fs:[0x2c]: 4'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs10_table_cases():
    """(unit rs10, the maintainer's decision 173) offsetmatch.callee_pop_balanced follows a switch's dispatch through
    its dominating guard, and a path it cannot follow gives no pop (OM_CALLEE_LOST, the default). F at 0x401000 is
    `call S; ret 4`; S at 0x401100. RS10_jt_followed: S `cmp eax, 1; ja L; jmp dword ptr [eax*4 + T]; E0: ret; E1: ret;
    L: ret`, T at 0x401180 (.text, after S's code) holding E0 and E1: S pops 0, F 4 (before: S unfollowed, no pop, and
    F none). RS10_jt_two_level: `cmp eax, 2; ja L; movzx eax, byte ptr [eax + B]; jmp dword ptr [eax*4 + T]`, B
    [0, 1, 0]: 0. RS10_jt_scheduled: 0x5514d0's form, `cmp ecx, 1; mov eax, [esp + 4]; push esi; ja L; push ebx; jmp
    dword ptr [ecx*4 + T]`, each entry `pop ebx; pop esi; ret`, L `pop esi; ret`: 0 (the entries walked at the
    dispatch's depth). RS10_jt_rdata: T in .rdata: 0. Each refused (S none): RS10_jt_entry_walked: E1 `push eax; ret`
    (every entry's path walked); RS10_jt_bound_past: `cmp eax, 2` with T's third dword int3 bytes (the guard's bound
    is K + 1); RS10_jt_not_dominating: `test ecx, ecx; jne D; cmp eax, 1; ja L; D: jmp ...` (a path into the dispatch
    the guard does not cover; RS10_jt_not_dominating_control: jne to L, 0); RS10_jt_cmp_not_dominating: the jne to the
    ja (flags the cmp did not set reach it); RS10_jt_reg_changed: `mov eax, ebx` between the ja and the dispatch
    (RS10_jt_reg_other_control: `mov ecx, ebx`, 0); RS10_jt_reg_part: `mov al, bl`; RS10_jt_segment: `mov ds, bx`;
    RS10_jt_flags_changed: `test ecx, ecx` between the cmp and the ja; RS10_jt_signed: `jg` for `ja`; RS10_jt_taken:
    the dispatch on the ja's taken edge; RS10_jt_other_index: `jmp dword ptr [ecx*4 + T]` under eax's guard;
    RS10_jt_entry_below: E1 0x4010f0 (a ret below S's entry); RS10_jt_entry_above: E1 0x401190 (a ret past T);
    RS10_jt_entry_data: T in .rdata at 0x402100, E1 0x402000 (a ret in .rdata, below T); RS10_jt_table_written: T in
    .data; RS10_jt_two_level_past: B [0, 3, 0] with T's fourth dword int3 bytes (the dword indices are B's bytes);
    RS10_jt_two_level_written: B in .data; RS10_jt_two_level_other: `movzx eax, byte ptr [ecx + B]` under eax's guard;
    RS10_jt_rets_differ: E1 `ret 4` (the pop is the walk's own rets', all the same; F none: S is code read, so its
    callers get no pop). RS10_callee_lost_trap: S `test eax, eax; je L; ud2; L: ret`: none for S and F (decision 173:
    a trap is a path the walk cannot follow in code it reads; OFFSETMATCH_NO_CALLEE_LOST=1: F 4, as before)."""
    import offsetmatch as om
    pop = lambda code: om.callee_pop_balanced(_OmImg(code), 0x401100)
    pop_f = lambda code: om.callee_pop_balanced(_OmImg({0x401000: 'e8fb000000' + 'c20400', **code}), 0x401000)
    le = lambda *xs: ''.join(x.to_bytes(4, 'little').hex() for x in xs)
    # S_basic: 401100 cmp eax, 1 / 401103 ja 401110 / 401105 jmp [eax*4 + 401180] / 40110c E0 ret / 40110d E1 ret /
    # 40110e int3 int3 / 401110 L ret
    basic = '83f801' + '770b' + 'ff248580114000' + 'c3' + 'c3' + 'cccc' + 'c3'
    t2 = {0x401180: le(0x40110c, 0x40110d)}
    walked = '83f801' + '770b' + 'ff248580114000' + 'c3' + '50c3' + 'cc' + 'c3'  # (E1: push eax; ret)
    past = '83f802' + '770b' + 'ff248580114000' + 'c3' + 'c3' + 'cccc' + 'c3'  # (cmp eax, 2: T[2] is int3 bytes)
    # S_dom: 401100 test ecx, ecx / 401102 jne D / 401104 cmp eax, 1 / 401107 ja 401112 / 401109 D: jmp [eax*4 + T] /
    # 401110 E0 ret / 401111 E1 ret / 401112 L ret
    dom = lambda jne: '85c9' + '75' + jne + '83f801' + '7709' + 'ff248580114000' + 'c3' + 'c3' + 'c3'
    tdom = {0x401180: le(0x401110, 0x401111)}
    # S_reg: 401100 cmp eax, 1 / 401103 ja 401110 / 401105 (2 bytes) / 401107 jmp [eax*4 + T] / 40110e E0 / 40110f E1 /
    # 401110 L
    reg = lambda mid: '83f801' + '770b' + mid + 'ff248580114000' + 'c3' + 'c3' + 'c3'
    treg = {0x401180: le(0x40110e, 0x40110f)}
    flags = '83f801' + '85c9' + '7709' + 'ff248580114000' + 'c3' + 'c3' + 'c3'  # (test ecx, ecx before the ja)
    signed = '83f801' + '7f0b' + 'ff248580114000' + 'c3' + 'c3' + 'cccc' + 'c3'  # (jg)
    # S_taken: 401100 cmp eax, 1 / 401103 ja 401106 / 401105 ret / 401106 jmp [eax*4 + T] / 40110d E0 / 40110e E1
    taken = '83f801' + '7701' + 'c3' + 'ff248580114000' + 'c3' + 'c3'
    other = '83f801' + '770b' + 'ff248d80114000' + 'c3' + 'c3' + 'cccc' + 'c3'  # (jmp [ecx*4 + T])
    # S_two: 401100 cmp eax, 2 / 401103 ja 401115 / 401105 movzx eax, byte ptr [eax + B] / 40110c jmp [eax*4 + T] /
    # 401113 E0 / 401114 E1 / 401115 L
    two = lambda b: '83f802' + '7710' + '0fb680' + le(b) + 'ff248580114000' + 'c3' + 'c3' + 'c3'
    ttwo = {0x401180: le(0x401113, 0x401114, 0x401115)}
    # S_sched: 401100 cmp ecx, 1 / 401103 mov eax, [esp + 4] / 401107 push esi / 401108 ja 401118 / 40110a push ebx /
    # 40110b jmp [ecx*4 + T] / 401112 E0 pop ebx; pop esi; ret / 401115 E1 the same / 401118 L pop esi; ret
    sched = '83f901' + '8b442404' + '56' + '770e' + '53' + 'ff248d80114000' + '5b5ec3' + '5b5ec3' + '5ec3'
    rets4 = '83f801' + '770b' + 'ff248580114000' + 'c3' + 'c20400' + 'c3'  # (E1: ret 4)
    tab_at = lambda t: '83f801' + '770b' + 'ff2485' + le(t) + 'c3' + 'c3' + 'cccc' + 'c3'  # (T at t)
    # (the switches by their environment, so a default the code gets wrong fails: rmut_rs10's #0 and #1)
    need = not os.environ.get("OFFSETMATCH_NO_TABLES")
    omn = not os.environ.get("OFFSETMATCH_ESP_ASSUMED")  # (=1: a lost depth taken for one not known, as before)
    lost = omn and not os.environ.get("OFFSETMATCH_NO_CALLEE_LOST")
    trap = '85c0' + '7402' + '0f0b' + 'c3'  # (test eax, eax; je L; ud2; L: ret)
    cases = [
        # (unit rs11: the integrator's ruling on rs10's point, a trap ends its path by decisions 160 and 175: S pops
        # its ret's 0, F 4; OFFSETMATCH_NO_TRAP_END=1: decision 173's trap, none)
        ('RS10_callee_lost_trap', lambda: (pop({0x401100: trap}), pop_f({0x401100: trap}))
         == ((0, 4) if om.OM_TRAP_END else (None, None)), lost or om.OM_TRAP_END,
         '`call S; ret 4`, S `test eax, eax; je L; ud2; L: ret` (a trap ends its path): S 0, F 4 (OFFSETMATCH_NO_TRAP_'
         'END=1: none, decision 173)'),
        # (unit rs11: with a trap ending its path RS10_callee_lost_trap no longer rests on decision 173; a walk not
        # followed does: rmut_rs10's #0)
        ('RS11_callee_lost_jmp', lambda: pop_f({0x401100: 'ffe0'}) is None, lost,
         '`call S; ret 4`, S `jmp eax` (a path the walk cannot follow): F none (decision 173; '
         'OFFSETMATCH_NO_CALLEE_LOST=1: 4)'),
        ('RS10_jt_followed', lambda: (pop({0x401100: basic, **t2}), pop_f({0x401100: basic, **t2})) == (0, 4), need,
         'S `cmp eax, 1; ja L; jmp dword ptr [eax*4 + T]`, T its two entries: S pops 0, `call S; ret 4` 4'),
        ('RS10_jt_two_level', lambda: pop({0x401100: two(0x401190), **ttwo, 0x401190: '000100'}) == 0, need,
         'the two-level form, `movzx eax, byte ptr [eax + B]` under `cmp eax, 2; ja`: 0'),
        ('RS10_jt_scheduled', lambda: pop({0x401100: sched, 0x401180: le(0x401112, 0x401115)}) == 0, need,
         '`cmp ecx, 1; mov eax, [esp + 4]; push esi; ja L; push ebx; jmp [ecx*4 + T]`: 0'),
        ('RS10_jt_rdata', lambda: pop({0x401100: tab_at(0x402000), 0x402000: le(0x40110c, 0x40110d)}) == 0,
         need, 'T in .rdata: 0'),
        ('RS10_jt_entry_walked', lambda: pop({0x401100: walked, **t2}) is None, True,
         'E1 `push eax; ret` (a ret below the entry esp): none (every entry walked)'),
        ('RS10_jt_bound_past', lambda: pop({0x401100: past, **t2}) is None, True,
         '`cmp eax, 2; ja` with two entries in T (its third dword int3 bytes): none'),
        ('RS10_jt_not_dominating', lambda: pop({0x401100: dom('05'), **tdom}) is None, True,
         '`test ecx, ecx; jne D; cmp eax, 1; ja L; D: jmp [eax*4 + T]`: none'),
        ('RS10_jt_not_dominating_control', lambda: pop({0x401100: dom('0e'), **tdom}) == 0, need,
         'the same with the jne to L: 0'),
        ('RS10_jt_reg_changed', lambda: pop({0x401100: reg('8bc3'), **treg}) is None, True,
         '`cmp eax, 1; ja L; mov eax, ebx; jmp [eax*4 + T]`: none'),
        ('RS10_jt_reg_other_control', lambda: pop({0x401100: reg('8bcb'), **treg}) == 0, need,
         'the same with `mov ecx, ebx`: 0'),
        ('RS10_jt_reg_part', lambda: pop({0x401100: reg('8ac3'), **treg}) is None, True,
         'the same with `mov al, bl`: none'),
        ('RS10_jt_flags_changed', lambda: pop({0x401100: flags, **treg}) is None, True,
         '`cmp eax, 1; test ecx, ecx; ja L; jmp [eax*4 + T]`: none'),
        ('RS10_jt_signed', lambda: pop({0x401100: signed, **t2}) is None, True,
         '`cmp eax, 1; jg L; jmp [eax*4 + T]`: none'),
        ('RS10_jt_taken', lambda: pop({0x401100: taken, 0x401180: le(0x40110d, 0x40110e)}) is None, True,
         '`cmp eax, 1; ja D; ret; D: jmp [eax*4 + T]` (the dispatch where eax > 1): none'),
        ('RS10_jt_other_index', lambda: pop({0x401100: other, **t2}) is None, True,
         '`cmp eax, 1; ja L; jmp [ecx*4 + T]`: none'),
        ('RS10_jt_entry_below', lambda: pop({0x401100: basic, 0x4010f0: 'c3', 0x401180: le(0x40110c, 0x4010f0)})
         is None, True, 'E1 a ret at 0x4010f0, below S\'s entry: none'),
        ('RS10_jt_entry_above', lambda: pop({0x401100: basic, 0x401190: 'c3', 0x401180: le(0x40110c, 0x401190)})
         is None, True, 'E1 a ret at 0x401190, past T: none'),
        ('RS10_jt_entry_data', lambda: pop({0x401100: tab_at(0x402100), 0x402000: 'c3',
                                            0x402100: le(0x40110c, 0x402000)}) is None, True,
         'T in .rdata, E1 a ret in .rdata below T: none'),
        ('RS10_jt_table_written', lambda: pop({0x401100: tab_at(0x403000), 0x403000: le(0x40110c, 0x40110d)})
         is None, True, 'T in .data (written): none'),
        ('RS10_jt_two_level_past', lambda: pop({0x401100: two(0x401190), **ttwo, 0x401190: '000300'}) is None, True,
         'B [0, 3, 0], T\'s fourth dword int3 bytes: none'),
        ('RS10_jt_two_level_written', lambda: pop({0x401100: two(0x403000), **ttwo, 0x403000: '000100'}) is None, True,
         'B in .data: none'),
        ('RS10_jt_two_level_other', lambda: pop({0x401100: two(0x401190).replace('0fb680', '0fb681'), **ttwo,
                                                 0x401190: '000100'}) is None, True,
         '`movzx eax, byte ptr [ecx + B]` under `cmp eax, 2; ja`: none'),
        ('RS10_jt_cmp_not_dominating', lambda: pop({0x401100: dom('03'), **tdom}) is None, True,
         '`test ecx, ecx; jne J; cmp eax, 1; J: ja L; jmp [eax*4 + T]`: none'),
        ('RS10_jt_segment', lambda: pop({0x401100: reg('8edb'), **treg}) is None, True,
         '`cmp eax, 1; ja L; mov ds, bx; jmp [eax*4 + T]`: none (om_kind refuses a segment write first)'),
        ('RS10_jt_rets_differ', lambda: (pop({0x401100: rets4, **t2}), pop_f({0x401100: rets4, **t2})) == (None, None),
         omn, 'E0 `ret`, E1 `ret 4`: none, and none for `call S; ret 4` (S is code read: no pop)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def decode_cases():  # noqa: F811 (unit rs9's esp and SEH cases appended; unit rs10's table cases)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases()


# (the audit aud17b) Counterexamples to units rs9's and rs10's rules, each an expected failure (XFAIL) until its fix;
# the check cases run with the module's switches (the defaults), each accepted by them. Their concrete runs (both
# sides from the same state) are the audit's scratch interpreter's (aud16b's emu16 with FIP, leave and ud2 added).
#
# AUD17B_end_jcc_loop: listing_why lets a code line fall past the listing's last byte ("a call that does not return"),
# but checks neither the line's kind (any fall, call or jcc) nor the callee; check()'s successors() drops a jcc's fall
# at the last line (`k + 1 < n`: no successor, where a last fall or call gives None, not known), so the path out of the
# listing is not seen at all. F (`mov ecx, 2; L: mov eax, 1; dec ecx; jne L`, ours edx for eax), each image's next
# byte a ret: safe; orig returns eax 1, ours eax as it was (edx 1). (Its control, AUD17B_end_jcc_loop_listed: the same
# with the ret listed: refused, a ret sees orig's eax in other registers of ours.) Fix direction: a fall past the
# listing's end only where both sides' next byte is the same trap (int3: GameSystem::ExitGame 0x44b580's `call exit`,
# the one counted exact function that falls past its end) or a caller checks the bytes after (offsetmatch's R7);
# successors() None for a last jcc, as for a last fall.
_A17_LOOP = lambda r, mv: [('mov ecx, 2', 'b902000000'), (f'mov {r}, 1', mv), ('dec ecx', '49'), ('jne -0x8', '75f8')]
CASES['AUD17B_end_jcc_loop'] = _cs(_A17_LOOP('eax', 'b801000000'), _A17_LOOP('edx', 'ba01000000'))
CALLEE_CODE['AUD17B_end_jcc_loop'] = ([(0x40100d, 'c3')], [(0x50100d, 'c3')])
NO_RELOC.add('AUD17B_end_jcc_loop')
RET_LIVE['AUD17B_end_jcc_loop'] = {'eax'}
EXPECT['AUD17B_end_jcc_loop'] = (False, None)  # (unit rs11: passes, A: listing_why's fall_to, successors())
# (unit rs11, A, successors()'s own part, with listing_why off as RS8_check_xbegin_* do: rs11's mutant runner) the
# same loop, and F `mov eax, 1; mov ecx, eax; mov eax, 2` falling past its end onto a ret (ours edx for eax): a last
# jcc's fall and a last line's fall not known (None: to any line, so what any line reads is live after): refused.
# (Where listing_why is on, a fall past the end it accepts lands on a trap both sides hold, which reads nothing.)
CASES['RS11_end_jcc_succ'] = CASES['AUD17B_end_jcc_loop']
CALLEE_CODE['RS11_end_jcc_succ'] = CALLEE_CODE['AUD17B_end_jcc_loop']
_A11_FALL = lambda r, m1, m2, m3: [(f'mov {r}, 1', m1), (f'mov ecx, {r}', m2), (f'mov {r}, 2', m3)]
CASES['RS11_end_fall_succ'] = _cs(_A11_FALL('eax', 'b801000000', '89c1', 'b802000000'),
                                  _A11_FALL('edx', 'ba01000000', '89d1', 'ba02000000'))
CALLEE_CODE['RS11_end_fall_succ'] = ([(0x40100c, 'c3')], [(0x50100c, 'c3')])
for _n in ('RS11_end_jcc_succ', 'RS11_end_fall_succ'):
    NO_RELOC.add(_n)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, None)
    CASE_SWITCHES[_n] = {'LISTING_CHECK': False}
CASES['AUD17B_end_jcc_loop_listed'] = _cs(_A17_LOOP('eax', 'b801000000') + [('ret', 'c3')],
                                          _A17_LOOP('edx', 'ba01000000') + [('ret', 'c3')])
NO_RELOC.add('AUD17B_end_jcc_loop_listed')
RET_LIVE['AUD17B_end_jcc_loop_listed'] = {'eax'}
EXPECT['AUD17B_end_jcc_loop_listed'] = (False, 'a ret sees')
# AUD17B_fip_order: the x87 instruction pointer (FIP: the last non-control x87 instruction's address, set by every
# one, SDM vol. 1, 8.1.8; unlike FDP no CPUID bit deprecates it) and opcode (FOP) are no cell: relocsafe.py's FP says
# they "hold code addresses and the opcode, the same on both sides up to relocations", which a reorder breaks. F
# (`fld dword ptr [0x600000]; fstp dword ptr [0x600010]; mov dword ptr [0x600020], 1; call G; ret`, ours the mov
# first) calls G, AUD16B_x87_fdp_order's with `mov eax, dword ptr [esp + 0xc]` (fnstenv's FIP): safe; orig returns
# 0x401006 (its fstp, 6 bytes in), ours 0x501010 (16 bytes in). Fix direction: FIP (and FOP) a cell, written by every
# non-control x87 instruction (insn_cells) and read by fnstenv and fnsave, so block_cells_why and dependence compare
# it. (Its control, AUD17B_fip_order_control: G reads fnstenv's control word: safe.)
_A17_XA = [('fld dword ptr [0x600000]', 'd90500006000'), ('fstp dword ptr [0x600010]', 'd91d10006000')]
_A17_MV = [('mov dword ptr [0x600020], 1', 'c7052000600001000000')]
_A17_FD = lambda rows: _a16_calls(rows + [('call G (FUNCTION)', 0x800), ('ret', 'c3')])
_A17_G = lambda off: _g([(i * 2, '6a00') for i in range(7)] + [(14, 'd93424'), (17, '8b4424' + f'{off:02x}')]
                        + [(21 + i, '59') for i in range(7)] + [(28, 'c3')])
CASES['AUD17B_fip_order'] = _cs(_A17_FD(_A17_XA + _A17_MV), _A17_FD(_A17_MV + _A17_XA))
CALLEE_CODE['AUD17B_fip_order'] = _A17_G(0x0c)
RET_LIVE['AUD17B_fip_order'] = {'eax'}
EXPECT['AUD17B_fip_order'] = (False, 'instruction pointer')  # (unit rs11: passes, F: fip_why)
CASES['AUD17B_fip_order_control'] = CASES['AUD17B_fip_order']
CALLEE_CODE['AUD17B_fip_order_control'] = _A17_G(0x00)
RET_LIVE['AUD17B_fip_order_control'] = {'eax'}
# (unit rs11, F) G's fnstenv stores the instruction pointer with the control word; which stored field G reads after it
# the check does not follow, so it takes the store for a read of every field: refused as AUD17B_fip_order is. The
# control that holds: G reads the control word alone (fnstcw: RS11_fip_order_fnstcw), safe
EXPECT['AUD17B_fip_order_control'] = (False, 'instruction pointer')
_R11_G = _g([(0, '6a00'), (2, 'd93c24'), (5, '8b0424'), (8, '59'), (9, 'c3')])  # (push 0; fnstcw [esp]; mov eax, [esp])
CASES['RS11_fip_order_fnstcw'] = CASES['AUD17B_fip_order']
CALLEE_CODE['RS11_fip_order_fnstcw'] = _R11_G
RET_LIVE['RS11_fip_order_fnstcw'] = {'eax'}
EXPECT['RS11_fip_order_fnstcw'] = (True, None) if _rs.CELL_READS else (False, 'instruction pointer')
# (unit rs11, F) the same writer, the same place: AUD17B_fip_order with the x87 pair first on both sides, the two movs
# after it swapped: safe (RS11_fip_same_place); the same writer at the same place with a register renamed in its
# memory operand (`fstp dword ptr [eax]`, ours `[edx]`: FOP's ModR/M byte differs): refused (RS11_fip_opcode; its
# control, G reading the control word alone: safe)
_R11_MV2 = [('mov dword ptr [0x600020], 1', 'c7052000600001000000'),
            ('mov dword ptr [0x600024], 2', 'c7052400600002000000')]
CASES['RS11_fip_same_place'] = _cs(_A17_FD(_A17_XA + _R11_MV2), _A17_FD(_A17_XA + _R11_MV2[::-1]))
CALLEE_CODE['RS11_fip_same_place'] = _A17_G(0x0c)
RET_LIVE['RS11_fip_same_place'] = {'eax'}
EXPECT['RS11_fip_same_place'] = (True, None)
_R11_OP = lambda r, mv, m: _A17_FD([(f'mov {r}, 0x600010', mv), ('fld dword ptr [0x600000]', 'd90500006000'),
                                    (f'fstp dword ptr [{r}]', m), ('xor edx, edx', '33d2'), ('xor eax, eax', '33c0')])
CASES['RS11_fip_opcode'] = _cs(_R11_OP('eax', 'b810006000', 'd918'), _R11_OP('edx', 'ba10006000', 'd91a'))
CALLEE_CODE['RS11_fip_opcode'] = _A17_G(0x0c)
NO_RELOC.add('RS11_fip_opcode')
EXPECT['RS11_fip_opcode'] = (False, 'another offset or opcode')
# (unit rs11, F, rs11's mutant runner: _fip_reaching's "anywhere") a reader the fld reaches only through a line of
# no known successors: `add ecx, 1` (orig 3 bytes, ours 6: the same text), `test ecx, ecx; je L; fld [a]; jmp eax`
# (no table: any line), `L: fnstenv [edx]; ret`: the fnstenv may store orig's fld 7 bytes in, ours 10: refused
_R11_ANY = lambda add: [('add ecx, 1', add), ('test ecx, ecx', '85c9'), ('je 0x8', '7408'),
                        ('fld dword ptr [0x600000]', 'd90500006000'), ('jmp eax', 'ffe0'),
                        ('fnstenv dword ptr [edx]', 'd932'), ('ret', 'c3')]
CASES['RS11_fip_anywhere'] = _cs(_R11_ANY('83c101'), _R11_ANY('81c101000000'))
NO_RELOC.add('RS11_fip_anywhere')
EXPECT['RS11_fip_anywhere'] = (False, 'instruction pointer')
CASES['RS11_fip_opcode_control'] = CASES['RS11_fip_opcode']
CALLEE_CODE['RS11_fip_opcode_control'] = _R11_G
NO_RELOC.add('RS11_fip_opcode_control')
EXPECT['RS11_fip_opcode_control'] = (True, None) if _rs.CELL_READS else (False, 'instruction pointer')
# (unit rs11, F) RS11_fip_ret: AUD17B_fip_order with no call (`fld [a]; fstp [b]; mov [c], 1; ret`, ours the mov
# first): a caller's fnstenv after the call would store orig's fstp 6 bytes in, ours 16. A ret reads fip (the
# maintainer's decision 180, unit rs12; before, RELOCSAFE_RET_FIP=1): refused. RS11_fip_ret_default, the same case with
# the module's default (rs11's ASSUMES: safe, the assumption decision 180 removed): refused
CASES['RS11_fip_ret'] = _cs(_A17_XA + _A17_MV + [('ret', 'c3')], _A17_MV + _A17_XA + [('ret', 'c3')])
CASE_SWITCHES['RS11_fip_ret'] = {'RET_FIP': True}
EXPECT['RS11_fip_ret'] = (False, 'instruction pointer')
CASES['RS11_fip_ret_default'] = CASES['RS11_fip_ret']
EXPECT['RS11_fip_ret_default'] = (False, 'instruction pointer')
# (unit rs12, decision 180) a caller's fnstenv after the ret: the fip F leaves. RS12_ret_fip_own_same: the x87 pair at
# the same place on both sides, the two movs after it swapped: proved. RS12_ret_fip_callee_other: F (`mov [c], 1; mov
# [d], 2; call G; ret`, ours the movs swapped) calls G (`fld [a]; fstp [b]; ret`), ours G with a nop before its fld:
# orig's ret leaves G's fstp 6 bytes in, ours 7: refused (safe before decision 180). Its control,
# RS12_ret_fip_callee_same (G the same on both sides, the place comparison's case): refused by the ret's read alone
CASES['RS12_ret_fip_own_same'] = _cs(_A17_XA + _R11_MV2 + [('ret', 'c3')], _A17_XA + _R11_MV2[::-1] + [('ret', 'c3')])
EXPECT['RS12_ret_fip_own_same'] = (True, None)
_R12_F = lambda mv: _a16_calls(mv + [('call G (FUNCTION)', 0x800), ('ret', 'c3')])
_R12_G = [(0, 'd90500006000'), (6, 'd91d10006000'), (12, 'c3')]  # (fld [a]; fstp [b]; ret)
CASES['RS12_ret_fip_callee_other'] = _cs(_R12_F(_R11_MV2), _R12_F(_R11_MV2[::-1]))
CALLEE_CODE['RS12_ret_fip_callee_other'] = (_g(_R12_G)[0], _g([(0, '90')] + [(o + 1, h) for o, h in _R12_G])[1])
EXPECT['RS12_ret_fip_callee_other'] = (False, 'instruction pointer')
CASES['RS12_ret_fip_callee_same'] = CASES['RS12_ret_fip_callee_other']
CALLEE_CODE['RS12_ret_fip_callee_same'] = _g(_R12_G)
EXPECT['RS12_ret_fip_callee_same'] = (False, 'instruction pointer')
# (unit rs12, the place comparison: callee_fip_places, fn_pair) each case's callees paired by FUNCS (reccmp's matched
# functions: orig's G 0x401800 and ours' 0x501800 as one, H 0x401840 and 0x501840 as another), G and H the same code
# on both sides unless said. A case proved here is refused without the place comparison (RELOCSAFE_NO_FIP_PLACES=1:
# a callee's x87 code refuses); a case refused pins a part of the rule a looser comparison would drop.
#   RS12_fip_callee_same: RS12_ret_fip_callee_same with G paired: G's fstp 6 bytes into G on both sides: proved.
#   RS12_fip_callee_other: RS12_ret_fip_callee_other with G paired (ours a nop first): 6 bytes in and 7: refused.
#   RS12_fip_callee_key: G the same code, ours paired with another function (key 0x401900): refused.
#   RS12_fip_callee_extent: G's size 8, its fstp 6 bytes in but its ret past: the fstp's place in; G's size 6: the
#     fstp past G's extent (another function's code, after a tail jump): refused.
#   RS12_fip_callee_opcode: G `fstp [eax]`, ours `fstp [edx]`: the same offset, FOP's ModR/M byte other: refused.
#   RS12_fip_callee_join: G `test ecx, ecx; je L; fld [a]; fstp [b]; ret; L: fld [a]; fstp [c]; ret`: two places
#     (which path G takes is not compared: G is no proof): refused.
#   RS12_fip_callee_one_path: G `test ecx, ecx; je L; fld [a]; fstp [b]; L: ret`: a path with no writer, where fip
#     is what F had at the call, and which path G takes is not compared: refused.
#   RS12_fip_callee_join_one: G `test ecx, ecx; je L; fld [a]; jmp M; L: fld [c]; M: fstp [b]; ret`: two paths, one
#     place (the fstp ends both): proved.
#   RS12_fip_nested_same: G `call H; ret`, H `fld [a]; fstp [b]; ret`: H's fstp on both sides: proved.
#   RS12_fip_nested_unpaired: the same, H not paired: refused.
#   RS12_fip_nested_in: G `fld [a]; fstp [b]; call H; ret`, H `test ecx, ecx; je L; fld [a]; fstp [b]; L: ret`:
#     H's path with no writer leaves G's fstp, the other H's: two places: refused.
#   RS12_fip_nested_in_after: G `call H; fld [a]; fstp [b]; ret` (H as above): G's own fstp ends both: proved.
#   RS12_fip_callee_icall: G `fld [a]; fstp [b]; call dword ptr [0x600040]; ret`: a callee not known: refused.
#   RS12_fip_callee_frstor: G `frstor [0x600100]; ret`: fip loaded from memory: refused.
#   RS12_fip_callee_fnop: G `fld [a]; fstp [b]; fnop; ret`: fnop may keep fip or write its own (a control
#     instruction, kept): two places: refused.
#   RS12_fip_callee_jmp_ptr: G `fld [a]; fstp [b]; test ecx, ecx; je L; jmp dword ptr [0x600040]; L: ret`: a path
#     that leaves the code known (a tail call through a pointer), whose fip is not known: refused (with DEAD_LEFT
#     off: G's frame walk refuses its jump first).
_R12_PAIR = ({0x401800: (0x401800, 0x40), 0x401840: (0x401840, 0x40)},
             {0x501800: (0x401800, 0x40), 0x501840: (0x401840, 0x40)})
_R12_CALLH = lambda at: (at, 'e8' + (0x40 - (at + 5)).to_bytes(4, 'little', signed=True).hex())  # (G's call H)
_R12_HJOIN = [(0x40, '85c9'), (0x42, '740c'), (0x44, 'd90500006000'), (0x4a, 'd91d10006000'), (0x50, 'c3')]
_R12_FIP = {
    'RS12_fip_callee_same': (_g(_R12_G), _R12_PAIR, True),
    'RS12_fip_callee_other': (CALLEE_CODE['RS12_ret_fip_callee_other'], _R12_PAIR, False),
    'RS12_fip_callee_key': (_g(_R12_G), (_R12_PAIR[0], {0x501800: (0x401900, 0x40)}), False),
    'RS12_fip_callee_extent': (_g(_R12_G), ({0x401800: (0x401800, 6)}, {0x501800: (0x401800, 6)}), False),
    'RS12_fip_callee_extent_in': (_g(_R12_G), ({0x401800: (0x401800, 8)}, {0x501800: (0x401800, 8)}), True),
    'RS12_fip_callee_opcode': ((_g([(0, 'b810006000'), (5, 'd90500006000'), (11, 'd918'), (13, 'c3')])[0],
                                _g([(0, 'ba10006000'), (5, 'd90500006000'), (11, 'd91a'), (13, 'c3')])[1]),
                               _R12_PAIR, False),
    'RS12_fip_callee_join': (_g([(0, '85c9'), (2, '740d'), (4, 'd90500006000'), (10, 'd91d10006000'), (16, 'c3'),
                                 (17, 'd90500006000'), (23, 'd91d14006000'), (29, 'c3')]), _R12_PAIR, False),
    'RS12_fip_callee_one_path': (_g([(o - 0x40, h) for o, h in _R12_HJOIN]), _R12_PAIR, False),
    'RS12_fip_callee_join_one': (_g([(0, '85c9'), (2, '7408'), (4, 'd90500006000'), (10, 'eb06'),
                                     (12, 'd90508006000'), (18, 'd91d10006000'), (24, 'c3')]), _R12_PAIR, True),
    'RS12_fip_nested_same': (_g([_R12_CALLH(0), (5, 'c3')] + [(0x40 + o, h) for o, h in _R12_G]), _R12_PAIR, True),
    'RS12_fip_nested_unpaired': (_g([_R12_CALLH(0), (5, 'c3')] + [(0x40 + o, h) for o, h in _R12_G]),
                                 ({0x401800: (0x401800, 0x40)}, {0x501800: (0x401800, 0x40)}), False),
    'RS12_fip_nested_in': (_g([(0, 'd90500006000'), (6, 'd91d10006000'), _R12_CALLH(12), (17, 'c3')] + _R12_HJOIN),
                           _R12_PAIR, False),
    'RS12_fip_nested_in_after': (_g([_R12_CALLH(0), (5, 'd90500006000'), (11, 'd91d10006000'), (17, 'c3')]
                                    + _R12_HJOIN), _R12_PAIR, True),
    'RS12_fip_callee_icall': (_g(_R12_G[:2] + [(12, 'ff1540006000'), (18, 'c3')]), _R12_PAIR, False),
    'RS12_fip_callee_frstor': (_g([(0, 'dd2500016000'), (6, 'c3')]), _R12_PAIR, False),
    'RS12_fip_callee_fnop': (_g(_R12_G[:2] + [(12, 'd9d0'), (14, 'c3')]), _R12_PAIR, False),
    'RS12_fip_callee_jmp_ptr': (_g(_R12_G[:2] + [(12, '85c9'), (14, '7406'), (16, 'ff2540006000'), (22, 'c3')]),
                                _R12_PAIR, False),
}
# (unit rs12) and a callee with x87 code on no path to its ret (xCutscene 0x46db70's __security_check_cookie, whose
# x87 code lies on its failure path) keeps fip: F (`fld [a]; fstp [b]; mov [c], 1; mov [d], 2; call G; ret`, ours the
# movs swapped) calls G (`test ecx, ecx; je L; ret; L: fld [a]; fstp [b]; int3`): the ret reads F's fstp, at one
# place on both sides: proved (RS12_fip_callee_keeps; refused before, G's x87 code a callee's writer). Its control,
# RS12_fip_callee_keeps_ret: G's L path ends in a ret, not a trap: a path with no writer and one with: refused
_R12_FK = _cs(_a16_calls(_A17_XA + _R11_MV2 + [('call G (FUNCTION)', 0x800), ('ret', 'c3')]),
              _a16_calls(_A17_XA + _R11_MV2[::-1] + [('call G (FUNCTION)', 0x800), ('ret', 'c3')]))
for _n, _end, _safe in (('RS12_fip_callee_keeps', 'cc', True), ('RS12_fip_callee_keeps_ret', 'c3', False)):
    CASES[_n] = _R12_FK
    CALLEE_CODE[_n] = _g([(0, '85c9'), (2, '7401'), (4, 'c3'), (5, 'd90500006000'), (11, 'd91d10006000'), (17, _end)])
    FUNCS[_n] = _R12_PAIR
    EXPECT[_n] = (True, None) if _safe else (False, 'instruction pointer')
    if _safe and not _rs.FIP_PLACES:
        XFAIL.add(_n)
# (unit rs12, decision 180) a jump that leaves the function (a tail call): what its caller reads after the callee's
# ret is what the callee leaves, or, where the callee writes no fip, what the jump had (before, fip_why read neither:
# a tail callee reading fip at its entry, or a caller after the ret). Each F ends `jmp G` (ours' G at 0x501800, orig's
# at 0x401800, paired), or a jump through a pointer.
#   RS12_fip_tail_keeps: `fld [a]; fstp [b]; mov [c], 1; mov [d], 2; jmp G` (ours the movs swapped), G `ret`: the
#     fip at the jump, one place on both sides: proved.
#   RS12_fip_tail_other: `add ecx, 1` (orig 3 bytes, ours 6), `fld [a]; fstp [b]; jmp G`, G `ret`: the fstp 9 bytes
#     in and 12: refused (safe before).
#   RS12_fip_tail_callee_same: `mov [c], 1; mov [d], 2; jmp G` (swapped), G `fld [a]; fstp [b]; ret`: proved.
#   RS12_fip_tail_callee_other: the same, ours' G with a nop first: refused (safe before).
#   RS12_fip_tail_reads: RS12_fip_tail_other with RET_FIP off, G `fnstenv [esp - 0x1c]; ret`: G reads the fip the
#     jump gives it: refused (safe before).
#   RS12_fip_tail_pointer: `add ecx, 1` (3 bytes and 6), `fld [a]; fstp [b]; jmp dword ptr [0x600040]`: a callee not
#     known: refused (safe before).
_R12_JMP = lambda rows: rows + [('jmp G (FUNCTION)', 'e9' + (0x800 - (sum(len(h) // 2 for _, h in rows) + 5))
                                 .to_bytes(4, 'little', signed=True).hex())]
_R12_ADD = lambda h: [('add ecx, 1', h)] + _A17_XA
_R12_TAIL = {
    'RS12_fip_tail_keeps': (_cs(_R12_JMP(_A17_XA + _R11_MV2), _R12_JMP(_A17_XA + _R11_MV2[::-1])), _g([(0, 'c3')]),
                            True),
    'RS12_fip_tail_other': (_cs(_R12_JMP(_R12_ADD('83c101')), _R12_JMP(_R12_ADD('81c101000000'))), _g([(0, 'c3')]),
                            False),
    'RS12_fip_tail_callee_same': (_cs(_R12_JMP(_R11_MV2), _R12_JMP(_R11_MV2[::-1])), _g(_R12_G), True),
    'RS12_fip_tail_callee_other': (_cs(_R12_JMP(_R11_MV2), _R12_JMP(_R11_MV2[::-1])),
                                   CALLEE_CODE['RS12_ret_fip_callee_other'], False),
    'RS12_fip_tail_reads': (_cs(_R12_JMP(_R12_ADD('83c101')), _R12_JMP(_R12_ADD('81c101000000'))),
                            _g([(0, 'd97424e4'), (4, 'c3')]), False),
    'RS12_fip_tail_pointer': (_cs(_R12_ADD('83c101') + [('jmp dword ptr [0x600040]', 'ff2540006000')],
                                  _R12_ADD('81c101000000') + [('jmp dword ptr [0x600040]', 'ff2540006000')]), None,
                              False),
}
for _n, (_case, _code, _safe) in _R12_TAIL.items():
    CASES[_n] = _case
    if _code:
        CALLEE_CODE[_n] = _code
    FUNCS[_n] = _R12_PAIR
    EXPECT[_n] = (True, None) if _safe else (False, 'instruction pointer')
    if 'ecx' in _case[0][0][1]:
        NO_RELOC.add(_n)
    if _safe and not _rs.FIP_PLACES and 'callee' in _n:
        XFAIL.add(_n)  # (RELOCSAFE_NO_FIP_PLACES=1: G's x87 code refuses; a G with none keeps fip, as before)
CASE_SWITCHES['RS12_fip_tail_reads'] = {'RET_FIP': False}
if not _rs.FIP_CHECK:
    XFAIL.add('RS12_fip_tail_reads')
# (unit rs12) listings cut from functions, whose jumps out of the listing go to code the case does not hold (taken for
# tail calls, with RET_FIP a callee whose fip is not known): each a case of another rule, run with RET_FIP off
for _n in ('x87_products', 'B7_hoist_frame_load', 'B7_hoist_pointer_load'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RET_FIP=False)
CASE_SWITCHES['RS12_fip_callee_jmp_ptr'] = {'DEAD_LEFT': False}
for _n, (_code, _pair, _safe) in _R12_FIP.items():
    CASES[_n] = CASES['RS12_ret_fip_callee_other']
    CALLEE_CODE[_n] = _code
    FUNCS[_n] = _pair
    EXPECT[_n] = (True, None) if _safe else (False, 'instruction pointer')
    if _safe and not _rs.FIP_PLACES:
        XFAIL.add(_n)  # (RELOCSAFE_NO_FIP_PLACES=1: a callee's x87 code refuses)
# (unit rs12; FIP_PATHS, on since decision 184: a paired callee takes the same path on both sides) each run with
# FIP_PATHS on. RS12_paths_join: RS12_fip_callee_join's G (two places, the same on both
# sides): proved. RS12_paths_join_other: the same, ours' second fstp 1 byte later (a nop before it): refused.
# RS12_paths_one_path: RS12_fip_callee_one_path's G (a path with no writer) after F's own `fld [a]; fstp [b]` at one
# place on both sides: proved. RS12_paths_one_path_other: F's own fstp at other places (`add ecx, 1`, 3 bytes and 6):
# refused. RS12_paths_icall: RS12_fip_callee_icall's G (a callee not known): refused. RS12_paths_after_call: F (`call H;
# call G; ret`), G RS12_fip_callee_one_path's, H `fld [a]; fstp [b]; ret` (ours a nop first): G's path with no writer
# leaves H's fstp, 6 bytes into H and 7: refused. With FIP_PATHS on, the RS12_fip_* cases refused for a join or a path
# with no writer are proved (expected failures)
_R12_J2 = lambda pad: [(0, '85c9'), (2, '740d'), (4, 'd90500006000'), (10, 'd91d10006000'), (16, 'c3'),
                       (17, 'd90500006000')] + ([(23, '90'), (24, 'd91d14006000'), (30, 'c3')] if pad else
                                                [(23, 'd91d14006000'), (29, 'c3')])
_R12_PATHS = {
    'RS12_paths_join': (CASES['RS12_ret_fip_callee_other'], _g(_R12_J2(False)), True),
    'RS12_paths_join_other': (CASES['RS12_ret_fip_callee_other'], (_g(_R12_J2(False))[0], _g(_R12_J2(True))[1]),
                              False),
    'RS12_paths_one_path': (_R12_FK, _R12_FIP['RS12_fip_callee_one_path'][0], True),
    'RS12_paths_one_path_other': (_cs(_a16_calls(_R12_ADD('83c101') + [('call G (FUNCTION)', 0x800), ('ret', 'c3')]),
                                      _a16_calls(_R12_ADD('81c101000000') + [('call G (FUNCTION)', 0x800),
                                                                            ('ret', 'c3')])),
                                  _R12_FIP['RS12_fip_callee_one_path'][0], False),
    'RS12_paths_icall': (CASES['RS12_ret_fip_callee_other'], _R12_FIP['RS12_fip_callee_icall'][0], False),
    'RS12_paths_after_call': (_cs(_a16_calls([('call H (FUNCTION)', 0x840), ('call G (FUNCTION)', 0x800), ('ret', 'c3')]),
                                  _a16_calls([('call H (FUNCTION)', 0x840), ('call G (FUNCTION)', 0x800), ('ret', 'c3')])),
                              (_R12_FIP['RS12_fip_callee_one_path'][0][0] + _g([(0x40 + o, h) for o, h in _R12_G])[0],
                               _R12_FIP['RS12_fip_callee_one_path'][0][1]
                               + _g([(0x40, '90')] + [(0x41 + o, h) for o, h in _R12_G])[1]), False),
}
for _n, (_case, _code, _safe) in _R12_PATHS.items():
    CASES[_n] = _case
    CALLEE_CODE[_n] = _code
    FUNCS[_n] = _R12_PAIR
    CASE_SWITCHES[_n] = {'FIP_PATHS': True}
    EXPECT[_n] = (True, None) if _safe else (False, 'instruction pointer')
    if 'ecx' in _case[0][0][1]:
        NO_RELOC.add(_n)
    if _safe and not _rs.FIP_PLACES or not _safe and not (_rs.FIP_CHECK and _rs.RET_FIP):
        XFAIL.add(_n)  # (a callee's x87 code refuses; a ret reads no fip)
NO_RELOC.add('RS12_paths_after_call')
# (the integrator, decision 184: FIP_PATHS on by default) the single-place cases run with FIP_PATHS off, so they keep
# pinning that rule; the RS12_paths_* cases above pin FIP_PATHS itself
for _n in ('RS12_fip_callee_join', 'RS12_fip_callee_one_path', 'RS12_fip_nested_in', 'RS12_fip_callee_fnop',
           'RS12_fip_callee_keeps_ret'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), FIP_PATHS=False)
# (unit rs11, F) these cases' rets are reached by a callee's x87 code, a runtime entry or x87 lines at other places on
# the two sides, so a ret's read of fip (RET_FIP, on since decision 180) refuses them; each is a case of another rule,
# so it runs with RET_FIP off (unit rs12), which keeps that rule tested (the RS12_ret_fip_* cases pin the ret's read)
# (and, under another rule's switch, RS9_ret_cells, RS9_stfree_callee, RS9_stfree_after and the two
# AUD14B_dead_left_fdp cases, whose callee's x87 code or reordered x87 lines reach the ret; and RS4_enter_escape, whose
# enter line of unknown effect may write fip: its ret's read refused it first, so no case pinned the escape, rmut_rs4's
# #2; and RS11_fip_anywhere, whose `jmp eax` leaves the function to code not known, which EJ refuses first, so no case
# pinned _fip_reaching's "anywhere", rmut_rs11's #15)
for _n in ('R3_icall_ebx_kept', 'RS4_x87_msvc_idiom', 'RS4_x87_block_ret', 'RS5_live_cycle', 'RS5_live_import',
           'RS5_live_import_call', 'RS5_live_import_thunk', 'AUD16B_x87_fdp_order_control', 'RS11_fip_order_fnstcw',
           'RS11_fip_opcode_control', 'RS9_ret_cells', 'RS9_stfree_callee', 'RS9_stfree_after',
           'AUD14B_dead_left_fdp', 'AUD14B_dead_left_fdp_unread', 'RS4_enter_escape', 'RS11_fip_anywhere'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RET_FIP=False)
_R12_REFUSED = ('RS11_fip_ret_default', 'RS12_ret_fip_callee_other', 'RS12_ret_fip_callee_same') + tuple(
    _n for _n, (_c, _p, _safe) in _R12_FIP.items() if not _safe) + ('RS12_fip_callee_keeps_ret',) + tuple(
    _n for _n, (_c, _p, _safe) in _R12_TAIL.items() if not _safe and _n != 'RS12_fip_tail_reads')
if not _rs.RET_FIP:  # (RELOCSAFE_NO_RET_FIP=1: rs11's assumption back)
    XFAIL.update(_R12_REFUSED)
if not _rs.FIP_CHECK:
    XFAIL.update(('AUD17B_fip_order', 'RS11_fip_opcode', 'RS11_fip_ret', 'RS11_fip_anywhere') + _R12_REFUSED)
    EXPECT['AUD17B_fip_order_control'] = (True, None)


def aud17b_cases():
    """(the audit aud17b) Pins of the counterexamples that are no check case, each an expected failure (XFAIL) but its
    controls, and one case showing an assumption (ASSUMES).
    AUD17B_exact_fall_past_end: same_bytes (the exact count) accepts two listings `push 0; call G` that fall past their
    end, G `ret 4` (its code returns), orig's next bytes `mov eax, 1; ret`, ours `xor eax, eax; ret`: orig returns 1,
    ours 0 (reccmp reads the original over our length, so an original that goes on after a call ours does not return
    from compares exact). AUD17B_exact_fall_past_end_int3: the same with int3 after both (GameSystem::ExitGame's
    form): accepted, as a fix must keep.
    AUD17B_pad_computed_jump: listing_why's padding exemption takes a padding line for one no flow enters when no
    direct target, table entry or fall reaches it, but a jump with no table (`jmp eax`) may go to any line (check()'s
    own reading, UNKNOWN_ANY): `mov eax, [esp + 4]; test eax, eax; jne J; jmp [ecx*4 + T]; J: jmp eax; nop; T: dd E;
    E: ret` is well formed, and from the nop the CPU runs T's entry (`16 10 40 00` in orig, `16 10 50 00` in ours:
    `adc [eax], al` / `adc [eax], dl`). In the counted functions no listing with padding before a table has such a
    jump (the audit's scan), so refusing the exemption there costs nothing. AUD17B_pad_computed_jump_control: `ret`
    for the `jmp eax`: well formed.
    AUD17B_om_tail_ret_slot: offsetmatch.callee_pop_balanced takes G `jmp dword ptr [esp]` (a memory operand with no
    index register at the entry depth: TJ's tail call through a pointer) for code it cannot read, but [esp] there is
    G's own return address: a ret that pops nothing (as `push dword ptr [esp]; ret`, which gives no pop). F `call G;
    ret 4` gets 4; on the CPU F's ret runs 4 below its entry esp, returns to itself, and its second ret returns to its
    first argument. AUD17B_om_tail_ret_slot_pushed: the pushed form, F none; AUD17B_om_tail_ret_slot_pointer: G `jmp
    dword ptr [eax + 0x28]`, F 4 (TJ's case, as a fix must keep).
    AUD17B_om_bp_callee: callee_pop_balanced keeps bp (ebp's depth) across a direct call whatever its callee does to
    ebp: F `push ebp; mov ebp, esp; call G; mov esp, ebp; pop ebp; ret 4`, G `sub ebp, 4; ret` (pop 0): F gets 4; on
    the CPU its ret runs 4 below its entry esp (it returns to the ebp it saved); relocsafe's finfo gives F no pop.
    AUD17B_om_bp_lost_callee: G a dispatch the walk does not follow (no guard: decision 173's lost callee) with an
    entry `sub ebp, 4; ret`, F's `leave` after the call: F gets 4 (the stale bp makes the depth known again past a
    callee whose code the walk did not read). AUD17B_om_bp_callee_control: G `ret`: F 4.
    AUD17B_opaque_pushed_ret (ASSUMES): past a call through a pointer both walks absorb every later move of esp into
    the depth not known: G `call dword ptr [eax]; push dword ptr [esp]; ret 4` (RS8_pushed_ret's copy of the return
    address, after a virtual call) pops 4 by finfo and callee_pop_balanced; a callee pops only what its caller pushed
    for it (none here), so on the CPU G's ret runs 4 below its entry esp whatever [eax] is. Shown as the
    own-return-address assumption's case, as the code takes it: the maintainer decides whether the assumption reaches
    the readable code after the call."""
    import relocsafe as rs
    import offsetmatch as om
    secs = ((".text", 0x401000, 0x402000, 0x60000020), (".text", 0x501000, 0x502000, 0x60000020),
            (".rdata", 0x402000, 0x403000, 0x40000040))
    e = lambda a: a.to_bytes(4, 'little').hex()

    def listing(rows, base, extra=None):
        lines, code, a = [], dict(extra or {}), base
        for t, h in rows:
            if h is None:
                lines.append((None, t))
                continue
            lines.append((a, t))
            code[a] = h
            a += len(h) // 2
        return lines, _OmImg(code, secs)

    def same(rows_o, rows_r, extra_o=None, extra_r=None):
        (lo, io), (lr, ir) = listing(rows_o, 0x401000, extra_o), listing(rows_r, 0x501000, extra_r)
        return rs.same_bytes(lo, lr, io.read, ir.read, *((lambda a, m=m: (m.section(a) or (None,))[0]) for m in (io, ir)))
    call_g = lambda s: 'e8' + e((0x800 - 7) & 0xFFFFFFFF)  # (`call G`, 2 bytes in, G at start + 0x800)
    fall = lambda s: [('push 0', '6a00'), ('call G (FUNCTION)', call_g(s))]
    g_o, g_r = {0x401800: 'c20400'}, {0x501800: 'c20400'}

    def padded(s, last):
        # 0 mov eax, [esp + 4] / 4 test eax, eax / 6 jne 0xf / 8 jmp [ecx*4 + T] / f <last: 2 bytes> / 11 nop / 12 T /
        # 16 ret (T's one entry)
        return [('mov eax, dword ptr [esp + 4]', '8b442404'), ('test eax, eax', '85c0'), ('jne 0xf', '7507'),
                ('jmp dword ptr [ecx*4 + <OFFSET1>]', 'ff248d' + e(s + 0x12))] + last + [
                ('nop', '90'), ('Jump table:', None), ('start + 0x16', e(s + 0x16)), ('ret', 'c3')]
    jmp_eax, ret_int3 = [('jmp eax', 'ffe0')], [('ret', 'c3'), ('int3', 'cc')]

    def why_pad(last):
        lines, img = listing(padded(0x401000, last), 0x401000)
        return rs.listing_why(lines, img.read)

    def same_pad(last):
        return same(padded(0x401000, last), padded(0x501000, last))
    pop_f = lambda code, f='e8fb000000' + 'c20400': om.callee_pop_balanced(_OmImg({0x401000: f, **code}), 0x401000)
    # F at 0x401000: push ebp; mov ebp, esp; call G (0x401100); mov esp, ebp; pop ebp; ret 4 (or leave; ret 4)
    f_bp = '55' + '8bec' + 'e8f8000000' + '8be5' + '5d' + 'c20400'
    f_leave = '55' + '8bec' + 'e8f8000000' + 'c9' + 'c20400'
    # G: jmp dword ptr [eax*4 + 0x401110] / 401107 ret / 401108 sub ebp, 4; ret / T 401110: 401107, 401108
    g_lost = {0x401100: 'ff248510114000', 0x401107: 'c3', 0x401108: '83ed04c3', 0x401110: e(0x401107) + e(0x401108)}
    g_pushed_ret = 'ff10' + 'ff3424' + 'c20400'  # (call dword ptr [eax]; push dword ptr [esp]; ret 4)

    def pushed_ret_pops():
        img = _OmImg({0x401100: g_pushed_ret})
        return rs.finfo(img.read, 0x401100).ret_n, om.callee_pop_balanced(img, 0x401100)
    cases = [
        ('AUD17B_exact_fall_past_end', lambda: same(fall(0x401000), fall(0x501000), {0x401007: 'b801000000c3', **g_o},
                                                    {0x501007: '31c0c3', **g_r}) is not None, True,  # (rs11: A)
         '`push 0; call G` falling past the end, G `ret 4`, other bytes after on each side: same_bytes refuses'),
        ('AUD17B_exact_fall_past_end_int3', lambda: same(fall(0x401000), fall(0x501000), {0x401007: 'cccc', **g_o},
                                                         {0x501007: 'cccc', **g_r}) is None, True,
         'the same with int3 after both (GameSystem::ExitGame\'s form): accepted'),
        ('AUD17B_pad_computed_jump', lambda: why_pad(jmp_eax) is not None and same_pad(jmp_eax) is not None, True,
         '`jmp eax` (any line) before the nop padding that falls into a jump table: listing_why and same_bytes refuse'),
        ('AUD17B_pad_computed_jump_control', lambda: why_pad(ret_int3) is None and same_pad(ret_int3) is None, True,
         '`ret; int3` for the `jmp eax`: well formed, same_bytes passes'),
        ('AUD17B_om_tail_ret_slot', lambda: pop_f({0x401100: 'ff2424'}) is None,
         om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED,  # (rs11: C)
         'F `call G; ret 4`, G `jmp dword ptr [esp]` (its own return address): F none'),
        ('AUD17B_om_tail_ret_slot_pushed', lambda: pop_f({0x401100: 'ff3424c3'}) is None,
         not om.OM_ESP_ASSUMED,  # (rs11: OFFSETMATCH_ESP_ASSUMED=1 takes the depth not known, as before)
         'G `push dword ptr [esp]; ret` (the same transfer): F none'),
        # (unit rs11, C: by the integrator's ruling only an absolute `[X]` is TJ's tail call; a base register's
        # pointer is TAIL_LOST's path, so the pointer form gives F none, and `jmp dword ptr [0x402000]` is the control)
        ('AUD17B_om_tail_ret_slot_pointer', lambda: all(pop_f({0x401100: g}) is None for g in ('ff6028', 'ffa000204000')),
         om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED,
         'G `jmp dword ptr [eax + 0x28]` or `[eax + 0x402000]` (eax may be a copy of esp, the displacement then an '
         'index: unit rs11, C): F none'),
        ('RS11_om_tail_ret_slot_abs', lambda: pop_f({0x401100: 'ff2500204000'}) == (None if om.OM_TAIL_LOST and
                                                                                    om.OM_CALLEE_LOST else 4), True,
         'G `jmp dword ptr [0x402000]` (TJ\'s tail call through a pointer, an import thunk\'s form): F 4'),
        ('RS11_om_tail_esp_copy', lambda: all(pop_f({0x401100: g}) is None for g in ('8bc4ff20', '8becff6500',
                                                                                     '8d0424ff20')),
         om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED,
         'G `mov eax, esp; jmp [eax]`, `mov ebp, esp; jmp [ebp]`, `lea eax, [esp]; jmp [eax]`: F none'),
        ('AUD17B_om_bp_callee', lambda: pop_f({0x401100: '83ed04c3'}, f_bp) is None, True,  # (rs11: D)
         'F `push ebp; mov ebp, esp; call G; mov esp, ebp; pop ebp; ret 4`, G `sub ebp, 4; ret`: F none'),
        ('AUD17B_om_bp_lost_callee', lambda: pop_f(g_lost, f_leave) is None, True,  # (rs11: D)
         'G a dispatch not followed (lost) with an entry `sub ebp, 4; ret`, F `...; call G; leave; ret 4`: F none'),
        ('AUD17B_om_bp_callee_control', lambda: pop_f({0x401100: 'c3'}, f_bp) == 4, True,
         'the same F, G `ret`: F 4'),
        # (unit rs11, E: the integrator's ruling, aud17b's option (b): a callee through a pointer pops no more than
        # its caller pushed; before, ASSUMES)
        ('AUD17B_opaque_pushed_ret', lambda: pushed_ret_pops() == (None, None),
         rs.ESP_BOUND and om.OM_ESP_BOUND and rs.ESP_SCOPE and not om.OM_ESP_ASSUMED,
         'G `call dword ptr [eax]; push dword ptr [esp]; ret 4`: no pop (finfo, callee_pop_balanced)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if ok is False:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def aud17b_pins():
    """(the audit aud17b) Pins of units rs9's and rs10's rules that no case held (each such rule's mutant passed every
    case: the audit's rmut_aud17b.py); each passes with the code as it is.
    listing_why's entered lines: AUD17B_pin_pad_entry (a jump table's entry targets the nop before a second table: the
    nop is entered, and falls into it), AUD17B_pin_pad_fall (`cmp eax, 1; nop` then a table: the nop is entered by the
    fall). seh_store's bytes: AUD17B_pin_seh_fs2 (`mov word ptr fs:[2], ax`, the upper half of the SEH pointer: no pop
    in either walk). callee_pop_balanced's dispatch and guard (S `cmp eax, 1; ja L; <dispatch>`, T's two entries rets):
    AUD17B_pin_jt_base (`jmp [ebx + eax*4 + T]`), _jt_scale (`jmp [eax*8 + T]`, T's third dword a `push eax; ret`
    entry), _jt_segment (`jmp fs:[eax*4 + T]`), _jt_call (a call between the ja and the dispatch, its callee `mov eax,
    2; ret`), _jt_byte_segment (`movzx eax, byte ptr fs:[eax + B]`), _jt_byte_scale (`movzx eax, byte ptr [eax*2 +
    B]`, B [0, 1, 0, 0, 2]: the CPU reads B[0], B[2], B[4]), _jt_byte_word (`movzx eax, word ptr [eax + B]`, B [0, 0,
    1, 0]: words 0, 0x100, 1): none for each. _esp_step's bp: AUD17B_pin_bp_pop (`push ebp; mov ebp, esp; push 0; pop
    ebp; mov esp, ebp; pop ebp; ret`: ebp the pushed 0, none), AUD17B_pin_bp_two (`test eax, eax; je L; push ecx; L:
    mov ebp, esp; mov esp, ebp; ret`: ebp's depth not one, none). frame_walk's mark (ESP_OPAQUE): AUD17B_pin_mark_callee
    (`test ecx, ecx; je L; call [eax]; L: call H; ret`, H `ret 4`: the je path's ret runs 4 above the entry esp, none),
    AUD17B_pin_mark_lost_side (`test ecx, ecx; je L; call [eax]; lea esp, [esp + 4]; L: ret`: a join whose one side
    lost esp in code read, the lea, and the other is at depth 0: none), AUD17B_pin_mark_write (`test ecx, ecx; je L; call [eax]; L: lea esp, [esp +
    4]; ret`: an esp write the mark does not model, none). Each pin has its control (the same code without the one
    thing the rule refuses: it counts), so that it cannot pass for another reason (a jump off the code, a callee not
    where the call goes)."""
    import relocsafe as rs
    import offsetmatch as om
    le = lambda *xs: ''.join(x.to_bytes(4, 'little').hex() for x in xs)

    def why(rows, base=0x401000):
        lines, code, a = [], {}, base
        for t, h in rows:
            if h is None:
                lines.append((None, t))
                continue
            lines.append((a, t))
            code[a] = h
            a += len(h) // 2
        return rs.listing_why(lines, _OmImg(code).read)
    pop = lambda code: om.callee_pop_balanced(_OmImg(code), 0x401100)
    ret_n = lambda code: rs.finfo(_OmImg(code).read, 0x401100).ret_n
    # S: 401100 cmp eax, 1 / 401103 ja 401110 / 401105 <dispatch, 7 bytes> / 40110c E0 ret / 40110d E1 ret / 40110e
    # int3 int3 / 401110 L ret; the segment form's dispatch 8 bytes (E0 40110d, E1 40110e)
    disp = lambda d: '83f801' + '770b' + d + 'c3' + 'c3' + 'cccc' + 'c3'
    t2 = {0x401180: le(0x40110c, 0x40110d)}
    # S_byte: 401100 cmp eax, 2 / 401103 ja L / 401105 <movzx, 7 bytes, or 8> / jmp [eax*4 + T] / E0 / E1 / L
    byte = lambda mz, n=7: '83f802' + ('7710' if n == 7 else '7711') + mz + 'ff248580114000' + 'c3' + 'c3' + 'c3'
    # each pin is (the form refused, its control: the same code without the one thing the rule refuses, which counts)
    ja_s = lambda: '83f801' + '770a' + 'ff248580114000' + 'c3' + 'c3' + 'cc' + 'c3'  # (plain dispatch, E0 40110c)
    t3 = lambda *xs: {0x401180: le(*xs)}
    cases = [
        ('AUD17B_pin_pad_entry', lambda: 'falls into' in (why([
            ('jmp dword ptr [eax*4 + T]', 'ff2485' + le(0x401009)), ('nop', '90'), ('nop', '90'), ('Jump table:', None),
            ('start + 0x8', le(0x401008)), ('ret', 'c3')]) or '') and why([
                ('jmp dword ptr [eax*4 + T]', 'ff2485' + le(0x401009)), ('nop', '90'), ('nop', '90'),
                ('Jump table:', None), ('start + 0xd', le(0x40100d)), ('ret', 'c3')]) is None,
         '`jmp [eax*4 + T]; nop; nop; T: dd <the second nop>`: the entry enters the nop, which falls into T (control: '
         'the entry the ret after T, the nops padding: none)'),
        ('AUD17B_pin_pad_fall', lambda: 'falls into' in (why([
            ('cmp eax, 1', '83f801'), ('nop', '90'), ('Jump table:', None), ('start + 0x8', le(0x401008)),
            ('ret', 'c3')]) or '') and why([('ret', 'c3'), ('nop', '90'), ('Jump table:', None),
                                              ('start + 0x6', le(0x401006)), ('ret', 'c3')]) is None,
         '`cmp eax, 1; nop` then a table: the nop is entered by the fall, and falls into the table (control: `ret; '
         'nop`: none)'),
        ('AUD17B_pin_seh_fs2', lambda: pop({0x401100: '6466a302000000' + 'c3'}) is None
         and not rs.finfo(_OmImg({0x401100: '6466a302000000' + 'c3'}).read, 0x401100).ok
         and pop({0x401100: '66a302000000' + 'c3'}) == 0,
         '`mov word ptr fs:[2], ax; ret`: no pop (offsetmatch), not ok (relocsafe) (control: ds:[2], pop 0)'),
        ('AUD17B_pin_jt_base', lambda: pop({0x401100: disp('ffa48380114000'), **t2}) is None
         and pop({0x401100: disp('ff248580114000'), **t2}) == 0,
         '`jmp [ebx + eax*4 + T]` under `cmp eax, 1; ja`: none (control: `jmp [eax*4 + T]`, 0)'),
        ('AUD17B_pin_jt_scale', lambda: pop({0x401100: disp('ff24c580114000'), 0x401180: le(0x40110c, 0x40110d, 0x401190),
                                             0x401190: '50c3'}) is None
         and pop({0x401100: disp('ff248580114000'), 0x401180: le(0x40110c, 0x40110d, 0x401190), 0x401190: '50c3'}) == 0,
         '`jmp [eax*8 + T]` (T[2], `push eax; ret`, at index 1): none (control: scale 4, 0)'),
        ('AUD17B_pin_jt_segment', lambda: pop({0x401100: '83f801' + '770b' + '64ff248580114000' + 'c3' + 'c3' + 'cc'
                                               + 'c3', **t3(0x40110d, 0x40110e)}) is None
         and pop({0x401100: ja_s(), **t3(0x40110c, 0x40110d)}) == 0,
         '`jmp fs:[eax*4 + T]`: none (control: no segment, 0)'),
        ('AUD17B_pin_jt_call', lambda: pop({0x401100: '83f801' + '770e' + 'e8f6000000' + 'ff248580114000' + 'c3' + 'c3'
                                            + 'c3', 0x401200: 'b802000000c3',
                                            **t3(0x401111, 0x401112, 0x4011a0), 0x4011a0: '50c3'}) is None
         and pop({0x401100: '83f801' + '770e' + '9090909090' + 'ff248580114000' + 'c3' + 'c3' + 'c3',
                  **t3(0x401111, 0x401112, 0x4011a0), 0x4011a0: '50c3'}) == 0,
         '`cmp eax, 1; ja L; call H; jmp [eax*4 + T]`, H `mov eax, 2; ret`, T[2] `push eax; ret`: none (control: five '
         'nops for the call, 0)'),
        ('AUD17B_pin_jt_byte_segment', lambda: pop({0x401100: byte('640fb680' + le(0x401190), 8),
                                                    **t3(0x401114, 0x401115, 0x401116), 0x401190: '000100'}) is None
         and pop({0x401100: byte('0fb680' + le(0x401190)), **t3(0x401113, 0x401114, 0x401115), 0x401190: '000100'}) == 0,
         '`movzx eax, byte ptr fs:[eax + B]`: none (control: no segment, 0)'),
        ('AUD17B_pin_jt_byte_scale', lambda: pop({0x401100: byte('0fb60445' + le(0x401190), 8),
                                                  **t3(0x401114, 0x401115, 0x4011a0), 0x4011a0: '50c3',
                                                  0x401190: '0001000002'}) is None
         and pop({0x401100: byte('0fb680' + le(0x401190)), **t3(0x401113, 0x401114, 0x4011a0), 0x4011a0: '50c3',
                  0x401190: '0001000002'}) == 0,
         '`movzx eax, byte ptr [eax*2 + B]`, B [0, 1, 0, 0, 2], T[2] `push eax; ret`: none (control: scale 1, 0)'),
        ('AUD17B_pin_jt_byte_word', lambda: pop({0x401100: byte('0fb780' + le(0x401190)),
                                                 **t3(0x401113, 0x401114, 0x401115), 0x401190: '00000100'}) is None
         and pop({0x401100: byte('0fb680' + le(0x401190)), **t3(0x401113, 0x401114, 0x401115),
                  0x401190: '00000100'}) == 0,
         '`movzx eax, word ptr [eax + B]` (words 0, 0x100, 1): none (control: a byte, 0)'),
        ('AUD17B_pin_bp_pop', lambda: pop({0x401100: '55' + '8bec' + '6a00' + '5d' + '8be5' + '5d' + 'c3'}) is None
         and pop({0x401100: '55' + '8bec' + '9090' + '90' + '8be5' + '5d' + 'c3'}) == 0,
         '`push ebp; mov ebp, esp; push 0; pop ebp; mov esp, ebp; pop ebp; ret`: none (control: nops, 0)'),
        ('AUD17B_pin_bp_two', lambda: pop({0x401100: '85c0' + '7401' + '51' + '8bec' + '8be5' + 'c3'}) is None
         and pop({0x401100: '85c0' + '7401' + '90' + '8bec' + '8be5' + 'c3'}) == 0,
         '`test eax, eax; je L; push ecx; L: mov ebp, esp; mov esp, ebp; ret`: none (control: nop for the push, 0)'),
        ('AUD17B_pin_mark_callee', lambda: ret_n({0x401100: '85c9' + '7402' + 'ff10' + 'e8f5000000' + 'c3',
                                                  0x401200: 'c20400'}) is None
         and ret_n({0x401100: '85c9' + '7402' + 'ff10' + 'e8f5000000' + 'c3', 0x401200: 'c3'}) == 0,
         '`test ecx, ecx; je L; call [eax]; L: call H; ret`, H `ret 4`: finfo no pop (control: H `ret`, 0)'),
        ('AUD17B_pin_mark_lost_side', lambda: ret_n({0x401100: '85c9' + '7406' + 'ff10' + '8d642404' + 'c3'}) is None
         and ret_n({0x401100: '85c9' + '7406' + 'ff10' + '90909090' + 'c3'}) == 0,
         '`test ecx, ecx; je L; call [eax]; lea esp, [esp + 4]; L: ret`: the join of a side with esp lost in code '
         'read (the lea) and one at depth 0: finfo no pop (control: nops for the lea, 0)'),
        ('AUD17B_pin_mark_write', lambda: ret_n({0x401100: '85c9' + '7402' + 'ff10' + '8d642404' + 'c3'}) is None
         and ret_n({0x401100: '85c9' + '7402' + 'ff10' + '90909090' + 'c3'}) == 0,
         '`test ecx, ecx; je L; call [eax]; L: lea esp, [esp + 4]; ret`: finfo no pop (control: nops, 0)'),
    ]
    # (unit rs11) each pin holds its rule with the rule on; with the rule's switch off, an expected failure (before,
    # a FAIL under OFFSETMATCH_NO_SEH_REFUSED, OFFSETMATCH_NO_TABLES and RELOCSAFE_ESP_ASSUMED)
    # ((unit rs15) the one table: relocsafe's decode gives an SEH registration no row, so offsetmatch's walk refuses it
    # with its own refusal off too)
    rule = {'AUD17B_pin_seh_fs2': (om.OM_SEH_REFUSED or om.OM_TABLE_ROWS) and rs.SEH_REFUSED}
    rule.update({n: om.OM_TABLES for n, _, _ in cases if n.startswith('AUD17B_pin_jt_')})
    rule.update({n: rs.ESP_SCOPE for n, _, _ in cases if n.startswith('AUD17B_pin_mark_')})
    rule['AUD17B_pin_mark_callee'] = rs.ESP_SCOPE and rs.CELL_READS  # (H reading every cell reads the call's mark)
    XFAIL.update(n for n, on in rule.items() if not on)
    return cases


# (unit rs11) AUD17B_opaque_pushed_ret was ASSUMES (the own-return-address assumption as the walks took it); under the
# integrator's ruling on E (ESP_BOUND, OM_ESP_BOUND) it passes, and with either bound off it is an expected failure


def rs11_section_cases():
    """(unit rs11, after the audit aud17b's minor points) The section checks and a table's bytes. RS11_no_sections: an
    image with no section list gives no range to code_ok, in_code or read_only (before, any range). RS11_jt_writable:
    relocsafe.jump_table of `jmp dword ptr [eax*4 + T]` with T's dwords (two near addresses) in .data, a writable
    section: None (before, the two; RS11_jt_control: T in .text, the two). RS11_jt_iat: T in .text but inside the
    image's import table (its .iat), which the loader writes: None. RS11_om_jt_iat: callee_pop_balanced's table walk
    (rs10's RS10_jt_rdata, T in .rdata) with T inside the import table: none (the control is RS10_jt_rdata: 0)."""
    import relocsafe as rs
    import offsetmatch as om
    le = lambda *xs: ''.join(x.to_bytes(4, 'little').hex() for x in xs)
    words = {0x600100: (0x401010, 0x401020), 0x401100: (0x401010, 0x401020)}

    def table(at, iat=None):
        mem = {at + 4 * k + i: b for k, w in enumerate(words[at]) for i, b in enumerate(w.to_bytes(4, 'little'))}
        read = _rd(lambda a, n: bytes(mem.get(a + i, 0xcc) for i in range(n)))
        read.iat = iat
        return rs.table_dwords(read, 0x401000, f'jmp dword ptr [eax*4 + {at:#x}]')  # ((unit rs16) the same reader)

    def om_iat():
        img = _OmImg({0x401100: '83f801' + '770b' + 'ff2485' + le(0x402000) + 'c3' + 'c3' + 'cccc' + 'c3',
                      0x402000: le(0x40110c, 0x40110d)})
        img.iat = (0x402000, 0x402008)
        return om.callee_pop_balanced(img, 0x401100)
    bare = lambda a, n: b'\xc3' * n
    cases = [
        ('RS11_no_sections', lambda: not rs.code_ok(bare, 0x401000, 0x401001) and not om.in_code(object(), 0x401000,
                                                                                                   0x401001)
         and not om.read_only(object(), 0x402000, 0x402004), True,
         'no section list: code_ok, in_code and read_only give no range'),
        ('RS11_jt_writable', lambda: table(0x600100) is None, True, 'T in .data (writable): jump_table None'),
        ('RS11_jt_control', lambda: table(0x401100) == [0x401010, 0x401020], True, 'T in .text: its two entries'),
        ('RS11_jt_iat', lambda: table(0x401100, (0x401100, 0x401108)) is None, True,
         'T in the import table (the loader writes it): None'),
        ('RS11_om_jt_iat', lambda: om_iat() is None, True, 'callee_pop_balanced, T in the import table: none'),
    ]
    return [(name, test, what) for name, test, ok, what in cases]


def rs11_esp_cases():
    """(unit rs11, after the audit aud17b's E: the integrator's ruling, aud17b's option (b)) A callee through a pointer
    pops no more than its caller pushed: past it esp is in an interval (from esp at the call up to the entry esp), which
    the function's own later moves shift; a ret is taken only where every path's interval holds the entry esp.
    RS11_fw_bound_two_calls: `push 0; call [eax]; mov ecx, esi; mov edx, esi; call [ebx]; push dword ptr [esp]; ret 4`
    (ecx and edx given anew, as RS9_fw_two_indirect, past DEAD_UNREAD's mark; the second call's esp not
    known, so _infer_esp finds neither; the mark: [-4, 0], then [-4, 0], then [-8, -4]): finfo no pop (before, the
    mark's depths empty after the first call: 4). RS11_om_bound_two_calls: the same by callee_pop_balanced (before,
    None absorbed the push: 4). RS11_om_bound_cdecl: `push 0; call [eax]; add esp, 4; ret` ([0, 4], then [-4, 0]): 0,
    as a caller-cleans call keeps; RS11_fw_bound_cdecl: the same, finfo 0. RS11_om_bound_msvc, RS11_fw_bound_msvc: `push
    esi; push 0; call [eax]; pop esi; ret 4` ([0, 8], then [-4, 4]): 4 (MSVC's form the ruling keeps). RS11_fw_infer_
    bound: `push 0; call [eax]; push 0; push dword ptr [esp + 4]; ret 4`: _infer_esp would find esp 4 above the
    entry after the call (it popped the caller's return address: k 4 > 0), refused: no pop (before, 4)."""
    import relocsafe as rs
    import offsetmatch as om
    walk = lambda code: _image_walk({0x401000: code})[0].ret_n
    pop = lambda code: om.callee_pop_balanced(_OmImg({0x401000: code}), 0x401000)
    two = '6a00' + 'ff10' + '8bce' + '8bd6' + 'ff13' + 'ff3424' + 'c20400'  # (ecx, edx given anew: DEAD_UNREAD)
    cdecl = '6a00' + 'ff10' + '83c404' + 'c3'
    msvc = '56' + '6a00' + 'ff10' + '5e' + 'c20400'
    infer = '6a00' + 'ff10' + '6a00' + 'ff742404' + 'c20400'
    fw = rs.ESP_BOUND and rs.ESP_SCOPE
    omb = om.OM_ESP_BOUND and not om.OM_ESP_ASSUMED
    cases = [
        ('RS11_fw_bound_two_calls', lambda: walk(two) is None, fw,
         '`push 0; call [eax]; mov ecx, esi; mov edx, esi; call [ebx]; push dword ptr [esp]; ret 4`: finfo no pop'),
        ('RS11_fw_bound_two_calls_control', lambda: walk(two.replace('ff3424', '909090')) == 4, rs.CELL_CONVENTION,
         'the same with nops for the push: finfo 4'),
        ('RS11_om_bound_two_calls_control', lambda: pop(two.replace('ff3424', '909090')) == 4, True,
         'the same: callee_pop_balanced 4'),
        ('RS11_om_bound_two_calls', lambda: pop(two) is None, omb, 'the same: callee_pop_balanced None'),
        ('RS11_om_bound_cdecl', lambda: pop(cdecl) == 0, True, '`push 0; call [eax]; add esp, 4; ret`: 0'),
        # (rs11's mutant runner: an interval's upper end checked too, the ret's esp 4 to 8 above its entry value)
        ('RS11_om_bound_above', lambda: pop('6a00' + 'ff10' + '83c408' + 'c3') is None, omb,
         '`push 0; call [eax]; add esp, 8; ret` (esp 4 to 8 above the entry at the ret): None'),
        ('RS11_fw_bound_cdecl', lambda: walk(cdecl) == 0, True, 'the same: finfo 0'),
        ('RS11_om_bound_msvc', lambda: pop(msvc) == 4, True, '`push esi; push 0; call [eax]; pop esi; ret 4`: 4'),
        ('RS11_fw_bound_msvc', lambda: walk(msvc) == 4, True, 'the same: finfo 4'),
        ('RS11_fw_infer_bound', lambda: walk(infer) is None, fw,
         '`push 0; call [eax]; push 0; push dword ptr [esp + 4]; ret 4`: finfo no pop (_infer_esp: k 4 > 0)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs11_cycle_cases():
    """(unit rs11, rs10's point: the integrator's ruling) offsetmatch.callee_pop_balanced: a trap ends its path
    (decisions 160 and 175), and a call into the walk's own cycle by induction (the callee in progress taken to pop what
    its own rets say, kept only where its walk confirms it). RS11_om_trap_end: G `test eax, eax; je L; int3; L: ret 8`:
    8 (the pop is the rets' own: callee_pop gives none past a trap), F `push 0; push 0; call G; ret` 0; all paths
    trapping (`int3`): none. RS11_om_cycle_confirmed: A `test eax, eax; je L; push 0; call B; L: ret 4`, B `push 0;
    call A; ret 4`: A 4 and B 4, asked in either order (B's walk takes A's 4 where it calls back, A's walk gives 4).
    RS11_om_cycle_refuted: A's call path pushes once more before its ret (`push 0; call B; push 0; L: ret 4`): A's walk
    loses esp, so the 4 B rested on is refuted: A none and B none, in either order. OFFSETMATCH_NO_CYCLE_INDUCTION=1:
    a call back into the walk is a path the walk cannot follow, as before (the confirmed case none)."""
    import offsetmatch as om
    pop = lambda code, at=0x401000: om.callee_pop_balanced(_OmImg(code), at)
    g = '85c0' + '7401' + 'cc' + 'c20800'  # (test eax, eax; je L; int3; L: ret 8)
    f = '6a00' + '6a00' + 'e8f7000000' + 'c3'  # (push 0; push 0; call 0x401100; ret)

    def both(a_code, b_code):
        # (A at 0x401000, B at 0x401100: each asked first in its own image)
        code = {0x401000: a_code, 0x401100: b_code}
        one, two = _OmImg(code), _OmImg(code)
        a1 = om.callee_pop_balanced(one, 0x401000)
        b1 = om.callee_pop_balanced(one, 0x401100)
        b2 = om.callee_pop_balanced(two, 0x401100)
        a2 = om.callee_pop_balanced(two, 0x401000)
        return (a1, b1), (a2, b2)
    # A: test eax, eax; je L; push 0; call B (0x401100); L: ret 4 (the call at 0x401006, 5 bytes: rel 0xf5)
    a_ok = '85c0' + '7407' + '6a00' + 'e8f5000000' + 'c20400'
    a_bad = '85c0' + '7409' + '6a00' + 'e8f5000000' + '6a00' + 'c20400'
    b = '6a00' + 'e8f9feffff' + 'c20400'  # (B: push 0; call A (0x401000); ret 4)
    ind = om.OM_CYCLE_INDUCTION
    cases = [
        ('RS11_om_trap_end', lambda: (pop({0x401000: g}), pop({0x401000: f, 0x401100: g}), pop({0x401000: 'cc'}),
                                      pop({0x401000: '85c0' + '7404' + 'cc' + 'c20400' + 'c20800'}))
         == (8, 0, None, 8), om.OM_TRAP_END,
         'G `test eax, eax; je L; int3; L: ret 8`: 8, `push 0; push 0; call G; ret`: 0, `int3` alone: none, '
         '`test eax, eax; je L; int3; ret 4; L: ret 8` (the trap\'s next bytes not its path): 8'),
        ('RS11_om_cycle_confirmed', lambda: both(a_ok, b) == ((4, 4), (4, 4)), ind,
         'A `je L; push 0; call B; L: ret 4`, B `push 0; call A; ret 4`: 4 and 4, either asked first'),
        ('RS11_om_cycle_refuted', lambda: both(a_bad, b) == ((None, None), (None, None)), not om.OM_ESP_ASSUMED,
         'A pushes once more after the call before its ret: A none, B none (the 4 it rested on refuted)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def decode_cases():  # noqa: F811 (the audit aud17b's cases appended; unit rs11's)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases() \
        + aud17b_cases() + aud17b_pins() + rs11_esp_cases() + rs11_cycle_cases() + rs11_section_cases()


# (the audit aud18b, 2027-01-01, on worker/aud18b: worker/rs12 170d870d and the integrator's 5f93c593, decision 184)
# Counterexamples to units rs11's and rs12's rules, each an expected failure (XFAIL) until its fix, each with a control
# that holds. The CPU's results are from tools/dfequiv_audit_test.py's x86-32 interpreter (the audit's scratch scripts
# emu_cyc1.py, probe_cyc2.py, probe_tail2.py).
# AUD18B_fip_trap: a trap reads the x87 instruction pointer. The exception's context (CONTEXT.FloatSave: FIP, FCS, FOP
# with FDP) goes to its handler, as EFLAGS does, which the check already reads at a trap ("a trap reads every flag: its
# handler sees them", unit rs2), and block_cells_why reads fip there (a trap's flow is a ret's); but fip_why's
# _fip_reads reads fip only at a `ret*`, so a reorder that moves the last x87 writer passes before int3 (hlt and ud2
# the same): `fld [a]; fstp [b]; mov [c], 1; int3`, ours the mov first: the handler sees orig's fstp 6 bytes in, ours
# 16: safe. RS11_fip_ret, the same with a ret: refused. AUD18B_fip_trap_control: the x87 pair at the same place on
# both sides, two movs after it swapped: safe.
CASES['AUD18B_fip_trap'] = _cs(_A17_XA + _A17_MV + [('int3', 'cc')], _A17_MV + _A17_XA + [('int3', 'cc')])
EXPECT['AUD18B_fip_trap'] = (False, 'instruction pointer')
CASES['AUD18B_fip_trap_control'] = _cs(_A17_XA + _R11_MV2 + [('int3', 'cc')],
                                       _A17_XA + _R11_MV2[::-1] + [('int3', 'cc')])
EXPECT['AUD18B_fip_trap_control'] = (True, None)
# AUD18B_fip_callee_trap: a direct callee's trap reads what fip holds there, its caller's where the callee writes none
# before it (callee_cell_reads takes a trap for no read; the flags' rule reads every flag there: RS2_fl_callee_int3).
# F `fld [a]; fstp [b]; mov [c], 1; call G; fld [a]; fstp [b]; ret`, ours the mov first (the ret's writer at the
# same place on both sides), G `test ecx, ecx; je L; int3; L: ret`: the handler of G's int3 sees orig's fstp 6 bytes
# in, ours 16: safe. AUD18B_fip_callee_trap_control: G `ret`: safe.
_A18_F = lambda rows: _a16_calls(rows + [('call G (FUNCTION)', 0x800)] + _A17_XA + [('ret', 'c3')])
CASES['AUD18B_fip_callee_trap'] = _cs(_A18_F(_A17_XA + _A17_MV), _A18_F(_A17_MV + _A17_XA))
CALLEE_CODE['AUD18B_fip_callee_trap'] = _g([(0, '85c9'), (2, '7401'), (4, 'cc'), (5, 'c3')])
EXPECT['AUD18B_fip_callee_trap'] = (False, 'instruction pointer')
CASES['AUD18B_fip_callee_trap_control'] = CASES['AUD18B_fip_callee_trap']
CALLEE_CODE['AUD18B_fip_callee_trap_control'] = _g([(0, 'c3')])
# (RELOCSAFE_NO_CELL_READS=1: every callee reads every cell, so both are refused)
EXPECT['AUD18B_fip_callee_trap_control'] = (True, None) if _rs.CELL_READS else (False, 'instruction pointer')
# (unit rs13, the integrator's ruling: a trap reads every cell, insn_cells, so both are refused; with
# RELOCSAFE_NO_FIP_CHECK=1 no rule compares fip's places: block_cells_why's writers are the same lines in both orders)
XFAIL |= {'AUD18B_fip_trap', 'AUD18B_fip_callee_trap'} if not _rs.FIP_CHECK else set()
# AUD18B_fip_callee_ffree: rs12's RS12_fip_callee_fnop with `ffree st(7)` for fnop (G `fld [a]; fstp [b]; ffree st(7);
# ret`): ffree is one of FIP_KEPT (a control instruction: it may keep fip), so two places: refused. No case held
# FIP_KEPT before (a mutant that empties it passed the suite). AUD18B_fip_callee_ffree_control: the ffree first, the
# fstp's place alone: proved.
for _n, _code, _safe in (('AUD18B_fip_callee_ffree', _g(_R12_G[:2] + [(12, 'ddc7'), (14, 'c3')]), False),
                         ('AUD18B_fip_callee_ffree_control', _g([(0, 'ddc7')] + [(o + 2, h) for o, h in _R12_G]),
                          True)):
    CASES[_n] = CASES['RS12_ret_fip_callee_other']
    CALLEE_CODE[_n] = _code
    FUNCS[_n] = _R12_PAIR
    EXPECT[_n] = (True, None) if _safe else (False, 'instruction pointer')
    CASE_SWITCHES[_n] = {'FIP_PATHS': False}  # (as RS12_fip_callee_fnop: the single-place rule)
    if _safe and not _rs.FIP_PLACES or not _safe and not (_rs.FIP_CHECK and _rs.RET_FIP):
        XFAIL.add(_n)  # (as rs12's: RELOCSAFE_NO_FIP_CHECK=1 or NO_RET_FIP=1, a ret's fip is not compared by place)
# AUD18B_paths_ffree: with FIP_PATHS on, RS12_paths_one_path_other's F (its own fstp at other places on the two sides:
# `add ecx, 1` 3 bytes and 6) then G `ffree st(7); ret`: ffree may keep fip, so F's fstp reaches the ret: refused (where
# ffree wrote fip, one place in G on both sides: proved).
CASES['AUD18B_paths_ffree'] = _R12_PATHS['RS12_paths_one_path_other'][0]
CALLEE_CODE['AUD18B_paths_ffree'] = _g([(0, 'ddc7'), (2, 'c3')])
FUNCS['AUD18B_paths_ffree'] = _R12_PAIR
CASE_SWITCHES['AUD18B_paths_ffree'] = {'FIP_PATHS': True}
EXPECT['AUD18B_paths_ffree'] = (False, 'instruction pointer')
NO_RELOC.add('AUD18B_paths_ffree')
if not (_rs.FIP_CHECK and _rs.RET_FIP):
    XFAIL.add('AUD18B_paths_ffree')
# AUD18B_trap_reg_rename: what a trap's handler reads, a scope question (ASSUMES, not counted, until unit rs13). A
# register renamed before a trap: `mov ecx, [a]; mov [b], ecx; int3`, ours edx: safe (before a ret, refused: edx is read
# there). The check read every flag at a trap (unit rs2: "its handler sees them") and, through block_cells_why, the x87
# cells, but no general register a ret does not read, though the exception's context carries them all to the handler
# as it carries EFLAGS. (Unit rs13, the integrator's ruling, aud18b's option a) a trap reads the whole context, every
# register in place (relocsafe.is_trap, check_texts): refused.
_A18_RN = lambda r, ld, st, end: [(f'mov {r}, dword ptr [0x600000]', ld), (f'mov dword ptr [0x600004], {r}', st), end]
CASES['AUD18B_trap_reg_rename'] = _cs(_A18_RN('ecx', '8b0d00006000', '890d04006000', ('int3', 'cc')),
                                      _A18_RN('edx', '8b1500006000', '891504006000', ('int3', 'cc')))
NO_RELOC.add('AUD18B_trap_reg_rename')
EXPECT['AUD18B_trap_reg_rename'] = (False, 'is overwritten in ours')  # (unit rs13: every register live at a trap)
# (unit rs13) RS13_trap_reg_swap: two registers' roles swapped before a trap (`mov ecx, [a]; mov edx, [b]; int3`, ours
# edx and ecx), no live value overwritten: at the trap orig's ecx is in our edx, so refused by the rule that every
# register is in place at a trap (check_texts' trap), not by the overwrite AUD18B_trap_reg_rename meets (as before a
# ret with no RET_LIVE, which reads every register: its control, RS13_trap_reg_swap_ret, refused alike).
_R13_SW = lambda end: ([('mov ecx, dword ptr [0x600000]', '8b0d00006000'), ('mov edx, dword ptr [0x600004]',
                                                                          '8b1504006000'), end],
                       [('mov edx, dword ptr [0x600000]', '8b1500006000'), ('mov ecx, dword ptr [0x600004]',
                                                                          '8b0d04006000'), end])
# (unit rs13) RS13_trap_stfree: RS9_ret_stfree's loads the other way round (the same sum, the same data pointer and
# instruction pointer: the store's), before int3 for its ret: the register the faddp freed holds the other load, which
# the trap's handler is handed (the freed registers' contents: a ret reads them only with RET_STFREE, off): refused
# (block_cells_why takes the trap's reads from insn_cells).
CASES['RS13_trap_stfree'] = _cs(_R9_SF('0x600010', '0x600014')[:-1] + [('int3', 'cc')],
                                _R9_SF('0x600014', '0x600010')[:-1] + [('int3', 'cc')])
EXPECT['RS13_trap_stfree'] = (False, 'stfree')
if not _rs.BLOCK_CELLS:
    XFAIL.add('RS13_trap_stfree')
CASES['RS13_trap_reg_swap'] = _cs(*_R13_SW(('int3', 'cc')))
EXPECT['RS13_trap_reg_swap'] = (False, 'a trap sees')
CASES['RS13_trap_reg_swap_ret'] = _cs(*_R13_SW(('ret', 'c3')))
EXPECT['RS13_trap_reg_swap_ret'] = (False, 'a ret sees')
NO_RELOC.update(('RS13_trap_reg_swap', 'RS13_trap_reg_swap_ret'))


def aud18b_cases():
    """(the audit aud18b) offsetmatch.callee_pop_balanced's call cycles by induction (unit rs11, _cycle_root) and C's
    tail jump through an absolute `[X]` (_tail_pointer). (Unit rs13 closed the cycle holes by computing a whole
    strongly connected component at once, _cpb_component, rs13_cycle_cases, and the tail hole by TJ's read_only
    test, rs13_tail_cases: the text below describes the code before.)
    AUD18B_om_cycle_unconfirmed: an answer kept on a hypothesis its owner's walk never checks. K `push dword ptr
    [esp]; call G; ret 4`, G `test ecx, ecx; je L; dec ecx; call F; L: ret`, F `push dword ptr [esp]; call K; ret 4`.
    K's first walk waits on F and G (K's hypothesis 4, G's 0, F's 4); on the second, F's walk takes K's 4 (F 4, resting
    on K), G's walk then loses esp (F pops 4 it never pushed), so G answers none and its conds, K among them, are
    dropped (_POP_COND only for an answer); K's walk meets G lost and answers none, but K is not in its own conds, so
    the induction's step (`key in conds`) never runs: F keeps 4. Asked K then F: F 4; the CPU: F pops 0 (ecx 0, 1, 2:
    K's `push [esp]; ret 4` pops nothing, so F's ret 4 takes the copy of its return address). The same when the root's
    second walk ends waiting on a member (`missing`, _cycle_root False): the answers resting on it stay. Its control,
    AUD18B_om_cycle_unconfirmed_control: F asked first: none.
    AUD18B_om_cycle_opaque: a provisional walk taken for the assumption's case. R `push dword ptr [esp]; call K; ret 4`,
    K `test ecx, ecx; je T; dec ecx; push dword ptr [esp]; call R; push dword ptr [esp]; ret 4; T: jmp dword ptr
    [0x402000]` (.rdata, to `ret 4`). K's walk calls back into R (missing) and has a tail jump through a pointer
    (opaque): it adds K to _POP_OPAQUE before it finds it must wait, and a caller tests _POP_OPAQUE before the call
    back (cache None, _POP_MISS), so R takes K for code not read, pops in [0, 4], and never waits: R 4. Asked K first,
    K is the cycle's root, but _cycle_root leaves the root's own stale _POP_OPAQUE, so R's second walk again takes K
    for opaque, not its hypothesis, and K's refutation (its `push [esp]; ret 4` path loses esp) reaches nothing: R 4.
    The CPU: R pops 4 with ecx 0 and 0 with ecx 1. Its control, AUD18B_om_cycle_opaque_control: K the tail jump alone
    (no cycle): R 4, the assumption's case.
    AUD18B_om_tail_global_ret_slot: C's argument ("a static object's pointer is never a stack slot, so never the
    function's own return address") holds for the pointer's place, not its value: G `mov eax, dword ptr [esp]; mov
    dword ptr [0x403000], eax; jmp dword ptr [0x403000]` (.data, writable) jumps to its own return address, as
    AUD17B_om_tail_ret_slot's `jmp dword ptr [esp]` (now none) does. F `push dword ptr [esp]; push dword ptr [esp];
    call G; ret 4`: F 4; the CPU: F pops 0 (its ret 4 runs twice, the second on the copy of its return address). Its
    control: G `jmp dword ptr [0x402000]` (.rdata: a value the image holds, an import thunk's form): F 4.
    Pins (each passes; each holds a check of rs11's that a mutant removed with the suite still passing, the audit's
    py/rmut_aud18b.py): AUD18B_om_tail_fs, G `jmp dword ptr fs:[0x402000]` (the TIB's slot): none, not the assumption's
    case (seh_store refuses it first; raw_prefixes refuses the prefix too; unit rs13: the segment test, which the prefix
    test implies, dropped); AUD18B_pad_based_dispatch, `jmp dword ptr
    [eax + ecx*4 + T]` (a base: no dispatch through T) before padding that falls into T: refused (B's base test), its
    control without the base well formed; AUD18B_fall_end_rdata, a call ending at .text's end with int3 after it in
    .rdata: refused (fall_to's code_ok), its control the same with the int3 in .text; AUD18B_fall_unlisted_trap, a
    call's return onto an int3 no line shows, inside the listing: refused (fall_to's trap only past the end)."""
    import offsetmatch as om
    import relocsafe as rs
    pop = lambda img, at: om.callee_pop_balanced(img, at)
    # (unconfirmed: K at 0x401000, G at 0x401100, F at 0x401200)
    k1 = 'ff3424' + 'e8f8000000' + 'c20400'
    g1 = '85c9' + '7406' + '49' + 'e8f6000000' + 'c3'
    f1 = 'ff3424' + 'e8f8fdffff' + 'c20400'
    c1 = {0x401000: k1, 0x401100: g1, 0x401200: f1}

    def k_then_f():
        img = _OmImg(c1)
        pop(img, 0x401000)
        return pop(img, 0x401200)
    # (opaque: R at 0x401000, K at 0x401100, the tail jump's target at 0x401300 through 0x402000)
    r2 = 'ff3424' + 'e8f8000000' + 'c20400'
    k2 = '85c9' + '740f' + '49' + 'ff3424' + 'e8f3feffff' + 'ff3424' + 'c20400' + 'ff2500204000'
    c2 = {0x401000: r2, 0x401100: k2, 0x401300: 'c20400', 0x402000: '00134000'}

    def r_both_orders(code):
        one, two = _OmImg(code), _OmImg(code)
        a = pop(one, 0x401000)
        pop(two, 0x401100)
        return a, pop(two, 0x401000)
    # (the tail jump: F at 0x401000, G at 0x401100)
    f3 = 'ff3424' + 'ff3424' + 'e8f5000000' + 'c20400'
    g3 = '8b0424' + 'a300304000' + 'ff2500304000'
    tail_lost = om.OM_TAIL_LOST and om.OM_CALLEE_LOST
    # (C's segment: G `jmp dword ptr fs:[0x402000]`, the TIB's slot, not the section's)
    fs_pop = lambda: pop(_OmImg({0x401000: f3, 0x401100: '64ff2500204000'}), 0x401000)
    # (B's base: `mov eax, [esp + 4]; jmp dword ptr [eax + ecx*4 + T]; nop; T: dd L; L: ret`, the nop padding no flow
    # of the listing enters, which falls into the table; the control `jmp dword ptr [ecx*4 + T]`)
    secs = ((".text", 0x401000, 0x402000, 0x60000020), (".rdata", 0x402000, 0x403000, 0x40000040))
    e = lambda a: a.to_bytes(4, 'little').hex()

    def pad_why(jmp):
        rows = [('mov eax, dword ptr [esp + 4]', '8b442404'), ('jmp', jmp + e(0x40100c)), ('nop', '90'),
                ('Jump table:', None), ('start + 0x10', e(0x401010)), ('ret', 'c3')]
        lines, code, a = [], {}, 0x401000
        for t, h in rows:
            lines.append((None, t) if h is None else (a, t))
            if h is not None:
                code[a] = h
                a += len(h) // 2
        return rs.listing_why(lines, _OmImg(code, secs).read)

    def fall_why(at):
        # `push 0; call G` at `at`, G at 0x401800, int3 at the byte after (.text ends at 0x402000, .rdata after)
        code = {at: '6a00' + 'e8' + e((0x401800 - (at + 7)) & 0xFFFFFFFF), at + 7: 'cc'}
        return rs.listing_why([(at, 'push 0'), (at + 2, 'call G')], _OmImg(code, secs).read)
    cases = [
        ('AUD18B_om_cycle_unconfirmed', lambda: k_then_f() in (None, 0), True,
         'K `push [esp]; call G; ret 4`, G `je L; dec ecx; call F; L: ret`, F `push [esp]; call K; ret 4`, asked K '
         'then F: F none (the CPU: F pops 0; before, 4 on K\'s hypothesis, which K\'s walk never checked)'),
        ('AUD18B_om_cycle_unconfirmed_control', lambda: pop(_OmImg(c1), 0x401200) is None, True,
         'the same, F asked first: none'),
        ('AUD18B_om_cycle_opaque', lambda: r_both_orders(c2) == (None, None), True,
         'R `push [esp]; call K; ret 4`, K `je T; dec ecx; push [esp]; call R; push [esp]; ret 4; T: jmp [0x402000]`: '
         'R none in either order (the CPU: R pops 4 or 0; before, 4: K\'s provisional walk taken for code not read)'),
        ('AUD18B_om_cycle_opaque_control',
         lambda: r_both_orders({0x401000: r2, 0x401100: 'ff2500204000', 0x401300: 'c20400', 0x402000: '00134000'})
         == ((None, None) if tail_lost else (4, 4)), True,
         'K `jmp dword ptr [0x402000]` alone (no cycle): R 4, the assumption\'s case'),
        ('AUD18B_om_tail_global_ret_slot', lambda: pop(_OmImg({0x401000: f3, 0x401100: g3}), 0x401000) is None,
         om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED,
         'F `push [esp]; push [esp]; call G; ret 4`, G `mov eax, [esp]; mov [0x403000], eax; jmp [0x403000]` (.data): '
         'F none (the CPU: F pops 0; before, 4)'),
        ('AUD18B_om_tail_global_control',
         lambda: pop(_OmImg({0x401000: f3, 0x401100: 'ff2500204000'}), 0x401000) == (None if tail_lost else 4), True,
         'G `jmp dword ptr [0x402000]` (.rdata): F 4'),
        ('AUD18B_om_tail_fs', lambda: fs_pop() == (pop(_OmImg({0x401000: f3, 0x401100: 'ff2500204000'}), 0x401000)
                                                   if om.OM_ESP_ASSUMED else None), True,
         'G `jmp dword ptr fs:[0x402000]` (a segment override: not the section\'s [X]): F none, a path not followed '
         '(seh_store refuses it first; unit rs13: _tail_pointer\'s segment test dropped, its prefix test pinned by '
         'RS13_om_tail_gs)'),
        ('AUD18B_pad_based_dispatch', lambda: 'no listed table' in (pad_why('ffa488') or ''), True,
         '`jmp dword ptr [eax + ecx*4 + T]` (a base: not a dispatch through T) before nop padding that falls into T: '
         'listing_why refuses (no case held the base test before)'),
        ('AUD18B_pad_based_dispatch_control', lambda: pad_why('ff248d') is None, True,
         '`jmp dword ptr [ecx*4 + T]`: well formed'),
        ('AUD18B_fall_end_rdata', lambda: 'past its end onto no trap' in (fall_why(0x401ff9) or ''), True,
         '`push 0; call G` ending at .text\'s end, int3 after it in .rdata (not executable): listing_why refuses (no '
         'case held fall_to\'s code_ok before)'),
        ('AUD18B_fall_end_rdata_control', lambda: fall_why(0x401ff8) is None, True,
         'the same 1 byte earlier, the int3 the last byte of .text: well formed'),
        ('AUD18B_fall_unlisted_trap', lambda: 'no line\'s start' in (rs.listing_why(
            [(0x401000, 'push 0'), (0x401002, 'call G'), (0x401008, 'ret')],
            _OmImg({0x401000: '6a00' + 'e8' + e((0x401800 - 0x401007) & 0xFFFFFFFF) + 'cc' + 'c3'}, secs).read) or ''),
         True, '`push 0; call G; <int3 no line shows>; ret`: the call\'s return falls into bytes no line shows: '
         'refused (fall_to takes int3 only past the end; no case held that before)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs13_cycle_cases():
    """(unit rs13, after the audit aud18b) offsetmatch.callee_pop_balanced's call cycles a whole strongly connected
    component at a time (_cpb_component). RS13_om_cycle_orders: the answer does not depend on which function is asked
    first: every order of asking the members of three cycles, each order in an image of its own: aud18b's K, G, F
    (AUD18B_om_cycle_unconfirmed: none, none, none), aud18b's R, K (AUD18B_om_cycle_opaque: none, none) and A `je L;
    push 0; call B; L: ret 4`, B `push 0; call C; ret 4`, C `push 0; call A; ret 4` (4, 4, 4). RS13_om_rounds_spent:
    with INDUCTION_ROUNDS 0 (no walk under the hypotheses) rs11's confirmed cycle (A, B) gives none for both, and no
    opaque mark (the rounds spent: every member none, not the assumption's case); its control, the default rounds: 4
    and 4; RS13_om_rounds_one_refuted: with one round, rs11's refuted cycle (A `je L; push 0; call B; push 0; L: ret
    4`) none and none (the rounds spent after a refutation: every member none). RS13_om_self_cycle: a component of one function that calls itself is a cycle (by induction): A `je L; push
    0; call A; L: ret 4` 4; RS13_om_self_cycle_refuted: a push after the call: none. RS13_om_two_calls: the call graph
    (_cpb_callees) takes every call a path reaches, past an earlier call too: A `call B; call C; ret 4` 4."""
    import itertools
    import offsetmatch as om
    k1 = 'ff3424' + 'e8f8000000' + 'c20400'
    g1 = '85c9' + '7406' + '49' + 'e8f6000000' + 'c3'
    f1 = 'ff3424' + 'e8f8fdffff' + 'c20400'
    r2 = 'ff3424' + 'e8f8000000' + 'c20400'
    k2 = '85c9' + '740f' + '49' + 'ff3424' + 'e8f3feffff' + 'ff3424' + 'c20400' + 'ff2500204000'
    # (A at 0x401000, B at 0x401100, C at 0x401200: each `push 0; call next`, A's behind `je L`)
    a3 = '85c0' + '7407' + '6a00' + 'e8f5000000' + 'c20400'
    b3 = '6a00' + 'e8f9000000' + 'c20400'
    c3 = '6a00' + 'e8f9fdffff' + 'c20400'
    cycles = [({0x401000: k1, 0x401100: g1, 0x401200: f1}, (0x401000, 0x401100, 0x401200)),
              ({0x401000: r2, 0x401100: k2, 0x401300: 'c20400', 0x402000: '00134000'}, (0x401000, 0x401100)),
              ({0x401000: a3, 0x401100: b3, 0x401200: c3}, (0x401000, 0x401100, 0x401200))]

    def orders(code, members):
        got = set()
        for order in itertools.permutations(members):
            img = _OmImg(code)
            ans = {m: om.callee_pop_balanced(img, m) for m in order}
            got.add(tuple(ans[m] for m in members))
        return got
    a_ok = '85c0' + '7407' + '6a00' + 'e8f5000000' + 'c20400'
    b = '6a00' + 'e8f9feffff' + 'c20400'
    a_bad = '85c0' + '7409' + '6a00' + 'e8f5000000' + '6a00' + 'c20400'  # (RS11_om_cycle_refuted's A)
    a_self = '85c0' + '7407' + '6a00' + 'e8f5ffffff' + 'c20400'  # (the call at 0x401006 to 0x401000)
    a_self_bad = '85c0' + '7409' + '6a00' + 'e8f5ffffff' + '6a00' + 'c20400'
    two = {0x401000: 'e8fb000000' + 'e8f6010000' + 'c20400', 0x401100: 'c3', 0x401200: 'c3'}

    def spent(rounds, a=a_ok):
        saved = om.INDUCTION_ROUNDS
        om.INDUCTION_ROUNDS = rounds
        try:
            img = _OmImg({0x401000: a, 0x401100: b})
            out = om.callee_pop_balanced(img, 0x401000), om.callee_pop_balanced(img, 0x401100)
            return out, any((id(img), x) in om._POP_OPAQUE for x in (0x401000, 0x401100))
        finally:
            om.INDUCTION_ROUNDS = saved
    ind = om.OM_CYCLE_INDUCTION and not om.OM_ESP_ASSUMED
    cases = [
        ('RS13_om_cycle_orders', lambda: (lambda got: got == [{(None, None, None)}, {(None, None)}, {(4, 4, 4)}] if ind
                                          else all(len(g) == 1 for g in got))([orders(c, m) for c, m in cycles]),
         True, 'every order of asking the members of three cycles: the same answers (K, G, F none; R, K none; a cycle '
         'of three that confirms 4, 4, 4)'),
        ('RS13_om_rounds_spent', lambda: spent(0) == ((None, None), False), True,
         'INDUCTION_ROUNDS 0: rs11\'s confirmed cycle none and none, no opaque mark (the rounds spent: every member '
         'none)'),
        ('RS13_om_rounds_spent_control', lambda: spent(om.INDUCTION_ROUNDS) == ((4, 4), False),
         om.OM_CYCLE_INDUCTION, 'the default rounds: 4 and 4'),
        ('RS13_om_rounds_one_refuted', lambda: spent(1, a_bad) == ((None, None), False), not om.OM_ESP_ASSUMED,
         'INDUCTION_ROUNDS 1: rs11\'s refuted cycle (the one walk under the hypotheses refutes A\'s): none and none'),
        ('RS13_om_self_cycle', lambda: om.callee_pop_balanced(_OmImg({0x401000: a_self}), 0x401000) == 4,
         om.OM_CYCLE_INDUCTION, 'A `je L; push 0; call A; L: ret 4` (a component of one that calls itself): 4'),
        ('RS13_om_self_cycle_refuted', lambda: om.callee_pop_balanced(_OmImg({0x401000: a_self_bad}), 0x401000) is None,
         not om.OM_ESP_ASSUMED, 'A `je L; push 0; call A; push 0; L: ret 4`: none'),
        ('RS13_om_two_calls', lambda: om.callee_pop_balanced(_OmImg(two), 0x401000) == 4, True,
         'A `call B; call C; ret 4`, B and C `ret`: 4 (the call graph takes every call a path reaches, C past B)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs13_trap_cases():
    """(unit rs13, the integrator's ruling after the audit aud18b) A trap (relocsafe.is_trap: int3, hlt, ud2) reads the
    whole context its handler is handed. RS13_trap_cells: insn_cells of each reads every cell (CELLS: the xmm
    registers, the x87 positions, status word, freed registers, data and instruction pointers, the control words, DF,
    the flags) and writes none. RS13_trap_callee_cells: callee_cell_reads of `int3` alone and of `test ecx, ecx; je L;
    ud2; L: ret` is every cell it gives (all but the flags, which callee_flags gives), of `movss xmm0, [a]; hlt` all
    but xmm0 (written whole before it); its control, `ret` alone: none."""
    import relocsafe as rs
    every = rs.CELLS - set(rs.FLAG_CELLS)
    cells = lambda h: rs.callee_cell_reads(_image_walk({0x401000: h})[1], 0x401000)

    def trap_cells(h):
        read = _image_walk({0x401000: h})[1]
        ins = rs.image_insn(read, 0x401000)[0]
        c = rs.insn_cells(ins)
        return rs.is_trap(ins) and c.r == rs.CELLS and not c.w
    return [
        ('RS13_trap_cells', lambda: all(trap_cells(h) for h in ('cc', 'f4', '0f0b')),
         'int3, hlt, ud2: insn_cells reads every cell, writes none'),
        ('RS13_trap_callee_cells', lambda: cells('cc') == every and cells('85c9' + '7402' + '0f0b' + 'c3') == every
         and cells('f30f100500204000' + 'f4') == every - {'xmm0'},
         'callee_cell_reads of `int3`, of `je L; ud2; L: ret`: every cell; of `movss xmm0, [a]; hlt`: all but xmm0'),
        ('RS13_trap_callee_cells_control', lambda: cells('c3') == frozenset(), 'callee_cell_reads of `ret`: none'),
    ]


def rs13_tail_cases():
    """(unit rs13, the integrator's ruling after the audit aud18b's hole 4) offsetmatch's TJ reads `jmp dword ptr [X]`
    as a tail call through a pointer only where read_only(image, X, X + 4) holds (_tail_pointer). F `push [esp]; push
    [esp]; call G; ret 4` as AUD18B_om_tail_global_ret_slot's. RS13_om_tail_data: G `jmp dword ptr [0x403000]` (.data,
    no store before it): F none (a path not followed; before, 4). RS13_om_tail_gs: G `jmp dword ptr gs:[0x402000]`
    (.rdata's address, a gs override: not X; seh_store reads fs alone): F none, by _tail_pointer's prefix test (no case
    held it alone). Their control is AUD18B_om_tail_global_control (.rdata: 4)."""
    import offsetmatch as om
    f3 = 'ff3424' + 'ff3424' + 'e8f5000000' + 'c20400'
    pop = lambda g: om.callee_pop_balanced(_OmImg({0x401000: f3, 0x401100: g}), 0x401000)
    strict = om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED
    cases = [
        ('RS13_om_tail_data', lambda: pop('ff2500304000') is None, strict,
         'G `jmp dword ptr [0x403000]` (.data, no store): F none'),
        ('RS13_om_tail_gs', lambda: pop('65ff2500204000') == (None if strict else pop('ff2500204000')), True,
         'G `jmp dword ptr gs:[0x402000]` (a gs override): F none, by the prefix test'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs13_fip_pins():
    """(unit rs13, after the audit aud18b: rs12's unpinned mutant #21) fip_why refuses an orig line that leaves the
    function (a tail call, _exit_target) and pairs with no line. prove's pairings are one to one (pair_lines checks it),
    so no listing reaches it through check(); this calls fip_why with a pairing that leaves orig's jump out, on
    RS12_fip_tail_callee_same (`mov [c], 1; mov [d], 2; jmp G`, G `fld [a]; fstp [b]; ret`, whose jump reads no fip:
    G's one place). RS13_fip_exit_unpaired: refused, "leaves the function and pairs with no line"; its control, the
    whole pairing (line j with line j): None. (rs12's mutant #9, a callee's jump to an import followed in
    callee_fip_places, is equivalent: image_succ gives no successor for such a jump, which refuses alike.)"""
    import relocsafe as rs
    orig, ours = CASES['RS12_fip_tail_callee_same']
    code = CALLEE_CODE['RS12_fip_tail_callee_same']

    def why(drop_last):
        sides = []
        for n, rows in enumerate((orig, ours)):
            mem = {a: bytes.fromhex(b) for a, _, b in rows}
            mem.update({a: bytes.fromhex(b) for a, b in code[n]})
            read = _rd(lambda a, k, mem=mem: (mem[a] + bytes(16))[:k])
            read.iat, read.funcs = None, _R12_PAIR[n]
            sides.append(rs.Side([(a, t) for a, t, _ in rows], read))
        n = len(ours)
        p = {j: j for j in range(n - 1 if drop_last else n)}
        saved = {k: getattr(rs, k) for k in ('FIP_CHECK', 'RET_FIP', 'FIP_PLACES', 'CELL_READS')}
        rs.FIP_CHECK = rs.RET_FIP = rs.FIP_PLACES = rs.CELL_READS = True  # (the switches' defaults, in every run)
        try:
            return rs.fip_why(sides[0], sides[1], p)
        finally:
            for k, v in saved.items():
                setattr(rs, k, v)
    return [
        ('RS13_fip_exit_unpaired', lambda: 'leaves the function and pairs with no line' in (why(True) or ''),
         'fip_why, orig\'s tail jump paired with no line: refused'),
        ('RS13_fip_exit_unpaired_control', lambda: why(False) is None, 'the whole pairing: None'),
    ]


def decode_cases():  # noqa: F811 (the audit aud18b's cases appended; unit rs13's)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases() \
        + aud17b_cases() + aud17b_pins() + rs11_esp_cases() + rs11_cycle_cases() + rs11_section_cases() \
        + aud18b_cases() + rs13_cycle_cases() + rs13_trap_cases() + rs13_tail_cases() + rs13_fip_pins()


# (the audit aud19b, 2027-01-01, on worker/aud19b: worker/rs13 c9cf7a4d) Counterexamples to the checks after unit rs13,
# each an expected failure (XFAIL) until its fix, each with a control that holds, and a pin. The CPU's results are from
# tools/dfequiv_audit_test.py's x86-32 interpreter (the audit's scratch scripts emu_raslot.py, probe_*.py).
# AUD19B_callee_trap_reg_rename: a direct callee's trap reads every register its handler is handed (the integrator's
# ruling after the audit aud18b: a trap reads the whole context), but callee_live_in (and mark_live_in's _live_graph)
# take int3, hlt and ud2 for a read of nothing: F `mov ecx, [a]; mov [b], ecx; call G; ret`, ours edx, G `int3`, no
# register read at F's ret (RET_LIVE empty): safe, though G's handler is handed orig's [a] in ecx and ours' in edx (the
# other register its entry value; with the fix, edx is live at the call, and ours overwrites it). Unit rs13 made the
# function's own trap see every register (AUD18B_trap_reg_rename, check_texts) and a callee's trap read every cell
# (callee_cell_reads, RS13_trap_callee_cells): the registers are the layer left. The same through a tail jump
# (AUD19B_tail_trap_reg_rename, `jmp G`) and two calls deep (AUD19B_callee2_trap_reg_rename, G `call H; ret`, H
# `int3`), and on one path of G (AUD19B_callee_cond_trap_reg_rename, G `je $+3; int3; ret`). Inside a call cycle the
# rename is refused (cycle_callee: every register). AUD19B_callee_trap_reg_control: G `ret`: safe (no register read
# after it); AUD19B_callee_trap_reg_read: G `mov [c], ecx; ret` (ecx an argument): refused.
_A19_RN = lambda r, ld, st: [(f'mov {r}, dword ptr [0x600000]', ld), (f'mov dword ptr [0x600004], {r}', st)]
_A19_CALL = lambda r, ld, st: _a16_calls(_A19_RN(r, ld, st) + [('call G (FUNCTION)', 0x800), ('ret', 'c3')])
_A19_JMP = lambda r, ld, st: _A19_RN(r, ld, st) + [('jmp G (FUNCTION)',
                                                    'e9' + (0x800 - 17).to_bytes(4, 'little').hex())]
_A19_ECX, _A19_EDX = ('ecx', '8b0d00006000', '890d04006000'), ('edx', '8b1500006000', '891504006000')
for _n, _f, _gc, _safe, _phrase in (
        ('AUD19B_callee_trap_reg_rename', _A19_CALL, [(0, 'cc')], False, 'is overwritten in ours'),
        ('AUD19B_tail_trap_reg_rename', _A19_JMP, [(0, 'cc')], False, 'is overwritten in ours'),
        ('AUD19B_callee2_trap_reg_rename', _A19_CALL, [(0, 'e83b000000'), (5, 'c3'), (0x40, 'cc')], False,
         'is overwritten in ours'),
        ('AUD19B_callee_cond_trap_reg_rename', _A19_CALL, [(0, '7401'), (2, 'cc'), (3, 'c3')], False,
         'is overwritten in ours'),
        ('AUD19B_callee_trap_reg_control', _A19_CALL, [(0, 'c3')], True, None),
        ('AUD19B_callee_trap_reg_read', _A19_CALL, [(0, '890d08006000'), (6, 'c3')], False, 'a call sees')):
    CASES[_n] = _cs(_f(*_A19_ECX), _f(*_A19_EDX))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = set()
    NO_RELOC.add(_n)
    EXPECT[_n] = (_safe, _phrase)
# (unit rs14, the integrator's ruling C: a trap reads the whole context wherever it is, is_trap the one source of
# every liveness and cell reader: callee_live_in and mark_live_in's _live_graph take every register live at a trap, so
# all four are refused; RS14_live_trap pins mark_live_in's)
# AUD19B_trap_fsw: a trap reads the x87 status word (insn_cells: every cell, fsw among them, unit rs13), but the one
# rule that compares the condition codes at a block's end, x87_block_same's, takes a trap for a ret (FSW_KILLS:
# `ins.flow == "ret"`, which int3, hlt and ud2 have; FSW_READS names no trap): the written assumption ("the x87
# condition codes do not live across a call or ret") names neither a trap. `fld [a]; fld [b]; fcom st(1); ftst; fstp
# [c]; fstp [d]; int3`, ours with ftst and fcom exchanged: C0, C2 and C3 at the trap are ftst's of b in orig and fcom's
# of b and a in ours (X87's own reading: A.cc != B.cc), the stack, the stores, the freed registers, fdp and fip's place
# the same: safe. hlt and ud2 the same (AUD19B_trap_fsw_hlt, AUD19B_trap_fsw_ud2). AUD19B_trap_fsw_fnstsw: `fnstsw ax`
# before the int3: refused. AUD19B_ret_fsw (ASSUMES): a ret for the trap: safe, by the written assumption alone (the
# function's callers read no condition codes it leaves; decision 180 has a ret read FIP, FLAGS_RET the flags, but no
# decision covers the status word at a ret: a question for the maintainer).
# AUD19B_callee_fsw: the same block, then `call G; ret`, G `fnstsw ax; mov [c], eax; ret`: G stores the condition codes
# its caller left, other values in the two orders, and callee_cell_reads says G reads fsw (from its code, the rulings of
# 2026-12-27 and 2026-12-29), but FSW_KILLS kills them at every call by the written assumption ("the x87 condition
# codes do not live across a call"), which decisions 167 and 171 back only for a callee the check cannot read: safe.
# AUD19B_callee_fsw_control: G `ret`: safe.
_A19_LD = [('fld dword ptr [0x600000]', 'd90500006000'), ('fld dword ptr [0x600004]', 'd90504006000')]
_A19_CMP = [('fcom st(1)', 'd8d1'), ('ftst', 'd9e4')]
_A19_ST = [('fstp dword ptr [0x600008]', 'd91d08006000'), ('fstp dword ptr [0x60000c]', 'd91d0c006000')]
for _n, _end, _safe, _phrase in (('AUD19B_trap_fsw', [('int3', 'cc')], False, 'status word'),
                                 ('AUD19B_trap_fsw_hlt', [('hlt', 'f4')], False, 'status word'),
                                 ('AUD19B_trap_fsw_ud2', [('ud2', '0f0b')], False, 'status word'),
                                 ('AUD19B_ret_fsw', [('ret', 'c3')], False, 'status word'),
                                 ('AUD19B_trap_fsw_fnstsw', [('fnstsw ax', 'dfe0'), ('int3', 'cc')], False,
                                  'status word')):
    CASES[_n] = _cs(_A19_LD + _A19_CMP + _A19_ST + _end, _A19_LD + _A19_CMP[::-1] + _A19_ST + _end)
    RET_LIVE[_n] = set()
    EXPECT[_n] = (_safe, _phrase)
# (unit rs14, the integrator's ruling on the condition codes: the status word one cell like the others, the written
# assumption gone) a trap and a ret read it (FSW_READS): the three trap cases and AUD19B_ret_fsw are refused; with
# RELOCSAFE_NO_RET_FSW=1 (a ret ends them, for comparisons) AUD19B_ret_fsw is safe again
if not _rs.RET_FSW:
    XFAIL.add('AUD19B_ret_fsw')
_A19_FC = lambda cmp: _a16_calls(_A19_LD + cmp + _A19_ST + [('call G (FUNCTION)', 0x800), ('ret', 'c3')])
for _n, _gc, _safe in (('AUD19B_callee_fsw', [(0, 'dfe0'), (2, 'a310006000'), (7, 'c3')], False),
                       ('AUD19B_callee_fsw_control', [(0, 'c3')], True)):
    CASES[_n] = _cs(_A19_FC(_A19_CMP), _A19_FC(_A19_CMP[::-1]))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = set()
    EXPECT[_n] = (_safe, None if _safe else 'status word')
# (unit rs14) a direct callee reads the status word where its code does (callee_cell_reads): refused. The control's G
# passes the condition codes through to F's ret, which reads them (RET_FSW): it runs with RELOCSAFE_NO_RET_FSW's
# reading to show the callee's own rule; RS14_callee_fsw_pass pins the ret's read through it
CASE_SWITCHES['AUD19B_callee_fsw_control'] = {'RET_FSW': False}
# AUD19B_ret_slot_skip: the pair form of AUD19B_om_ret_slot_write (aud19b_cases): a callee that returns past its return
# address skips a line of its caller, so two lines after the call that change order skip different lines. F `call G;
# lea eax, [eax + 1]; lea ecx, [ecx + 1]; ret`, ours the two leas exchanged, G `add dword ptr [esp], 3; ret`: the
# check takes a call to fall to the next line (successors(), the written "a function returns through its own return
# address", which the integrator's ruling keeps for code the check cannot read; G is read): safe. The CPU
# (py/probe_raskip.py, dfequiv_audit_test's interpreter, eax 0x10, ecx 0x20): orig returns eax 0x10, ecx 0x21, ours
# eax 0x11, ecx 0x20. AUD19B_ret_slot_skip_copy: G `mov eax, esp; add dword ptr [eax], 3; ret` the same (orig eax
# 0x1fffb8, ours 0x1fffb9). AUD19B_ret_slot_skip_push: G `pop edx; add edx, 3; push edx; ret`, the return address
# taken, changed and pushed back (py/probe_raskip2.py: the CPU as AUD19B_ret_slot_skip's; `jmp edx` for the push and
# ret is refused, by DEAD_LEFT, incidentally). AUD19B_ret_slot_skip_control: G `ret`: safe. A fix of the pops alone (finfo(G).ret_n none)
# leaves these safe: F's check reads no pop of G here; the audit's py/patch_y.py part 7 refuses a pair with a direct
# call of such a callee, and its crude part 3 (any write over the slot) refuses AUD11B_xe_ret_rule_pin's G too, `pop
# ecx; mov eax, esp; push ecx; ret`, which writes the slot back with the return address itself.
_A19_SK = lambda a, b: _a16_calls([('call G (FUNCTION)', 0x800), a, b, ('ret', 'c3')])
_A19_LA, _A19_LC = ('lea eax, [eax + 1]', '8d4001'), ('lea ecx, [ecx + 1]', '8d4901')
for _n, _gc, _safe in (('AUD19B_ret_slot_skip', [(0, '83042403'), (4, 'c3')], False),
                       ('AUD19B_ret_slot_skip_copy', [(0, '89e0'), (2, '830003'), (5, 'c3')], False),
                       ('AUD19B_ret_slot_skip_push', [(0, '5a'), (1, '83c203'), (4, '52'), (5, 'c3')], False),
                       ('AUD19B_ret_slot_skip_control', [(0, 'c3')], True)):
    CASES[_n] = _cs(_A19_SK(_A19_LA, _A19_LC), _A19_SK(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (_safe, None)
XFAIL |= {'AUD19B_ret_slot_skip', 'AUD19B_ret_slot_skip_copy', 'AUD19B_ret_slot_skip_push'}


def aud19b_cases():
    """(the audit aud19b) A readable function's pop where a callee writes its own return address's slot, and a pin.
    AUD19B_om_ret_slot_write: the pop walks prove esp at its entry value at every ret, not that the slot there still
    holds the return address: G `add dword ptr [esp], 3; ret` returns 3 bytes past its return address; F `call G; ret
    4; ret`: offsetmatch.callee_pop_balanced(F) 4; the CPU (py/emu_raslot.py): F returns through G's `ret` onto its own
    `ret`, pops 0. The integrator's ruling has "a function returns through its own return address" stand only for code
    the check cannot read; G's write is a direct esp-relative store at a known offset, not the indexed or escaped
    access the saved-slot exemption (decision of 2026-12-29) takes to reach frame objects only. AUD19B_rs_ret_slot_write:
    relocsafe.finfo(F).ret_n the same 4 (frame_walk's params count only bytes above the return address; a store to the
    entry slot is no saved slot's). AUD19B_om_ret_slot_copy, AUD19B_rs_ret_slot_copy: G `mov eax, esp; add dword ptr
    [eax], 3; ret`, the write through a copy of esp (the pop walk takes `mov eax, esp` for no step: a fix at esp- and
    ebp-based operands alone, the audit's py/patch_y.py part 3, leaves offsetmatch's 4 here; `push esp; pop eax` the
    same). Their controls, AUD19B_ret_slot_control: G `ret` (F pops 4): 4 by both.
    AUD19B_om_call_ret_slot: the call form of AUD17B_om_tail_ret_slot: F `call dword ptr [esp]; ret 4` calls its own
    return address (its caller's code after the call, no function's entry), which the pop walks take for a call through
    a pointer, the assumption's case inside the bound E (no more than F pushed, 0): callee_pop_balanced(F) 4 and
    finfo(F).ret_n 4 (AUD19B_rs_call_ret_slot). The CPU (py/probe_callslot.py): with H `push 1; call F; pop ecx; ret`, the
    continuation runs twice, F's `ret 4` never runs, and F returns to H with esp 4 above its entry value: F pops 0 (H
    itself returns, popping 0, with ecx 1). AUD19B_om_call_ret_slot_reg: `mov eax, [esp]; call eax; ret 4` the same. The
    bound's text says such a callee pops "never the caller's return address", which F's continuation does; C's ruling
    read `jmp dword ptr [esp]` as no tail call for the same reason. Their control, AUD19B_call_ret_slot_control: `call
    dword ptr [0x402000]; ret 4` (.rdata): 4 by both.
    Pin (passes; rs13's runner did not mutate it, the audit's py/rmut_aud19b.py #0 passed the suite):
    AUD19B_om_tail_cross: G `jmp dword ptr [0x402ffe]`, a pointer whose 4 bytes cross .rdata's end into .data: F none
    (read_only tests the whole range in one section); its control AUD18B_om_tail_global_control."""
    import offsetmatch as om
    import relocsafe as rs
    g_skip, g_ret, g_copy = '83042403' + 'c3', 'c3', '89e0' + '830003' + 'c3'
    f = 'e8fb000000' + 'c20400' + 'c3'  # (F at 0x401000: call G (0x401100); ret 4; ret)

    def pops(g):
        img = _OmImg({0x401000: f, 0x401100: g})
        return om.callee_pop_balanced(img, 0x401000), rs.finfo(img.read, 0x401000).ret_n
    f3 = 'ff3424' + 'ff3424' + 'e8f5000000' + 'c20400'
    strict = om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED

    def call_pops(f):
        img = _OmImg({0x401100: f, 0x402000: '00134000', 0x401300: 'c3'})
        return om.callee_pop_balanced(img, 0x401100), rs.finfo(img.read, 0x401100).ret_n
    cases = [
        ('AUD19B_om_ret_slot_write', lambda: pops(g_skip)[0] in (None, 0), False,
         'F `call G; ret 4; ret`, G `add dword ptr [esp], 3; ret`: callee_pop_balanced(F) none or 0 (the CPU: 0; now 4)'),
        ('AUD19B_rs_ret_slot_write', lambda: pops(g_skip)[1] in (None, 0), False,
         'the same: relocsafe.finfo(F).ret_n none or 0 (the CPU: 0; now 4)'),
        ('AUD19B_om_ret_slot_copy', lambda: pops(g_copy)[0] in (None, 0), False,
         'G `mov eax, esp; add dword ptr [eax], 3; ret`: callee_pop_balanced(F) none or 0 (the CPU: 0; now 4)'),
        ('AUD19B_rs_ret_slot_copy', lambda: pops(g_copy)[1] in (None, 0), False,
         'the same: relocsafe.finfo(F).ret_n none or 0 (the CPU: 0; now 4)'),
        ('AUD19B_ret_slot_control', lambda: pops(g_ret) == (4, 4), True, 'G `ret`: F pops 4 by both'),
        ('AUD19B_om_call_ret_slot', lambda: call_pops('ff1424' + 'c20400')[0] is None, False,
         'F `call dword ptr [esp]; ret 4` (a call of its own return address): callee_pop_balanced(F) none (the CPU: 0 '
         'with a caller `push 1; call F; pop ecx; ret`; now 4)'),
        ('AUD19B_rs_call_ret_slot', lambda: call_pops('ff1424' + 'c20400')[1] is None, False,
         'the same: relocsafe.finfo(F).ret_n none (now 4)'),
        ('AUD19B_om_call_ret_slot_reg', lambda: call_pops('8b0424' + 'ffd0' + 'c20400')[0] is None, False,
         'F `mov eax, dword ptr [esp]; call eax; ret 4`: callee_pop_balanced(F) none (now 4)'),
        ('AUD19B_call_ret_slot_control', lambda: call_pops('ff1500204000' + 'c20400') == (4, 4), True,
         'F `call dword ptr [0x402000]; ret 4` (.rdata): 4 by both'),
        ('AUD19B_om_tail_cross',
         lambda: om.callee_pop_balanced(_OmImg({0x401000: f3, 0x401100: 'ff25fe2f4000'}), 0x401000) is None, strict,
         'G `jmp dword ptr [0x402ffe]` ([X, X + 4) crosses .rdata\'s end into .data): F none'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def decode_cases():  # noqa: F811 (the audit aud19b's cases appended)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases() \
        + aud17b_cases() + aud17b_pins() + rs11_esp_cases() + rs11_cycle_cases() + rs11_section_cases() \
        + aud18b_cases() + rs13_cycle_cases() + rs13_trap_cases() + rs13_tail_cases() + rs13_fip_pins() + aud19b_cases()


# (unit rs14, 2027-01-01, on worker/rs14: worker/aud19b) The audit aud19b's holes closed, each family by construction
# (the integrator's rulings A, B, C and the condition codes'), and pins for the new rules.
# (unit rs14, the condition codes' ruling: a ret reads them, RET_FSW) these end their reordered x87 block with other
# condition codes (the strict reading: each fld, fst and fstp leaves C0..C3 a function of its operands) that reach the
# ret, or a callee that passes them through to it: each tests another rule, which it keeps testing with RET_FSW off;
# AUD19B_ret_fsw and RS14_callee_fsw_pass pin the ret's read
for _n in ('x87_equality', 'RS2_fa_x87_test_ah_jp_control', 'RS4_x87_block_ret', 'AUD16B_x87_fdp_order_control',
           'RS9_ret_stfree', 'RS9_stfree_callee_control', 'RS9_fst_fdp_pair_control'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RET_FSW=False)
# (unit rs14, the condition codes) RS14_callee_fsw_pass: AUD19B_callee_fsw's F with G `ret`: G passes the condition codes
# through (its code writes no status word: callee_cell_writes), so F's ret reads the two orders' (RET_FSW): refused
# (safe with RELOCSAFE_NO_RET_FSW=1). RS14_callee_fsw_through: the same with `fnstsw ax; mov [0x600010], eax` after the
# call: F's own fnstsw reads what G passed through: refused in either reading (before, the call killed them: safe).
# RS14_icall_fsw_control: a call through a pointer for G's: the status word after it is that callee's result
# (decisions 167 and 171): safe. RS14_callee_fsw_kill_control: `fldz; ftst; fstp st(0)` after the call: ftst writes
# them whole from the same operands in both orders: safe. RS14_block_end_compare: `test ecx, ecx; je L; fld [a]; fld
# [b]; fcompp; L: fnstsw ax; mov [c], eax; ret`, ours the two loads exchanged: the block ends at fcompp, whose result
# differs (C0: the operands exchanged), and L's fnstsw reads it: refused (before, the end check skipped a block whose
# last line is a compare, FSW_KILLS of it: safe).
for _n, _tail, _gc, _safe in (
        ('RS14_callee_fsw_pass', [('call G (FUNCTION)', 0x800), ('ret', 'c3')], [(0, 'c3')], not _rs.RET_FSW),
        ('RS14_callee_fsw_through', [('call G (FUNCTION)', 0x800), ('fnstsw ax', 'dfe0'),
                                     ('mov dword ptr [0x600010], eax', 'a310006000'), ('ret', 'c3')], [(0, 'c3')], False),
        ('RS14_icall_fsw_control', [('call dword ptr [0x402000]', 'ff1500204000'), ('ret', 'c3')], None, True),
        ('RS14_callee_fsw_kill_control', [('call G (FUNCTION)', 0x800), ('fldz', 'd9ee'), ('ftst', 'd9e4'),
                                          ('fstp st(0)', 'ddd8'), ('ret', 'c3')], [(0, 'c3')], True)):
    CASES[_n] = _cs(_a16_calls(_A19_LD + _A19_CMP + _A19_ST + _tail),
                    _a16_calls(_A19_LD + _A19_CMP[::-1] + _A19_ST + _tail))
    if _gc is not None:
        CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = set()
    EXPECT[_n] = (_safe, None if _safe else 'status word')
# RS14_callee_fsw_read_killed: AUD19B_callee_fsw's G (`fnstsw ax; mov [0x600010], eax; ret`: it reads the status word
# it is given) with `fldz; ftst; fstp st(0)` after the call, which writes the condition codes whole, the same in both
# orders: only the value G reads differs (X87's call_sw): refused. AUD19B_callee_fsw runs without the ret's read
# (RET_FSW off) to show the callee's own.
CASES['RS14_callee_fsw_read_killed'] = _cs(
    _a16_calls(_A19_LD + _A19_CMP + _A19_ST + [('call G (FUNCTION)', 0x800), ('fldz', 'd9ee'), ('ftst', 'd9e4'),
                                               ('fstp st(0)', 'ddd8'), ('ret', 'c3')]),
    _a16_calls(_A19_LD + _A19_CMP[::-1] + _A19_ST + [('call G (FUNCTION)', 0x800), ('fldz', 'd9ee'), ('ftst', 'd9e4'),
                                                     ('fstp st(0)', 'ddd8'), ('ret', 'c3')]))
CALLEE_CODE['RS14_callee_fsw_read_killed'] = _g([(0, 'dfe0'), (2, 'a310006000'), (7, 'c3')])
RET_LIVE['RS14_callee_fsw_read_killed'] = set()
EXPECT['RS14_callee_fsw_read_killed'] = (False, 'status word')
if not _rs.CELL_READS:  # (every cell read: the end check refuses it already)
    EXPECT['RS14_callee_fsw_read_killed'] = (False, None)
CASE_SWITCHES['AUD19B_callee_fsw'] = dict(CASE_SWITCHES.get('AUD19B_callee_fsw', {}), RET_FSW=False)
# (RS2_fa_x87_test_ah_pushfd pins the flags rule FA; the ret's read of the status word refuses it too, which would hide
# a fault of FA, rmut9's #26: it runs without it)
CASE_SWITCHES['RS2_fa_x87_test_ah_pushfd'] = dict(CASE_SWITCHES.get('RS2_fa_x87_test_ah_pushfd', {}), RET_FSW=False)
_R14_BE = lambda a, b: [('test ecx, ecx', '85c9'), ('je L', '740e'), a, b, ('fcompp', 'ded9'), ('fnstsw ax', 'dfe0'),
                        ('mov dword ptr [0x600008], eax', 'a308006000'), ('ret', 'c3')]
CASES['RS14_block_end_compare'] = _cs(_R14_BE(*_A19_LD), _R14_BE(*_A19_LD[::-1]))
RET_LIVE['RS14_block_end_compare'] = set()
EXPECT['RS14_block_end_compare'] = (False, 'status word')
# (the ret reads the data pointer the last load left, other in the two orders, RET_CELLS; and the instruction pointer a
# callee through a pointer leaves, a place not known, RET_FIP: each case runs without that rule)
CASE_SWITCHES['RS14_block_end_compare'] = {'RET_CELLS': False, 'RET_STFREE': False}
CASE_SWITCHES['RS14_icall_fsw_control'] = {'RET_FIP': False}
if not _rs.CELL_READS:  # (RELOCSAFE_NO_CELL_READS=1: a direct callee reads every cell, the status word too)
    XFAIL |= {'AUD19B_callee_fsw_control', 'RS14_callee_fsw_kill_control'}


def rs14_live_cases():
    """(unit rs14, C: a trap reads the whole context wherever it is) RS14_live_trap: mark_live_in (DEAD_LEFT's caller
    side, _live_graph) of `int3`, and of `je $+3; int3; ret`: every register (before, none: a trap was a ret there);
    with RELOCSAFE_NO_PRECISE_LIVE=1 it is callee_live_in's, the same. RS14_live_trap_control: `ret`: none."""
    import relocsafe as rs
    allr = frozenset(rs.GPRSET - {'esp'})

    def live(code):
        return frozenset(rs.mark_live_in(_OmImg({0x401000: code}).read, 0x401000))
    return [
        ('RS14_live_trap', lambda: live('cc') == allr and live('7401' + 'cc' + 'c3') == allr,
         'mark_live_in of `int3` and of `je $+3; int3; ret`: every register (a trap\'s handler is handed them all)'),
        ('RS14_live_trap_control', lambda: live('c3') == frozenset(), 'mark_live_in of `ret`: none'),
    ]


# (unit rs14, the integrator's rulings A and B: the return address a tracked value in its slot, relocsafe's frame_walk
# and offsetmatch's walk alike; a ret where its slot may hold another value, a transfer through it, a store of it the
# walk does not follow: its return not known, the function's pop none, and check_texts refuses a pair that calls it)
_RS14_RA_RS = {'AUD19B_rs_ret_slot_write', 'AUD19B_rs_ret_slot_copy', 'AUD19B_rs_call_ret_slot'}
_RS14_RA_OM = {'AUD19B_om_ret_slot_write', 'AUD19B_om_ret_slot_copy', 'AUD19B_om_call_ret_slot',
               'AUD19B_om_call_ret_slot_reg'}
if _rs.RA_HOME:
    XFAIL -= {'AUD19B_ret_slot_skip', 'AUD19B_ret_slot_skip_copy', 'AUD19B_ret_slot_skip_push'}
# cases of other rules whose callee's return is not known (esp lost in it, a tail jump through a writable pointer, no
# ret but a trap): refused first by ruling A's check (RS14_ret_unknown_* pin it), so run with RA_HOME off
for _n in ('RS2_xe_xchg_order', 'RS2_xe_xadd', 'RS12_fip_callee_jmp_ptr', 'AUD19B_callee_trap_reg_rename',
           'AUD19B_callee2_trap_reg_rename'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RA_HOME=False)
# RS14_ret_unknown_trap: F calls G `int3` (no ret: after the trap its handler may resume anywhere): refused with
# RET_UNREAD (on since decision 188), with no line of F moved; RS14_ret_unknown_jmp_ptr: G `jmp dword ptr [0x600040]` (.data: a
# tail jump through a pointer the program may write), the same (both walks fail on these two: by default, for the
# switch's cost, expected failures); RS14_ret_unknown_xchg: G `xchg eax, esp; mov esp, eax; ret` (esp lost, back by a copy the walk does
# not follow); RS14_ret_write_back: G `pop ecx; push ecx; ret` (the slot written back with the return address itself,
# as AUD11B_xe_ret_rule_pin): safe; RS14_ret_copy_read: G `push dword ptr [esp]; pop eax; ret` (a read that only copies
# it, ruling B): safe; RS14_ret_copy_stored: G `mov eax, [esp]; mov [0x600000], eax; ret` (a copy stored where the walk
# does not follow it): refused; RS14_ret_slot_ebp: G `push ebp; mov ebp, esp; add dword ptr [ebp + 4], 3; pop ebp; ret`
# (through ebp): refused; RS14_ret_slot_push_esp: G `push esp; pop eax; add dword ptr [eax], 3; ret`: refused;
# RS14_ret_unknown_ra_stored: G `mov eax, [esp]; mov [0x600000], eax; int3`: neither walk follows it, but offsetmatch's
# finds its return address stored to a static: refused with RELOCSAFE_NO_RET_UNREAD=1 too.
import offsetmatch as _om14  # noqa: E402
if not _rs.BLOCK_CELLS and _rs.RET_FSW:
    # (the status word the ret reads differs after the two fld's order changes: refused by x87_block_same's end check)
    for _n in ('RS9_ret_cells', 'RS9_stfree_callee', 'RS9_stfree_after'):
        EXPECT[_n] = (False, 'status word')
if not _rs.RET_CELLS and _rs.RET_FSW:
    EXPECT['RS9_ret_cells'] = (False, 'status word')
# (pins of other rules whose callee's ret the return address's tracking takes for not home under some comparison
# switch, conservatively: AUD9B_loop_pop_pin's G, past `lea esp, [ecx]`, with RELOCSAFE_NO_DEAD_LEFT=1 or
# RELOCSAFE_NO_TAINT_LOADS=1; AUD11B_dead_left_failed_global_control's G, whose frame walk fails with
# RELOCSAFE_NO_DEAD_FAILED=1 and which offsetmatch's walk gives no pop: run with RA_HOME off)
for _n in ('AUD9B_loop_pop_pin', 'AUD11B_dead_left_failed_global_control'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RA_HOME=False)
# (RS5_live_cycle's K calls itself, so its frame walk has no pop past the call and its ret is at an esp not known: its
# return is offsetmatch's verdict (RET_ESP), which its cycle's induction gives; OFFSETMATCH_NO_CYCLE_INDUCTION=1: none,
# stricter, refused)
if not _om14.OM_CYCLE_INDUCTION and _om14.OM_RA_HOME and _rs.RA_HOME and _rs.RET_ESP and _rs.ESP_SCOPE:
    XFAIL.add('RS5_live_cycle')
_RS14_F = _A19_CALL(*_A19_ECX)
for _n, _gc, _safe in (
        ('RS14_ret_unknown_trap', [(0, 'cc')], False),
        ('RS14_ret_unknown_jmp_ptr', [(0, 'ff2540006000')], False),
        ('RS14_ret_unknown_xchg', [(0, '87e0'), (2, '89c4'), (4, 'c3')], False),
        ('RS14_ret_write_back', [(0, '59'), (1, '51'), (2, 'c3')], True),
        ('RS14_ret_copy_read', [(0, 'ff3424'), (3, '58'), (4, 'c3')], True),
        ('RS14_ret_copy_stored', [(0, '8b0424'), (3, 'a300006000'), (8, 'c3')], False),
        ('RS14_ret_slot_ebp', [(0, '55'), (1, '89e5'), (3, '83450403'), (7, '5d'), (8, 'c3')], False),
        ('RS14_ret_slot_push_esp', [(0, '54'), (1, '58'), (2, '830003'), (5, 'c3')], False),
        ('RS14_ret_unknown_ra_stored', [(0, '8b0424'), (3, 'a300006000'), (8, 'cc')], False)):
    CASES[_n] = _cs(_RS14_F, _RS14_F)
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = set()
    NO_RELOC.add(_n)
    EXPECT[_n] = (_safe, None if _safe else "its callee's return is not known")
    # (the two whose callee neither walk follows: refused only with RET_UNREAD, on since decision 188, which paid its
    # cost, RET_UNREAD's note: expected failures by default, the holes the switch closes)
    unread = _n in ('RS14_ret_unknown_trap', 'RS14_ret_unknown_jmp_ptr')
    if not _safe and not (_rs.RA_HOME and (not unread or _rs.RET_UNREAD and _om14.OM_RA_HOME)
                          and (_n != 'RS14_ret_unknown_ra_stored' or _om14.OM_RA_HOME)):
        XFAIL.add(_n)
if not _om14.OM_CALLEE_LOST:  # (G's `jmp [.data]` then a path taken for code not read, the assumption's case)
    XFAIL.add('RS14_ret_unknown_jmp_ptr')
if not _rs.ESP_SCOPE:  # (RELOCSAFE_ESP_ASSUMED=1: a ret where esp was lost taken for one at the entry esp, as before)
    XFAIL.add('RS14_ret_unknown_xchg')
CASE_SWITCHES['RS14_ret_unknown_jmp_ptr'] = {'DEAD_LEFT': False}  # (DEAD_LEFT refuses it first: no dead frame known)


def rs14_ra_cases():
    """(unit rs14, rulings A and B) offsetmatch's walk and relocsafe's finfo of F `call G; ret 4; ret` with G as in the
    pair cases above: RS14_om_ret_write_back, G `pop ecx; push ecx; ret`: 4 by both; RS14_om_ret_copy_read, G `push
    dword ptr [esp]; pop eax; ret`: 4 by both (a copy read, ruling B: AUD18B's controls); RS14_om_ret_slot_ebp, G through
    ebp: none or 0 by both; RS14_om_ret_slot_push_esp, G `push esp; pop eax; add [eax], 3; ret`: none or 0 by both;
    RS14_om_ret_slot_lea, G `lea eax, [esp + 8]; sub eax, 8; add dword ptr [eax], 3; ret`: none or 0 by both;
    RS14_om_ret_dead, G `pop ecx; push 0; ret` (the slot below esp, then another value written over it): none or 0;
    RS14_om_ret_copy_stored, G `mov eax, [esp]; mov [0x403000], eax; ret`: offsetmatch none; RS14_om_call_handed, F
    `push dword ptr [esp]; call H; add esp, 4; call eax; ret` with H `mov eax, [esp + 4]; ret` (a callee handed a copy
    may return it): offsetmatch's F none; RS14_om_returns_home: offsetmatch.returns_home of G `ret` true, of G `add
    dword ptr [esp], 3; ret` false; RS14_rs_table_ret_slot, RS14_rs_ret_esp_lost and RS14_rs_ret_esp_om (relocsafe's
    fallbacks to offsetmatch's walk: a switch table, a ret where esp was lost in code read). Each but the safe ones an
    expected failure with OFFSETMATCH_NO_RA_HOME=1 (its om
    part) or RELOCSAFE_NO_RA_HOME=1 (its rs part)."""
    import offsetmatch as om
    import relocsafe as rs
    f = 'e8fb000000' + 'c20400' + 'c3'

    def pops(g):
        img = _OmImg({0x401000: f, 0x401100: g})
        return om.callee_pop_balanced(img, 0x401000), rs.finfo(img.read, 0x401000).ret_n
    bad = lambda g, k: pops(g)[k] in (None, 0)
    omf = om.OM_RA_HOME and not om.OM_ESP_ASSUMED  # (F's pop past G's LOST: ESP_ASSUMED takes it, as before)
    g_ebp = '55' + '89e5' + '83450403' + '5d' + 'c3'
    g_pesp = '54' + '58' + '830003' + 'c3'
    g_lea = '8d442408' + '83e808' + '830003' + 'c3'
    g_dead = '59' + '6a00' + 'c3'
    g_store = '8b0424' + 'a300304000' + 'c3'
    f_hand = 'ff3424' + 'e8f8000000' + '83c404' + 'ffd0' + 'c3'
    g_tbl = '83f801' + '770d' + 'ff248500204000' + 'c3' + '83042403' + 'c3' + 'c3'
    h_pf = '9c' + '9d'  # pushfd; popfd: finfo's walk fails, offsetmatch's follows it
    cases = [
        ('RS14_om_ret_write_back', lambda: pops('59' + '51' + 'c3') == (4, 4), True,
         'G `pop ecx; push ecx; ret`: F pops 4 by both'),
        ('RS14_om_ret_copy_read', lambda: pops('ff3424' + '58' + 'c3') == (4, 4), True,
         'G `push dword ptr [esp]; pop eax; ret`: F pops 4 by both'),
        ('RS14_om_ret_slot_ebp', lambda: bad(g_ebp, 0), omf, 'G through ebp: callee_pop_balanced(F) none or 0'),
        ('RS14_rs_ret_slot_ebp', lambda: bad(g_ebp, 1), rs.RA_HOME, 'the same: finfo(F).ret_n none or 0'),
        ('RS14_om_ret_slot_push_esp', lambda: bad(g_pesp, 0), omf,
         'G `push esp; pop eax; add dword ptr [eax], 3; ret`: callee_pop_balanced(F) none or 0'),
        ('RS14_rs_ret_slot_push_esp', lambda: bad(g_pesp, 1), rs.RA_HOME, 'the same: finfo(F).ret_n none or 0'),
        ('RS14_om_ret_slot_lea', lambda: bad(g_lea, 0), omf,
         'G `lea eax, [esp + 8]; sub eax, 8; add dword ptr [eax], 3; ret`: callee_pop_balanced(F) none or 0'),
        ('RS14_rs_ret_slot_lea', lambda: bad(g_lea, 1), rs.RA_HOME, 'the same: finfo(F).ret_n none or 0'),
        ('RS14_om_ret_dead', lambda: bad(g_dead, 0), omf,
         'G `pop ecx; push 0; ret`: callee_pop_balanced(F) none or 0'),
        ('RS14_rs_ret_dead', lambda: bad(g_dead, 1), rs.RA_HOME, 'the same: finfo(F).ret_n none or 0'),
        ('RS14_om_ret_copy_stored', lambda: bad(g_store, 0), omf,
         'G `mov eax, [esp]; mov [0x403000], eax; ret`: callee_pop_balanced(F) none or 0'),
        ('RS14_om_call_handed',
         lambda: om.callee_pop_balanced(_OmImg({0x401000: f_hand, 0x401100: '8b442404' + 'c3'}), 0x401000) is None,
         om.OM_RA_HOME, 'F `push [esp]; call H; add esp, 4; call eax; ret`, H returns its argument: F none'),
        ('RS14_om_ret_dead_sub', lambda: bad('59' + '83ec04' + 'c3', 0), omf,
         'G `pop ecx; sub esp, 4; ret` (the slot dead below esp between): callee_pop_balanced(F) none or 0'),
        ('RS14_rs_ret_dead_sub', lambda: bad('59' + '83ec04' + 'c3', 1), rs.RA_HOME, 'the same: finfo(F).ret_n none or 0'),
        ('RS14_om_ret_join', lambda: bad('85c9' + '7407' + 'c7042400000000' + 'c3', 0), omf,
         'G `test ecx, ecx; je L; mov dword ptr [esp], 0; L: ret` (the slot written on one path): F none or 0'),
        ('RS14_rs_caller_home', lambda: not rs.ret_known(_OmImg({0x401000: f, 0x401100: '83042403' + 'c3'}).read,
                                                         0x401000), rs.RA_HOME,
         'F `call G; ret 4; ret`, G `add dword ptr [esp], 3; ret`: F\'s own return not known (its callee\'s is not)'),
        ('RS14_rs_cycle_home',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3',
                                          0x401100: '85c9' + '7405' + 'e8f7feffff' + '83042403' + 'c3'}).read, 0x401000),
         rs.RA_HOME, 'G `call K; ret`, K `test ecx, ecx; je L; call G; L: add dword ptr [esp], 3; ret` (one cycle): '
         'G\'s return not known (ret_known asks every member)'),
        ('RS14_rs_ra_slot_call',
         lambda: not rs.finfo(_OmImg({0x401000: 'c7042400000000' + 'e8f4000000' + 'c3',
                                      0x401100: '85c9' + '7403' + 'c20400' + 'c3'}).read, 0x401000).ret_home,
         rs.RA_HOME, 'F `mov dword ptr [esp], 0; call H; ret`, H pops 4 or 0 (esp not known after it): F not home'),
        ('RS14_rs_table_ret_slot',
         lambda: not rs.finfo(_OmImg({0x401100: g_tbl, 0x402000: '0c114000' + '0d114000'}).read, 0x401100).ret_home,
         rs.RA_HOME,
         'G `cmp eax, 1; ja L; jmp [eax*4 + T]; ret; add dword ptr [esp], 3; ret; L: ret` (a table\'s case writes the '
         'slot): G not home (the table fallback takes offsetmatch\'s verdict, not home too)'),
        ('RS14_rs_ret_esp_lost',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3', 0x401100: h_pf + 'c20400'}).read, 0x401000),
         rs.RA_HOME and rs.RET_ESP and rs.ESP_SCOPE and om.OM_RA_HOME,
         'F `call H; ret`, H `pushfd; popfd; ret 4` (finfo has no pop of H, offsetmatch 4: F\'s ret pops its caller\'s '
         'argument): F\'s return not known'),
        ('RS14_rs_ret_esp_om',
         lambda: rs.ret_known(_OmImg({0x401000: 'e8fb000000' + '6a00' + '58' + 'c3', 0x401100: h_pf + 'c3'}).read,
                              0x401000), rs.RET_ESP and om.OM_RA_HOME or not rs.ESP_SCOPE or not rs.RA_HOME,
         'F `call H; push 0; pop eax; ret`, H `pushfd; popfd; ret` (a control: offsetmatch\'s walk has H\'s pop 0): F '
         'returns home'),
        ('RS14_rs_ret_esp_unread',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3',
                                          0x401100: h_pf + '85c0' + '7403' + 'c20400' + 'c3'}).read, 0x401000), True,
         'F `call U; ret`, U `pushfd; popfd; test eax, eax; je L; ret 4; L: ret` (neither walk follows U: its walk '
         'fails, offsetmatch\'s gives no pop): F\'s return not known'),
        ('RS14_rs_ret_esp_ambiguous',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3',
                                          0x401100: '85c0' + '7403' + 'c20400' + 'c3'}).read, 0x401000),
         rs.RA_HOME and rs.RET_ESP and rs.ESP_SCOPE and om.OM_RA_HOME and not om.OM_ESP_ASSUMED,
         'F `call U; ret`, U `test eax, eax; je L; ret 4; L: ret` (U read: its pop 4 or 0): F\'s return not known '
         '(OFFSETMATCH_ESP_ASSUMED=1: offsetmatch\'s walk takes a pop past U, as before)'),
        ('RS14_rs_ret_esp_unread_and',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + '83e4f0' + 'c3',
                                          0x401100: h_pf + '85c0' + '7403' + 'c20400' + 'c3'}).read, 0x401000),
         rs.RA_HOME and rs.RET_ESP and rs.ESP_SCOPE and om.OM_RA_HOME and not om.OM_ESP_ASSUMED
         or rs.RET_UNREAD and rs.RA_HOME and om.OM_RA_HOME,  # (unit rs15: the integrator's ruling 6)
         'F `call U; and esp, -16; ret`, U as in RS14_rs_ret_esp_unread (esp then written in code read, ESP_UNREAD '
         'ends): F\'s return not known'),
        ('RS14_om_returns_home',
         lambda: om.returns_home(_OmImg({0x401100: 'c3'}), 0x401100)
         and not om.returns_home(_OmImg({0x401100: '83042403' + 'c3'}), 0x401100), om.OM_RA_HOME,
         'offsetmatch.returns_home: G `ret` true, G `add dword ptr [esp], 3; ret` false'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def _rs14_aud19b_cases():
    """aud19b's decode cases, off their expected failures where the fix is on (RA_HOME, OM_RA_HOME)."""
    import offsetmatch as om
    out = aud19b_cases()
    if _rs.RA_HOME:
        XFAIL.difference_update(_RS14_RA_RS)
    if om.OM_RA_HOME:
        XFAIL.difference_update(_RS14_RA_OM)
        if om.OM_ESP_ASSUMED:  # (F's pop past G's LOST: ESP_ASSUMED takes it, as before)
            XFAIL.update(('AUD19B_om_ret_slot_write', 'AUD19B_om_ret_slot_copy'))
    return out


def _rs14_xfail():
    """(unit rs14) Earlier cases whose expected failure under a comparison switch the return address's tracking (A, B)
    or the status word's read at a ret (RET_FSW) now refuses anyway, or whose callee's return a switch makes not known."""
    import offsetmatch as om
    _XF0.update(XFAIL)
    if om.OM_RA_HOME and not om.OM_ESP_ASSUMED:
        XFAIL.discard('AUD18B_om_tail_global_ret_slot')  # (G stores its return address to .data: not followed)
    if not om.OM_TRAP_END and _rs.RA_HOME and om.OM_RA_HOME and _rs.RET_UNREAD:
        XFAIL.update(('RS5_lenient_noret', 'RS5_lenient_noret_args'))  # (G's trap path not followed: G's return
        # not known, so the pair is refused)
    if not _rs.ESP_BOUND and _rs.RA_HOME:  # (`push dword ptr [esp]` past a call through a pointer with esp not known:
        # a store that may reach the slot, so no pop with the bound off too)
        XFAIL.difference_update(('RS11_fw_bound_two_calls', 'RS11_fw_infer_bound'))
        if om.OM_ESP_BOUND:
            XFAIL.discard('AUD17B_opaque_pushed_ret')
    return []


_XF0 = set()  # (XFAIL as the earlier cases left it, before _rs14_xfail's changes: the RA-off pins' own)


def rs14_pins():
    """(unit rs14) The E bound's cases (AUD17B_opaque_pushed_ret, AUD17B_pin_mark_callee, RS11_fw_bound_two_calls,
    RS11_fw_infer_bound) refused now by the return address's tracking too (`push dword ptr [esp]` past a call through
    a pointer may write the slot), which would hide a fault of the bound (rmut_rs11's #7 and #9, rmut_aud17b's #16):
    each again as RS14_pin_NAME, with RELOCSAFE_NO_RA_HOME's and OFFSETMATCH_NO_RA_HOME's rules, expected to fail where
    the original was before unit rs14."""
    import offsetmatch as om
    names = ('AUD17B_opaque_pushed_ret', 'AUD17B_pin_mark_callee', 'RS11_fw_bound_two_calls', 'RS11_fw_infer_bound')
    keep = set(XFAIL)
    orig = {n: (t, w) for n, t, w in aud17b_cases() + aud17b_pins() + rs11_esp_cases() if n in names}
    XFAIL.clear()
    XFAIL.update(keep)

    def off(t):
        def run():
            saved = (_rs.RA_HOME, om.OM_RA_HOME)
            _rs.RA_HOME = om.OM_RA_HOME = False
            try:
                return t()
            finally:
                _rs.RA_HOME, om.OM_RA_HOME = saved
        return run
    out = []
    for n in names:
        t, w = orig[n]
        if n in _XF0:
            XFAIL.add('RS14_pin_' + n)
        out.append(('RS14_pin_' + n, off(t), w + ' (the return address not tracked)'))
    return out


def decode_cases():  # noqa: F811 (unit rs14's cases appended)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases() \
        + aud17b_cases() + aud17b_pins() + rs11_esp_cases() + rs11_cycle_cases() + rs11_section_cases() \
        + aud18b_cases() + rs13_cycle_cases() + rs13_trap_cases() + rs13_tail_cases() + rs13_fip_pins() \
        + _rs14_aud19b_cases() + rs14_live_cases() + rs14_ra_cases() + _rs14_xfail() + rs14_pins()


# The audit aud20b (2027-01-01) of unit rs14's fixes of the audit aud19b's holes (worker/rs14 0819a3a1 and the
# integrator's 7cd2d87a, decision 188): expected failures (XFAIL), each with a passing control. The CPU runs are in
# build/scratch/aud20b/py/ of the audit's workspace (dfequiv_audit_test's interpreter with the string instructions,
# cmpxchg and pushfd added).
# S: a string instruction through a register holding a copy of esp reads or writes the return address's slot unseen:
# frame_walk's access() takes a string access ("str") for one of frame objects only, and saved() names the return
# address's slot since unit rs14; _acc_ra skips "str". AUD20B_str_ret_slot_skip: AUD19B_ret_slot_skip's pair, G `mov
# esi, esp; mov edi, esp; lodsd; add eax, 3; stosd; ret` (its return address read, moved 3 on, stored back): safe. The
# CPU (eax 0x10, ecx 0x20): orig eax 0x700008, ecx 0x21; ours eax 0x700009, ecx 0x20. Its control, G `...; lodsd; add
# eax, 3; mov dword ptr [esp], eax; ret`: rejected (the store a frame access at a known offset).
_A20_LODS = [(0, '89e6'), (2, '89e7'), (4, 'ad'), (5, '83c003')]
for _n, _gc, _safe in (('AUD20B_str_ret_slot_skip', _A20_LODS + [(8, 'ab'), (9, 'c3')], False),
                       ('AUD20B_str_ret_slot_skip_control', _A20_LODS + [(8, '890424'), (11, 'c3')], False)):
    CASES[_n] = _cs(_A19_SK(_A19_LA, _A19_LC), _A19_SK(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (_safe, None)
XFAIL.add('AUD20B_str_ret_slot_skip')
# W: offsetmatch's _ra_step takes a store for one where capstone gives its operand write access, or its mnemonic is in
# _RA_STORES, or it is a stos or movs; capstone 5 gives cmpxchg, cmpxchg8b, rol, ror, rcl, rcr to memory, 13 of the
# setcc forms (seta, setae, setbe, setg, setge, setl, setle, setno, setnp, setns, seto, setp, sets; only setb listed) and
# the SSE stores (movq, movups, movlps, ...) a read access only; and a store through a segment override (ss:, ds:, es:),
# a stos's or movs's destination (es:) among them, is placed nowhere (_ra_operand: None), so only a store of a value
# the walk took for the return address counts. With relocsafe's frame walk failing (`pushfd; popfd`), ret_known asks
# offsetmatch.returns_home: AUD20B_ret_slot_skip_unread_cmpxchg, G `pushfd; popfd; mov eax, dword ptr [esp]; lea ecx,
# [eax + 3]; cmpxchg dword ptr [esp], ecx; ret` (eax equals the slot: ecx stored): safe. The CPU: orig eax 0x700005,
# ecx 0x700009; ours eax 0x700006, ecx 0x700008. Its control, `xchg dword ptr [esp], ecx` for the cmpxchg: rejected.
_A20_PF = [(0, '9c'), (1, '9d'), (2, '8b0424'), (5, '8d4803')]
for _n, _gc, _safe in (('AUD20B_ret_slot_skip_unread_cmpxchg', _A20_PF + [(8, '0fb10c24'), (12, 'c3')], False),
                       ('AUD20B_ret_slot_skip_unread_xchg_control', _A20_PF + [(8, '870c24'), (11, 'c3')], False)):
    CASES[_n] = _cs(_A19_SK(_A19_LA, _A19_LC), _A19_SK(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (_safe, None)
XFAIL.add('AUD20B_ret_slot_skip_unread_cmpxchg')
# P (offsetmatch): _ra_step takes a mov or xchg of register parts for a copy of the whole register (_ra_fam): `mov
# bh, ah` with eax holding the return address leaves ebx "ra". AUD20B_ret_slot_skip_unread_part: G `pushfd; popfd; pop
# eax; lea ebx, [eax + 3]; mov bh, ah; push ebx; ret` (ebx the return address plus 3 where its low byte does not carry):
# safe through returns_home. The CPU: orig eax 0x700005, ecx 0x21; ours eax 0x700006, ecx 0x20. Its control, `mov ebx,
# eax` for the `mov bh, ah` (the return address itself pushed back): safe, as it should be.
_A20_PP = [(0, '9c'), (1, '9d'), (2, '58'), (3, '8d5803')]
for _n, _gc, _safe in (('AUD20B_ret_slot_skip_unread_part', _A20_PP + [(6, '88e7'), (8, '53'), (9, 'c3')], False),
                       ('AUD20B_ret_slot_skip_unread_part_control', _A20_PP + [(6, '89c3'), (8, '53'), (9, 'c3')], True)):
    CASES[_n] = _cs(_A19_SK(_A19_LA, _A19_LC), _A19_SK(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (_safe, None)
XFAIL.add('AUD20B_ret_slot_skip_unread_part')
# F: ruling B through the status flags. Both walks take the flags an instruction sets from the return address for no
# value they follow (relocsafe._ra_step's docstring cites "the Assumptions: a value rebuilt from the status flags, as
# from branches", which the Assumptions make only with RELOCSAFE_NO_TAINT_FLAGS=1; decision 166 turned the flags' taint
# on). AUD20B_ret_flags_call: AUD19B_ret_slot_skip's F with `fld1; fstp st(0)` before its ret (so FIP has one place on
# both sides), G `mov eax, dword ptr [esp]; xor ebx, ebx; mov ecx, 32; L: shl eax, 1; adc ebx, ebx; dec ecx; jne L;
# add ebx, 3; call ebx; ret` (the return address rebuilt in ebx through CF, moved 3 on, called: its caller's code
# past the first lea runs, returns into G, and G returns): safe (a call through a pointer, E's case). The CPU (the
# pair without the two x87 lines): orig eax 1, ecx 2; ours eax 2, ecx 1. Its control, G `mov eax, dword ptr [esp];
# add eax, 3; call eax; ret`: rejected (ruling B).
_A20_FL = lambda a, b: _a16_calls([('call G (FUNCTION)', 0x800), a, b, ('fld1', 'd9e8'), ('fstp st(0)', 'ddd8'),
                                   ('ret', 'c3')])
for _n, _gc in (('AUD20B_ret_flags_call', [(0, '8b0424'), (3, '31db'), (5, 'b920000000'), (10, 'd1e0'), (12, '11db'),
                                           (14, '49'), (15, '75f9'), (17, '83c303'), (20, 'ffd3'), (22, 'c3')]),
                ('AUD20B_ret_flags_call_control', [(0, '8b0424'), (3, '83c003'), (6, 'ffd0'), (8, 'c3')])):
    CASES[_n] = _cs(_A20_FL(_A19_LA, _A19_LC), _A20_FL(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (False, None)
XFAIL.add('AUD20B_ret_flags_call')
if not _rs.RA_HOME:
    XFAIL.add('AUD20B_ret_flags_call_control')
# X: Side.dead_after(pos) starts at the line after pos, not at pos's successors, and x87_block_same's end check (as
# block_cells_why's) asks dead_after(hi) with hi the block's last line, which may be a jump: for a jmp the line after it
# (reached only from elsewhere) decides, and its target is never read. AUD20B_x87_block_jmp_fsw: F `fld1; fldz; fld1;
# test ecx, ecx; je M; fcom st(1); fcom st(2); jmp L; M: fcomp st(1); L: fcomi st(1); fnstsw ax; ret`, ours the fcoms
# exchanged: the condition codes at the jmp differ (the last compare's), M's fcomp kills them on the path the check
# reads, and L reads them (fcomi sets C1 and keeps C0, C2, C3; fnstsw stores them in ax; the fcomi gives FIP the same
# place on both sides): safe. The SDM (st0 1, st1 0, st2 1; ecx not 0): orig's last compare 1 = 1 (C3 1), ours' 1 > 0
# (C3 0): ah differs at the ret. Its control, `fnop` at M (no kill): rejected (the status word read later).
def _a20_xb(first, second, at_m):
    l = 16 + len(bytes.fromhex(at_m[1]))
    return [('fld1', 'd9e8'), ('fldz', 'd9ee'), ('fld1', 'd9e8'), ('test ecx, ecx', '85c9'), ('je 0x10', '7406'), first,
            second, (f'jmp {l:#x}', 'eb' + f'{l - 16:02x}'), at_m, ('fcomi st(1)', 'dbf1'), ('fnstsw ax', 'dfe0'),
            ('ret', 'c3')]


_A20_C1, _A20_C2 = ('fcom st(1)', 'd8d1'), ('fcom st(2)', 'd8d2')
for _n, _m, _phrase in (('AUD20B_x87_block_jmp_fsw', ('fcomp st(1)', 'd8d9'), None),
                        ('AUD20B_x87_block_jmp_fsw_control', ('fnop', 'd9d0'), 'status word')):
    CASES[_n] = _cs(_a20_xb(_A20_C1, _A20_C2, _m), _a20_xb(_A20_C2, _A20_C1, _m))
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, _phrase)
XFAIL.add('AUD20B_x87_block_jmp_fsw')
# E: decode() makes a memory operand with an es: or cs: override an access anywhere ("any"), which the frame walk takes,
# as the maintainer's decision of 2026-12-29 takes bt, bts, btr and btc with a register bit offset and a VSIB access,
# for one of frame objects only: never a saved register's slot nor the return address. Those are accesses of an object
# whose place in it decode cannot know (C's object model); `es:[esp]` is none: in the flat model it is [esp]
# (compiled code has no such override). AUD20B_es_saved_slot: A1_control's pair, G `push esi; mov dword ptr es:[esp],
# 0; pop esi; ret`: safe (G taken to keep esi); G returns esi 0, so orig returns 0 and ours [ecx]. Its control, the
# same store without the override: rejected.
for _n, _gc in (('AUD20B_es_saved_slot', [(0, '56'), (1, '26c7042400000000'), (9, '5e'), (10, 'c3')]),
                ('AUD20B_es_saved_slot_control', [(0, '56'), (1, 'c7042400000000'), (8, '5e'), (9, 'c3')])):
    CASES[_n] = CASES['A1_control']
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax'}
    EXPECT[_n] = (False, None)
    NO_RELOC.add(_n)
XFAIL.add('AUD20B_es_saved_slot')
# (unit rs15) the R8 cases' callee holds an instruction with no row of the one table (AVX, xrstor), which offsetmatch's
# walk now refuses as relocsafe's does: its return is not known, the first rejection; they test the register reads
# their callee's code is taken to make, which they keep testing with RA_HOME off for their own run
for _n in ('R8_vsib_param', 'R8_kmask_param', 'R8_xrstor_param', 'R8_vldmxcsr_param'):
    CASE_SWITCHES[_n] = dict(CASE_SWITCHES.get(_n, {}), RA_HOME=False)
# (unit rs15, 2027-01-01) closed: S and E by place(), the one placing of a memory access for both walks (a string
# instruction's access through its own register, an es:, ds:, ss: or cs: override flat); X by successors() in
# Side.dead_after (a jump's target, not the line after it). Each failed on the base (the audit's XFAIL) and passes now.
XFAIL -= {'AUD20B_x87_block_jmp_fsw', 'AUD20B_es_saved_slot'}
if _rs.STR_PLACE and _rs.RA_HOME:
    XFAIL.discard('AUD20B_str_ret_slot_skip')
# (unit rs15) W, P and offsetmatch's E: its walk reads relocsafe's table (table_insn) and places by place(); F: both
# walks follow the return address through the flags
if _rs.RA_HOME and __import__('offsetmatch').OM_RA_HOME:
    XFAIL -= {'AUD20B_ret_slot_skip_unread_cmpxchg', 'AUD20B_ret_slot_skip_unread_part'}
if _rs.RA_FLAGS_ON and _rs.RA_HOME:
    XFAIL.discard('AUD20B_ret_flags_call')
# (unit rs15, X) x87_equality (GUI_SaveVidOptions 0x45d060, not counted: partial): its block ends at a jnp whose taken
# path the end check now reads (before, only the line after it, whose fld writes the data pointer), and a reader of
# the data pointer there sees the one the two orders leave: rejected by block_cells_why (BLOCK_CELLS, RET_CELLS; with
# either off, safe as before; with RELOCSAFE_NO_CELL_READS=1 rejected as well, no longer an expected failure)
if _rs.BLOCK_CELLS and _rs.RET_CELLS:
    EXPECT['x87_equality'] = (False, 'the fdp differs at the end of the block')
    XFAIL.discard('x87_equality')
# (unit rs15, the switch matrix: each expectation as the rules give it under each switch)
_om15 = __import__('offsetmatch')
# the integrator's ruling 6: RS14_rs_ret_esp_unread_and rests on RET_UNREAD (decision 188) only with the return
# address's tracking on in both walks (with RELOCSAFE_NO_RA_HOME=1 or OFFSETMATCH_NO_RA_HOME=1 every return is taken
# home, as before: rs14_rs_cases); RS5_live_import_thunk: with OFFSETMATCH_TAIL_LOST=1 the thunk's tail jump loses
# esp, so offsetmatch's walk, which RET_ESP asks where the frame walk lost esp past the thunk, gives G no pop: G's return
# not known, refused (RET_ESP on since decision 188)
if _om15.OM_TAIL_LOST and _rs.RET_ESP and _rs.RA_HOME and _om15.OM_RA_HOME:
    EXPECT['RS5_live_import_thunk'] = (False, "its callee's return is not known")
    XFAIL.discard('RS5_live_import_thunk')
# S (place()) makes AUD6_string_store_local's G (`push ecx; mov edi, esp; mov ecx, 1; rep stosd; pop ecx; ret`) write
# its saved ecx's slot, so G does not preserve ecx: with RELOCSAFE_NO_DEAD_LEFT=1 or RELOCSAFE_NO_MARK_READ_LIVE=1 the
# check refuses the renamed ecx at the call for that (before, G's string store reached frame objects only); with
# RELOCSAFE_NO_TAINT_LOADS=1 likewise (the load of the slot not tainted by the mark)
if _rs.STR_PLACE and not (_rs.DEAD_LEFT and _rs.MARK_READ_LIVE and _rs.TAINT_LOADS):
    EXPECT['AUD6_string_store_local'] = (False, "orig's ecx")
# the one table: R8_xrstor_param's G has an instruction with no row, which offsetmatch's walk now refuses too, so with
# the argument cells' refusal off (RELOCSAFE_NO_DEAD_FAILED=1, RELOCSAFE_NO_DEAD_LEFT=1, RELOCSAFE_NO_FAILED_CELLS=1)
# the pair is refused for G's return not known, before the renamed register
if not (_rs.DEAD_LEFT and _rs.DEAD_FAILED and _rs.FAILED_CELLS) and _om15.OM_TABLE_ROWS and _rs.RA_HOME \
        and _om15.OM_RA_HOME:
    EXPECT['RS6_cells_unknown_code'] = (False, "its callee's return is not known")
# (_acc_ra, aud20b's note: a read with esp lost may reach the slot RA_SLOT keeps) with RELOCSAFE_ESP_ASSUMED=1
# A8B_esp_pushed_while_lost's G pops at an esp its walk lost (`push esp; pop eax` past a join of two depths), a read
# that may be the return address's: G's return not known, refused for that
if not _rs.ESP_SCOPE and _rs.RA_HOME:
    EXPECT['A8B_esp_pushed_while_lost'] = (False, "its callee's return is not known")
# (unit rs15, the surviving mutants of the audit aud20b's runner: the x87 status word across a call) RS15_callee_fsw_partial:
# AUD19B_callee_fsw's F with `fnstsw ax; mov [0x600010], eax` after the call, G `test eax, eax; je L; fldz; ftst; fstp
# st(0); L: ret`: G writes the condition codes on one path only, so what F reads after it depends on what the two orders
# left: refused (a callee's result keeps its input, X87: rmut_aud20b's #22, a callee that writes the status word taken
# to kill it). RS15_fsw_after_jmp: the compare block ends at `jmp L` (L the next line), and L's `call G; fnstsw ax`
# (G `ret`, passing them through) reads what the two orders left: the end check follows the direct call (FSW_KILLS:
# only a call the check cannot read kills them; rmut_aud20b's #23, every call): refused
for _n, _tail, _gc in (
        ('RS15_callee_fsw_partial', [('call G (FUNCTION)', 0x800), ('fnstsw ax', 'dfe0'),
                                     ('mov dword ptr [0x600010], eax', 'a310006000'), ('ret', 'c3')],
         [(0, '85c0'), (2, '7406'), (4, 'd9ee'), (6, 'd9e4'), (8, 'ddd8'), (10, 'c3')]),
        ('RS15_fsw_after_jmp', [('jmp L', 'eb00'), ('call G (FUNCTION)', 0x800), ('fnstsw ax', 'dfe0'),
                                ('mov dword ptr [0x600010], eax', 'a310006000'), ('ret', 'c3')], [(0, 'c3')])):
    CASES[_n] = _cs(_a16_calls(_A19_LD + _A19_CMP + _A19_ST + _tail),
                    _a16_calls(_A19_LD + _A19_CMP[::-1] + _A19_ST + _tail))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = set()
    EXPECT[_n] = (False, 'status word')
    CASE_SWITCHES[_n] = {'RET_FSW': False, 'RET_FIP': False}  # (their own rules: not the ret's reads)
if not _rs.RA_HOME:  # (the controls that the return address's tracking refuses)
    XFAIL.update(('AUD20B_str_ret_slot_skip_control', 'AUD20B_ret_slot_skip_unread_xchg_control'))
if not _rs.RA_HOME or not __import__('offsetmatch').OM_RA_HOME:  # (the unread callee's: offsetmatch's verdict)
    XFAIL.add('AUD20B_ret_slot_skip_unread_xchg_control')


def _aud20b_pair(orig, ours, code, ret_live, sections):
    """(the audit aud20b) relocsafe.check on two stand-in images (_OmImg: every byte readable, the sections given, reads
    bound to the image as offsetmatch.Image's are), so relocsafe's fallbacks to offsetmatch's walk read a switch table
    the way they do on the real images (relocsafe._om_image's stand-in for a bare read has no section(), so run()'s
    cases never reach offsetmatch's table walk). orig, ours: [(text, hex)] at 0x401000 and 0x501000; code: {address:
    hex} per side."""
    from reccmp.compare.asm import fixes as fx
    from reccmp.compare.pinned_sequences import SequenceMatcherWithPins
    import relocsafe
    case = _cs(orig, ours)
    o, r = [t for _, t, _ in case[0]], [t for _, t, _ in case[1]]
    codes = SequenceMatcherWithPins(o, r, []).get_opcodes()
    reads = []
    for n, side in enumerate(case):
        img = _OmImg({**{a: h for a, _, h in side}, **code[n]}, sections)
        img.iat, img.funcs = None, None
        reads.append(img.read)
    return (fx.find_effective_match(codes, o, r), bool(fx.relocate_instructions(codes, o, r))), \
        relocsafe.check(codes, [(a, t) for a, t, _ in case[0]], [(a, t) for a, t, _ in case[1]], *reads,
                        ret_live=frozenset(ret_live))


def aud20b_cases():
    """(the audit aud20b) The walks' own verdicts, as rs14_ra_cases reads them (G at 0x401100 alone).
    S: AUD20B_rs_str_lods_stos, G `mov esi, esp; mov edi, esp; lodsd; add eax, 3; stosd; ret`: finfo(G).ret_home false
    (now true; AUD20B_om_str_lods_stos: offsetmatch's walk sees the lodsd's read: false, passes);
    AUD20B_rs_str_stos_arg and AUD20B_om_str_stos_arg, G `mov edi, esp; mov eax, dword ptr [esp + 4]; stosd; ret` (its
    argument over its return address: it returns to its argument): both walks take G home;
    AUD20B_rs_str_movs_arg and AUD20B_om_str_movs_arg, G `lea esi, [esp + 4]; mov edi, esp; movsd; ret`: the same.
    W (offsetmatch): AUD20B_om_ret_slot_cmpxchg, _cmpxchg8b, _rol, _seta, _movq, _ss_mov and AUD20B_om_call_ss (`call
    dword ptr ss:[esp]; ret`, ruling B's call with a segment override): returns_home true (relocsafe's frame walk
    refuses each, or fails); the control AUD20B_om_ret_slot_sete_control (sete: capstone's write access): false.
    P (offsetmatch): AUD20B_om_ret_part_mov, G `pop eax; mov bl, al; push ebx; ret`, and AUD20B_om_ret_part_xchg, G `pop
    eax; xchg ah, al; push eax; ret`: returns_home true (relocsafe's walk refuses both); the control
    AUD20B_om_ret_part_control, `mov ebx, eax`: true.
    T (finfo's fallbacks): where finfo's walk followed a switch table (FrameInfo.tables) it takes offsetmatch's
    returns_home for the whole function, even where its own walk found the slot written (ra_bad): AUD20B_rs_table_ra_bad,
    G `cmp eax, 1; ja D; jmp [eax*4 + T]; ret; rol dword ptr [esp], 1; ret; D: ret`: finfo(G).ret_home true (W: its
    walk misses the rol; a walk that misses any write relocsafe's sees would do the same); its control with `add dword
    ptr [esp], 3` (which both see): false. RET_ESP's fallback is kept off ra_bad, but not off another exit whose slot the
    walk found written (no ra_bad: exit_home false): AUD20B_rs_ret_esp_other_exit, G `test ecx, ecx; je B; call H; ret;
    B: seta byte ptr [esp]; ret`, H `pushfd; popfd; ret` (finfo has no pop of H, offsetmatch's walk 0): ret_home true;
    its control with `mov byte ptr [esp], 0x10` at B (offsetmatch sees it): false. AUD20B_ret_slot_skip_table: the pair
    of AUD20B_ret_slot_skip_unread_cmpxchg through G `cmp edx, 1; ja D; jmp [edx*4 + T]; ret; mov eax, dword ptr
    [esp]; lea ecx, [eax + 3]; cmpxchg dword ptr [esp], ecx; ret; D: ret` (T in .rdata; _aud20b_pair): safe; the CPU
    with edx 1: orig eax 0x700005, ecx 0x700009, ours 0x700006, 0x700008; its control with `nop` for the case's three
    lines: safe, as it should be.
    E: AUD20B_rs_es_ret_slot, G `mov dword ptr es:[esp], 0; ret`: finfo(G).ret_home false (now true)."""
    import offsetmatch as om
    import relocsafe as rs

    def g_home(h, extra=None):
        img = _OmImg({0x401100: h, **(extra or {})})
        return rs.finfo(img.read, 0x401100).ret_home, om.returns_home(img, 0x401100)
    lods = '89e6' + '89e7' + 'ad' + '83c003' + 'ab' + 'c3'
    stos = '89e7' + '8b442404' + 'ab' + 'c3'
    movs = '8d742404' + '89e7' + 'a5' + 'c3'

    def tbl(case1, at=0x401100, t=0x402000, reg='f8', idx='85'):
        c0 = at + 12
        body = 'c3' + case1 + 'c3'
        dflt = c0 + len(body) // 2
        h = '83' + reg + '01' + '77' + f'{dflt - (at + 5):02x}' + 'ff24' + idx + t.to_bytes(4, 'little').hex() + body + 'c3'
        return h, c0.to_bytes(4, 'little').hex() + (c0 + 1).to_bytes(4, 'little').hex()

    def ret_esp(b):  # G at 0x401100, H at 0x401200
        g = '85c9' + '7406' + 'e8' + ((0x401200 - 0x401109) & 0xffffffff).to_bytes(4, 'little').hex() + 'c3' + b + 'c3'
        return g_home(g, {0x401200: '9c9dc3'})[0]
    skip = lambda a, b: _a16_calls([('call G (FUNCTION)', 0x800), a, b, ('ret', 'c3')])
    secs = [(".text", 0x401000, 0x402000, 0x60000020), (".rdata", 0x402000, 0x403000, 0x40000040),
            (".text", 0x501000, 0x502000, 0x60000020), (".rdata", 0x502000, 0x503000, 0x40000040),
            (".data", 0x600000, 0x700000, 0xC0000040)]

    def skip_table(case1):
        code = []
        for base in (0x401000, 0x501000):
            h, t = tbl(case1, base + 0x800, base + 0x1000, 'fa', '95')
            code.append({base + 0x800: h, base + 0x1000: t})
        (eff, moved), v = _aud20b_pair(skip(_A19_LA, _A19_LC), skip(_A19_LC, _A19_LA), code, {'eax', 'ecx'}, secs)
        return eff and moved and v.safe
    cases = [
        ('AUD20B_rs_str_lods_stos', lambda: not g_home(lods)[0], rs.STR_PLACE and rs.RA_HOME,
         'G `mov esi, esp; mov edi, esp; lodsd; add eax, 3; stosd; ret`: finfo(G).ret_home false (now true)'),
        ('AUD20B_om_str_lods_stos', lambda: not g_home(lods)[1], om.OM_RA_HOME and rs.STR_PLACE,
         'the same: offsetmatch.returns_home(G) false (its walk sees the lodsd read the slot)'),
        ('AUD20B_rs_str_stos_arg', lambda: not g_home(stos)[0], rs.STR_PLACE and rs.RA_HOME,
         'G `mov edi, esp; mov eax, dword ptr [esp + 4]; stosd; ret`: finfo(G).ret_home false (now true)'),
        ('AUD20B_om_str_stos_arg', lambda: not g_home(stos)[1], om.OM_RA_HOME and rs.STR_PLACE,
         'the same: offsetmatch.returns_home(G) false (now true)'),
        ('AUD20B_rs_str_movs_arg', lambda: not g_home(movs)[0], rs.STR_PLACE and rs.RA_HOME,
         'G `lea esi, [esp + 4]; mov edi, esp; movsd; ret`: finfo(G).ret_home false (now true)'),
        ('AUD20B_om_str_movs_arg', lambda: not g_home(movs)[1], om.OM_RA_HOME and rs.STR_PLACE,
         'the same: offsetmatch.returns_home(G) false (now true)'),
    ]
    for name, h, what in (('cmpxchg', '8b0424' + '8d4803' + '0fb10c24', 'mov eax, [esp]; lea ecx, [eax + 3]; cmpxchg '
                                                                        'dword ptr [esp], ecx'),
                          ('cmpxchg8b', '31c0' + '31d2' + '0fc70c24', 'xor eax, eax; xor edx, edx; cmpxchg8b qword ptr '
                                                                      '[esp]'),
                          ('rol', 'd10424', 'rol dword ptr [esp], 1'), ('seta', '0f970424', 'seta byte ptr [esp]'),
                          ('movq', '660fd60424', 'movq qword ptr [esp], xmm0'),
                          ('ss_mov', '36c7042400000000', 'mov dword ptr ss:[esp], 0')):
        cases.append((f'AUD20B_om_ret_slot_{name}', lambda h=h: not g_home(h + 'c3')[1], om.OM_RA_HOME,
                      f'G `{what}; ret`: offsetmatch.returns_home(G) false (now true)'))
    cases += [
        ('AUD20B_om_ret_part_mov', lambda: not g_home('58' + '88c3' + '53' + 'c3')[1], om.OM_RA_HOME,
         'G `pop eax; mov bl, al; push ebx; ret` (P: a part taken for the whole): offsetmatch.returns_home(G) false '
         '(now true)'),
        ('AUD20B_om_ret_part_xchg', lambda: not g_home('58' + '86c4' + '50' + 'c3')[1], om.OM_RA_HOME,
         'G `pop eax; xchg ah, al; push eax; ret` (P): offsetmatch.returns_home(G) false (now true)'),
        ('AUD20B_om_ret_part_control', lambda: g_home('58' + '89c3' + '53' + 'c3')[1], True,
         'G `pop eax; mov ebx, eax; push ebx; ret`: offsetmatch.returns_home(G) true'),
        ('AUD20B_om_call_ss', lambda: not g_home('36ff1424' + 'c3')[1], om.OM_RA_HOME,
         'G `call dword ptr ss:[esp]; ret`: offsetmatch.returns_home(G) false (now true; ruling B\'s call)'),
        ('AUD20B_om_ret_slot_sete_control', lambda: not g_home('0f940424' + 'c3')[1], om.OM_RA_HOME,
         'G `sete byte ptr [esp]; ret`: offsetmatch.returns_home(G) false'),
        ('AUD20B_rs_table_ra_bad', lambda: not g_home(*((lambda h, t: (h, {0x402000: t}))(*tbl('d10424'))))[0],
         rs.RA_HOME,
         'G `cmp eax, 1; ja D; jmp [eax*4 + T]; ret; rol dword ptr [esp], 1; ret; D: ret`: finfo(G).ret_home false '
         '(now true: the table fallback takes offsetmatch\'s walk, which misses the rol, over its own ra_bad)'),
        ('AUD20B_rs_table_ra_bad_control',
         lambda: not g_home(*((lambda h, t: (h, {0x402000: t}))(*tbl('83042403'))))[0], rs.RA_HOME,
         'the same with `add dword ptr [esp], 3` (both walks see it): finfo(G).ret_home false'),
        ('AUD20B_rs_ret_esp_other_exit', lambda: not ret_esp('0f970424'),
         rs.RA_HOME,
         'G `test ecx, ecx; je B; call H; ret; B: seta byte ptr [esp]; ret`, H `pushfd; popfd; ret`: finfo(G).ret_home '
         'false (now true: RET_ESP\'s fallback over B\'s exit, whose slot the walk found written)'),
        ('AUD20B_rs_ret_esp_other_exit_control', lambda: not ret_esp('c6042410'), rs.RA_HOME,
         'the same with `mov byte ptr [esp], 0x10` at B (offsetmatch\'s walk sees it): finfo(G).ret_home false'),
        ('AUD20B_ret_slot_skip_table', lambda: not skip_table('8b0424' + '8d4803' + '0fb10c24'),
         rs.RA_HOME,
         'AUD19B_ret_slot_skip\'s pair, G `cmp edx, 1; ja D; jmp [edx*4 + T]; ret; mov eax, [esp]; lea ecx, [eax + 3]; '
         'cmpxchg [esp], ecx; ret; D: ret`: rejected (now safe; the CPU with edx 1 differs)'),
        ('AUD20B_ret_slot_skip_table_control', lambda: skip_table('90'), True,
         'the same with `nop` for the case\'s three lines: safe'),
        # (pins: rs14's mutants 12 and 24 (rmut_rs14.py) survived under decision 188's defaults, RS14_rs_caller_home's
        # and RS14_rs_cycle_home's `add dword ptr [esp], 3` being seen by offsetmatch's walk as well, which RET_ESP's
        # fallback asks for the ret after a callee whose pop is not known; a rol only relocsafe's walk sees)
        ('AUD20B_pin_caller_home_rol',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3', 0x401100: 'd10424' + 'c3'}).read, 0x401000),
         rs.RA_HOME, 'F `call G; ret`, G `rol dword ptr [esp], 1; ret`: F\'s return not known (its callee\'s is not)'),
        ('AUD20B_pin_cycle_home_rol',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3',
                                          0x401100: '85c9' + '7406' + 'e8f7feffff' + 'c3' + 'd10424' + 'c3'}).read,
                                  0x401000), rs.RA_HOME,
         'G `call K; ret`, K `test ecx, ecx; je L; call G; ret; L: rol dword ptr [esp], 1; ret` (one cycle): G\'s return '
         'not known (ret_known asks every member)'),
        # K (offsetmatch): across a direct callee its walk takes ebx, esi, edi and ebp for kept (the convention; only
        # eax, ecx and edx get a value from what the callee is handed), where relocsafe's walk reads the callee's code
        # (ra_handed, its preserved registers). AUD20B_om_callee_saved_ra, G `mov ebx, dword ptr [esp]; call H; mov
        # dword ptr [esp], ebx; ret`, H `add ebx, 3; ret` (G returns 3 past its return address): returns_home true.
        # The pair through it (with relocsafe's walk failing, `pushfd; popfd`) is refused by DEAD_LEFT
        # (failed_arg_cells: H's result stored in G's slot), so it stands at this level only.
        ('AUD20B_om_callee_saved_ra',
         lambda: not g_home('8b1c24' + 'e8f8000000' + '891c24' + 'c3', {0x401200: '83c303' + 'c3'})[1],
         om.OM_RA_HOME and om.OM_CALLEE_KEPT, 'G `mov ebx, [esp]; call H; mov [esp], ebx; ret`, H `add ebx, 3; ret`: '
         'offsetmatch.returns_home(G) false (now true)'),
        ('AUD20B_om_callee_saved_ra_control',
         lambda: g_home('8b1c24' + 'e8f8000000' + '891c24' + 'c3', {0x401200: '53' + '83c303' + '5b' + 'c3'})[1], True,
         'the same with H `push ebx; add ebx, 3; pop ebx; ret`: offsetmatch.returns_home(G) true'),
        # (pins: the audit's mutants of unit rs14's code (build/scratch/aud20b/py/rmut_aud20b.py in its workspace)
        # that no case caught: each of these fails under the mutant named)
        ('AUD20B_pin_rs_join_reg', lambda: not g_home('85c9' + '7403' + '8b0424' + 'ffd0' + 'c3')[0], rs.RA_HOME,
         'G `test ecx, ecx; je L; mov eax, [esp]; L: call eax; ret`: not home (_frame_merge\'s RAD)'),
        ('AUD20B_pin_rs_copy_read', lambda: not g_home('89e1' + '0301' + 'ffd0' + 'c3')[0], rs.RA_HOME,
         'G `mov ecx, esp; add eax, dword ptr [ecx]; call eax; ret`: not home (_acc_ra through a copy of esp)'),
        ('AUD20B_pin_rs_xmm', lambda: not g_home('8b0424' + '660f6ec0' + '660f7ec1' + 'ffd1' + 'c3')[0], rs.RA_HOME,
         'G `mov eax, [esp]; movd xmm0, eax; movd ecx, xmm0; call ecx; ret`: not home (in an xmm register)'),
        ('AUD20B_pin_rs_x87', lambda: not g_home('db0424' + 'db1b' + 'ff13' + 'c3')[0], rs.RA_HOME,
         'G `fild dword ptr [esp]; fistp dword ptr [ebx]; call dword ptr [ebx]; ret`: not home (in an x87 register)'),
        ('AUD20B_pin_rs_push_mem', lambda: not g_home('ff3424' + '58' + 'ffd0' + 'c3')[0], rs.RA_HOME,
         'G `push dword ptr [esp]; pop eax; call eax; ret`: not home (a push of its slot: its copy)'),
        ('AUD20B_pin_rs_push_part', lambda: not g_home('ff742401' + '58' + '890424' + 'c3')[0], rs.RA_HOME,
         'G `push dword ptr [esp + 1]; pop eax; mov dword ptr [esp], eax; ret`: not home (a part: RAD, not RA)'),
        ('AUD20B_pin_rs_exact_copy', lambda: g_home('8b0424' + '890424' + 'c3')[0], True,
         'G `mov eax, dword ptr [esp]; mov dword ptr [esp], eax; ret`: home (an exact copy stored back)'),
        ('AUD20B_pin_rs_zero', lambda: g_home('8b0424' + '31c0' + 'ffd0' + 'c3')[0], True,
         'G `mov eax, dword ptr [esp]; xor eax, eax; call eax; ret`: home (the zero idiom reads nothing)'),
        ('AUD20B_pin_rs_frame_copy', lambda: g_home('51' + '8b442404' + '890424' + '59' + 'c3')[0], True,
         'G `push ecx; mov eax, [esp + 4]; mov [esp], eax; pop ecx; ret`: home (a copy in a frame slot followed)'),
        ('AUD20B_pin_rs_handed',
         lambda: not g_home('8b0424' + 'e8f8000000' + 'ffd1' + 'c3', {0x401200: '89c1' + 'c3'})[0], rs.RA_HOME,
         'G `mov eax, [esp]; call H; call ecx; ret`, H `mov ecx, eax; ret`: not home (a callee handed it hands it back)'),
        ('AUD20B_pin_rs_callee_args',
         lambda: not g_home('e8fb000000' + 'c3', {0x401200: '8344240403' + 'c3'})[0], rs.RA_HOME,
         'G `call H; ret`, H `add dword ptr [esp + 4], 3; ret` (its argument G\'s return address): not home'),
        ('AUD20B_pin_om_xmm', lambda: not g_home('8b0424' + '660f6ec0' + '660f7ec1' + 'ffd1' + 'c3')[1], om.OM_RA_HOME,
         'G `mov eax, [esp]; movd xmm0, eax; movd ecx, xmm0; call ecx; ret`: offsetmatch.returns_home(G) false'),
        ('AUD20B_pin_om_lea', lambda: not g_home('8b0424' + '8d4803' + 'ffd1' + 'c3')[1], om.OM_RA_HOME,
         'G `mov eax, [esp]; lea ecx, [eax + 3]; call ecx; ret`: offsetmatch.returns_home(G) false'),
        ('AUD20B_rs_es_ret_slot', lambda: not g_home('26c7042400000000' + 'c3')[0], rs.RA_HOME,
         'G `mov dword ptr es:[esp], 0; ret`: finfo(G).ret_home false (now true: decode\'s "any", objects only)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


def rs15_cases():
    """(unit rs15, 2027-01-01) Pins for the rules that closed the audit aud20b's holes (G at 0x401100 alone, as
    aud20b_cases reads them; each fails on the code without its rule).
    T (finfo's fallbacks settle only what the frame walk could not judge): RS15_T_table_join, G `cmp eax, 1; ja D; jmp
    [eax*4 + T]; ret; test edx, edx; je C; mov eax, [esp]; jmp E; C: mov eax, esp; E: ret; D: ret` (a join of the return
    address with a frame address on a path the guard lets through, which offsetmatch's walk does not flag): finfo(G)
    .ret_home false (with RELOCSAFE_NO_OM_UNJUDGED=1 offsetmatch's verdict, true). RS15_T_table_unreached: the ruling's
    other half, G's table read past its guard's extent (jump_table reads a third entry the guard `cmp eax, 1` excludes,
    whose code writes the slot): true, offsetmatch's walk never reaching that code.
    S (place(): a repeated string instruction from its start up, ecx's count where the walk knows it): RS15_str_rep_count,
    G `push esi; push edi; sub esp, 0x10; mov edi, esp; mov ecx, 4; xor eax, eax; rep stosd; add esp, 0x10; pop edi; pop
    esi; ret`: home, esi and edi kept; RS15_str_rep_nocount, the same with `mov ecx, dword ptr [esp + 0x1c]`: not home
    (the run may reach the slot); RS15_str_rep_std, the count known but `std` before (cld after): not home (DF not known
    clear: anywhere); RS15_str_one_std: a single stosd at [esp - 8] after std: home (one element is at its register).
    The om_ forms: offsetmatch.returns_home the same.
    F (the flags): RS15_om_flags_call, G `pushfd; popfd; mov eax, [esp]; xor ebx, ebx; mov ecx, 32; L: shl eax, 1; adc
    ebx, ebx; dec ecx; jne L; call ebx; ret`: offsetmatch.returns_home(G) false; RS15_rs_flags_pushfd and
    RS15_om_flags_pushfd, G `mov eax, [esp]; cmp eax, 0x401000; pushfd; pop ebx; call ebx; ret`: not home in both walks;
    RS15_flags_defined_control, G `mov eax, [esp]; cmp eax, 0x401000; xor ebx, ebx; add ebx, 1; adc ebx, 0; call ebx;
    ret` (`add` defines all five flags from no value of it first): home in both.
    K: RS15_om_ptr_convention, G `mov ebx, [esp]; call dword ptr [0x403000]; mov [esp], ebx; ret` (a call through a
    pointer keeps ebx by the convention, the accepted assumption): offsetmatch.returns_home(G) true.
    The one table (an instruction with no row refuses in both walks): RS15_om_no_row, G `popcnt eax, ecx; ret`:
    offsetmatch.callee_pop_balanced(G) None (before, 0); RS15_gs_refused, decode of `mov eax, dword ptr gs:[0]`: unknown
    flow; RS15_es_flat, decode of `mov eax, dword ptr es:[esp + 4]`: a pointer access through esp (E: flat).
    X: RS15_x87_jcc_end, Side.dead_after at a block's last line, a jcc whose fall kills and whose target reads: not
    dead (before, the fall alone).
    The table's implicit accesses: RS15_leave_ra, G `push dword ptr [esp]; mov ebp, esp; leave; call ebp; ret`: not
    home in both walks (leave's load of [ebp] on its row; before, a call through the return address both took for a
    call through a pointer); RS15_leave_ra_control, an MSVC epilogue reading [ebp + 4]: home.
    K's question inside offsetmatch's walk (_CPB_ACTIVE, _CPB_CACHE): RS15_om_reentry, AUD18B_om_cycle_unconfirmed's
    cycle with `mov ebx, esp` first in K: every member none in every order of asking, with OFFSETMATCH_ESP_ASSUMED=1
    too (before the guards, F 4 there: a walk nested in the component's answered K and F alone)."""
    import offsetmatch as om
    import relocsafe as rs

    def g_home(h, extra=None):
        img = _OmImg({0x401100: h, **(extra or {})})
        return rs.finfo(img.read, 0x401100).ret_home, om.returns_home(img, 0x401100)

    def tbl(case1, entries=2, at=0x401100, t=0x402000):
        c0 = at + 12
        body = 'c3' + case1 + 'c3'
        dflt = c0 + len(body) // 2
        h = '83f801' + '77' + f'{dflt - (at + 5):02x}' + 'ff2485' + t.to_bytes(4, 'little').hex() + body + 'c3'
        ents = [c0, c0 + 1] + [c0 + 1] * (entries - 2)
        return h, ''.join(e.to_bytes(4, 'little').hex() for e in ents)
    join = '85d2' + '7405' + '8b0424' + 'eb02' + '89e0'  # (test edx, edx; je C; mov eax, [esp]; jmp E; C: mov eax, esp)

    def table_home(case1, tail=''):
        h, t = tbl(case1)
        return g_home(h + tail, {0x402000: t})[0]
    # RS15_T_table_unreached: a third table entry (past the guard) pointing at code after D that writes the slot
    h2, t2 = tbl('90')
    extra_at = 0x401100 + len(h2) // 2
    t2 = t2 + extra_at.to_bytes(4, 'little').hex()
    rep = lambda cnt, pre='', post='': '56' + '57' + '83ec10' + '89e7' + cnt + '31c0' + pre + 'f3ab' + post + \
        '83c410' + '5f' + '5e' + 'c3'
    cnt4, cnt_mem = 'b904000000', '8b4c241c'
    one_std = '89e7' + '83ef08' + 'fd' + 'ab' + 'fc' + 'c3'
    flags_call = '9c9d' + '8b0424' + '31db' + 'b920000000' + 'd1e0' + '11db' + '49' + '75f9' + 'ffd3' + 'c3'
    pushfd = '8b0424' + '3d00104000' + '9c' + '5b' + 'ffd3' + 'c3'
    defined = '8b0424' + '3d00104000' + '31db' + '83c301' + '83d300' + 'ffd3' + 'c3'

    def x87_jcc_end():
        rows = [(0x401000, 'fld1', 'd9e8'), (0x401002, 'fcom st(1)', 'd8d1'), (0x401004, 'jne 0x40100a', '7504'),
                (0x401006, 'fcomp st(1)', 'd8d9'), (0x401008, 'fnop', 'd9d0'), (0x40100a, 'fnstsw ax', 'dfe0'),
                (0x40100c, 'ret', 'c3')]
        m = {a: bytes.fromhex(b) for a, _, b in rows}
        side = rs.Side([(a, t) for a, t, _ in rows], _rd(lambda a, n, m=m: (m[a] + bytes(16))[:n]))
        return not side.dead_after(2, lambda ins: rs.FSW_READS(ins, side), rs.FSW_KILLS)
    dec = lambda h: rs.decode(0x401100, None, _OmImg({0x401100: h}).read)

    def reentry():
        # K `mov ebx, esp; push [esp]; call G; ret 4`, G `test ecx, ecx; je L; dec ecx; call F; L: ret`, F `push [esp];
        # call K; ret 4` (AUD18B_om_cycle_unconfirmed's cycle, ebx a copy of esp across K's call, so K asks the callee's
        # walk), under OFFSETMATCH_ESP_ASSUMED=1 too: every order of asking gives every member none
        call = lambda at, to: 'e8' + ((to - (at + 5)) & 0xFFFFFFFF).to_bytes(4, 'little').hex()
        c = {0x401000: '8bdc' + 'ff3424' + call(0x401005, 0x401100) + 'c20400',
             0x401100: '85c9' + '7406' + '49' + call(0x401105, 0x401200) + 'c3',
             0x401200: 'ff3424' + call(0x401203, 0x401000) + 'c20400'}
        was, res = om.OM_ESP_ASSUMED, []
        try:
            for assumed in (False, True):
                om.OM_ESP_ASSUMED = assumed
                for order in ((0x401200,), (0x401000, 0x401200), (0x401100, 0x401200), (0x401100, 0x401000)):
                    img = _OmImg(c)
                    res += [om.callee_pop_balanced(img, a) for a in order]
        finally:
            om.OM_ESP_ASSUMED = was
        return res == [None] * len(res)
    leave_ra = 'ff3424' + '89e5' + 'c9' + 'ffd5' + 'c3'
    rs_home = lambda h: g_home(h)[0]
    # (unit rs15) The surviving mutants with no pin, each with why. rmut_aud20b's #15 (RA_SLOT kept over a push with esp
    # lost): equivalent under the defaults: a push with esp lost and RA_SLOT set follows either a call through a pointer,
    # whose ESP_OPAQUE intervals start at or below the entry esp (the walk refuses esp above it first: `add esp, 4; call
    # [p]` fails the walk), so the clause keeps the mark anyway, or a direct callee with no pop, past which the ret is
    # not home (esp lost, RET_UNREAD) whatever the mark says. #21 (call_sw without the x87 lines run): equivalent: the
    # pair check refuses an x87 line moved across a call (a call reads the x87 cells, `register fdp/fip/fpst/fsw`), so
    # both orders run the same x87 lines before each call. #24 (FSW_KILLS takes a ret): equivalent: dead_from asks reads
    # before kills and a ret reads the condition codes (RET_FSW); with RELOCSAFE_NO_RET_FSW=1 a ret has no successors,
    # so its path ends there either way. #25, #26 (offsetmatch's capstone store rules) and #5, #6, #28-#30, #32: code the
    # table and place() replaced, ported as rmut_rs15's #32, #33, #7, #4, #34-#38 (caught). rmut_rs14's #16, #23, #30,
    # #32-#35, #38, #40-#42: likewise ported (rmut_rs15's #47, #48, #39-#45, #34; caught); its #2, #6, #15, #18-#22,
    # #26, #39 as unit rs14 and the audit aud20b explained them. rmut_rs15's own: #6 (ECX_COUNT kept across a call):
    # equivalent: the call rule drops every key of regs but the registers the callee preserves, the count's with them;
    # #9 (gs: flat): equivalent: decode's catch-all (a segment other than es, cs, ds, ss and fs) refuses gs: too; #23
    # (a part of a register taken for a whole copy in offsetmatch): equivalent: the part's name (`bl`) is a key no rule
    # reads (the copies and values are keyed by the 32-bit register, whose own entry the part's write drops); #15
    # (pushfd's slot without the flags' value) and #26 (K asking a member of the walk's own component): no case found
    # (the pushfd shapes tried are refused or home alike with and without it; relocsafe's finfo of a member of the
    # walk's own call cycle gave no preserved register in the shapes tried, so asking it gives the same as not); #46
    # (`mov esp, ebp`'s copy taken into esp, the crash that ccc3af49 fixed): the crash came from a function of the image
    # (progress.py's run), not reproduced in small code; #51 (_esp_step's refusal of a row writing a part of esp):
    # equivalent on every form tried: capstone names the part too, so its own test refuses first. The older runners'
    # mutants on code unit rs15 rewrote (rmut_aud14b's #14 = rmut_rs8's #27, rmut_rs2's #33, rmut_rs9's #9): ported as
    # rmut_rs15's #53-#55 (caught); those the table's refusals mask (rmut_port11's #7 and #8, rmut_rs9's #10,
    # rmut_rs13's #10): RS15_pin_*_rows_off run their cases with the refusals off.
    # (the pins for the surviving mutants: rmut_aud20b's and rmut_rs14's numbers) two calls through a pointer on one
    # path, whose pops _infer_esp does not find (RS9_fw_two_indirect's shape: esp lost between them, the mark's
    # intervals, RA_SLOT), the other path at a known depth
    two = lambda mid: '56' + '85c0' + f'{0x74:02x}{len(bytes.fromhex("ff5608" + mid + "8bce8bd6ff560c")):02x}' + \
        'ff5608' + mid + '8bce' + '8bd6' + 'ff560c' + '5e' + 'c20400'
    pre = lambda first: '56' + '85c0' + f'74{len(bytes.fromhex(first + "ff56088bce8bd6ff560c")):02x}' + first + \
        'ff5608' + '8bce' + '8bd6' + 'ff560c' + '5e' + 'c20400'
    rs_only = '8b0424' + '01e0' + 'c3'  # (`mov eax, [esp]; add eax, esp; ret`: relocsafe refuses it, offsetmatch not)
    seh_reg = '6800184000' + '64ff3500000000' + 'b8fcffffff' + '64896004' + '31d2' + 'f7f2' + '8b0c24' + 'b8fcffffff' \
        + '64894804' + '83c408' + 'c3'  # (RS9_om_seh_reg's G)
    data = {0x403000: '00104000'}
    handed_flags = lambda adc: 'ff3424' + 'e8f8000000' + '59' + 'b800000000' + adc + 'a300304000' + 'c3'

    def _with_om(**sw):
        def run(f):
            old = {k: getattr(om, k) for k in sw}
            for k, v in sw.items():
                setattr(om, k, v)
            try:
                return f()
            finally:
                for k, v in old.items():
                    setattr(om, k, v)
        return run

    def esp_row(pw):
        class Row:
            pass
        r = Row()
        r.pw = frozenset(pw)
        return om._esp_step(om.decode_detail(_OmImg({0x401000: '90' + 'c3'}), 0x401000), frozenset((4,)), 8, r)

    def rows_off(f):
        return _with_om(OM_TABLE_ROWS=False, OM_RA_HOME=False)(f)

    def guard_active():
        img = _OmImg({0x401100: 'c3'})
        om._CPB_ACTIVE.add((img, 0x401100))
        try:
            return om.callee_pop_balanced(img, 0x401100), (img, 0x401100) in om._CPB_CACHE
        finally:
            om._CPB_ACTIVE.discard((img, 0x401100))

    def guard_tarjan():
        img = _OmImg({0x401000: 'e8fb000000' + 'c3', 0x401100: 'c3'})
        om._CPB_ACTIVE.add((img, 0x401100))
        try:
            return om.callee_pop_balanced(img, 0x401000), (img, 0x401100) in om._CPB_CACHE
        finally:
            om._CPB_ACTIVE.discard((img, 0x401100))
    cases = [
        ('RS15_pin_join_slot', lambda: not rs_home('85c9' + '7404' + '6a00' + 'eb03' + 'ff3424' + '58'
                                                   + 'a300304000' + 'c3'), rs.RA_HOME,
         'G `test ecx, ecx; je L; push 0; jmp M; L: push dword ptr [esp]; M: pop eax; mov [0x403000], eax; ret` (the '
         'slot holds the return address on the path the walk takes second): finfo(G) not home (rmut_aud20b #2)'),
        ('RS15_pin_ra_slot_join', lambda: not rs_home(two('85f6' + '7408' + 'c744240400000000')), rs.RA_HOME and rs.ESP_SCOPE,
         '`push esi; test eax, eax; je L; call [esi + 8]; test esi, esi; je M; mov dword ptr [esp + 4], 0; M: mov ecx, '
         'esi; mov edx, esi; call [esi + 0xc]; L: pop esi; ret 4` (a store that may reach the slot on one of two paths '
         'with esp lost): not home (rmut_aud20b #3, #14, #19)'),
        ('RS15_pin_ra_slot_call', lambda: not rs_home(pre('c744240400000000')), rs.RA_HOME and rs.ESP_SCOPE,
         'the same with `mov dword ptr [esp + 4], 0` before the first call (the slot not the return address\'s when '
         'esp is lost): not home (rmut_rs14 #10)'),
        ('RS15_pin_slot_join_fd', lambda: not rs_home('85c9' + '7403' + '54' + 'eb03' + 'ff3424' + '58' + 'c3'),
         rs.RA_HOME, 'G `test ecx, ecx; je L; push esp; jmp M; L: push dword ptr [esp]; M: pop eax; ret` (one slot '
         'the return address or a frame address): not home (rmut_aud20b #4)'),
        ('RS15_pin_ra_add_esp', lambda: not rs_home(rs_only), rs.RA_HOME and rs.DEAD_LEFT,
         'G `mov eax, [esp]; add eax, esp; ret` (one register the return address and a frame address): not home '
         '(rmut_aud20b #8)'),
        ('RS15_pin_handed_fd', lambda: not rs_home('54' + 'ff742404' + 'ff1500304000' + '83c408' + 'c3'), rs.RA_HOME and rs.DEAD_LEFT,
         'G `push esp; push dword ptr [esp + 4]; call [0x403000]; add esp, 8; ret` (a callee handed the return '
         'address and a frame address): not home (rmut_aud20b #17)'),
        ('RS15_pin_om_xchg', lambda: not g_home('8b0424' + '87c3' + 'ffd3' + 'c3')[1], om.OM_RA_HOME,
         'G `mov eax, [esp]; xchg ebx, eax; call ebx; ret`: offsetmatch.returns_home(G) false (rmut_aud20b #27)'),
        ('RS15_pin_index_control', lambda: g_home('8b040c' + 'ffd0' + 'c3') == (True, True), True,
         'G `mov eax, [esp + ecx]; call eax; ret` (an indexed frame read: frame objects only, the saved-slot '
         'exemption): home in both walks (rmut_aud20b #6, stricter, ported to place())'),
        ('RS15_pin_caller_rs_only',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3', 0x401100: rs_only}).read, 0x401000),
         rs.RA_HOME and rs.DEAD_LEFT, 'F `call G; ret`, G as RS15_pin_ra_add_esp (offsetmatch\'s walk, which RET_ESP asks for F, has '
         'G home): F\'s return not known (rmut_rs14 #12; AUD20B_pin_caller_home_rol\'s G offsetmatch now refuses too)'),
        ('RS15_pin_cycle_rs_only',
         lambda: not rs.ret_known(_OmImg({0x401000: 'e8fb000000' + 'c3', 0x401100: '85c9' + '7406' + 'e8f7feffff'
                                          + 'c3' + rs_only}).read, 0x401000), rs.RA_HOME and rs.DEAD_LEFT,
         'G `call K; ret`, K `test ecx, ecx; je L; call G; ret; L: mov eax, [esp]; add eax, esp; ret` (one cycle): G\'s '
         'return not known (rmut_rs14 #24)'),
        # (rmut_rs15's numbers: unit rs15's own code)
        ('RS15_pin_rep_count', lambda: not any(g_home('b902000000' + '8d7c24fc' + 'f3ab' + 'c3')),
         rs.RA_HOME and om.OM_RA_HOME and rs.STR_PLACE,
         'G `mov ecx, 2; lea edi, [esp - 4]; rep stosd; ret` (the count known: two elements, the second the slot): '
         'not home in either walk (rmut_rs15 #0)'),
        ('RS15_pin_popfd_df', lambda: not any(g_home('6800040000' + '9d' + '8d7c2404' + 'b902000000' + 'f3ab' + 'fc'
                                                     + 'c3')), om.OM_RA_HOME and rs.STR_PLACE,
         'G `push 0x400; popfd; lea edi, [esp + 4]; mov ecx, 2; rep stosd; cld; ret` (popfd may set DF: the run may go '
         'down over the slot): not home (rmut_rs15 #5; offsetmatch\'s walk shows it, the frame walk fails on popfd)'),
        ('RS15_pin_om_count_write', lambda: not g_home('b901000000' + '8b4c2404' + '8d7c24fc' + 'f3ab' + 'c3')[1],
         om.OM_RA_HOME and rs.STR_PLACE,
         'G `mov ecx, 1; mov ecx, [esp + 4]; lea edi, [esp - 4]; rep stosd; ret` (the count written again): '
         'offsetmatch.returns_home(G) false (rmut_rs15 #49)'),
        ('RS15_pin_handed_flags',
         lambda: not g_home(handed_flags('11c0'), {0x401200: '8b442404' + 'c3', **data})[0],
         rs.RA_HOME and rs.RA_FLAGS_ON,
         'F `push dword ptr [esp]; call G; pop ecx; mov eax, 0; adc eax, eax; mov [0x403000], eax; ret`, G `mov eax, '
         '[esp + 4]; ret` (G is handed the return address, so the flags it leaves may hold it): finfo(F) not home '
         '(rmut_rs15 #16)'),
        ('RS15_pin_handed_flags_control',
         lambda: g_home(handed_flags(''), {0x401200: '8b442404' + 'c3', **data})[0], True,
         'the same without the adc: finfo(F) home (a copy the callee leaves in eax is overwritten)'),
        ('RS15_pin_flags_handed',
         lambda: not g_home('8b0424' + '83c000' + 'b800000000' + 'e8f0000000' + 'a300304000' + 'c3',
                            {0x401200: 'b800000000' + '11c0' + 'c3', **data})[0], rs.RA_HOME and rs.RA_FLAGS_ON,
         'F `mov eax, [esp]; add eax, 0; mov eax, 0; call G; mov [0x403000], eax; ret`, G `mov eax, 0; adc eax, eax; '
         'ret` (the flags hand G the return address, which it leaves in eax): finfo(F) not home (rmut_rs15 #17)'),
        ('RS15_pin_flags_handed_control',
         lambda: all(g_home('8b0424' + '83c000' + '29c0' + 'e8f3000000' + 'a300304000' + 'c3',
                            {0x401200: 'b800000000' + '11c0' + 'c3', **data})), True,
         'the same with `sub eax, eax` for the mov (every flag defined from no value of it): home in both (unit rs16, '
         'FA: before, `xor eax, eax`, which leaves AF undefined, so AF\'s own mark now hands G the return address)'),
        ('RS15_pin_om_no_row_pop', lambda: _with_om(OM_RA_HOME=False)(
            lambda: om.callee_pop_balanced(_OmImg({0x401100: 'f30fb8c1' + 'c3'}), 0x401100) is None),
         om.OM_TABLE_ROWS, 'RS15_om_no_row with OFFSETMATCH_NO_RA_HOME=1: the pop walk refuses the row-less '
         'instruction itself (rmut_rs15 #22)'),
        ('RS15_om_esp_step_row', lambda: esp_row({('esp', 0), ('esp', 1)}) == 'refuse'
         and esp_row({('ebp', 0), ('ebp', 1), ('ebp', 2)}) == (frozenset((4,)), None) and esp_row(set()) == (frozenset((4,)), 8),
         True, 'offsetmatch._esp_step reads the row\'s writes of esp and ebp too (a `nop` with a row writing sp: refused; '
         'writing ebp: ebp not known; writing neither: as before)'),
        ('RS15_pin_seh_reg_rows_off', lambda: _with_om(OM_TABLE_ROWS=False, OM_RA_HOME=False)(
            lambda: om.callee_pop_balanced(_OmImg({0x401000: seh_reg}), 0x401000) is None), om.OM_SEH_REFUSED,
         'RS9_om_seh_reg with OFFSETMATCH_NO_TABLE_ROWS=1 and OFFSETMATCH_NO_RA_HOME=1 (the row-less refusals, which '
         'refuse `mov fs:[0], eax` first, off): seh_store itself refuses a registration through a register '
         '(rmut_port11 #7)'),
        ('RS15_pin_seh_fs2_rows_off', lambda: _with_om(OM_TABLE_ROWS=False, OM_RA_HOME=False)(
            lambda: om.callee_pop_balanced(_OmImg({0x401100: '6466a302000000' + 'c3'}), 0x401100) is None),
         om.OM_SEH_REFUSED, 'AUD17B_pin_seh_fs2\'s `mov word ptr fs:[2], ax; ret` likewise (rmut_port11 #8)'),
        ('RS15_pin_sp16_rows_off', lambda: rows_off(lambda: om.callee_pop_balanced(_OmImg({0x401000: 'ff3424' + '83c404'
                                                                                       + '6683ec04' + 'c20400'}),
                                                                             0x401000) != 4), True,
         'AUD16B_om_sp16 with the table\'s refusals off (OFFSETMATCH_NO_TABLE_ROWS=1, OFFSETMATCH_NO_RA_HOME=1): '
         '_esp_step itself refuses `sub sp, 4` (capstone names sp; rmut_rs9 #10, which the row\'s write masks)'),
        ('RS15_pin_leave16_rows_off', lambda: rows_off(lambda: om.callee_pop_balanced(_OmImg({0x401000: 'ff3424' + '55'
                                                                                          + '8bec' + '66c9' + '8bec'
                                                                                          + '66c9' + 'c20400'}),
                                                                                0x401000) != 4), True,
         'AUD16B_om_leave16 likewise: _esp_step refuses leave with 0x66 (rmut_rs9 #9, ported as rmut_rs15 #55)'),
        ('RS15_pin_tail_gs_rows_off', lambda: rows_off(
            lambda: om.callee_pop_balanced(_OmImg({0x401000: 'ff3424' + 'ff3424' + 'e8f5000000' + 'c20400',
                                                   0x401100: '65ff2500204000'}), 0x401000)
            == (None if om.OM_CALLEE_LOST and not om.OM_ESP_ASSUMED else rows_off(
                lambda: om.callee_pop_balanced(_OmImg({0x401000: 'ff3424' + 'ff3424' + 'e8f5000000' + 'c20400',
                                                       0x401100: 'ff2500204000'}), 0x401000)))),
         True, 'RS13_om_tail_gs likewise: _tail_pointer\'s prefix test itself refuses `jmp dword ptr gs:[X]` (the row\'s '
         'gs: refusal masks it: rmut_rs13 #10)'),
        ('RS15_pin_guard_active', lambda: guard_active() == (None, False), True,
         'callee_pop_balanced(G) asked while G\'s component is being walked (_CPB_ACTIVE): None, and nothing cached '
         '(rmut_rs15 #27)'),
        ('RS15_pin_guard_tarjan', lambda: guard_tarjan()[1] is False and (guard_tarjan()[0] is None or om.OM_ESP_ASSUMED),
         True, 'F `call G; ret` asked while G is being walked: G is not walked again inside (Tarjan skips an active '
         'member), so F is not answered from it (with OFFSETMATCH_ESP_ASSUMED=1 G\'s pop is assumed) (rmut_rs15 #28)'),
        ('RS15_leave_ra', lambda: g_home(leave_ra) == (False, False), rs.RA_HOME and om.OM_RA_HOME,
         'G `push dword ptr [esp]; mov ebp, esp; leave; call ebp; ret` (leave pops the copy of the return address into '
         'ebp, the call goes through it): not home in both walks (before, home in both: leave\'s load not on its row)'),
        ('RS15_leave_ra_control', lambda: g_home('55' + '8bec' + '8b4504' + 'c9' + 'c3') == (True, True), True,
         'G `push ebp; mov ebp, esp; mov eax, [ebp + 4]; leave; ret`: home in both walks'),
        ('RS15_om_reentry', reentry, True,
         'a cycle whose walk asks relocsafe\'s finfo (K: ebx a copy of esp): every member none in every order, with '
         'OFFSETMATCH_ESP_ASSUMED=1 too (before, F 4 there: a nested walk answered K and F alone)'),
        ('RS15_T_table_join', lambda: not table_home(join), rs.RA_HOME and (rs.OM_UNJUDGED or rs.GUARDED_TABLES),
         'G `cmp eax, 1; ja D; jmp [eax*4 + T]; ret; (a join of its return address with a frame address); ret; D: ret`: '
         'finfo(G).ret_home false (T: offsetmatch\'s verdict never overrules the walk\'s finding)'),
        ('RS15_T_table_unreached', lambda: g_home(h2 + 'd10424' + 'c3', {0x402000: t2})[0],
         om.OM_RA_HOME and om.OM_TABLES or rs.GUARDED_TABLES,  # ((unit rs16) the frame walk reads no third entry)
         'the same table read past its guard (a third entry, whose code rotates the slot): finfo(G).ret_home true'),
        ('RS15_str_rep_count', lambda: all(g_home(rep(cnt4))), True,
         'G `push esi; push edi; sub esp, 0x10; mov edi, esp; mov ecx, 4; xor eax, eax; rep stosd; ...; ret`: home'),
        ('RS15_str_rep_count_kept',
         lambda: {'esi', 'edi'} <= rs.finfo(_OmImg({0x401100: rep(cnt4)}).read, 0x401100).preserved, True,
         'the same: esi and edi kept (the count bounds the run below their slots)'),
        ('RS15_str_rep_nocount', lambda: not any(g_home(rep(cnt_mem))), rs.RA_HOME and om.OM_RA_HOME and rs.STR_PLACE,
         'the same with `mov ecx, dword ptr [esp + 0x1c]`: not home in either walk (the run may reach the slot)'),
        ('RS15_str_rep_std', lambda: not any(g_home(rep(cnt4, 'fd', 'fc'))),
         rs.RA_HOME and om.OM_RA_HOME and rs.STR_PLACE,
         'the same with the count known and `std` before the rep (`cld` after): not home (DF not known clear)'),
        ('RS15_str_one_std', lambda: all(g_home(one_std)), True,
         'G `mov edi, esp; sub edi, 8; std; stosd; cld; ret`: home in both (one element is at its register)'),
        ('RS15_om_flags_call', lambda: not g_home(flags_call)[1], om.OM_RA_HOME and rs.RA_FLAGS_ON,
         'G `pushfd; popfd; mov eax, [esp]; ...; shl eax, 1; adc ebx, ebx; ...; call ebx; ret`: '
         'offsetmatch.returns_home(G) false (F: the flags carry it)'),
        ('RS15_rs_flags_pushfd', lambda: not g_home(pushfd)[0], rs.RA_HOME and rs.RA_FLAGS_ON,
         'G `mov eax, [esp]; cmp eax, 0x401000; pushfd; pop ebx; call ebx; ret`: finfo(G).ret_home false'),
        ('RS15_om_flags_pushfd', lambda: not g_home(pushfd)[1], om.OM_RA_HOME and rs.RA_FLAGS_ON,
         'the same: offsetmatch.returns_home(G) false'),
        ('RS15_flags_defined_control', lambda: all(g_home(defined)), True,
         'G `mov eax, [esp]; cmp eax, 0x401000; xor ebx, ebx; add ebx, 1; adc ebx, 0; call ebx; ret`: home in both'),
        ('RS15_om_ptr_convention', lambda: g_home('8b1c24' + 'ff1500304000' + '891c24' + 'c3')[1], True,
         'G `mov ebx, [esp]; call dword ptr [0x403000]; mov [esp], ebx; ret`: offsetmatch.returns_home(G) true'),
        ('RS15_om_no_row', lambda: om.callee_pop_balanced(_OmImg({0x401100: 'f30fb8c1' + 'c3'}), 0x401100) is None,
         om.OM_TABLE_ROWS or om.OM_RA_HOME, 'G `popcnt eax, ecx; ret`: offsetmatch.callee_pop_balanced(G) None (no '
         'row; with OFFSETMATCH_NO_TABLE_ROWS=1 the pop walk passes it, and the return address\'s tracking, which '
         'reads the row, refuses it)'),
        ('RS15_gs_refused', lambda: dec('658b0500000000').flow == 'unknown', True,
         'decode `mov eax, dword ptr gs:[0]`: unknown flow (E: gs: refused)'),
        ('RS15_es_flat', lambda: [(a.kind, a.base) for a in dec('268b442404').mem] == [('ptr', 'esp')], True,
         'decode `mov eax, dword ptr es:[esp + 4]`: a pointer access through esp (E: flat)'),
        ('RS15_x87_jcc_end', x87_jcc_end, True,
         'Side.dead_after at a jne whose fall kills the condition codes and whose target reads them: not dead (X)'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)
        out.append((name, test, what))
    return out


# (unit rs15, after the audit aud20b: the one table) A case for each kind of row the two images' code uses (the forms
# unit rs15's scan of every instruction the report's functions reach found, in either image): decode()'s effects of
# one instance, as the SDM gives them, checked by hand (docs/matching.md, round 12):
# (mnemonic, bytes, the register parts read, those written (a family alone: all of it; .0 its low byte, .1 the next,
# .2 the upper half), the memory accesses (r or w, * a repeated one, the kind, base+index, size), the status flags
# (read mask / defined-write mask: CF 1, PF 2, AF 4, ZF 8, SF 16, OF 32; f: it may change one; -: none), the flow).
# Where the table is coarser than the SDM it is so on the safe side: ucomisd defines OF, SF and AF too (cleared),
# cmpxchg8b ZF (the table: none defined, so none taken for killed).
_RS15_ROWS = [
    ('mov', '8b442404', 'esp', 'eax', 'r:ptr:esp:4', '-', ''),
    ('mov', '89442404', 'eax esp', '', 'w:ptr:esp:4', '-', ''),
    ('mov', '66c7030000', 'ebx', '', 'w:ptr:ebx:2', '-', ''),
    ('mov', 'b9ffffff7f', '', 'ecx', '', '-', ''),
    ('mov', '88c1', 'eax.0', 'ecx.0', '', '-', ''),
    ('mov', '64a100000000', '', 'eax', 'r:tib::4', '-', ''),
    ('movzx', '0fb6c8', 'eax.0', 'ecx', '', '-', ''),
    ('movsx', '0fbf40fc', 'eax', 'eax', 'r:ptr:eax:2', '-', ''),
    ('lea', '8d7801', 'eax', 'edi', '', '-', ''),
    ('xchg', '87d8', 'eax ebx', 'eax ebx', '', '-', ''),
    ('cdq', '99', 'eax', 'edx', '', '-', ''),
    ('add', '0345f8', 'eax ebp', 'eax', 'r:ptr:ebp:4', '0/63f', ''),
    ('add', '83c408', 'esp', 'esp', '', '0/63f', ''),
    ('add', '0110', 'eax edx', '', 'r:ptr:eax:4 w:ptr:eax:4', '0/63f', ''),
    ('adc', '11f0', 'eax esi', 'eax', '', '1/63f', ''),
    ('sbb', '83da00', 'edx', 'edx', '', '1/63f', ''),
    ('sbb', '19c0', 'eax', 'eax', '', '1/63f', ''),
    ('sub', '2bc1', 'eax ecx', 'eax', '', '0/63f', ''),
    ('and', '21f7', 'edi esi', 'edi', '', '0/59f', ''),
    ('or', '09c8', 'eax ecx', 'eax', '', '0/59f', ''),
    ('xor', '31c0', 'eax', 'eax', '', '0/59f', ''),
    ('cmp', '3bc1', 'eax ecx', '', '', '0/63f', ''),
    ('test', '85c0', 'eax', '', '', '0/59f', ''),
    ('cmp', '803b00', 'ebx', '', 'r:ptr:ebx:1', '0/63f', ''),
    ('inc', '40', 'eax', 'eax', '', '0/62f', ''),
    ('dec', '4a', 'edx', 'edx', '', '0/62f', ''),
    ('inc', 'ff01', 'ecx', '', 'r:ptr:ecx:4 w:ptr:ecx:4', '0/62f', ''),
    ('neg', 'f7d9', 'ecx', 'ecx', '', '0/63f', ''),
    ('not', 'f7d3', 'ebx', 'ebx', '', '-', ''),
    ('mul', 'f7e6', 'eax esi', 'eax edx', '', '0/33f', ''),
    ('imul', 'f7e9', 'eax ecx', 'eax edx', '', '0/33f', ''),
    ('imul', '0fafce', 'ecx esi', 'ecx', '', '0/33f', ''),
    ('imul', '69c904020000', 'ecx', 'ecx', '', '0/33f', ''),
    ('div', 'f7f1', 'eax ecx edx', 'eax edx', '', '0/0f', ''),
    ('idiv', 'f7f9', 'eax ecx edx', 'eax edx', '', '0/0f', ''),
    ('sar', 'c1f804', 'eax', 'eax', '', '0/27f', ''),
    ('shl', 'd1e0', 'eax', 'eax', '', '0/59f', ''),
    ('shl', 'd3e2', 'ecx.0 edx', 'edx', '', '0/0f', ''),
    ('rcr', 'd1db', 'ebx', 'ebx', '', '1/33f', ''),
    ('rol', 'd10424', 'esp', '', 'r:ptr:esp:4 w:ptr:esp:4', '0/33f', ''),
    ('shld', '0fa5c2', 'eax ecx.0 edx', 'edx', '', '0/0f', ''),
    ('shld', '0fa4c103', 'eax ecx', 'ecx', '', '0/27f', ''),
    ('sete', '0f94c1', '', 'ecx.0', '', '8/0', ''),
    ('setg', '0f9fc1', '', 'ecx.0', '', '56/0', ''),
    ('sete', '0f940424', 'esp', '', 'w:ptr:esp:1', '8/0', ''),
    ('je', '7400', '', '', '', '8/0', 'jcc'),
    ('ja', '7700', '', '', '', '9/0', 'jcc'),
    ('jmp', 'eb00', '', '', '', '-', 'jmp'),
    ('jmp', 'ffe0', 'eax', '', '', '-', 'jmp'),
    ('jmp', 'ff248500204000', 'eax', '', 'r:ptr:+eax:4', '-', 'jmp'),
    ('call', 'e800000000', 'eax ebp ebx ecx edi edx esi esp', 'eax ebp ebx ecx edi edx esi esp', 'w:fresh::0 r:callee::0 w:callee::0', '-f', ''),
    ('call', 'ffd3', 'eax ebp ebx ecx edi edx esi esp', 'eax ebp ebx ecx edi edx esi esp', 'w:fresh::0 r:callee::0 w:callee::0', '-f', ''),
    ('call', 'ff1500304000', 'eax ebp ebx ecx edi edx esi esp', 'eax ebp ebx ecx edi edx esi esp', 'r:static::4 w:fresh::0 r:callee::0 w:callee::0', '-f', ''),
    ('ret', 'c3', 'esp', 'esp', 'r:ptr:esp:4', '-', 'ret'),
    ('ret', 'c20800', 'esp', 'esp', 'r:ptr:esp:4', '-', 'ret'),
    ('push', '6a05', 'esp', 'esp', 'w:fresh::0', '-', ''),
    ('push', '55', 'ebp esp', 'esp', 'w:fresh::0', '-', ''),
    ('push', 'ff7508', 'ebp esp', 'esp', 'r:ptr:ebp:4 w:fresh::0', '-', ''),
    ('pop', '5d', 'esp', 'ebp esp', 'r:ptr:esp:4', '-', ''),
    ('leave', 'c9', 'ebp esp', 'ebp esp', 'r:ptr:ebp:4', '-', ''),
    ('cld', 'fc', '', '', '', '-', ''),
    ('std', 'fd', '', '', '', '-', ''),
    ('sahf', '9e', 'eax.1', '', '', '0/31f', ''),
    ('lahf', '9f', '', 'eax.1', '', '31/0', ''),
    ('pushfd', '9c', 'esp', 'esp', 'w:fresh::0', '63/0', ''),
    ('popfd', '9d', 'esp', 'esp', 'r:ptr:esp:4', '0/63f', ''),
    ('movsb', 'a4', 'edi esi', 'edi esi', 'w:str:edi:1 r:str:esi:1', '-', ''),
    ('rep movsd', 'f3a5', 'ecx edi esi', 'ecx edi esi', 'w*:str:edi:4 r*:str:esi:4', '-', ''),
    ('rep stosd', 'f3ab', 'eax ecx edi', 'ecx edi', 'w*:str:edi:4', '-', ''),
    ('stosb', 'aa', 'eax.0 edi', 'edi', 'w:str:edi:1', '-', ''),
    ('repe cmpsb', 'f3a6', 'ecx edi esi', 'ecx edi esi', 'r*:str:esi:1 r*:str:edi:1', '0/0f', ''),
    ('fld', 'd9442404', 'esp', '', 'r:ptr:esp:4', '-', ''),
    ('fld', 'dd0500304000', '', '', 'r:static::8', '-', ''),
    ('fld', 'db2c24', 'esp', '', 'r:ptr:esp:10', '-', ''),
    ('fstp', 'd91c24', 'esp', '', 'w:ptr:esp:4', '-', ''),
    ('fistp', 'db5c240c', 'esp', '', 'w:ptr:esp:4', '-', ''),
    ('fistp', 'df7c2410', 'esp', '', 'w:ptr:esp:8', '-', ''),
    ('fnstsw', 'dfe0', '', 'eax.01', '', '-', ''),
    ('fnstcw', 'd93c24', 'esp', '', 'w:ptr:esp:2', '-', ''),
    ('fldcw', 'd96c2406', 'esp', '', 'r:ptr:esp:2', '-', ''),
    ('fnsave', 'dd7108', 'ecx', '', 'w:ptr:ecx:108', '-', ''),
    ('frstor', 'dd6108', 'ecx', '', 'r:ptr:ecx:108', '-', ''),
    ('fnclex', 'dbe2', '', '', '', '-', ''),
    ('fxch', 'd9c9', '', '', '', '-', ''),
    ('faddp', 'dec1', '', '', '', '-', ''),
    ('wait', '9b', '', '', '', '-', ''),
    ('movss', 'f30f10442404', 'esp', '', 'r:ptr:esp:4', '-', ''),
    ('movaps', '0f2907', 'edi', '', 'w:ptr:edi:16', '-', ''),
    ('movd', '660f7ee0', '', 'eax', '', '-', ''),
    ('cvtsd2si', 'f20f2dc3', '', 'eax', '', '-', ''),
    ('ucomisd', '660f2eff', '', '', '', '0/11f', ''),
    ('stmxcsr', '0fae5c2404', 'esp', '', 'w:ptr:esp:4', '-', ''),
    ('int3', 'cc', '', '', '', '-', 'ret'),
    ('nop', '90', '', '', '', '-', ''),
    ('bt', '0fa3c8', 'eax ecx', '', '', '0/1f', ''),
    ('cmpxchg', '0fb1442404', 'eax esp', 'eax', 'r:ptr:esp:4 w:ptr:esp:4', '0/63f', ''),
    ('cmpxchg8b', '0fc70c24', 'eax ebx ecx edx esp', 'eax edx', 'r:ptr:esp:8 w:ptr:esp:8', '63/0f', ''),
    ('xadd', '0fc1c1', 'eax ecx', 'eax ecx', '', '0/63f', ''),
    ('bswap', '0fc8', 'eax', 'eax', '', '-', ''),
]


def rs15_row_cases():
    """(unit rs15) One case per row kind of _RS15_ROWS: decode() of its bytes gives its effects."""
    import relocsafe as rs

    def parts(ps):
        d = {}
        for f, k in ps:
            d.setdefault(f, set()).add(k)
        return " ".join(f + ("" if v == {0, 1, 2} else "." + "".join(map(str, sorted(v)))) for f, v in sorted(d.items()))

    def effects(h):
        i = rs.decode(0x401100, None, _OmImg({0x401100: h}).read)
        mem = " ".join(f"{'w' if a.write else 'r'}{'*' if a.rep else ''}:{a.kind}:{a.base or ''}"
                       f"{'+' + a.index if a.index else ''}:{a.hi - a.lo}" for a in i.mem)
        fl = ("-" if i.flm is None else f"{i.flm[0]}/{i.flm[1]}") + ("f" if "flags" in i.w else "")
        return (i.mnemonic, parts(i.pr), parts(i.pw), mem, fl, i.flow or "")
    out = []
    for m, h, r, w, mem, fl, flow in _RS15_ROWS:
        # (RELOCSAFE_FLAGS_LAX=1: a flag the SDM leaves undefined counts as written, as before: the flags column as the
        # default's only by default)
        out.append((f'RS15_row_{m}_{h}', lambda h=h, e=(m, r, w, mem, fl, flow): effects(h) == e if rs.FLAGS_STRICT
                    else effects(h)[:4] + effects(h)[5:] == e[:4] + e[5:],
                    f'decode of `{m}` ({h}): reads {r or "none"}, writes {w or "none"}, memory {mem or "none"}, flags '
                    f'{fl}, flow {flow or "none"}'))
    return out


def decode_cases():  # noqa: F811 (the audit aud20b's cases appended)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases() \
        + aud17b_cases() + aud17b_pins() + rs11_esp_cases() + rs11_cycle_cases() + rs11_section_cases() \
        + aud18b_cases() + rs13_cycle_cases() + rs13_trap_cases() + rs13_tail_cases() + rs13_fip_pins() \
        + _rs14_aud19b_cases() + rs14_live_cases() + rs14_ra_cases() + _rs14_xfail() + rs14_pins() + aud20b_cases() \
        + rs15_cases() + rs15_row_cases()


# The audit aud21b (2027-01-02) of unit rs15's one table and one placing (worker/rs15 4e57caea): expected failures
# (XFAIL), each with a control. The CPU runs (dfequiv_audit_test's interpreter, aud20b's string ops added) are in
# build/scratch/aud21b/py/ of the audit's workspace.
# I (place()): an access whose only register is its index, holding a frame address (`[ecx*1 + disp]`: SIB with no
# base; capstone prints it `[ecx]`), is placed "objects" (an element of a frame array: frame objects only, the return
# address's slot exempt), though it is a frame address plus a constant, which place()'s own docstring places "at".
# AUD21B_index_only_ret_slot: AUD19B_ret_slot_skip's pair, G `mov ecx, esp; add dword ptr [ecx*1], 3; ret` (the same
# text as `add dword ptr [ecx], 3`): safe. The CPU (eax 0x10, ecx 0x20): orig eax 0x10, ecx 0x1fffb9; ours eax 0x11,
# ecx 0x1fffb8. Its control, G `mov ecx, esp; add dword ptr [ecx], 3; ret` (a base): rejected.
for _n, _gc in (('AUD21B_index_only_ret_slot', [(0, '89e1'), (2, '83040d0000000003'), (10, 'c3')]),
                ('AUD21B_index_only_ret_slot_control', [(0, '89e1'), (2, '830103'), (5, 'c3')])):
    CASES[_n] = _cs(_A19_SK(_A19_LA, _A19_LC), _A19_SK(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (False, None)
if not _rs.INDEX_BASE:  # (unit rs16, I: Acc normalises `[ecx*1 + d]` to a base; RELOCSAFE_NO_INDEX_BASE=1: as before)
    XFAIL.add('AUD21B_index_only_ret_slot')
# PM (offsetmatch's _ra_step, from decode()'s row): `pop dword ptr [esp]`'s store is placed at esp before the pop (the
# row's explicit operand, placed through the depth before the instruction); the SDM computes a pop's memory address
# after esp is incremented, so it writes [entry esp] here, the return address's slot. relocsafe's frame walk refuses
# a pop to memory (not modelled: the walk fails), so ret_known asks offsetmatch.returns_home: true.
# AUD21B_pop_mem_ret_slot: AUD19B_ret_slot_skip's pair, G `push F + 8; pop dword ptr [esp]; ret` (each side its own F's
# second lea): safe. The CPU (G `push 0x700008; ...` at the interpreter's base): orig eax 0x10, ecx 0x21; ours eax
# 0x11, ecx 0x20. Its control, G `push F + 8; pop eax; mov dword ptr [esp], eax; ret`: rejected.
for _n, _mid in (('AUD21B_pop_mem_ret_slot', [(5, '8f0424'), (8, 'c3')]),
                 ('AUD21B_pop_mem_ret_slot_control', [(5, '58'), (6, '890424'), (9, 'c3')])):
    CASES[_n] = _cs(_A19_SK(_A19_LA, _A19_LC), _A19_SK(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = tuple([(base + 0x800, '68' + (base + 8).to_bytes(4, 'little').hex())]
                            + [(base + 0x800 + o, h) for o, h in _mid] for base in (0x401000, 0x501000))
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (False, None)
if not _rs.POP_SP_AFTER:  # (unit rs16, PM: the row's sp+4; RELOCSAFE_NO_POP_SP_AFTER=1: as before)
    XFAIL.add('AUD21B_pop_mem_ret_slot')


# FA (both walks' RA_FLAGS, F): the mark is cleared by an instruction that defines CF, PF, ZF, SF and OF from no value
# of the return address, but the mark is the flags' as a whole, AF among them (lahf and pushfd read it), and no such
# instruction defines AF but add, sub, cmp, neg, xadd and their kin: test, and, or, xor and the shifts leave it
# undefined, which FLAGS_STRICT (decision of 2026-12-30, FA) reads as not written (an instruction kills only the flags
# it defines; the AF cell keeps its taint). AUD21B_ra_flags_af: AUD20B_ret_flags_call's pair, G `mov edi, [esp]; xor
# ebx, ebx; mov ecx, 32; L: rol edi, 1; mov edx, edi; and edx, 1; shl edx, 3; add dl, 8; test esi, esi; lahf; shr
# eax, 12; and eax, 1; shl ebx, 1; or ebx, eax; dec ecx; jne L; xor edi, edi; xor edx, edx; add ebx, 3; call ebx;
# ret` (each bit of the return address carried into AF by the add, kept by the test, read by lahf): safe. On a CPU
# whose test leaves AF as it was (the SDM: undefined) ebx is the return address after the loop, and G is
# AUD20B_ret_flags_call's G (its CPU run: orig eax 1, ecx 2; ours eax 2, ecx 1). Its control, without the test (lahf
# reads the add's flags, RA_FLAGS): rejected.
_A21_AF0 = [(0, '8b3c24'), (3, '31db'), (5, 'b920000000'), (10, 'd1c7'), (12, '89fa'), (14, '83e201'), (17, 'c1e203'),
            (20, '80c208')]
_A21_AF1 = ['9f', 'c1e80c', '83e001', 'd1e3', '09c3', '49', None, '31ff', '31d2', '83c303', 'ffd3', 'c3']


def _a21_af(mid):
    out, off = list(_A21_AF0), 23
    for h in mid + _A21_AF1:
        h = h or ('75' + ((10 - (off + 2)) & 0xff).to_bytes(1, 'little').hex())  # (jne L, L at 10)
        out.append((off, h))
        off += len(h) // 2
    return out


for _n, _mid in (('AUD21B_ra_flags_af', ['85f6']), ('AUD21B_ra_flags_af_control', [])):
    CASES[_n] = _cs(_A20_FL(_A19_LA, _A19_LC), _A20_FL(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_a21_af(_mid))
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (False, None)
if not _rs.RA_AF_ON or not _rs.FLAGS_STRICT:  # (unit rs16, FA: AF's own mark; RELOCSAFE_NO_RA_AF=1: as before;
    XFAIL.add('AUD21B_ra_flags_af')          # RELOCSAFE_FLAGS_LAX=1: test defines AF, the assumption back)
if not _rs.RA_FLAGS_ON:  # (unit rs16: the control rests on RA_FLAGS, F; RELOCSAFE_NO_RA_FLAGS=1: its hole back)
    XFAIL.add('AUD21B_ra_flags_af_control')

# XD (both walks): the return address's value in the x87 data pointer or status word, which the tracking of the return
# address does not follow: `_ra_step` (relocsafe) and offsetmatch's take an instruction that reads it into an x87 or
# xmm register for a return not known, but leave FDP and FSW out ("fip", "fdp", "fsw" excluded from that rule), and
# neither is a cell either walk's tracking holds. FDP: an x87 instruction with a memory operand leaves the operand's
# address there (the tools' own X87_STATE model), which fnstenv and fnsave store. AUD21B_ra_fdp: AUD20B_ret_flags_call's
# pair, G `mov eax, [esp]; fldz; fcom dword ptr [eax + 3]; fstp st(0); xor eax, eax; sub esp, 0x20; fnstenv [esp];
# fldenv [esp]; mov ecx, [esp + 20]; add esp, 0x20; call ecx; ret` (FDP, at offset 20 of the environment, is the
# return address plus 3; fcom reads F's code bytes there): safe. FSW: AUD21B_ra_fsw, G binary-searches its return
# address with `fild dword ptr [esp]; ficom dword ptr [esp + 8]; fnstsw ax` (C0 and C3 into ax, then ebx |= c where c
# <= the return address, no branch on them) and calls ebx + 3: safe. On the CPU each is AUD20B_ret_flags_call's G
# (its run: orig eax 1, ecx 2; ours eax 2, ecx 1; FDP where the CPU updates it for a masked operation, as the tools
# model it). Its control, AUD21B_ra_fsw_control, the same search through EFLAGS (`cmp edx, eax; setbe al`, F's
# RA_FLAGS): rejected.
_A21_FDP = [(0, '8b0424'), (3, 'd9ee'), (5, 'd85003'), (8, 'ddd8'), (10, '31c0'), (12, '83ec20'), (15, 'd93424'),
            (18, 'd92424'), (21, '8b4c2414'), (25, '83c420'), (28, 'ffd1'), (30, 'c3')]
_A21_FSW = [(0, '83ec08'), (3, '31db'), (5, 'b91e000000'), (10, 'ba01000000'), (15, 'd3e2'), (17, '09da'),
            (19, '891424'), (22, 'db0424'), (25, 'da542408'), (29, 'dfe0'), (31, 'ddd8'), (33, '89c6'), (35, 'c1ee08'),
            (38, 'c1e80e'), (41, '09c6'), (43, '83e601'), (46, 'f7de'), (48, '21d6'), (50, '09f3'), (52, '49'),
            (53, '79d3'), (55, '83c408'), (58, '83c303'), (61, '31c0'), (63, '31d2'), (65, '31f6'), (67, 'ffd3'),
            (69, 'c3')]
_A21_FSW_C = [(0, '83ec08'), (3, '31db'), (5, 'b91e000000'), (10, 'ba01000000'), (15, 'd3e2'), (17, '09da'),
              (19, '891424'), (22, '8b442408'), (26, '39c2'), (28, '0f96c0'), (31, '0fb6f0'), (34, 'f7de'), (36, '21d6'),
              (38, '09f3'), (40, '49'), (41, '79df'), (43, '83c408'), (46, '83c303'), (49, '31c0'), (51, '31d2'),
              (53, '31f6'), (55, 'ffd3'), (57, 'c3')]
for _n, _gc in (('AUD21B_ra_fdp', _A21_FDP), ('AUD21B_ra_fsw', _A21_FSW), ('AUD21B_ra_fsw_control', _A21_FSW_C)):
    CASES[_n] = _cs(_A20_FL(_A19_LA, _A19_LC), _A20_FL(_A19_LC, _A19_LA))
    CALLEE_CODE[_n] = _g(_gc)
    RET_LIVE[_n] = {'eax', 'ecx'}
    EXPECT[_n] = (False, None)
if not _rs.RA_FDP_FSW:  # (unit rs16, XD: FDP and FSW cells of the mark; RELOCSAFE_NO_RA_FDP_FSW=1: as before)
    XFAIL |= {'AUD21B_ra_fdp', 'AUD21B_ra_fsw'}
if not _rs.RA_FLAGS_ON:  # (unit rs16: the control, a search through EFLAGS, rests on RA_FLAGS, F)
    XFAIL.add('AUD21B_ra_fsw_control')


# (unit rs16) the switches aud21b's pairs rest on (the matrix of switches): each a hole its switch opens again
import offsetmatch as _om  # noqa: E402
if not _rs.RA_HOME:
    XFAIL.update(('AUD21B_index_only_ret_slot', 'AUD21B_index_only_ret_slot_control', 'AUD21B_pop_mem_ret_slot',
                  'AUD21B_pop_mem_ret_slot_control', 'AUD21B_ra_flags_af', 'AUD21B_ra_flags_af_control',
                  'AUD21B_ra_fdp', 'AUD21B_ra_fsw', 'AUD21B_ra_fsw_control'))
if not _om.OM_RA_HOME:
    XFAIL.add('AUD21B_pop_mem_ret_slot')  # (relocsafe's walk refuses pop m32: ret_known asks offsetmatch)


def aud21b_cases():
    """(the audit aud21b) The walks' own verdicts (G at 0x401100 alone, as aud20b_cases reads them) and the pairs that
    need sections (_aud20b_pair).
    I: AUD21B_rs_index_only and AUD21B_om_index_only, G `mov ecx, esp; add dword ptr [ecx*1], 3; ret`: finfo(G).ret_home
    and offsetmatch.returns_home(G) false (now true: place() takes the index for a frame array's element); the control
    AUD21B_rs_index_base_control, `[ecx]` with a base: false.
    PM: AUD21B_om_pop_mem, G `push 0x401008; pop dword ptr [esp]; ret`: offsetmatch.returns_home(G) false (now true);
    the control AUD21B_om_pop_mem_control, `pop dword ptr [esp - 4]` (after the pop [entry esp - 4], below esp): true.
    JT (relocsafe.jump_table, before rs15): the table's entries are read while each lies within 64 KB of the dispatch,
    the first one past taken for the table's end ("every entry of a table is a label of its function"); a function's
    case more than 64 KB from its dispatch is then no path of the frame walk, which answers for the function alone
    (finfo takes offsetmatch's walk, which follows the case by its guard, only where its own is not home).
    AUD21B_rs_table_far_case, G `cmp eax, 1; ja D; jmp [eax*4 + T]; D: ret; C0: ret` and C1 at G + 0x10100 `add dword
    ptr [esp], 3; ret` (T = [C0, C1] after C1): finfo(G).ret_home false (now true; offsetmatch's walk: false);
    AUD21B_ret_slot_skip_far_case, AUD19B_ret_slot_skip's pair through that G: rejected (now safe; with eax 1, G is
    AUD19B_ret_slot_skip's G); the controls with C1 at G + 0x100 (jump_table reads it): false, rejected.
    DT (the same cut, in offsetmatch's walk): df_may_set follows relocsafe.image_succ, so a std in such a case is not
    seen, and offsetmatch's walk, which follows it, takes DF for clear there: AUD21B_om_df_far_case, C1 `std; lea edi,
    [esp + 4]; mov eax, 0x401008; mov ecx, 2; rep stosd; cld; ret` (DF set: [esp + 4], then [esp]): offsetmatch's
    returns_home(G) false (now true); the control with C1 at G + 0x100: false.
    AL (offsetmatch's walk, which relocsafe.ret_known asks where relocsafe's frame walk fails): past `and esp, imm`
    (an aligned frame) the depth is LOST and _ra_step does not judge an access through esp ("a lost path has no pop"),
    but `mov esp, ebp` restores the depth, so the path reaches its ret at esp's entry value. AUD21B_om_aligned_store,
    G `push ebp; mov ebp, esp; and esp, -16; sub esp, 0x20; mov dword ptr [esp + 0x2c], 0x401008; mov esp, ebp; pop
    ebp; ret` ([esp + 0x2c] is the return address's slot where the entry esp is 12 modulo 16):
    offsetmatch.returns_home(G) false (now true); the controls: relocsafe's own walk of it, AUD21B_rs_aligned_store
    (false), and the store through ebp (`[ebp + 4]`), AUD21B_om_aligned_store_ebp_control (false).
    AUD21B_aligned_store_failed_walk, AUD19B_ret_slot_skip's pair through that G with `call H; mov ecx, [eax]` before
    its epilogue and H `lea eax, [esp - 8]; ret` (a load through H's mark: relocsafe's frame walk fails, dead_read, and
    the lenient walk clears DEAD_LEFT; `xor eax, eax; xor ecx, ecx` after): rejected (now safe; on the CPU, with the
    entry esp 12 modulo 16, it is AUD19B_ret_slot_skip's G); the control `mov ecx, [ecx]` (relocsafe's walk succeeds,
    not home): rejected. (run()'s stand-in cannot show it: _callee_keeps_ebp asks finfo through the stand-in's
    offsetmatch image, whose read has no sections, so the walk gives G no pop.)"""
    import offsetmatch as om
    import relocsafe as rs

    def g_home(h, extra=None):
        img = _OmImg({0x401100: h, **(extra or {})})
        return rs.finfo(img.read, 0x401100).ret_home, om.returns_home(img, 0x401100)
    secs = [(".text", 0x401000, 0x420000, 0x60000020), (".text", 0x501000, 0x520000, 0x60000020),
            (".data", 0x600000, 0x700000, 0xC0000040)]

    def far_g(base, far, c1):
        """G at base + 0x800 (the dispatch's guard eax 0..1), C1 at G + far, T after it: {address: hex}."""
        g = base + 0x800
        t = g + far + 0x40
        return {g: '83f801' + '7707' + 'ff2485' + t.to_bytes(4, 'little').hex() + 'c3' + 'c3', g + far: c1,
                t: (g + 13).to_bytes(4, 'little').hex() + (g + far).to_bytes(4, 'little').hex()}

    def far_home(far, c1, which):
        img = _OmImg(far_g(0x401000, far, c1), secs)
        return (rs.finfo(img.read, 0x401800).ret_home, om.returns_home(img, 0x401800))[which]

    def far_pair(far, c1):
        skip = lambda a, b: _a16_calls([('call G (FUNCTION)', 0x800), a, b, ('ret', 'c3')])
        (eff, moved), v = _aud20b_pair(skip(_A19_LA, _A19_LC), skip(_A19_LC, _A19_LA),
                                       [far_g(0x401000, far, c1), far_g(0x501000, far, c1)], {'eax', 'ecx'}, secs)
        return eff and moved and v.safe
    skip3 = '83042403' + 'c3'
    std = 'fd' + '8d7c2404' + 'b808104000' + 'b902000000' + 'f3ab' + 'fc' + 'c3'
    cases = [
        ('AUD21B_rs_index_only', lambda: not g_home('89e1' + '83040d0000000003' + 'c3')[0],
         'G `mov ecx, esp; add dword ptr [ecx*1], 3; ret`: finfo(G).ret_home false (now true: "objects")'),
        ('AUD21B_om_index_only', lambda: not g_home('89e1' + '83040d0000000003' + 'c3')[1],
         'the same G: offsetmatch.returns_home(G) false (now true)'),
        ('AUD21B_rs_index_base_control', lambda: not g_home('89e1' + '830103' + 'c3')[0],
         'G `mov ecx, esp; add dword ptr [ecx], 3; ret`: finfo(G).ret_home false'),
        ('AUD21B_om_pop_mem', lambda: not g_home('6808104000' + '8f0424' + 'c3')[1],
         'G `push 0x401008; pop dword ptr [esp]; ret`: offsetmatch.returns_home(G) false (now true: the store placed '
         'before the pop)'),
        ('AUD21B_om_pop_mem_control', lambda: g_home('6808104000' + '8f4424fc' + 'c3')[1],
         'G `push 0x401008; pop dword ptr [esp - 4]; ret` (below esp after the pop): offsetmatch.returns_home(G) true'),
        ('AUD21B_rs_table_far_case', lambda: not far_home(0x10100, skip3, 0),
         'G `cmp eax, 1; ja D; jmp [eax*4 + T]; D: ret; C0: ret`, C1 at G + 0x10100 `add dword ptr [esp], 3; ret`: '
         'finfo(G).ret_home false (now true: jump_table stops at C1, more than 64 KB away)'),
        ('AUD21B_rs_table_far_case_control', lambda: not far_home(0x100, skip3, 0),
         'the same with C1 at G + 0x100: finfo(G).ret_home false'),
        ('AUD21B_ret_slot_skip_far_case', lambda: not far_pair(0x10100, skip3),
         'AUD19B_ret_slot_skip\'s pair through that G: rejected (now safe)'),
        ('AUD21B_ret_slot_skip_far_case_control', lambda: not far_pair(0x100, skip3),
         'the same with C1 at G + 0x100: rejected'),
        ('AUD21B_om_df_far_case', lambda: not far_home(0x10100, std, 1),
         'that G with C1 `std; lea edi, [esp + 4]; mov eax, 0x401008; mov ecx, 2; rep stosd; cld; ret`: '
         'offsetmatch.returns_home(G) false (now true: df_may_set misses the std, past jump_table\'s end)'),
        ('AUD21B_om_df_far_case_control', lambda: not far_home(0x100, std, 1),
         'the same with C1 at G + 0x100: offsetmatch.returns_home(G) false'),
    ]
    al = '55' + '89e5' + '83e4f0' + '83ec20' + 'c744242c08104000' + '89ec' + '5d' + 'c3'
    al_ebp = '55' + '89e5' + '83e4f0' + '83ec20' + 'c7450408104000' + '89ec' + '5d' + 'c3'

    def al_g(base, load):
        return {base + 0x800: '55' + '89e5' + '83e4f0' + '83ec20' + 'c744242c' + (base + 8).to_bytes(4, 'little').hex()
                + 'e80a000000' + load + '31c0' + '31c9' + '89ec' + '5d' + 'c3' + '8d4424f8' + 'c3'}

    def al_pair(load):
        skip = lambda a, b: _a16_calls([('call G (FUNCTION)', 0x800), a, b, ('ret', 'c3')])
        (eff, moved), v = _aud20b_pair(skip(_A19_LA, _A19_LC), skip(_A19_LC, _A19_LA),
                                       [al_g(0x401000, load), al_g(0x501000, load)], {'eax', 'ecx'}, secs)
        return eff and moved and v.safe
    cases += [
        ('AUD21B_om_aligned_store', lambda: not g_home(al)[1],
         'G `push ebp; mov ebp, esp; and esp, -16; sub esp, 0x20; mov dword ptr [esp + 0x2c], 0x401008; mov esp, ebp; '
         'pop ebp; ret`: offsetmatch.returns_home(G) false (now true: a store through esp at a LOST depth not judged)'),
        ('AUD21B_rs_aligned_store', lambda: not g_home(al)[0], 'the same G: finfo(G).ret_home false'),
        ('AUD21B_om_aligned_store_ebp_control', lambda: not g_home(al_ebp)[1],
         'the same with the store through ebp (`mov dword ptr [ebp + 4], 0x401008`): offsetmatch.returns_home(G) false'),
        ('AUD21B_aligned_store_failed_walk', lambda: not al_pair('8b08'),
         'AUD19B_ret_slot_skip\'s pair through that G with `call H; mov ecx, [eax]` (H `lea eax, [esp - 8]; ret`: '
         'relocsafe\'s frame walk fails, offsetmatch\'s answers): rejected (now safe)'),
        ('AUD21B_aligned_store_failed_walk_control', lambda: not al_pair('8b09'),
         'the same with `mov ecx, [ecx]` (relocsafe\'s walk succeeds: not home): rejected'),
    ]
    if not rs.INDEX_BASE:
        XFAIL.update(('AUD21B_rs_index_only', 'AUD21B_om_index_only'))
    if not rs.POP_SP_AFTER:
        XFAIL.add('AUD21B_om_pop_mem')
    if not (om.OM_LOST_ANY or om.OM_ALIGNED) or om.OM_ESP_ASSUMED:  # (AD or AL; OFFSETMATCH_ESP_ASSUMED=1: None)
        XFAIL.update(('AUD21B_om_aligned_store', 'AUD21B_aligned_store_failed_walk'))
    if not rs.GUARDED_TABLES:  # (unit rs16, JT and DT: the guard's entries; RELOCSAFE_NO_GUARDED_TABLES=1: as before)
        XFAIL.update(('AUD21B_rs_table_far_case', 'AUD21B_ret_slot_skip_far_case', 'AUD21B_om_df_far_case'))
    # (unit rs16) the switches the walk-level cases rest on (the matrix): offsetmatch's tracking of the return address,
    # relocsafe's, and place()'s string accesses (the DT cases' rep stosd)
    if not om.OM_RA_HOME:
        XFAIL.update(('AUD21B_om_index_only', 'AUD21B_om_pop_mem', 'AUD21B_om_df_far_case',
                      'AUD21B_om_df_far_case_control', 'AUD21B_om_aligned_store', 'AUD21B_om_aligned_store_ebp_control',
                      'AUD21B_aligned_store_failed_walk'))
    if not rs.RA_HOME:
        XFAIL.update(('AUD21B_rs_index_only', 'AUD21B_rs_index_base_control', 'AUD21B_rs_table_far_case',
                      'AUD21B_rs_table_far_case_control', 'AUD21B_ret_slot_skip_far_case',
                      'AUD21B_ret_slot_skip_far_case_control', 'AUD21B_rs_aligned_store',
                      'AUD21B_aligned_store_failed_walk', 'AUD21B_aligned_store_failed_walk_control'))
    if not rs.STR_PLACE:
        XFAIL.update(('AUD21B_om_df_far_case', 'AUD21B_om_df_far_case_control'))

    return cases


def rs16_cases():
    """(unit rs16, after the audit aud21b: the integrator's rulings) The walk-level pins of rs16's fixes in the walk the
    audit's pair cases do not show, and of the two gaps.
    RS16_ra_af_lahf: G `mov eax, [esp]; add eax, 0; xor eax, eax; lahf; mov [0x403000], eax; ret` (the add's AF holds a
    bit of the return address; xor leaves AF undefined, so its mark stays; lahf reads it into ah, stored where neither
    walk follows it): home in neither walk (FA; before, in both); RS16_ra_af_lahf_control, `sub eax, eax` (every flag
    defined): home in both. RS16_ra_af_pushfd, the same through pushfd; RS16_ra_af_handed, a callee `lahf; ret` handed
    the mark (a read inside the callee, not across the call: decision 151); each with its `sub eax, eax` control.
    RS16_index_scale2 (I): `[ecx*2]` stays indexed (frame objects only): home in both walks.
    RS16_om_ra_fdp, RS16_om_ra_fsw: aud21b's XD Gs (AUD21B_ra_fdp's, AUD21B_ra_fsw's): home in neither walk (before, in
    both).
    RS16_om_join_depths (AL: "a join of more than eight depths likewise"): G `push ebp; mov ebp, esp; L: sub esp, 4;
    dec ecx; jne L; mov dword ptr [esp], 0; mov esp, ebp; pop ebp; ret` (the loop's depths past DEPTHS: LOST; the store
    is placed "any"): offsetmatch.returns_home(G) false (before, true); RS16_om_join_depths_control, the store through
    ebp (`mov dword ptr [ebp - 4], 0`): true. RS16_om_join_push, the loop `L: push eax; dec ecx; jne L` and no store
    (a push at a LOST depth is an access through esp too, placed "any"): false; RS16_om_join_push_control, two pushes
    and no loop: true. RS16_om_aligned_push (AD): G `push ebp; mov
    ebp, esp; and esp, -16; push 0x401008; push 0x401008; mov esp, ebp; pop ebp; ret` (an aligned frame's pushes, below
    its esp at every depth the interval holds): home; RS16_om_aligned_reach, `and esp, -16; mov dword ptr [esp + 8],
    0x401008` in the same G (esp up to 15 bytes below ebp: the store may reach the slot): not home.
    RS16_om_aligned_copy,
    `lea eax, [esp + 8]; mov dword ptr [eax], 0x401008` in it (a copy of the aligned esp keeps its interval: the store
    may reach the slot): not home (before, at a LOST depth no copy: home); RS16_om_aligned_copy_control, `lea eax, [esp
    - 8]`: home. RS16_om_lost_copy (AL): G `push ebp; mov ebp, esp; call H; lea eax, [esp
    + 8]; mov dword ptr [eax], 0x401008; mov esp, ebp; pop ebp; ret` with H `and esp, -16; ret` (no pop: LOST past the
    call; the copy is one of a depth not known): not home; RS16_om_lost_copy_control, the store through ebp: home.
    RS16_rs_lost_store ("the same wherever relocsafe's walk loses esp"): G `push 0; call [0x403000]; mov dword ptr
    [esp], 0x401008; ret` (past the call esp in [entry - 4, entry]: the store may reach the slot): home in neither walk
    (so before too); RS16_rs_lost_store_control, the store at [esp - 4] (below esp at every depth): home in both.
    RS16_esp_operand_rows (R6, the gap): offsetmatch._esp_operand reads the row: fstp's store a write (capstone: a read,
    which R6 patched by name), pop m32's from esp after the increment (PM: before, R6 took [esp + 4] for pop's [esp +
    4] before it), cmpxchg's a read and write, fnsave's 108 bytes, lea's address, add's read and write.
    RS16_om_seh_cmpxchg (seh_store, the gap): `cmpxchg dword ptr fs:[0], ecx` stores to fs:[0] (a conditional write,
    the row's k): seh_store true (capstone's marks give a read: false before); the control `mov eax, dword ptr fs:[0]`
    (a load of a field TIB_NOSELF lists): false; with no row to read (no image), any fs: operand: true.
    Pins for the unit's own mutants its first cases left untested (build/scratch's rmut_rs16): RS16_ra_af_handed_five,
    F `mov eax, [esp]; call G; xor eax, eax; lahf; mov [0x403000], eax; ret`, G `mov ecx, eax; ret` (G is handed the
    return address and may leave it in AF, which the xor leaves undefined): home in neither walk, its control with `sub
    eax, eax` in both; RS16_ra_flags_handed_inc, the flags handed past `inc ecx` (AF defined from no value, CF still
    marked): neither, its control with `sub ecx, ecx` both; RS16_om_join_bp, two ebps joined before `mov esp, ebp; ret`:
    not home, its control one ebp: home; RS16_om_table_join_guard and RS16_om_table_join_cmp, a path with no guard (no
    compare) into a dispatch (a ja) another path guards: not home, their controls with a ret there: home; AD's:
    RS16_om_aligned_call (a call through a pointer at an aligned depth: LOST), RS16_om_bound_aligned (the bound's
    interval, then `and esp`: LOST), RS16_om_aligned_sub (the tag kept past sub and add: esp not known at the ret),
    RS16_om_aligned_twice (a second `and` adds its low bits), RS16_om_aligned_cap (`and esp, 0`: past ALIGN_CAP, LOST;
    an interval that wide would wrap onto the slot) with its control, and RS16_om_lost_mov_copy (`mov eax, esp` at a
    LOST depth: a copy not known): not home."""
    import offsetmatch as om
    import relocsafe as rs

    def g_home(h, extra=None):
        img = _OmImg({0x401100: h, **(extra or {})})
        return rs.finfo(img.read, 0x401100).ret_home, om.returns_home(img, 0x401100)

    def eo(h):
        img = _OmImg({0x401000: h + 'c3'})
        return om._esp_operand(om.Aligned(img, [(0x401000, 'x'), (0x401000 + len(h) // 2, 'ret')]), 0)

    def seh(h, with_image=True):
        img = _OmImg({0x401000: h + 'c3'})
        return om.seh_store(om.decode_detail(img, 0x401000), img if with_image else None)
    af = lambda zero: '8b0424' + '83c000' + zero + '9f' + 'a300304000' + 'c3'
    af_p = lambda zero: '8b0424' + '83c000' + zero + '9c' + '59' + '890d00304000' + 'c3'
    af_h = lambda zero: '8b0424' + '83c000' + zero + 'e8f3000000' + 'a300304000' + 'c3'
    join = lambda store, body='83ec04': ('55' + '89e5' + body + '49' + ('75fa' if body == '83ec04' else '75fc') + store
                                         + '89ec' + '5d' + 'c3')
    aligned = lambda mid: '55' + '89e5' + '83e4f0' + mid + '89ec' + '5d' + 'c3'
    af_f = lambda zero: '8b0424' + 'e8f8000000' + zero + '9f' + 'a300304000' + 'c3'
    le = lambda v: v.to_bytes(4, 'little').hex()
    t26 = lambda d: ('83f801' + '7709' + 'ff2485' + le(0x402000) + 'c3' + 'c3' + d + 'd10424' + 'c3',
                     {0x402000: le(0x40110c) + le(0x40110d) + le(0x401110)})
    t27 = lambda b: ('85c9' + '740e' + '83f801' + '770f' + 'ff2485' + le(0x402000) + 'c3' + 'c3' + b + 'd10424' + 'c3'
                     + 'c3', {0x402000: le(0x401110) + le(0x401111) + le(0x401114)})
    both = rs.RA_HOME and om.OM_RA_HOME
    cases = [
        ('RS16_ra_af_lahf', lambda: g_home(af('31c0')) == (False, False), both and rs.RA_AF_ON and rs.FLAGS_STRICT,
         'G `mov eax, [esp]; add eax, 0; xor eax, eax; lahf; mov [0x403000], eax; ret`: home in neither walk'),
        ('RS16_ra_af_lahf_control', lambda: g_home(af('29c0')) == (True, True), True,
         'the same with `sub eax, eax` (every flag defined from no value of it): home in both'),
        ('RS16_ra_af_pushfd', lambda: g_home(af_p('31c0')) == (False, False), both and rs.RA_AF_ON and rs.FLAGS_STRICT,
         'G `mov eax, [esp]; add eax, 0; xor eax, eax; pushfd; pop ecx; mov [0x403000], ecx; ret` (pushfd reads AF): '
         'home in neither walk'),
        ('RS16_ra_af_pushfd_control', lambda: g_home(af_p('29c0')) == (True, True), om.OM_RA_HOME and rs.RET_ESP,
         'the same with `sub eax, eax`: home in both (the frame walk loses esp at pushfd: finfo asks offsetmatch\'s '
         'walk, RET_ESP)'),
        ('RS16_ra_af_handed', lambda: g_home(af_h('31c0'), {0x401200: '9f' + 'c3'}) == (False, False),
         both and rs.RA_AF_ON and rs.FLAGS_STRICT,
         'F `mov eax, [esp]; add eax, 0; xor eax, eax; call G; mov [0x403000], eax; ret`, G `lahf; ret` (G is handed '
         'AF\'s mark, which it leaves in ah): home in neither walk'),
        ('RS16_ra_af_handed_control', lambda: g_home(af_h('29c0'), {0x401200: '9f' + 'c3'}) == (True, True), True,
         'the same with `sub eax, eax`: home in both'),
        ('RS16_index_scale2', lambda: g_home('89e1' + '83044d0000000003' + 'c3') == (True, True), True,
         'G `mov ecx, esp; add dword ptr [ecx*2], 3; ret` (an index of scale 2, no base: indexed, frame objects only, '
         'the ruling of 2026-12-29): home in both walks (I normalises scale 1 alone)'),
        ('RS16_om_ra_fdp', lambda: g_home(''.join(h for _, h in _A21_FDP)) == (False, False),
         both and rs.RA_FDP_FSW, 'AUD21B_ra_fdp\'s G (the return address in FDP, fnstenv): home in neither walk'),
        ('RS16_om_ra_fsw', lambda: g_home(''.join(h for _, h in _A21_FSW)) == (False, False),
         both and rs.RA_FDP_FSW, 'AUD21B_ra_fsw\'s G (its bits through ficom into FSW, fnstsw): home in neither walk'),
        ('RS16_om_join_depths', lambda: not g_home(join('c7042400000000'))[1],
         om.OM_RA_HOME and om.OM_LOST_ANY and not om.OM_ESP_ASSUMED,
         'G `push ebp; mov ebp, esp; L: sub esp, 4; dec ecx; jne L; mov dword ptr [esp], 0; mov esp, ebp; pop ebp; '
         'ret`: offsetmatch.returns_home(G) false (the store at a LOST depth placed "any")'),
        ('RS16_om_join_depths_control', lambda: g_home(join('c745fc00000000'))[1], True,
         'the same with the store through ebp (`mov dword ptr [ebp - 4], 0`): offsetmatch.returns_home(G) true'),
        ('RS16_om_join_push', lambda: not g_home(join('', '50'))[1],
         om.OM_RA_HOME and om.OM_LOST_ANY and not om.OM_ESP_ASSUMED,
         'G `push ebp; mov ebp, esp; L: push eax; dec ecx; jne L; mov esp, ebp; pop ebp; ret`: '
         'offsetmatch.returns_home(G) false (the pushes at a LOST depth placed "any")'),
        ('RS16_om_join_push_control', lambda: g_home('55' + '89e5' + '50' + '50' + '89ec' + '5d' + 'c3')[1], True,
         'the same with two pushes and no loop: offsetmatch.returns_home(G) true'),
        ('RS16_om_aligned_push', lambda: g_home(aligned('6808104000' * 2))[1],
         om.OM_ALIGNED or not (om.OM_LOST_ANY and om.OM_RA_HOME) or om.OM_ESP_ASSUMED,  # (AL alone: pushes at LOST)
         'G `push ebp; mov ebp, esp; and esp, -16; push 0x401008; push 0x401008; mov esp, ebp; pop ebp; ret`: '
         'offsetmatch.returns_home(G) true (AD: the pushes below the aligned esp)'),
        ('RS16_om_aligned_copy', lambda: not g_home(aligned('8d442408' + 'c70008104000'))[1],
         om.OM_RA_HOME and (om.OM_ALIGNED or om.OM_LOST_ANY or om.OM_ESP_ASSUMED),
         'the same with `lea eax, [esp + 8]; mov dword ptr [eax], 0x401008`: offsetmatch.returns_home(G) false'),
        ('RS16_om_aligned_copy_control', lambda: g_home(aligned('8d4424f8' + 'c70008104000'))[1],
         not om.OM_RA_HOME or not om.OM_ESP_ASSUMED and (om.OM_ALIGNED or not om.OM_LOST_ANY),
         'the same with `lea eax, [esp - 8]`: offsetmatch.returns_home(G) true'),
        ('RS16_om_lost_copy', lambda: not g_home('55' + '89e5' + 'e8f8000000' + '8d442408' + 'c70008104000' + '89ec'
                                                 + '5d' + 'c3', {0x401200: '83e4f0' + 'c3'})[1],
         om.OM_RA_HOME and (om.OM_LOST_ANY or not om.OM_CALLEE_LOST) and not om.OM_ESP_ASSUMED,
         'G `push ebp; mov ebp, esp; call H; lea eax, [esp + 8]; mov dword ptr [eax], 0x401008; mov esp, ebp; pop ebp; '
         'ret`, H `and esp, -16; ret`: offsetmatch.returns_home(G) false (a copy made at a LOST depth)'),
        ('RS16_om_lost_copy_control', lambda: g_home('55' + '89e5' + 'e8f8000000' + 'c745fc08104000' + '89ec' + '5d'
                                                     + 'c3', {0x401200: '83e4f0' + 'c3'})[1], True,
         'the same with `mov dword ptr [ebp - 4], 0x401008` for the copy and its store: true'),
        ('RS16_om_aligned_reach', lambda: not g_home(aligned('c744240808104000'))[1],
         om.OM_RA_HOME and (om.OM_ALIGNED or om.OM_LOST_ANY) and not om.OM_ESP_ASSUMED,
         'the same with `mov dword ptr [esp + 8], 0x401008` for the pushes (esp up to 15 bytes below ebp): '
         'offsetmatch.returns_home(G) false'),
        ('RS16_rs_lost_store', lambda: g_home('6a00' + 'ff1500304000' + 'c7042408104000' + 'c3') == (False, False),
         both and om.OM_ESP_BOUND and not om.OM_ESP_ASSUMED,  # (with the bound off, the assumption's None: not judged)
         'G `push 0; call [0x403000]; mov dword ptr [esp], 0x401008; ret`: home in neither walk'),
        ('RS16_rs_lost_store_control', lambda: g_home('6a00' + 'ff1500304000' + 'c74424fc08104000' + 'c3')
         == (True, True), True, 'the same with the store at [esp - 4]: home in both'),
        ('RS16_esp_operand_rows', lambda: [eo(h) for h in ('d95c2408', '8f442404', '0fb14c2404', 'dd3424', '8d442410',
                                                            '8344240401')]
         == [(8, 4, 'w'), (8, 4, 'w'), (4, 4, 'rw'), (0, 108, 'w'), (16, 4, 'lea'), (4, 4, 'rw')], rs.POP_SP_AFTER,
         'offsetmatch._esp_operand (R6) by the row: fstp [esp + 8] w, pop [esp + 4] at 8, cmpxchg [esp + 4], ecx rw, '
         'fnsave [esp] 108 bytes, lea [esp + 0x10], add [esp + 4], 1 rw'),
        ('RS16_om_seh_cmpxchg', lambda: seh('640fb10d00000000') and not seh('64a100000000')
         and seh('64a100000000', False), om.OM_ACCESS_ROWS,
         'seh_store by the row: `cmpxchg dword ptr fs:[0], ecx` true, `mov eax, dword ptr fs:[0]` false; no row: true'),
        # (unit rs16's own mutants: pins for what its first cases left untested)
        ('RS16_ra_af_handed_five', lambda: g_home(af_f('31c0'), {0x401200: '89c1' + 'c3'}) == (False, False),
         both and rs.RA_AF_ON and rs.FLAGS_STRICT,
         'F `mov eax, [esp]; call G; xor eax, eax; lahf; mov [0x403000], eax; ret`, G `mov ecx, eax; ret` (handed the '
         'return address: it may leave it in AF, which the xor leaves undefined): home in neither walk'),
        ('RS16_ra_af_handed_five_control', lambda: g_home(af_f('29c0'), {0x401200: '89c1' + 'c3'}) == (True, True),
         True, 'the same with `sub eax, eax`: home in both'),
        ('RS16_ra_flags_handed_inc', lambda: g_home('8b0424' + '83c000' + 'b800000000' + '41' + 'e8ef000000'
                                                    + 'a300304000' + 'c3', {0x401200: '9f' + 'c3'}) == (False, False),
         both and rs.RA_FLAGS_ON,
         'F `mov eax, [esp]; add eax, 0; mov eax, 0; inc ecx; call G; mov [0x403000], eax; ret`, G `lahf; ret` '
         '(the inc defines AF from no value of it, CF keeps the mark: G is handed the flags): home in neither walk'),
        ('RS16_ra_flags_handed_inc_control', lambda: g_home('8b0424' + '83c000' + 'b800000000' + '29c9' + 'e8ee000000'
                                                            + 'a300304000' + 'c3', {0x401200: '9f' + 'c3'})
         == (True, True), True, 'the same with `sub ecx, ecx` (every flag defined): home in both'),
        ('RS16_om_join_bp', lambda: not g_home('85c9' + '7404' + '89e5' + 'eb04' + '8d6c24f8' + '89ec' + 'c3')[1],
         om.OM_RA_HOME,
         'G `test ecx, ecx; je B; mov ebp, esp; jmp J; B: lea ebp, [esp - 8]; J: mov esp, ebp; ret`: '
         'offsetmatch.returns_home(G) false (the join of two ebps: not known)'),
        ('RS16_om_join_bp_control', lambda: g_home('85c9' + '7404' + '89e5' + 'eb04' + '89e5' + '9090' + '89ec'
                                                   + 'c3')[1], True,
         'the same with `mov ebp, esp; nop; nop` at B: true'),
        ('RS16_om_table_join_guard', lambda: not g_home(*t26('ebf5'))[1],
         om.OM_RA_HOME and om.OM_CALLEE_LOST,  # (a dispatch not known: with CALLEE_LOST off the assumption's case)
         'G `cmp eax, 1; ja D; L: jmp [eax*4 + T]; ret; ret; D: jmp L; rol dword ptr [esp], 1; ret` (T: both rets and '
         'the rol): offsetmatch.returns_home(G) false (D reaches L with no guard: the dispatch not known)'),
        ('RS16_om_table_join_guard_control', lambda: g_home(*t26('c390'))[1], om.OM_TABLES,  # (no table: LOST)
         'the same with `ret` at D: true (the guard dominates L)'),
        ('RS16_om_table_join_cmp', lambda: not g_home(*t27('ebf3'))[1], om.OM_RA_HOME and om.OM_CALLEE_LOST,
         'G `test ecx, ecx; je B; cmp eax, 1; J: ja D; jmp [eax*4 + T]; ret; ret; B: jmp J; rol dword ptr [esp], 1; '
         'ret; D: ret`: offsetmatch.returns_home(G) false (B reaches the ja with no compare)'),
        ('RS16_om_table_join_cmp_control', lambda: g_home(*t27('c390'))[1], om.OM_TABLES,
         'the same with `ret` at B: true'),
        ('RS16_om_aligned_call', lambda: not g_home(aligned('ff1500304000' + 'c784240001000008104000'))[1],
         om.OM_RA_HOME and om.OM_LOST_ANY and not om.OM_ESP_ASSUMED,
         'G `push ebp; mov ebp, esp; and esp, -16; call [0x403000]; mov dword ptr [esp + 0x100], 0x401008; mov esp, '
         'ebp; pop ebp; ret`: offsetmatch.returns_home(G) false (AD: a call through a pointer at an aligned depth: '
         'LOST, not the bound\'s interval)'),
        ('RS16_om_bound_aligned', lambda: not g_home('55' + '89e5' + 'ff1500304000' + '83e4f0'
                                                     + 'c784240001000008104000' + '89ec' + '5d' + 'c3')[1],
         om.OM_RA_HOME and om.OM_LOST_ANY and not om.OM_ESP_ASSUMED,  # (LOST either way: AL's "any")
         'the same with the call before the `and` (the bound\'s interval, then aligned): false (LOST)'),
        ('RS16_om_aligned_sub', lambda: not g_home('83e4f0' + '83ec04' + '83c404' + 'c3')[1],
         om.OM_RA_HOME and not om.OM_ESP_ASSUMED,  # (the assumption: `and esp` a depth not known, not judged)
         'G `and esp, -16; sub esp, 4; add esp, 4; ret`: offsetmatch.returns_home(G) false (the interval keeps its '
         'tag: esp is not known at the ret)'),
        ('RS16_om_aligned_twice', lambda: not g_home(aligned('81e400ffffff' + 'c784240001000008104000'))[1],
         om.OM_RA_HOME and (om.OM_ALIGNED or om.OM_LOST_ANY) and not om.OM_ESP_ASSUMED,
         'G `push ebp; mov ebp, esp; and esp, -16; and esp, -256; mov dword ptr [esp + 0x100], 0x401008; mov esp, ebp; '
         'pop ebp; ret`: offsetmatch.returns_home(G) false (the second `and` adds its low bits)'),
        ('RS16_om_aligned_cap', lambda: not g_home('55' + '89e5' + '83e400' + 'c74424f008104000' + '89ec' + '5d'
                                                   + 'c3')[1],
         om.OM_RA_HOME and om.OM_LOST_ANY and not om.OM_ESP_ASSUMED,
         'G `push ebp; mov ebp, esp; and esp, 0; mov dword ptr [esp - 0x10], 0x401008; mov esp, ebp; pop ebp; ret`: '
         'offsetmatch.returns_home(G) false (a mask past ALIGN_CAP: LOST; an interval of 2^32 bytes would wrap onto '
         'the slot, which its bounds do not show)'),
        ('RS16_om_aligned_cap_control', lambda: g_home(aligned('c74424f008104000'))[1],
         not om.OM_RA_HOME or om.OM_ESP_ASSUMED or om.OM_ALIGNED or not om.OM_LOST_ANY,  # (AL alone: LOST, "any")
         'the same with `and esp, -16`: true (the store below esp at every depth)'),
        ('RS16_om_lost_mov_copy', lambda: not g_home('55' + '89e5' + 'e8f8000000' + '89e0' + 'c7400808104000' + '89ec'
                                                     + '5d' + 'c3', {0x401200: '83e4f0' + 'c3'})[1],
         om.OM_RA_HOME and (om.OM_LOST_ANY or not om.OM_CALLEE_LOST) and not om.OM_ESP_ASSUMED,
         'RS16_om_lost_copy\'s G with `mov eax, esp; mov dword ptr [eax + 8], 0x401008`: false'),
    ]
    out = []
    for name, test, ok, what in cases:
        if not ok:
            XFAIL.add(name)  # (a pin of a fix its switch turns off)
        out.append((name, test, what))
    return out


def decode_cases():  # noqa: F811 (the audit aud21b's cases and unit rs16's pins appended)
    return _aud16b_decode_cases() + rs9_cases() + rs9_esp_cases() + rs9_seh_cases() + rs10_table_cases() \
        + aud17b_cases() + aud17b_pins() + rs11_esp_cases() + rs11_cycle_cases() + rs11_section_cases() \
        + aud18b_cases() + rs13_cycle_cases() + rs13_trap_cases() + rs13_tail_cases() + rs13_fip_pins() \
        + _rs14_aud19b_cases() + rs14_live_cases() + rs14_ra_cases() + _rs14_xfail() + rs14_pins() + aud20b_cases() \
        + rs15_cases() + rs15_row_cases() + aud21b_cases() + rs16_cases()


def main():
    import relocsafe
    failed = 0
    xfailed = 0
    assumed = 0
    for name, test, what in decode_cases() + site_cases() + order_cases():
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
        saved = {k: getattr(relocsafe, k) for k in CASE_SWITCHES.get(name, {})}
        for k, val in CASE_SWITCHES.get(name, {}).items():
            setattr(relocsafe, k, val)
        try:
            (eff, moved), v = run(CASES[name], name in STUB_CALLEES, RET_LIVE.get(name), CALLEE_CODE.get(name),
                                  IAT.get(name), FUNCS.get(name))
        finally:
            for k, val in saved.items():
                setattr(relocsafe, k, val)
        why = []
        if not eff or moved != (name not in NO_RELOC):
            why.append(f"precondition: reccmp's effective flag {eff}, relocations {moved}")
        if v.safe != safe:
            why.append(f"verdict {'safe' if v.safe else 'rejected'}, expected {'safe' if safe else 'rejected'}")
        if phrase and not any(phrase in x for x in v.rejects):
            why.append(f"no rejection says {phrase!r}")
        if name in HOIST_VARIANTS:
            rows = CASES[name][0]
            m = {a: bytes.fromhex(b) for a, _, b in rows}
            side = relocsafe.Side([(a, t) for a, t, _ in rows], _rd(lambda a, n, m=m: (m[a] + bytes(16))[:n]))
            got = len(relocsafe.hoist_variants(side, [(a, t) for a, t, _ in rows], side.read, None))
            if got != HOIST_VARIANTS[name]:
                why.append(f"hoist_variants gives {got} variants, expected {HOIST_VARIANTS[name]}")
        if name in ASSUMES:
            print(f"ASSUMES {name} ({ASSUMES[name]}): "
                  + ("holds even without the assumption" if not why else "wrong only where the assumption excludes")
                  + f": {'safe' if v.safe else 'rejected'}" + ("; " + "; ".join(why) if why else ""))
            assumed += 1
            continue
        tag = ('XPASS' if not why else 'XFAIL') if name in XFAIL else ('ok  ' if not why else 'FAIL')
        print(f"{tag} {name}: {'safe' if v.safe else 'rejected'}"
              + (f" ({v.rejects[0][:150]})" if v.rejects else "") + ("; " + "; ".join(why) if why else ""))
        if name in XFAIL:
            xfailed += bool(why)
        else:
            failed += bool(why)
    total = len(EXPECT) + len(site_cases()) + len(decode_cases()) + len(order_cases()) - assumed
    print(f"{total - failed - xfailed}/{total} passed" + (f", {xfailed} expected failures (XFAIL)" if xfailed else "")
          + (f"; {assumed} case{'s' if assumed > 1 else ''} showing an assumption (ASSUMES, not counted)"
             if assumed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
