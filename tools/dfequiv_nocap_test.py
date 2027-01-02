#!/usr/bin/env python3
"""Counterexamples to tools/dfequiv.py's callee-capture rule (NOCAP, "Callees that keep no copy of the
frame's address", unit esc1), from the independent audit of it (unit aud3, 2026-12-29).

  tools/dfequiv_nocap_test.py [--no-implicit] [--no-argreads] [--no-argvals] [--no-nonnull] [--no-own-esp]
                              [--no-oe-ret] [--no-oe-flow] [--no-oe-guess] [--no-oe-chain] [--no-callee-saved]
                              [--no-dead-frame] [--no-tib-strict] [--no-dead-stale] [--no-cookie-flow]
                              [--no-frame0] [--no-oe-table] [--no-fault-esp] [--no-cookie-exact] [--no-call-ebp]
                              [--no-tib-given] [--no-fault-align] [--no-end-align] [--no-tib-exact]
                              [--no-tib-self] [--no-stale-any] [--no-seh-handler] [--no-seh-restore]
                              [--no-code-ro] [--no-fault-ctx] [--no-fpstat] [--no-fpstat-ret] [--seh-outside]
                              [--no-seh-deep] [--no-fault-deep] [--no-fpstat-fop] [--no-fpstat-call]
                              [--no-fpstat-mask] [--no-fpstat-undef] [--no-fpstat-fip] [--seh-scope]
                              [--seh-scope-abi] [--fpstat-undef] [--fpstat-push] [--no-fpstat-push] [--no-fpstat-ctl]
                              [--no-fpstat-fip-pair] [--no-seh-scope] [--no-fault-kernel] [--no-fault-cpuid]
                              [--no-fpstat-entry] [--seh-callee-frame] [--no-seh-callee-frame] [NAME ...]
                                                          (in the dev shell: it needs capstone; --no-own-esp: dfequiv's
                                                          OWN_ESP off, on by default since 2026-12-29, see below;
                                                          --no-oe-ret, --no-oe-flow: its OE_RET or OE_FLOW off, unit
                                                          fx4's F4 and F5 in OWN_ESP's check; --no-oe-guess,
                                                          --no-oe-chain: its OE_GUESS or OE_CHAIN off, unit fx5's;
                                                          --no-callee-saved: its CALLEE_SAVED off, on by default
                                                          since 2026-12-30; --callee-saved is kept, the default;
                                                          --no-dead-frame: its DEAD_FRAME off, unit fx5's, on by
                                                          default since 2026-12-30; --dead-frame is kept;
                                                          --no-oe-table, --no-fault-esp, --no-cookie-exact: unit
                                                          fx7's OE_TABLE, FAULT_ESP, COOKIE_EXACT off, see below;
                                                          --no-call-ebp, --no-tib-given, --no-fault-align,
                                                          --no-end-align: unit fx8's CALL_EBP, TIB_GIVEN,
                                                          FAULT_ALIGN, END_ALIGN off; --no-tib-exact,
                                                          --no-tib-self: unit fx9's TIB_EXACT, TIB_SELF off;
                                                          --no-stale-any: unit fx10's STALE_ANY off;
                                                          --no-seh-handler, --no-seh-restore, --no-code-ro,
                                                          --no-fault-ctx: unit fx13's SEH_HANDLER, SEH_RESTORE,
                                                          CODE_RO, FAULT_CTX off; --no-fpstat, --no-fpstat-ret:
                                                          unit fx14's FPSTAT, its ret half, off; --seh-outside:
                                                          its SEH_OUTSIDE on, off since decision 178;
                                                          --no-seh-deep, --no-fault-deep: its SEH_DEEP, FAULT_DEEP
                                                          off, on since decisions 177 and 179 (--seh-deep and
                                                          --fault-deep are kept, the defaults);
                                                          --no-fpstat-fop, --no-fpstat-call, --no-fpstat-mask:
                                                          unit fx15's FPSTAT_FOP, FPSTAT_CALL, FPSTAT_MASK off;
                                                          --no-fpstat-undef: its FPSTAT_UNDEF off, on since
                                                          decision 181, which accepted its assumption
                                                          (--fpstat-undef is kept, the default); --no-fpstat-fip:
                                                          unit fx16's FPSTAT_FIP off; --seh-scope: its SEH_SCOPE on,
                                                          off since unit fx17 (the integrator's ruling; the
                                                          P_aud18a_scope_* pins then run, expected failures;
                                                          --no-seh-scope is kept, the default); --seh-scope-abi:
                                                          its SEH_SCOPE_ABI on, an assumption for the maintainer,
                                                          and SEH_SCOPE with it; --no-fpstat-push: unit fx17's
                                                          FPSTAT_PUSH off, on since unit fx18 (decision 186; its
                                                          --fpstat-push is kept, the default); --no-fpstat-ctl,
                                                          --no-fpstat-fip-pair: its FPSTAT_CTL (the integrator's
                                                          ruling) and FPSTAT_FIP_PAIR (decision 185: FIP by the
                                                          offset, as unit fx16 had it) off; --no-fault-kernel: its
                                                          FAULT_KERNEL off; --no-fault-cpuid, --no-fpstat-entry:
                                                          unit fx18's FAULT_CPUID (the integrator's ruling: cpuid
                                                          and rdtsc in FAULT_KERNEL's list) and FPSTAT_ENTRY
                                                          (decision 186's entry state) off; --no-seh-callee-frame:
                                                          its SEH_CALLEE_FRAME off, on since decision 189, for the
                                                          comparisons only (--seh-callee-frame is kept, the default))
  tools/dfequiv_nocap_test.py --mutants                   the checks of IMPLICIT, ARGREADS, the callee's own view of
                                                          the frame (W), PA, the aligned frames' (AW, AS2), ARGVALS,
                                                          NONNULL and OWN_ESP's (N, with it on) taken out one at a
                                                          time (see below)

dfequiv's IMPLICIT switch ("Control dependence" in its docstring) is on by default since 2026-12-29: the
control-dependence cases below must be UNPROVEN with the rule on and off, and their controls still proven;
a run without options fails when dfequiv has the switch off (DFEQUIV_NO_IMPLICIT=1 in the environment, or
dfequiv's default changed back). --no-implicit turns it off and expects the five cases as XFAIL, as on
esc1's code.

Each case is a synthetic pair of callers, the original and ours, that differ only in the order of a
store to a local and a load through a pointer, with the callees they share. The test runs both sides
on a small concrete x86 interpreter (Emu below, the instructions the cases use) and asserts that they
really return different values (the pointer does reach the local), then asks dfequiv for a verdict:
it must be UNPROVEN with the rule on (the sound answer) and, as a control, with --no-nocap (the
pre-escape rule of 2026-12-15, as on main). Each counterexample has a control beside it, the same
caller with the one thing that keeps the address taken out: both sides then agree concretely, and the
rule on proves the pair (so the counterexample fails for its own reason, not another).

Images: the caller at 0x700000, the callees at 0x700900, 0x700a00, ... (sorted by name), an identity
table (byte k = k) at 0x700e00, the "global" cell at 0x700f00. The two images are the run's IMAGES, so
0x700f00 is inside an image, as a .data global is in a real run (dfequiv's in_image). The callers'
frame: `sub esp, 0x20`, locals at [esp+0x10..0x1f], arguments from [esp+0x24].

Expected failures on esc1's code (XFAIL; each PROVEN with the rule on, UNPROVEN without it; fixed since, all but
X0_control, which was lost rightly and is proved again by ARGREADS (below); the control-dependence ones need
IMPLICIT, the others are fixed in the rule):
  P_ebp_to_global      a plain ebp frame calls KE, which stores ebp to a global. nocap_callee's fallback
                       for "only a frame pointer in ebp" turns every failure that does not start with
                       "the callee" into "keeps nothing", the NoCapFail of a store the analysis saw too,
                       and in a plain frame as well as an aligned one.
  PA_aligned_ebp       the same in an aligned frame. On main (rule off) a callee that was analysed and
                       reads ebp is a leak (Exec.i_call); the fallback makes the rule weaker than main.
                       The two sides differ when (esp0 - 4) % 16 == 0.
  A_table_launder      no callee: the frame address laundered byte by byte through an identity table.
                       nc_load_clean takes a load through a frame-derived address as clean when tc is
                       empty (tc_ptr), but a load's value can be a function of its address.
  I_own_arg_nested     the callee KX overwrites its own argument through a pointer to it (KW(&arg)),
  I_own_arg_rep        or with rep stos, then stores the caller's frame address through the argument.
                       In a callee's analysis arg_cell uses the top-level function's ESCAPE_ARGS (False
                       here), so the reload has the version ver0 and nc_argptr takes it as the entry
                       value: the store is recorded as a write into the caller's object, not as a store
                       to a global.
  IP_out_arg_rep       the caller overwrites its own outgoing argument cell (rep stos) after pushing it;
                       Exec.nc_call maps the callee's write into "argument 0's object" through the last
                       plain store to the cell in allstores, which is the stale push.
  E2_push_ret          the callee is `push K1; ret`: a jump to K1, which keeps the address.
                       nocap_analyse does not check that esp at a ret is the entry esp.
  E1_join_depth        the callee's stack depth differs at a join (a push on one arm only, balanced by a
                       second branch on the same condition); Func.depths() takes the first path's depth
                       and nocap_analyse does not check the depths' consistency, so the read of the
                       argument on the other path is modelled as a read of the return address cell.
  S1_add_esp_neg       the caller allocates with `add esp, -0x10` the cells where a callee left a copy;
  S2_callee_add_esp_neg  likewise a later callee for its uninitialised local. nc_expose runs only for
                       `sub esp, imm`.
  X_argx_container_of  argx: the caller's local L (a frame address) lies above the outgoing arguments,
                       so its bytes count as the callee's "incoming argument bytes" that no pointer
                       reaches; the callee reads L through &L2 - 8 (container_of) and stores it.
  B_store_address      no callee: the function stores constants through addresses made from the bits of
                       its frame address (a clean value through a frame-derived pointer is no escape in
                       nc_store), then reads the bits back from constant addresses (clean: in_image) and
                       rebuilds the address in eax.
  B_branch_rebuild     no callee: the function rebuilds its frame address in eax bit by bit from branches
                       on it (eax is made of constants only), then uses eax as a pointer. A gap of the
                       pre-escape rule of 2026-12-15 (PROVEN with the rule off too, as on main), which
                       the callee-capture rule inherits: neither follows control dependence in the
                       function itself (a callee's analysis refuses a branch on a frame-derived value).
  B_branch_store       control dependence again (esc1b), a gap of the callee-capture rule only: bit b of the
                       address decides whether a constant is stored to the byte 0x700f40 + b, which is read
                       back from its constant address (the 2026-12-15 rule loads nothing clean after the lea).
  B_branch_call        likewise, the constant stored by a callee (KST) called under the branch.
  B_branch_shift0      as B_branch_rebuild (main too), the branch on flags that a shift by a count of 0 left
                       as `test edx, bit` set them (the flags model's shift by cl replaces them; IMPLICIT
                       takes the older ones along).
  B_branch_dec_cf      as B_branch_rebuild (main too), `jb` on the CF of `cmp ecx, 1` (ecx: a bit of the
                       address) across `dec esi`, which keeps CF.
                       These five pass with IMPLICIT (the default); beside them, three controls that must
                       still prove with it: B0_counter_control (a loop whose counter is not frame-derived reloads the
                       pointer), B0_array_control (a loop on such a counter fills a local array, indexed
                       `[esp + 4 * ecx]`) and B0_join_control (a branch on the address, the pointer loaded
                       where the branches rejoin and used after it). Each check of IMPLICIT, taken out,
                       makes one of them fail: `--mutants` runs dfequiv with each taken out in turn.
The flags after a shift by a count that may be 0 (unit dfs1; esc1b's finding, on main too; each PROVEN before):
  F_shift0_flags       no frame address: `cmp eax, K; shl ebx, cl; je` with K the argument on one side and K + 1
                       on the other, cl 0 (the identity table's byte 0): the shift leaves the cmp's ZF, so the
                       branches differ; the flags model took the shift's flags as a function of ebx and cl.
  F_shift0_flags_block the same with a block boundary between the cmp and the shift (`jmp X; X:`): the flags
                       liveness took the shift as killing them, so X started from the same flags on both sides.
  B_setcc_shift0       NOCAP's data flow: eax rebuilt from `setne bl` after `test edx, 1 << b; shl esi, cl`, edx
                       the frame address, cl 0: clean() took setne as a function of esi and cl.
                       --mutants drops the old flags from the shift's node (these and B_branch_shift0 then fail)
                       and the liveness rule (F_shift0_flags_block fails).
An entry block that a loop enters (unit dfs1; PROVEN before, on esc1's code too):
  I_entry_loop         the callee KL is a loop from its first instruction, storing ecx at [ecx] and stepping
                       ecx by 4: given &L - 4, it stores &L into L. nc_argptr took the entry block's ecx,
                       in(0, ecx), as the argument's value on every pass, so the caller tainted [&L - 4]
                       only. I0_entry_loop_control: the loop without the stores. --mutants puts the old
                       test back.
A callee's reads through its arguments (ARGREADS, unit dfs1; on by default, --no-argreads turns it off): a load
at an argument's entry value plus a constant reads the caller's cell, clean when that cell is. Each case below
stores &L in the global through such a read; each check, taken out (--mutants), lets one of them be PROVEN:
  R_read_tainted_cell  the cell read holds &L (the caller's tc: Exec.nc_read_cell);
  R_read_below_esp     the pointer is to a cell below the caller's esp, where the callee pushed &L (nc_read_cell);
  R_read_after_write   the callee first stores its argument into the object of another (nc_argread_ok);
  R_read_own_arg       the pointer is to the callee's own argument cell, where it stored &L (nc_own_args_given);
  R_nested_after_write the read is a nested callee's, after the callee's write (Exec.nc_reads);
  R_tail_after_write   the read is a tail-called target's, through ecx, after the callee's write (nc_block_end).
  The controls R0_nested_control and R0_tail_control (a clean cell read through a nested call and a tail jump)
  and X0_control prove with ARGREADS only (XFAIL with --no-argreads).
The flags after `sub esp`, and the flags a call or a division left (unit flg1, "Flags after sub esp" in dfequiv;
each PROVEN before but C_flags_callee and the two controls):
  F_sub_esp_flags      dfs1's reproduction, no frame address: `cmp eax, 0x1234; sub esp, 8; je` against `sub esp, 8;
                       cmp eax, 0x1234; je`: Exec.i_sub set no flags for `sub esp, imm` outside an aligned frame.
  F_call_inc_cf        `cmp eax, K; push 1; call KFR; inc ecx; jb`, K the argument on one side and K + 1 on the
                       other, KFR `ret 4`: inc keeps the CF the call left (the cmp's), which the flags model took
                       as the block's entry flags; F_call_inc_cf_block the same with `jmp X; X:` before the jb (the
                       flags at a block's exit), F_div_dec_cf with `div ecx` (the Emu leaves the flags: the SDM has
                       them undefined) and `dec ebx`, F_call_shift0 with `shl ebx, cl` (cl 0) and je. The control
                       F0_call_dec_zf_control (`call KFR; dec ecx; jne`: dec's own ZF) still proves.
  C_flags_callee       NOCAP: 32 times `lea edx, &L; test edx, 1 << b; mov edx, 0; push b; call KFL`, KFL setne
                       and ors the bit into the global, which the caller then holds &L in: a callee reading the
                       flags it is given is still analysed with them (flags_read).
  C_flags_passthrough  the same with `call KFN; call KFL`, KFN `ret` (given nothing frame-derived, it reads no
                       flags and leaves them): the flags after a call were taken as clean.
  C_flags_tail         the bit tested by the callee KFT, given edx = &L, which tail-jumps to KFL: a tail jump
                       gave its target the flags as clean.
  C0_flags_unread_control  a callee the analysis cannot follow (KFU: `cmp ecx, 0; bt ecx, 0`, bt unmodelled),
                       reading no flags, called right after `sub esp` with the frame's address made and gone:
                       PROVEN, and UNPROVEN with the naive fix (the flags of `sub esp` handed to every callee).
  --mutants takes out each piece: `sub esp`'s flags, the flu leaf (Exec.fold), flags_undef's refusals (a branch, a
  block exit, after a division, after a shift by cl), inc/dec keeping CF only, flags_read either way, Exec.flt and
  the tail jump's flags.
Caught on esc1's code, and kept here because esc1's own selftest does not cover them (each fails once
its check is taken out of dfequiv.py, and no case of --selftest-nocap does; aud3's mutation run):
  C_branch_bits        the callee rebuilds the address from branches on it and stores the rebuilt value
                       (the refusal of a branch on a frame-derived value, Exec.nc_block_end);
  C_arg_bytes          the callee copies the address into its other argument cell, which the caller then
                       reads (the argument bytes a callee leaves tainted, nocap_callee's second result).
The audit of worker/dfs1 (unit aud4a, 2026-12-29). Each PROVEN on 8faada0e with the rule on, UNPROVEN off, the two sides
differing concretely; all fixed by unit nc2 (AUD4A_OPEN, the expected failures while one is open, is empty):
  W_ptr_own_arg        a callee's store of a frame-derived value through an argument's pointer is recorded in its
  W_ptr_own_arg_ret    writes (Exec.nc_store) and nowhere else, so its own tc misses it where that pointer reaches its
  W_ptr_caller_local   own view of the frame, [esp0 + 4 ...): the caller passes edx = the address of its outgoing
  W_ptr_nested         argument cell (or of its local M) and ecx = &L; the callee stores ecx through edx and reads the
                       cell back through esp as clean (into the global; returned in eax; M at [esp+0x18]; the store
                       made by a nested callee KS2, mapped into writes by Exec.nc_call). Controls W0_control,
                       W0_ret_control.
  R_nested_own_view    ARGREADS's form of the same hole (PROVEN with ARGREADS only): after that write the callee hands
                       its own view of M, [esp0+0x18], to KR, and Exec.nc_read_cell finds no taint there.
                       Fixed (unit nc2): after such a write the cells [esp0 + 4, ...) of the callee's view are deep
                       (Exec.nc_argw): tc_hit has them all, ARGREADS too (dfequiv's "The callee's own view of the frame").
                       Its neighbours (unit nc2; each PROVEN on 8faada0e, a --mutants entry for each check):
  W_ptr_below_esp      the caller's pointer is below its esp, into the callee's own frame (KBW reads it back as its
                       uninitialised local): the caller now refuses a write below its esp (Exec.nc_write_target_ok);
  W_nested_unanalysed  after the write into its own argument cell the callee, holding nothing tainted, calls KA, which
                       reads that cell as its second argument: deep is handed on (Exec.nc_callee_deep), and a callee
                       given deep cells is analysed; control W0_nested_control (KA0 reads nothing);
  W_tail_target        the same read by a tail-called target (KA2); control W0_tail_control;
  W_rep_source         a rep movsd copies the cell to the global (a count of 1; W_rep_source_count: a count loaded, so
  W_rep_source_count   not known: nc_rep's upward range);
  W_indexed_load       an indexed load [esp + 4 * eax + 4] reads it, eax a clean load (tc_empty).
  D_aligned_entry_region  deep from the caller (dfequiv's `deep`, computed but never consulted before unit nc2): an
                       aligned frame stores &L into its own incoming argument cell, which KD reads at [esp+0x30] at one
                       entry esp of four; the callee's tc names the aligned region's cells only. Control
                       D0_aligned_control (the cell not written).
  I_own_arg_pre_args   aud3's I fix (ESCAPE_ARGS True in a callee's analysis) bypassed: Exec.version takes
  I_own_arg_pre_args_nested  arg_cell(a, pre=True), which ignores ESCAPE_ARGS, in a block of Func.pre_args (before
                       an instruction taking an argument's address, LATE). The callee overwrites its own argument cell
                       through the caller's pointer edx (or a nested callee does), reloads it as ver0, the entry value
                       (nc_argptr), and stores &L through it as "into argument 0's object" (the caller taints M; the
                       store went to the global). Control I0_pre_args_control; I_own_arg_no_late_lea (no LATE) is
                       refused, as aud3's fix has it. Fixed (unit nc2): Exec.version uses pre_args only outside a
                       callee's analysis (a --mutants entry puts pre_args back). I_own_arg_pre_args_rep (unit nc2,
                       PROVEN on 8faada0e too): the same overwrite by a rep stos through edi = edx, which only the
                       block's barrier records.
aud4a's re-check of nc2's fixes (worker/fx2, 2026-12-29), fixed by nc2's second round (AUD4A_OPEN is empty again): each
was PROVEN with the rule on (ARGREADS and IMPLICIT on or off, but for the one marked), UNPROVEN off, the sides differing
concretely, and PROVEN on 24a7a22f too (before nc2). All four are in aligned frames, where an ESP0 cell below the
pre-alignment esp lies in the aligned region, at a place relative to A that the alignment decides:
  A_write_below_esp_aligned  W_ptr_below_esp's neighbour: the aligned frame hands KBA edx = ebp - 0x40, below its esp,
                       and KBA stores ecx = &L there and reads its own local [esp] (the same cell at one entry esp of
                       four) into the global. Exec.nc_write_target_ok's aligned clause takes every ESP0 cell to lie at
                       or above esp while esp is in the aligned region. A_write_below_esp_aligned_callee: the same from
                       an aligned callee KAC. Controls A0_write_below_esp_aligned_control, A0_..._callee_control: edx
                       = ebp + 8, the entry region, above esp (the write a fix must still take; KBA's local holds no
                       copy then).
  A_stale_below_align  D_aligned_entry_region's neighbour: two pushes of &arg0 popped before the prologue leave a copy
                       at esp0 - 8 (in tc), below the pre-alignment esp; nc_callee_deep's aligned clause gives the
                       callee [A, ...) only, and below_t counts A cells only, so KSA's read of A - 4 (the copy, at one
                       entry esp of four) is clean; it computes &L from it. Control A0_stale_below_align_control (the
                       pushes of 0). A_stale_below_align_read, ARGREADS's form (PROVEN with ARGREADS only): the frame
                       hands KRA a pointer to A - 4, an A cell, which Exec.nc_read_cell finds clean (the copy is
                       named (esp0, -8)); control A0_stale_below_align_read_control. The prover refuses a direct
                       access below the pre-alignment esp after the alignment ("entry-frame access below esp"), so a
                       callee is needed in each.
  Fixed (unit nc2's second round; a --mutants entry for each part): Exec.nc_write_target_ok's aligned clause bounds the
  cell written, o + d >= max(0, esp's offset from A) (A_write_below_esp_aligned*); Exec.nc_rebase names tc's bytes on
  the new base at `and esp` (A_stale_below_align*) and at `mov esp, ebp` (below the pre-alignment esp only). nc2's
  neighbours, each PROVEN on bdc1d4a7: A_write_below_esp_aligned_offset (edx = ebp + 8, KBO writes [edx - 0x48]: the
  bound is on the cell, not the pointer; control A0_..._offset_control), A_stale_after_restore (a push of &M in the
  aligned region read back through esp after `mov esp, ebp`, an entry-esp name; control A0_stale_after_restore_control),
  A_padding_wide (`and esp, -64`: 60 bytes of padding, of which tc had 16; KXP leaves &arg0 there before the frame;
  control A0_padding_wide_control). A0_restore_padding_control: the padding renamed at the restore must not reach the
  saved ebp (an aligned callee popping ebp after `mov esp, ebp`, analysed with below: BoxGeom::SqrDistance was lost to
  that).
Closed by nc2's fixes (each PROVEN on 24a7a22f): W_pop_mem and W_add_mem (`pop dword [edx]`, `add [edx], ecx` as the
write into M: every store goes through Exec.store), I_pre_args_callee_nested (KQ's pre_args block reached through a
nested call from KQN, which hands it edx = the address of KQ's own argument cell).
An assumption the pre-escape rule shares (PROVEN with the rule on and off): N_given_nothing_esp_ret, a callee given
nothing frame-derived (so not analysed: "its results are clean") returns lea eax, [esp+0x14], the caller's &L, made
from its own esp. Checked by dfequiv's OWN_ESP (unit nc2; off by default: OWN_ESP_CASES are expected failures unless
--own-esp, which this harness passes on), with its neighbours N_nested (KEN gets it from KER2), N_tail (KET jumps to
KER), N_esp_copied (`mov eax, esp; add eax, 0x14`), N_store (KES stores it in the global) and N_frame_pointer_pushed
(KEP hands its ebp, set from esp, to KEQ, which returns ebp + 0x18); controls
N0_own_frame_control (the address of the callee's own local: its object) and N0_ebp_register_control (ebp loaded
from an argument cell and returned: a register like any other, not a frame pointer). N_read_as_argument
(NC2_ASSUMED, expected to fail in every run until unit fx5) is what OWN_ESP still assumes: KEA reads [esp+0x14] (L)
as its fifth argument, so taking its address is taking its own argument's; with DEAD_FRAME on (unit fx5) the address
of its argument cell it returns is followed into the caller, and the case is refused (DEAD_FRAME_CLOSES).
Refused today, kept because nothing else pins them: R_twice_cache (the same callee twice, the cell clean at the first
call, holding &L at the second; control R0_twice_control), R_negative_offset, R_past_frame (a read at arg - 8, at arg +
0x14 into the caller's own incoming argument cell), R_nested_tainted_cell, R_read_straddle ([&N - 1] >> 8 is &L) and
R_tail_changed_arg (ecx changed before the tail jump), the last three each caught by a --mutants entry; and IMPLICIT's
B_loop_count (a loop counting up to the address), B_branch_flags_block, B_rejoin_at_call, B_nested_clean_inner (XFAIL
with --no-implicit; all but B_rejoin_at_call main's gap too), control B0_unchanged_control. F0_fallback_nested_control
documents that the summary a refused read falls back to is not --no-argreads's: KFB's own read is refused, and its
re-analysis without argreads still takes KR's read of KFB's own local as clean (PROVEN; with --no-argreads UNPROVEN).

Unit wb1 (2026-12-29): ARGVALS ("Argument values in a callee": an argument's value across a callee's blocks and
through reloads of its own argument cells) and NONNULL ("Null tests of an argument"). --no-argvals and --no-nonnull
turn them off and expect their controls as XFAIL (NEED_ARGVALS, NEED_NONNULL). Controls, proved with the rule only:
  V0_reload_control    KV reloads its arguments after a call and stores arg1 (&L) into arg0's object (M);
  V0_block_control     the same store in a later block, after a clean branch;
  V0_below_control     a store through arg0 after the pushes of KS2's arguments, which it does not void;
  N0_nonnull_control   `test eax, eax; je` on arg0 (&M), then the store (ARGVALS too);
  N0_nested_control    KN2 hands its arguments to KNZ, which tests arg0 against 0.
Counterexamples (the callee ends up storing &L in the global; each refused, and PROVEN with its check taken out by a
--mutants entry):
  V_own_store_reload   the callee overwrites its arg0 cell with &g (a plain store), reloads it and stores arg1
  V_indexed_store_reload  through it; the same with an indexed store [esp + 4 * eax + 4] (eax a clean load, 0);
  V_loop_step          a pointer stepped by 4 in a loop that is not the entry block (given &L - 4: it stores &L into L,
                       which the caller copies to the global): the meet keeps no argument value;
  V_join_two_args      a register holding arg0 (&M) on one path and arg1 (&g) on the other;
  V_read_after_write_block  ARGREADS: a read through arg1 (&L) in a later block, after a write of &L through arg0 (aw);
  V_reload_after_ptr_store  the caller's pointer edx reaches the callee's arg0 cell, which the callee overwrites with
                       &g through it, then reloads and stores &L through (rel: the caller sees the overlap);
  V_ptr_own_arg_nested KS4 reads its third argument from KBN's own arg0 cell, which KBN stored &M into (a plain store)
                       and then &g through the caller's pointer (a cell in KBN's own argument area: no nc_below_own_args);
  V_ptr_below_esp_push the caller's pointer lies below its esp, on the cell KPB pushes as KS2's first argument, which
  V_ptr_masked_below_push  KPB overwrites through it with &g (KS2 then stores &L there); the same pointer masked
                       (`and edx, -4`: not a plain cell, so the caller can't check it);
  V_rep_reload         a rep stosd of &g through arg1 (= &arg0's cell) with a count the callee does not know, then
  V_rep_nested_reload  arg0 reloaded and &L stored through it; the same rep in a nested KUS (aa NC_TOP);
  V_nested_writes_arg_cell  KW8 writes &g at its own [esp+0xc], KAA's arg0 cell past KW8's one argument (aa);
  V_tail_writes_arg_cell   the same KW8 reached by a tail jump;
  W_ptr_own_arg_block  nc2's W_ptr_own_arg with the store in a later block: deep comes from the meet (its least offset,
                       which no case pinned while a write was recognised in the entry block only);
  D_aligned_below_entry  an aligned frame hands KS2 ebp - 0x24, below the esp its `and` started from, where at one
                       entry esp of four its local [esp+8] lies, and reads [esp+8] back as the pointer: KS2's store of
                       &L there was taken as a write into the entry region (PROVEN on worker/nc2; nc_write_target_ok);
  N_masked_arg         &L & (1 << b) passed for every bit b to KNZ, which ORs 1 << b into the global when its arg0 is
  N_masked_nested      not 0, rebuilding &L (directly, through KN2, through KNT's tail jump);
  N_masked_tail
  N_test_mask          `test arg0, arg1` (arg1 the bit's mask): no null test.
The audit of ARGVALS, NONNULL, AW, AS2 and OWN_ESP (unit aud5a, 2026-12-29; worker/wb1 with worker/nc2's OWN_ESP
merged). Its counterexamples, each PROVEN there and the two sides differing concretely, were expected failures in
every run (AUD5A_OPEN; AUD5A_ARGVALS unless --no-argvals); unit fx4 closed them all (F1 to F5), so the sets are empty:
  V_call_above_entry   ARGVALS: KAV2(&M, &L) pops its return address and arg0, so its `call KZ` runs with esp at esp0 +
                       8 and pushes its return address (0x700907) on arg0's cell; Exec.i_call models no store of it, so
                       ak misses it, and arg0's reload is taken as &M: &L stored through it goes into KAV2's code at
                       0x700907, which the caller reads back from that constant address. Control
                       V0_call_above_entry_control (no pops; with ARGVALS only, NEED_ARGVALS).
  V_nested_local_above_entry  the same with KAV3 popping its arguments too (esp at esp0 + 12): KAVP's own push of &g, its
                       local, lands on KAV3's arg0 cell (a nested callee's frame is in no summary part; aa is its
                       argument area). KAV3 lowers esp back over the cell (Exec.nc_esp adds nothing to ak) and stores
                       &L through the reload, into the global. Both are refused with --no-argvals. Closed by unit
                       fx4 (F1): a callee's call with esp above its entry esp (or not known) is refused.
  C_ret_redirect_rep   NOCAP (since unit esc1; PROVEN on worker/nc2): the caller passes edx = esp - 4, the cell where
                       the call puts K5RR's return address, and K5RR writes K5G's address there with a rep stosd through
                       edx, a clean value: no part of the summary records a rep through an argument's pointer (ak
                       becomes NC_TOP, no cw entry), so the caller never checks it against its esp. K5RR's ret, at the
                       entry esp, goes to K5G, which stores ecx (&L) in the global and goes on at the caller's return
                       point. Closed by unit fx4 (F3): a rep string through an argument's pointer is recorded (cw)
                       and the caller refuses the target below its esp; one that may run over the callee's return
                       address cell, or through another frame-derived pointer, is refused. Control
                       C0_ret_redirect_rep_control (since fx4: edx = esp + 8, a cell of the caller at or above its
                       esp: still taken; before, K5G storing nothing, a return address rewritten all the same).
  C_ret_redirect_store the same with a plain store (K5RS): PROVEN with --no-argvals (a clean store through an
                       argument's pointer was in no summary part before ARGVALS), refused with ARGVALS (cw: the caller
                       refuses a target below its esp); AUD5A_NO_ARGVALS. Closed with --no-argvals too by unit fx4
                       (F2): cw is recorded and checked with ARGVALS off as well.
  C_own_ret_overwrite  K5MO writes K5G's address over its own return address (`mov dword [esp], K5G`) and returns at the
                       entry esp: nocap_analyse checks esp at a ret (unit aud3's E2_push_ret), not what the return
                       address cell holds. Control C0_own_ret_control. Closed by unit fx4 (F2, with the next): a store
                       that may write the return address cell is refused (Exec.nc_ret_hit).
  C_nested_ret_overwrite  the same write made by a nested K5WR, given K5MN's esp (the address of K5MN's return address
                       cell, a plain cell at or above its esp: nc_write_target_ok takes it). Closed by unit fx4 (F2):
                       a nested callee's store through an argument's pointer over it is refused (nc_argvals_call).
  C_indexed_ret_overwrite  (unit fx4) the same overwrite by K5IO's indexed store `mov dword [esp + edx], K5G`, edx 0
                       from the caller: an indexed frame store may write the return address cell (Exec.nc_ret_hit).
  N_ret_gadget         OWN_ESP: K5N0, given nothing, writes K5ND's address over its return address; K5ND (called by
                       nobody) builds &L from esp after the ret and stores it in the global. own_esp_check reads K5N0's
                       code only. PROVEN with OWN_ESP on and off and with the rule off (the pre-escape rule's
                       assumption, PRE_EXISTING). Control N0_ret_gadget_control (since unit fx4 K5N0 writes its own
                       local instead). Closed by unit fx4 (F4) with OWN_ESP on: own_esp_check refuses a write of the
                       return address cell (OWN_ESP_CASES).
  N_aligned_ret_write  (unit fx4) OWN_ESP: K5AW writes K5ND's address at [esp+0x10] after `and esp, -16`, its return
                       address cell at one alignment of four (F4: a write at an offset not known from the entry esp,
                       not bounded below it); control N0_aligned_write_control, [esp+0x0c] after `sub esp, 0xc`, at
                       least 0x10 below (the _ftol2 form, taken by oe_min_depth's bound).
  N_own_local_plus_const  OWN_ESP: K5LP, given nothing, takes its own local's address (`lea eax, [esp-4]`, below
                       top: accepted) and adds 0x18: esp0 + 0x14, the caller's &L, returned. own_esp_check checks the
                       offset of each lea, not what is done with its result afterwards. Control N0_own_local_control.
  N_own_arg_plus_const the same from its argument cell's address (`lea eax, [esp+4]`, the caller pushed the cell, and
                       K5AP reads it, so relocsafe's "a callee reads no further than its arguments" holds) + 0x14.
                       Control N0_own_arg_control. Both PROVEN with OWN_ESP on and off, and with the rule off
                       (PRE_EXISTING): the pre-escape rule's object-model assumption. Closed by unit fx4 (F5,
                       OE_FLOW; OWN_ESP_CASES, OE_FLOW_CASES): OWN_ESP's value flow follows the lea's result to the
                       ret, where it is above top. Its neighbours (unit fx4): N_spill_plus_const (the address
                       spilled to K5SP's frame and reloaded before the add), N_nested_given_plus_const (handed to a
                       nested K5NA, which adds the constant and returns it; control N0_nested_given_control, K5NA
                       returning it as it is), N_branch_rebuild_own (rebuilt bit by bit from branches on its bits,
                       REBUILD; control N0_branch_rebuild_control, a constant rebuilt). With OE_FLOW,
                       N_callee_leaves_ebp is refused with CALLEE_SAVED off too (ebp at the ret: an address made from
                       its esp).
Checks no case pinned (each case refused; PROVEN with its check taken out of a copy of dfequiv.py, aud5a's
build/scratch/aud5a/py/mutate.py, where --mutants has no entry for it):
  N_ebp_lea            OWN_ESP (OWN_ESP_CASES): `lea eax, [ebp+0x18]` with ebp set from esp (own_esp_check took every
                       lea of ebp for the caller's when the test of sets_ebp was dropped);
  N_lea_index          `lea eax, [esp + ecx]`, ecx 0x14: an lea at an unknown offset;
  N_xchg_ebp           `xchg ebp, ecx` (ebp the first operand, which the read-as-a-value test skips) hands the frame
                       pointer to ecx;
  A_stale_below_align_delta  AS2: a copy of &arg0 at esp0 - 0x10 only, read by K5SA as A - 8, which it is when
                       (esp0 - 4) % 16 == 4: Exec.nc_rebase must name each byte below the old esp under every alignment,
                       not only delta 0's (A_stale_below_align's copy is at A - 4 when delta is 0). Control
                       A0_stale_below_align_delta_control.
NONNULL's own form checks (a 4-byte test, je/jne only, `cmp p, 0`, offset 0, and the caller's offset 0) are pinned by
no case: taken out, each lets a branch on a frame address that is never 0 test something else (a byte of it, its sign,
its distance to a constant), and in this harness rebuilding &L from such tests needs constants equal to a frame address
at one entry esp (unit aud4a's H0_const_ptr's category, the object model).
The audit of unit fx4's F1-F5 (unit aud6a, 2026-12-30, worker/fx4 at c690e350). Its counterexamples, each PROVEN with
every switch on and the two sides differing concretely, are expected failures in every run (AUD6A_OPEN); each has a
control beside it (the same code with the one thing taken out), which proves. The image's unused bytes read as 0xCC, so
`[0x700f04]` is 0xCCCCCCCC.
  C_nested_arg_area_ret  NOCAP (F2): K6A, given ecx = &L, calls K6B at its entry esp; K6B writes K5G's address at its
                       [esp+4], the first cell of its argument area, which is K6A's return address cell. K6B's analysis
                       records the write in aa (its own incoming-argument area), and Exec.nc_argvals_call only kills ak
                       with it; nc_ret_hit is asked for cw (writes through pointers), not for aa, and with --no-argvals
                       aa is not even recorded. K6A's ret, at its entry esp, goes to K5G. Control
                       C0_nested_arg_area_control ([esp+8]).
  N_nested_arg_area_ret  OWN_ESP (F4, F5): the same, K6C given nothing, the gadget K6G building &L. F4 checks each
                       callee's own cell [esp0, esp0 + 4) only, and _oe_flow passes a nested callee its caller's return
                       address cells (rets) only when it hands it an address, and checks only writes through a register
                       against them, not a write through esp at an offset that is its argument (relocsafe's written
                       assumption lets a cdecl callee with no `add esp, n` after its call write every slot above esp).
                       Control N0_nested_arg_area_control.
  N_guessed_pop_ret    OWN_ESP (F4): K6F pops 8 bytes on the path taken and none on the other, so callee_pop has no
                       answer and K6E's call is guessed to pop 0. Func.depths (and so F4 and oe_min_depth) and
                       jt_stack_check take the guess; the check at the ret catches a wrong guess only "under the
                       existing assumption that the callee returns behind its call (so its real depth at a ret is 0)",
                       the premise F4 was to replace with a check: K6E's ret, 8 bytes above its entry esp, pops the
                       caller's second argument, the gadget's address, and the gadget goes back to the caller's return
                       point (the call returns behind itself, read narrowly). Control N0_guessed_pop_control (`ret` on
                       both paths).
  C_guessed_pop_ret    the same in NOCAP's analysis (F2's "so that a ret is a return": Exec.i_call guesses the pop too),
                       K6E given ecx = &L, K5G storing it.
  N_pop_stale          OWN_ESP (F5): K6Q leaves its local's address in its dead frame (allowed: below its esp0), which
                       _oe_flow hands back to K6P as its stale cells; K6P lowers esp over the cell and pops it, and
                       _oe_flow's pop reads cells.get(-d, E), not the stale value a load reads; + 0x1c, the caller's &L.
                       Control N0_pop_stale_control.
  N_seh_reload         OWN_ESP (F5): `mov fs:[0], esp` (allowed: the SEH record), then `mov eax, fs:[0]`, a load through
                       fs:, which _oe_flow takes as no address; + 0x14. Control N0_seh_reload_control.
  N_mul_flags          OWN_ESP (F5): the address rebuilt bit by bit from `mul`'s CF (bit b, isolated, times 2^(32 - b)):
                       _oe_flow takes a mul's flags as made from its explicit operand only, not from eax (sahf, cmpxchg
                       and scas have the same implicit operand). Control N0_mul_flags_control (a constant rebuilt).
  N_scan_count         OWN_ESP (F5): ecx = the address, `repne scasb` stops after one byte; _oe_flow sets ecx to no
                       address and its known constant to 0 after any rep (the count left, for repne/repe scas and cmps).
                       Control N0_scan_count_control.
  N_known_count_subreg OWN_ESP (F4, F5): `mov ecx, 1; mov cl, 2`: _oe_flow's known constants (kc) are dropped only by a
                       32-bit write (also missed: mul's, div's, cdq's and lods' implicit eax and edx), so rep stosd from
                       esp0 - 4 is taken as 4 bytes and writes 8, over the return address. Control
                       N0_known_count_control (`mov cl, 1`).
  N_may_address_diff   OWN_ESP (F5): the difference of two addresses on the same esp is taken as no address, but a value
                       set is what a register may hold, not what it must: eax is an address on one path and 0 on the one
                       taken, so `sub eax, ecx` is minus the address (negated: the address). Control
                       N0_may_address_diff_control (the other path).
  N_fnsave_ret         OWN_ESP (F4): fnsave stores 108 bytes, but capstone gives its operand 4 (fxsave too: 512), so the
                       write at esp0 - 0x1c is taken as below the entry esp; st0's significand (`fild qword` of 2^62 +
                       K6G / 2) lands on the return address. The caller's frame is 0x80 bytes, L at [esp+0x70], above
                       the 108 bytes. Control N0_fnsave_control (fnsave [esp-0x6c]).
  N_maskmov_ret        OWN_ESP (F4, F5): maskmovdqu stores at [edi], no operand capstone lists (maskmovq the same), so
                       oe_mem_written finds none and _oe_flow sees an instruction on no address: with edi = esp0 it
                       writes the return address. Control N0_maskmov_control (edi = esp0 - 0x10).
The boundary unit fx4 states (OE_FLOW's docstring: the function proved's own use of an address of its callee's dead
frame is the object model's, not followed), expected failures in every run until the maintainer decides (AUD6A_ASSUMED):
  N_dead_frame_plus_const  the caller adds 0x18 to what K5LP0 returns (`lea eax, [esp-4]`, its dead local: accepted,
                       below its top) and reaches its own L: N_nested_own_plus_const one level up, which F5 refuses
                       there.
  N_dead_frame_arg_plus_const  the same through its outgoing argument cell, where K5SA2 (the top-level callee: allowed)
                       stores its local's address: N_nested_store_arg one level up.
Checks no case pinned until unit aud6a (each case refused; PROVEN with the check taken out of a copy of dfequiv.py, unit
aud6a's build/scratch/aud6a/py/mutate.py: the checks are inline, --mutants cannot replace them):
  V_call_above_entry_intact  F1 (Exec.nc_call's call with esp above the entry esp): KAV4 is KAV2 without the push that
                       writes its own return address cell, so F2 does not refuse it (V_call_above_entry and
                       V_nested_local_above_entry are refused by F2 with F1 taken out).
  N_push_above_entry   F4's push or call with esp above the entry esp (`add esp, 4; push K6G; ret`); control
                       N0_push_above_entry_control.
  N_ret_through_reg    F5's write through a register over a return address cell (`lea eax, [esp]; mov [eax], K6G`),
                       which F4's operand check does not see; control N0_ret_through_reg_control.
  C_rep_own_ret        F3's rep string through its own esp over its return address cell (rep stosd, 8 bytes from esp0 -
                       4); control C0_rep_own_ret_control (4 bytes).
  N_store_outside_plus_const  F5: its local's address + 0x18 (the caller's &L) stored in the global; control
                       N0_store_outside_control (not stored).
  N_tail_returns_plus_const  F5: its local's address handed to a tail-called target, which adds 0x18 and returns it;
                       control N0_tail_returns_control.
  N_movd_roundtrip     F5: the address through xmm0 and back (`movd`), + 0x18 (an address in an instruction the flow
                       does not follow; no control: any such instruction is refused).
  N_call_unknown_depth F5: a call after `and esp, -16` (a depth not known) while eax holds an address of its frame,
                       which the callee moves to the caller's &L (no control: any such call is refused).
Unit fx5 (2026-12-30) closed six of AUD6A_OPEN (and each case below, its neighbours, each PROVEN on worker/aud6a,
e3fd5712: FX5_FIXED):
  OE_CHAIN (C/N_nested_arg_area_ret): a nested callee's writes are checked against its callers' return address cells
                       too, whatever it is given: OWN_ESP's rets always go down (oe_rets_down), a store through esp or
                       the frame's ebp is checked against them (_oe_flow's store, F4), and NOCAP's analyses carry them
                       (nocap_callee's rets, cal["rets"], Exec.nc_ret_hit), also to a callee given nothing (oe_summary
                       with them) and a tail-called target. Its cases: N_nested2_arg_area_ret / C_nested2_arg_area_ret
                       (two levels down, [esp+8]), N_nested_tail_arg_area_ret / C_nested_tail_arg_area_ret (through a
                       tail jump), C_nested_given_nothing_ret (NOCAP's callee drops ecx: its callee is only
                       own_esp_check's), C_aligned_nested_arg_area_ret (after `and esp, -16`: the cells lie at a bound,
                       oe_ret_hit's ("ge", r)). Each with a control a cell higher (C0_/N0_..._control).
  OE_GUESS (N/C_guessed_pop_ret): a callee analysed as returning may make no call whose pop its callee's code does not
                       show (OWN_ESP's check; NOCAP's analysis of a plain frame: guessed_calls).
  The writers' table (N_fnsave_ret, N_maskmov_ret): oe_mem_written takes the extents of OE_WRITE_SIZE (fnsave 108,
                       fxsave 512, xsave not known) and maskmovq/maskmovdqu's [edi] (OE_WRITE_EDI). N_fxsave_ret:
                       fxsave [esp-0x20] (st0 at +32 on the return address; the Emu ends a misaligned one as #GP);
                       control N0_fxsave_control.
  The flat segments: an ss:, ds:, es: or cs: operand is a flat one (oe_tib: only fs: and gs: are the TIB's).
                       N_ss_prefix_ret: `mov dword ss:[esp], K6G`, which F4 and _oe_flow skipped; N_ss_esp_store:
                       `mov ss:[0x700f00], esp` (after `lea esp, [esp+0x14]`), passed as the SEH record's `mov fs:[0],
                       esp`. Controls N0_ss_prefix_control, N0_ss_esp_store_control.
  enter (N_enter_ret): capstone lists no write of esp for `enter`, so Func.depths, jt_stack_check and oe_min_depth took
                       it as leaving esp alone; K7N's `mov ebp, K7G; enter 0, 0; ret` returns to K7G (ESP_UNLISTED).
                       Control N0_enter_control (no enter).
  _oe_flow (F5; no switch) closed aud6a's other six: N_known_count_subreg (a register written in any way, in part or
                       implicitly, keeps no known constant unless the handler sets it, `mov cl, 1` into a known ecx
                       exactly), N_pop_stale (pop and leave read as a load does: dead and overlapping cells too),
                       N_seh_reload (the fs:/gs: cells followed: a store there is kept, a load reads it, a nested
                       callee is given them, its ret must leave there only what it was given), N_mul_flags (implicit
                       operands, oe_regs and OE_IMPLICIT; every flag an instruction may write, oe_flags_may: undefined
                       ones and the ones a count of 0 keeps), N_scan_count (after a rep compare the count left and the
                       pointers are a function of what it compared) and N_may_address_diff (the difference rule, sub
                       and cmp, only of two registers holding an address on every path; its control is now an
                       address on both paths: aud6a's, the branch the other way, differs from the case only in the
                       global's value). The neighbours (FX5_G2, each PROVEN on worker/aud6a, a control each):
                       N_callee_ebx (a nested callee's write of a given address into ebx: every register now comes
                       back, OE_RV), N_div_edx (div's edx), N_lahf_partial, N_cwd_partial, N_mul8_edx, N_lods_partial
                       (writes of a part: the rest kept), N_xlat_frame (xlatb's [ebx + al], no operand in capstone),
                       N_sahf_flags, N_cmpxchg_flags, N_scasd_flags, N_shcl_flags (the address rebuilt bit by bit
                       from flags of implicit operands or of a shift by cl), N_std_ret (std: string instructions step
                       down; a function with std may run none on an address) and N_seh_nested (a nested callee reads
                       its caller's SEH record from fs:[0]). No concrete case for cmp's difference rule (one compare
                       gives one bit; the rule is sub's). Group 3, each PROVEN on worker/aud6a and on the group 2
                       commit: N_bts_ret (F4: bts with a register bit offset writes [esp-0x20 + offset / 8], here two
                       bits of its return address, where oe_mem_written took the operand's four bytes; a bit string
                       is at an offset not known now, oe_bit_string), N_std_call (std, then a call: the callee's
                       stosd steps down onto its return address; the direction flag is followed now, and a call, ret
                       or tail jump with it not known clear refused) and N_teb_alias (a nested callee reads its
                       caller's SEH record through fs:[0x18], the TIB's own linear address, as a flat load; a load
                       of an fs:/gs: cell it did not store, while they hold an address, refused).
Still pinned by no case (each check's text taken out, the harness still passes): F2's nc_call check of a nested callee's
frame-derived store over its caller's return address cell (it would send the ret into data), nc_ret_hit's aligned
branch (a write above the aligned base is refused before it, as an aligned-frame access), F3's refusal of a rep
string of unknown length through an argument's pointer and through another frame-derived pointer, and _oe_flow's checks
of a write through an address beyond its bound or at an offset not known, a push of an address at a depth not known, a
table jump on an address, `leave`'s stale cells and the flags handed to a callee.
Unit aud7a's counterexamples on worker/fx5 (322970c5), the audit of unit fx5's fixes (AUD7A_OPEN: expected failures in
every run until dfequiv is fixed; each PROVEN with every switch on and with the rule off, the sides differ, a control
each, N0_..._control, proved). Callees given nothing (OWN_ESP's value flow, _oe_flow, and DEAD_FRAME):
  N_fxrstor_launder    fxrstor reads 512 bytes, capstone gives its operand 4 (frstor 108 and xrstor the same), and
                       _oe_flow's other-instruction branch loads the operand's size: the address stored in xmm0's slot
                       of the image comes back through `movd eax, xmm0` as no address (a table of the true read extents,
                       as OE_WRITE_SIZE is for writes, is what is missing).
  N_teb_before_seh     fs:[0x18] loaded before `mov fs:[0], esp`: tib_load refuses the load only while the fs: cells hold
                       an address, so the flat load of the record through it afterwards reads esp0 as no address (the
                       TEB's address is a value to follow, not a load to refuse at one moment).
  N_dead_frame_stale   DEAD_FRAME reads what a callee given nothing leaves in registers and argument cells (rv_out), not
  N_dead_frame_next_callee  the addresses it leaves in its dead frame (oe_summary's fourth, `left`): the function proved
                       pops one after `sub esp, 8`, or its next callee given nothing (checked with nothing given, its
                       uninitialised locals no address) reads one, and adds a constant (Exec.nc_call, Func.find_escape).
  N_partial_store_cell _oe_flow's store of fewer than 4 bytes at a cell's own offset takes the cell's value as the new
  N_partial_store_stale  bytes' and drops the old one, whose other bytes stay: `mov byte [esp-8], 0xa8` over esp0 - 4
                       leaves the caller's &L at the first esp0 (in its own cell, and in a dead cell its callee left; a
                       stosb the same). fx5 made a register written in part keep the rest; a cell does not.
  N_stale_above_esp    a call gives its callee the caller's cells above esp only where `cells` has one: a cell the caller
                       allocated and did not write reads as stale in the caller but as no address in the callee
                       (load_at, an offset >= 0 not in cells), here K9L's dead local's address as K9C's first argument.
  N_sp_low_bits        rd() takes any part of esp as no address and F4 checks only ESP and EBP operands: `movzx eax, sp`
                       gives esp's low 16 bits; with the high 16 from fs:[4] (the stack's base, 64K-aligned, esp less
                       than 64K below it) the caller's &L (also `add ax, sp`, `test sp, ...`).
  N_fdp_launder        the x87 environment holds the last data pointer (FDP, the linear address of the last memory
                       operand): `fld dword [esp-4]`, then fnstenv stores esp0 - 4 at +20, which _oe_flow takes as no
                       address (fnsave and fxsave store it too; the instruction pointer FIP the same, of code).
  N_cookie_read_back   _oe_flow takes the /GS cookie xor's value as no address (`k in cookie`): a nested callee called
                       with no `add esp` after it (the cookie cell is in its argument area) reads the cell and the
                       cookie global and gets its caller's esp back. In the function proved (C_cookie_read_back) NOCAP's
                       Exec taints the cell and refuses it.
The boundaries (AUD7A_ASSUMED, expected failures until the maintainer decides): N_teb_const_seh (N_teb_before_seh with the
TEB's address from elsewhere than fs:[0x18], here a constant: dfequiv's "fs: operands" ASSUMES fs:[0] a separate address
space for the function proved; whether a callee's flat loads are covered) and N_teb_stack_base (fs:[4], the stack's
base, minus a constant: whether a pointer read from the TIB counts as reaching no frame, the object model).
Its pins (AUD7A_PINS; each caught its text mutant of dfequiv.py, which the harness missed: build/scratch's
py/mutate.py of unit aud7a): N_std_callee_ret (DF at a callee's ret: K9E `std; ret`, then its caller's stosd steps down),
N_std_tail (DF at a tail jump), N_known_count_load8 (`mov cl, [T + 2]`: the general drop of a known constant, as no
handler sets one; N0_known_count_control is its control), N_seh_left (the fs: cells at the ret: a callee leaves its record
installed, the next reads it), N_scan_count_esi (N_scan_count with esi cleared: without the fix the old branch gave esi
the count, which refused that case for another reason), N_dead_frame_tail_arg (DEAD_FRAME through a tail jump's argument
cells) and N_partial_reg_write (an 8-bit write of a register holding an address keeps its other bytes). Still unpinned:
OE_CHAIN's two store checks one at a time (F4's and _oe_flow's each catch what the other misses, so either alone
passes; unit fx6: each is pinned in the mode where it is the only guard, chain_store with --no-oe-ret, chain_f4 with
--no-oe-flow), _NC_ACTIVE (a refusal only; --selftest-nocap's K24 pins it), popfd's drop of the direction flag (the stack
checks refuse popfd in a callee: dead code, removed by unit fx6), oe_regs' mul/div eax and edx (capstone lists them
already).
The Emu since unit aud7a: fxrstor (xmm0-xmm7 from +160, a misaligned operand a #GP), 16-bit register reads, fs:[4]
(linear 4 here) the stack's base 0x200000, and the x87 data pointer (fld, fild, fnstenv, fnsave).

Unit fx6 (2026-12-30) closed AUD7A_OPEN (now empty) and the neighbours it found, FX6_FIXED (each PROVEN on
worker/aud7a, or a pin that fails with its check taken out; dfequiv.py's "A callee's own esp", unit fx6):
  N_frstor_launder     N_fxrstor_launder's neighbour: frstor reads 108 bytes (OE_READ_SIZE).
  N_stosb_partial      N_partial_store_cell's: a stosb writes one byte of a cell, which keeps the rest.
  N_hole_join, N_hole_string_move, N_hole_scan  N_stale_above_esp's: the cell its caller allocated and left, read
                       after a join where one path wrote it, by rep movsd, by repne scasb (whose flags branch).
  N_push16             a 16-bit push moves esp by 2 (two `push word` and a pop give eax both words): Exec and the
                       stack-depth prover took it as 4, in the function proved too (refused in every mode).
  N_fdp_from_caller, N_fdp_after_call, N_fdp_after_clear  N_fdp_launder's: FDP set by the function proved's fld, by a
                       nested callee's, after fninit by its own.
  N_kernel_esp         `int 0x2e` (NtGetContextThread, modelled in the Emu) writes esp into memory: OE_KERNEL.
  N_cookie_dead        N_cookie_read_back's: the cookie cell left in a dead frame, popped after `sub esp, 8`.
  N_teb_from_callee, N_teb_given_down, N_teb_store, N_teb_join  N_teb_before_seh's: the TIB's address returned by a
                       callee given nothing, handed down in ecx, stored through, stored at fs:[0x18] on one path.
  N_never0_out_of_frame, N_never0_cmp_out_of_frame, N_nonnull_out_of_frame, N_nonnull_aligned_out_of_frame  aud7a's
                       point on "a frame address is never 0": esp minus 0x1fff94 (and so on) is 0 at one esp0.
  N_tib_store_disp     a pin of unit fx5's tib_store (a clean store at fs:[0x14] keeps fs:[0]'s record).
  N_seh_left_proved    a pin of unit fx5's check of the fs: cells at a callee's ret: K9X leaves its record at fs:[0]
                       and the function proved reads it there (TIB_STRICT refuses N_seh_left's own reader before it).
  N_teb_store_half, N_teb_store_mixed  pins of OE_TIBP's stores: two bytes through the TIB's address (a weak store),
                       a store through an address that may be the TIB's or a frame's.
Their controls are the N0_ cases beside them (N0_never0_control: `test r, r` on a frame address, a clause that was
dead before). N_diff_aligned (aud7a's difference rule after `and esp`) is refused by F4 (FX6_F4, with N_sp_low_bits).
Switches (FX6_SWITCH_CASES: expected failures with each off): --no-dead-stale (DEAD_STALE), --no-cookie-flow
(COOKIE_FLOW), --no-frame0 (OE_FRAME0). TIB_STRICT, the sound check of AUD7A_ASSUMED (N_teb_const_seh and
N_teb_stack_base pass with it), is on, measured free; its cost here is incompleteness only, the controls
TIB_STRICT_COST, expected failures (each returns or stores what it found at fs:[0] or fs:[4] plus a constant);
--no-tib-strict turns it off (AUD7A_ASSUMED then expected failures).
With --no-own-esp or --no-oe-flow TIB_STRICT has nothing to act in (AUD7A_ASSUMED expected failures); with
--no-dead-frame its value flow still refuses TIB_STRICT_NO_DEAD. With it on it refuses first where fx5's tib_given and
tib_store's displacement, OE_TIBP's weak and mixed stores, nc_call's TIB escape and oe_map's TIB step would: their
pins (N_seh_nested, N_teb_alias, N_tib_store_disp, N_teb_store_half, N_teb_store_mixed, N_teb_from_callee,
N_teb_given_down) fail with --no-tib-strict when each is taken out.
FX6_DEAD_FRAME: closed in DEAD_FRAME's branch (expected failures with --no-dead-frame). N_xlat_frame's callee clears
its cell before its ret (else DEAD_STALE refuses it too, and it pins OE_IMPLICIT no more). Unit fx6's text mutants
(each check taken out alone, in the mode where it is the only guard: chain_store with --no-oe-ret, chain_f4 and F4's
register parts with --no-oe-flow) left two unpinned: rd()'s model of a part of esp (F4 refuses such a use first, so
the model is not reached) and OE_FRAME0's upper bound on an aligned base (an offset past it is 0 only on a stack
above 2 GB).
The Emu since unit fx6: fninit, frstor, fstp m80, stosb, `int 0x2e`, a 16-bit push.

Unit aud9a's counterexamples on worker/fx6 (b29940e5), the audit of unit fx6's fixes (AUD9A_OPEN: expected failures in
every run until dfequiv is fixed; each PROVEN with every switch on, most with the rule off too, the sides differ, a
control each, N0_..., proved). All are callees given nothing (OWN_ESP's value flow, _oe_flow, and F4):
  N_arg_byte_exact     a nested callee's clean byte store into its own argument cell: the call leaves its caller's
                       cells as they were, so the caller's outgoing cell keeps the exact address it stored, whose low
                       byte the callee changed (to its return address cell at one esp0, the gadget written through it).
  N_seg_lfs, N_seg_lgs lfs (lgs) loads fs (gs) with the flat selector: F4 skips every fs:/gs: write and _oe_flow takes a
                       clean store there as a TIB store, so `mov dword fs:[esp], K6G` rewrites its return address
                       unseen (`mov fs, r` reaches only an internal error, Exec.wr_reg's KeyError; `pop fs` the stack
                       prover refuses; les, lds, lss and `mov ds/es/ss, r` are accepted too).
  N_stos_addr16        stosd with a 0x67 prefix writes es:[di]; the string branch takes edi whole, so the cell it
                       believes overwritten keeps its address (0x67 on other operands not checked).
  N_below_cells_after_call  the cells below esp that `cells` holds are kept across a call, whose frame lies there: the
                       pop after `sub esp, 8` reads the entry (0), not the address the callee left (stale).
  N_tib_partial_store, N_tib_partial_base  tib_store keeps an exact fs: cell over a clean store of fewer than 4 bytes
                       at its displacement, or one with a base: `mov byte fs:[0], 0x9c` makes the record pointer the
                       return address cell.
  N_cookie_join, N_cookie_callee_clears  the /GS epilogue's rule is not monotone: E wherever ecx may hold esp ^ cookie,
                       while C is 0 on one path (rep stosd from [esp] over it) or after a callee given it cleared its
                       argument cell: ecx after the xor is esp itself. K9K returns on a mismatch (the idiom checks the
                       check's first instruction only; MSVC's __security_check_cookie would end the process).
  N_teb_rep_movs       the string branch's source for an esi holding an address is the frame's cells only, never the
                       fs: cells: rep movsd from the TIB's address (fs:[0x18]) copies the installed record (OE_TIBP).
  N_teb_xlat_const     xlatb's implicit read through a clean ebx (the TIB at a constant) gets no flat_tib (TIB_STRICT).
  N_offset_wrap        offsets are not taken mod 2^32: `sub eax, 0xfffffffc` (capstone's unsigned immediate) is believed
                       esp0 - 2^32, a dead cell; the address is esp0, its return address cell.
  N_teb_stack_base_nested  TIB_STRICT's OE_UP decays on its way up (oe_unmap: OE_UP_TAG - 1, which oe_up, oe_framey and
                       oe_dead_left do not see): aud7a's N_teb_stack_base one level further down is proved.
  N_maskmov_keeps      maskmovdqu writes only the bytes its mask selects; OE_WRITE_EDI makes its four cells E and the
                       address stays (maskmovq and vmaskmovdqu the same).
  N_fxsave_keeps       fxsave leaves bytes 464..511 of its area (the SDM: available to software); OE_WRITE_SIZE's 512
                       makes them E.
  N_table_launder      unit aud3's A_table_launder one level down: load_at for an address made from esp at an offset not
                       known reads the frame's cells only; esp's bytes plus the identity table's address read the
                       table's bytes, esp0 - 4 rebuilt in a register its address never was in.
A pin (not a hole): N_nonnull_aligned_high, OE_FRAME0's upper bound on an aligned base, which unit fx6 left unpinned:
`lea ecx, [esp+0x7ffffff0]` on the aligned base is 0 on a stack above 2 GB, so the case runs at entry esps from 2 GB
(CASE_ESP0); fx6's text mutant frame0_algn_hi proves it.
AUD9A_NO_STRICT: N_teb_from_callee_nested, OE_TIBP decaying one level up the same way (OE_TIB_TAG - 1, an OE_UP tag), a
hole only with TIB_STRICT off: OE_TIBP's escape checks rely on TIB_STRICT there.
The Emu since unit aud9a: lfs, lgs, les, lds, lss (the selector not kept: every segment has base 0), stosd and stosb with
a 16-bit address, prefixed call and ret (bnd, notrack, repz), fxsave leaving bytes 464..511.

Unit fx7 (2026-12-31) closed AUD9A_OPEN and AUD9A_NO_STRICT (both empty now) and the neighbours it found (dfequiv.py's
"A callee's own esp", unit fx7): FX7_FIXED (the value flow's), FX7_F4 (F4's or the table's: refused with OE_FLOW off
too), FX7_TABLE_FLOW (the table's, and with it off the flow's own models), FX7_STRICT (N_teb_stack_base_nested: through
TIB_STRICT, as aud7a's N_teb_stack_base). Its own cases, each with a control:
  N_may_join_store     a store through a pointer that is a frame address on one path and a global's on the other (a
                       value set's join takes the frame address alone): the caller's &L stored into the global. A hole
                       on the merge (2aa026cd).
  N_arg_byte_tail      N_arg_byte_exact's nested callee reached by a tail jump. A hole on the merge.
  N_unknown_offset_byte  a clean byte store through esp at a depth not known (after `and esp, -16`) onto the cell
                       that holds its own address. A hole on the merge.
  N_tib_unknown_self   a pin: fs:[0x18] loaded after a store at fs:[edx] (edx 0x18), the base N_tib_partial_base's
                       fs:[ecx] with ecx 0 does not tell from the displacement.
  N_tib_unknown_store  a pin: the caller's &L stored at [fs:[0x18] + ecx], fs:[0] (a store through the TIB's address
                       at an offset not known), read by the function proved.
  N_string_stale       a pin: a rep movsd from below esp copies the caller's &L a nested callee left in its dead
                       frame (the string read's stale), returned.
OE_TABLE (dfequiv's OE_FORMS) is checked before the flow's own models: the counterexamples it refuses first are
OE_TABLE_REFUSES (each pinned with --no-oe-table, where the check that closed it is the only guard; the mutants run
with it off), and its cost here is the controls OE_TABLE_COST (each uses an instruction or form off the table).
FAULT_ESP's cost is FAULT_ESP_COST (N0_div_edx_control: a division may raise #DE); it refuses N_div_edx before
OE_FLOW's check (FAULT_ESP_REFUSES). --no-oe-table, --no-fault-esp and
--no-cookie-exact (COOKIE_EXACT, whose cases are in FX6_SWITCH_CASES) turn them off. Unit fx7's text mutants (its
notes' py/mutate7.py, each check taken out alone in the mode where it is the only guard) are caught but one, the kill
of COOKIE_EXACT's mark at a call's result registers, which cookie_xors makes unreachable (the epilogue's xor follows
`mov ecx, [C]`, which sets or kills the mark).

Unit aud10a's counterexamples on worker/fx7 (17463da6), the audit of unit fx7's fixes (AUD10A_OPEN: expected failures in
every run until dfequiv is fixed; each PROVEN, its two sides differing concretely, a control each, proved):
  N_tib_self_stale     a callee's clean store to fs:[0x18], the TIB's self pointer, does not come back to its caller's
                       flow, which then takes `mov ecx, fs:[0x18]` for the TIB's address on every path (must): its store
                       through ecx kills the model's fs:[0], whose real value (esp0, an SEH record installed) it reads
                       back as clean and returns plus 0x14, the caller's &L.
  N_tib_self_stale_store  the same pointer: &L stored through it lands in the global (the model's fs:[-0x40], cleared).
  N_tib_self_given     the caller's own clean store to fs:[0x18] is not handed down (only fs: cells holding an
                       address are), and its callee does what N_tib_self_stale's does.
  N_ebp_callee_ret     a frame pointer across a direct call: Func.depths keeps ebp's depth (the callee is taken to keep
                       ebp), so F4's OE_RET check of `mov [ebp+8], K` sees esp0 + 4, while the callee left ebp 8 bytes
                       lower; the value flow knows, but leaves the own return address cell to F4. The ret goes to
                       the gadget (N_ret_gadget's family).
Open refusal pins (AUD10A_REFUSE, XFAIL while accepted, with FAULT_ESP on): a legacy SSE instruction with a 16-byte
memory operand (movaps, andps) faults (#GP) unless the address is 16-aligned, and FAULT_ESP takes only the SIMD
floating-point exceptions; the Emu has no SEH dispatch to show the handler.
Unit aud10a's pins (passing; its text mutants of fx7's checks found no case that failed with each taken out):
N_tib_may_store, N_tib_may_given, N_tib_may_tail and N_tib_self_rewritten (a store through a pointer that may be the
TIB's is a weak write of the fs: cells, in the function, in a callee given it, in a tail-called one, and after the
function stored fs:[0x18] itself), and AUD10A_FAULT's refusal pins (idiv's, aam's and the SSE arithmetic's faults).

Unit fx8 (2026-12-31) closed AUD10A_OPEN (empty now) and AUD10A_REFUSE as families (dfequiv.py's "A callee's own esp",
unit fx8), each case an expected failure with its switch off:
  FX8_EBP (CALL_EBP)   N_ebp_callee_ret and aud10a's unbuilt variant, N_ebp_callee_leave and N_ebp_callee_mov_esp (esp
                       restored from an ebp the callee moved; refused on the base by saved_kept's check of a callee
                       that sets ebp, holes with --no-callee-saved, closed there by the flow's esp-restore check); the
                       pin P_ebp_callee_leave_pop (pop_shown shows no pop through such a restore); P_saved_kept_ebp
                       (saved_kept, which CALL_EBP reads, shows every way of writing ebp: nine forms, two controls).
  FX8_TIB_GIVEN        aud10a's three N_tib_self_*, N_tib_clean_given and N_tib_clean_tail (a clean fs:[0] a callee
  (TIB_GIVEN)          or its tail-called target leaves holding the stack's base: TIB_STRICT too), N_tib_self_stale_tail
                       (through a tail jump), N_tib_self_sibling (a callee of the function proved leaves fs:[0x18] for
                       the next); N_tib_tail_leaves (FX8_TIB_GIVEN_STRICT: a tail jump's exit, open only with TIB_STRICT
                       or DEAD_FRAME off as well); the pins FX8_TIB_JOIN, N_tib_absent_join (the summary's join of a
                       field one exit did not store) and N_tib_clean_tail_own (a clean cell handed to a tail-called
                       target). TIB_GIVEN_COST: the controls whose callee stores fs:[0x18] or at a displacement not
                       known; TIB_GIVEN_GAIN: a control refused without it.
  FX8_ALIGN (FAULT_ALIGN)  xorps, shufps, unpcklps, movdqa, movapd, pshufd, movntps, fxrstor on an operand not known
                       aligned (refusal pins, with the table off; with it on the table refuses most first), and
                       AUD10A_REFUSE; the control R0_movups_control (an unaligned move: no fault); FAULT_ALIGN_COST, the
                       fxsave and fxrstor controls; P_movaps_may_end (END_ALIGN: callee_returns shows no return).
--no-call-ebp, --no-tib-given, --no-fault-align, --no-end-align turn them off. Unit fx8's text mutants
(its notes' py/mutate8.py, each check taken out alone in the mode where it is the only guard): see its round's notes in
docs/matching.md.

Unit aud12a's counterexamples on worker/fx8 (e05203fd), the audit of unit fx8's fixes (expected failures in every run;
each PROVEN, its two sides differing concretely, a control each, proved):
  AUD12A_OPEN          holes. The TIB's self pointer changed by a flat store: a load of fs:[0x18] is the TIB's address on
                       every path (must) while the flow has seen no store at fs:[0x18]; TIB_GIVEN follows the fs: stores
                       across calls, but the field is ordinary memory, which a store through a clean pointer reaches
                       unseen (the TIB is no frame): N_tib_self_flat and N_tib_self_flat_reg (the function proved stores
                       a global's address at linear 0x18, fs:[0x18] here, then calls K16H), N_tib_self_flat_callee and
                       N_tib_self_flat_load (the store in the callee itself, through a constant or a loaded pointer),
                       N_tib_self_flat_sibling (in a sibling callee). K16H's store through the pointer clears the
                       model's fs:[0], whose real value (its esp0) it returns plus 0x14, the caller's &L. (Each reaches
                       the TIB through a pointer not made from fs:, as AUD12A_ASSUMED's do and TIB_STRICT's flat_tib
                       allows for, N_teb_const_seh: if the maintainer rules that out, these five go with them.) And
                       N_tib_up_left (fs: operands only, a hole either way): a callee stores fs:[4] - 0x58 (TIB_STRICT's OE_UP, the function proved's &L) at
                       fs:[0]; tib_left takes any OE_UP there for the record the callee found ("OE_UP at fs:[0] at its
                       ret is the record it found restored"), a kind, not the value, and NOCAP's Exec takes the function
                       proved's load of fs:[0] as clean. N_tib_rec_left: the same from the record itself (the caller's
                       record, CASE_FS0's fs:[0] at esp0 + 0x40 in the Emu, minus 0x58), so a fix that only marks the
                       stack's base would not close it: fs:[0]'s entry value needs its own exact element.
                       N_tib_overlap_left: a store at fs:[1] whose bytes over fs:[0]'s make it &L (tib_write's mix, OE_UP
                       at an offset not known, taken for the record too).
  AUD12A_ASSUMED       boundaries, expected failures until the maintainer decides: the stack's base read through a flat
                       pointer. TIB_STRICT gives OE_UP to a load of fs:[4] and to a flat load through the address read
                       from fs:[0x18]; through any other pointer (a constant, one loaded from memory) flat_tib gives only
                       the fs: cells the flow stored, not the fields it did not: N_teb_flat_base, N_teb_flat_base_load
                       (aud7a's N_teb_const_seh for the stack's base, TIB_STRICT's two halves combined), and
                       A_teb_flat_base_self, the function proved's own flat load of it (PROVEN with the rule off too, on
                       the base as well: Exec's load through a clean pointer is clean). Does the object model, or
                       dfequiv's ASSUMED "fs: operands", cover a TIB field reached through a pointer not made from fs:
                       (a constant, a pointer loaded from memory)? If it does, these and AUD12A_OPEN's five flat stores
                       are outside the model; if not, TIB_STRICT must give every such flat load the stack's base.
Its pins (passing): AUD12A_EBP, N_ebp_callee_ret's K13H reached through a tail jump (N_ebp_callee_tail) and a nested
call (N_ebp_callee_nested), refused by CALL_EBP and by the flow (expected failures with both off, as FX8_EBP_RET).

Unit fx9's fixes of unit aud12a's holes (AUD12A_OPEN is empty; each case PROVEN on worker/aud12a, or with the check
that closed it taken out, its two sides differing, a control each):
  FX9_TIB_EXACT        TIB_EXACT (an exact element for each TIB field's entry value, oe_fs: only it passes tib_left
                       where a callee did not store): aud12a's N_tib_up_left, N_tib_rec_left, N_tib_overlap_left and
                       the rest of the family, N_tib_base_left (fs:[4], the stack's base, left at fs:[0]) and
                       N_tib_base_left_tibp (the same through the TIB's address); FX9_TIB_EXACT_GIVEN,
                       N_tib_unknown_up_left (a store at a displacement not known, with TIB_GIVEN off). TIB_EXACT_COST:
                       N0_tib_field_kind_control (fs:[8] left holding fs:[4]'s value shifted, of the same kind) and
                       N0_tib_partial_control (a byte stored over fs:[4], off the table). FX9_GIVEN_EXACT: unit fx8's cases TIB_EXACT refuses with TIB_GIVEN off.
  FX9_TIB_SELF         TIB_SELF (no must at fs:[0x18]: a flat store the flow cannot place may have changed it, so a
                       store through the address read there is weak): aud12a's five N_tib_self_flat*. TIB_SELF_COST:
                       ten controls whose callee stores a clean value at fs:[0] through the TIB's address (a
                       constant, 0, the field's own value), weak now (two only with TIB_STRICT, TIB_SELF_COST_STRICT);
                       FX9_SELF_CLOSES: cases it refuses too.
  FX9_TIB_UNSEEN       the TIB's cells a store or a read reached unseen, off the table (OE_FORMS refuses each first):
                       N_tib_maskmov_keeps (a weak store through the TIB's address taken as strong), N_tib_maskmov_fs and
                       N_tib_lods_fs (an fs: segment on an implicit operand taken as flat).
  ASSUMES              the cases resting on the maintainer's decision 162 (code reaches the TIB only through fs:
                       operands and the self pointer read from fs:[0x18]): AUD12A_ASSUMED, N_teb_const_seh and, with
                       --no-tib-self, FX9_TIB_SELF; reported ASSUMES where expected to fail, counted neither way.
  fx9_pins()           P_tib_mixed_read (tib_at's mix: unit fx7's tib_at_mixed mutant, missed in one mode before),
                       P_unmap_at_unknown (oe_unmap_at's branch no case reaches), P_may_fault (oe_may_fault's
                       OE_FAULT_NOXMM and ymm operands, off the table), P_tib_weak_seg (a weak store at an fs:
                       operand, fnsave's), P_fxsave_align (FAULT_ALIGN's fxsave, its fxrstor case refused first now).
--no-tib-exact and --no-tib-self turn TIB_EXACT and TIB_SELF off. Unit fx9's text mutants: its notes' py/mutate9.py.

Unit aud13a's counterexamples on worker/fx9 (76aa1cc2), the audit of unit fx9's fixes (expected failures in every run;
each PROVEN, its two sides differing concretely, a control each, proved):
  AUD13A_OPEN          holes. A rep string read through an address of the callers' frames: _oe_flow's seen() gives the
                       kind of the callee's own cells, the stale and the hole, the fs: cells through the TIB's address,
                       and the pointer's elements at OE_ANY, but no OE_UP, which load_at gives a load through such an
                       address (TIB_STRICT). Before TIB_EXACT a load of fs:[0] was OE_UP at OE_ANY, which the last term
                       kept; now it is the field's own element, oe_fs(0), at no OE_ANY. N_tib_up_rep: K20A copies the
                       first cell of the caller's SEH record (CASE_FS0: R = esp0 + 0x40), the next record's address
                       (CASE_MEM: N = esp0 + 0x60), into its frame with `rep movsd`, reads it back and leaves N - 0x78,
                       the function proved's &L, at fs:[0]: clean in the flow, which tib_left lets pass and NOCAP's Exec
                       reads back as clean. N_tib_up_add_rep: the same through an index (fs:[0] plus a table byte), the
                       element at OE_ADD, which d6350165's oe_kind keeps (fe7c32b8's made it OE_ANY). With TIB_EXACT off
                       both are PROVEN through aud12a's N_tib_up_left instead. N_tib_up_rep_ret: the copy returned in
                       eax (no fs: store), refused with TIB_EXACT off (AUD13A_EXACT): fe7c32b8's alone. Each reads a cell of the callers' frames
                       through the SEH chain, as TIB_STRICT's rule for load_at models it (OE_UP); a ruling that such a
                       read is outside "a callee reads and writes only its own stack arguments" would put both there.
  AUD13A_REFUSE        open refusal pins (XFAIL while OWN_ESP's check accepts each, with FAULT_ESP on; aud13a_pins): a
                       LOCK prefix before a REP prefix, which capstone does not show (it keeps one prefix of each group,
                       the last): R_lock_rep_movsd, R_lock_rep_stosb, R_lock_rep_mov (`mov [eax], eax`) and
                       R_lock_repne_xor (a register destination). The CPU raises #UD for LOCK on any instruction that
                       is not a lockable read-modify-write of memory, a fault whose handler gets the CONTEXT with esp,
                       as a division's; OE_FORMS's prefix check and oe_may_fault see the instruction as capstone
                       decodes it. No concrete pair can show it (the Emu runs what capstone decodes, and has no SEH).
Its pin (AUD13A_PINS, passing): N_tib_up_load, the same read with a mov, refused (load_at's OE_UP for a load through
an address of the callers' frames, which no case pinned). CASE_MEM: cells of the callers' frames a case's Emu starts
with written, {esp0 + at: esp0 + v} (unit aud13a).

Unit fx10's fixes of them (each case failing on worker/aud13a, a73ba7a0):
  AUD13A_CLOSED        AUD13A_OPEN's three, closed: seen() reads through load_at, one reader for every read, which gives
                       OE_UP for a pointer into the callers' frames (TIB_STRICT). Expected failures with TIB_STRICT,
                       OWN_ESP or OE_FLOW off; N_tib_up_rep and N_tib_up_add_rep with TIB_EXACT off (aud12a's
                       N_tib_up_left's way); N_tib_up_rep_ret with DEAD_FRAME off (AUD13A_CLOSED_DEAD).
  FX10_ONE_READER      a pin of the one reader (refused on worker/aud13a too): N_hole_rep_count, a rep's read of two
                       cells, the second the hole, read as load_at reads its bytes, the count's, not one unit's.
  N_push16_imm         N_push16 with `66 68 imm16`, the pin of op16 (refused on worker/aud13a too): capstone decodes
                       N_push16's `66 6a 01` as `push 1`, so prefix_hidden refuses it first.
  AUD13A_REFUSE        closed, passing refusal pins: Func refuses an instruction with a legacy prefix its decoding does
                       not show (dfequiv's prefix_hidden), and OE_FORMS's check reads the prefix bytes (raw_prefixes).
  fx10_pins()          P_prefix_main (FX10_MAIN: the main proof, which proved `lock rep xor eax, eax; ret` the same as
                       `xor eax, eax; ret`, and a REP, a second segment, a repeated 0x66, a 0x66 on nop: each UNPROVEN,
                       each original against itself PROVEN), P_prefix_table (FX10_TABLE: OE_FORMS's check from the
                       bytes, a repeat refused, called directly), P_prefix_hidden (prefix_hidden and oe_tib_prefix and
                       entry_fate directly), P_may_fault_vex (oe_may_fault off the table: every VEX or EVEX instruction,
                       AVX-512's vcvtss2usi with a memory source among them, and fldcw, fldenv and frstor, OE_UNMASK).
  FX10_STALE           STALE_ANY (stale and the hole read at an offset not known): aud13a's two pairs PROVEN with
                       --no-dead-stale, N_stale_mix_left (a stale copy of fs:[0] overwritten in part by a callee, read
                       back whole and left at fs:[0]) and N_stale_mix_esp (an own address so, stored through), and
                       N_stale_mix_join (the copy read at a join, oe_absent's on one path). Expected failures with
                       STALE_ANY and DEAD_STALE both off, or OWN_ESP or OE_FLOW off. Their controls, FX10_STALE_COST,
                       are refused by either switch (expected failures but with both off): each keeps a value below its
                       esp across a call, which MSVC's code does not.

Unit aud14a's counterexamples on worker/fx10 (a5d7e37c), the audit of unit fx10's fixes (expected failures in every run;
each PROVEN with the rule on and off, its two sides differing concretely, a control each, proved):
  AUD14A_OPEN          holes of the main proof (not NOCAP's), from two roots. A near branch with an operand-size prefix
                       is 16-bit on the CPU (the SDM, CALL, JMP, Jcc: EIP = tempEIP AND 0xFFFF; a call pushes IP, 2
                       bytes), here into the null page; capstone gives the rel16 target untruncated, removing the 0x66
                       changes the size, so prefix_hidden passes it, and neither i_call, the prover's targets nor
                       find_table/jt_prove read it: M_call16 (`66 e8 rel16`), M_jmp16 (`66 e9`), M_jcc16 (`66 0f 84`),
                       M_jtab16 (`jmp word ptr [eax*4 + T]`, the table's dwords taken for the targets; its control has
                       a nop for the 0x66). A callee's branch whose mnemonic a prefix renames, `bnd jmp` (f2
                       eb), `bnd je` (f2 74), `notrack jmp` (3e eb), all plain branches on a CPU without MPX and CET:
                       Func's decoding and om.callee_pop's walk do not take "bnd jmp" for a branch (m.startswith("j")),
                       so pop_shown and callee_pop read the `ret 4` behind it where the CPU reaches `ret 8`, and the
                       function proved reads one cell through esp and ebp on the two sides (G_bnd_jmp_pop, G_bnd_jcc_pop,
                       G_notrack_jmp_pop; the last shares G0_bnd_jmp_pop_control).
  AUD14A_TABLE_OFF     the second root in OWN_ESP's flow, open with OE_TABLE off (OE_FORMS refuses `bnd jmp`): K26's
                       jump is the flow's "anything else", no branch, and F4 has no check of it, so the callee returns
                       the caller's &L unseen (N_bnd_jmp_flow; with OWN_ESP off too).
Its pin (AUD14A_PINS, passing): N_hole_pop_unknown, a pop at a depth Func.depths does not know, which unit fx10 found no
shape for: an aligned callee with a frame pointer, accepted by the depth walk, pops the hole its caller hands down;
refused through stale (fx10's pop_dnone, the hole left out, is an equivalent mutant: the hole is made from stale at
every call and tail jump, and stale only grows). The Emu since unit aud14a: a direct call, jmp or jcc with 0x66 (16-bit),
a fetch from the null page as a fault, (0xAC0E, eip), branches renamed by bnd or notrack, ja, jbe, and a jmp through a
register or memory.

Unit fx11's fixes of them (each case failing on the code before its commit; worker/aud14a, d45e8c8d, for the first):
  AUD14A_CLOSED        AUD14A_OPEN's seven, closed in every mode: Func's prefix_hidden refuses (kind_why) every transfer
                       with 0x66 or 0x67 (the M_*: "a 16-bit transfer") and a prefix capstone reads into the name (a
                       callee's `bnd jmp`, `bnd je`, `notrack jmp`: callee_pop_walk and pop_shown's decoding give no pop
                       for it, so the G_* are refused at the restore of esp after the guessed pop).
  AUD14A_CLOSED_TABLE_OFF  N_bnd_jmp_flow, closed: Func refuses K26's `bnd jmp` where OWN_ESP decodes it.
  fx11_pins()          P_kind_bytes (FX11_KINDS: ikind, the one classifier, from the bytes, and prefix_hidden's answer:
                       the 16-bit transfers, the renamed ones, a far call capstone names `call`, refused; each kind as
                       MSVC emits it, the SSE2 movsd, rep strings, accepted, its name of its bytes' kind),
                       P_kind_reasons (FX11_REASONS: the closed cases' reasons), P_kind_walks (callee_pop_walk,
                       callee_pop_read and stack_pop_read give no pop for K25B, K25J, K25T and 4 for K25B0, and
                       clear_image_caches empties the walk's cache; entry_fate takes `bnd ret` and `bnd jmp` as code
                       not decoded), P_kind_names (kind_why's rules each alone, on names made
                       here: the exact name of a jcc, loop or string instruction, a jump through a word; the reason for
                       a prefix read into the name).

Unit aud15a's counterexamples on worker/fx11 (b8ece2cf), the audit of unit fx11's fixes (expected failures in every run;
each PROVEN with the rule on and off, its two sides differing concretely, a control each, proved), of one root: a
callee's transfer that no walk follows, though ikind names the first by its bytes. Func's decoding ends a path at a near
ret or a branch (BRANCH_KINDS) only, and refuses a far call or jump; callee_pop_walk and stack_pop_read stop at a near ret:
  AUD15A_OPEN          G_retf_pop: a far return, `retf` (ikind 'retf'), is a 'fall' block into the bytes behind it, and
                       capstone lists no write of esp for it (jt_stack_check: no stack operation); the CPU pops EIP and
                       CS, 8 bytes (the SDM, RET, to the same privilege level), here to the Emu's code segment, EMU_CS,
                       whose selector K27R stores in its argument cell: a pop of 4 for its caller, where pop_shown and
                       callee_pop_walk read the `ret 8` behind it. G_xbegin_pop: `xbegin rel32` (c7 f8), a branch to its
                       fallback when the transaction aborts, is of no kind (ikind 'other'; capstone groups it a relative
                       jump, relocsafe takes it for a jcc), so `xbegin L; ret 4; L: ret 8` is read as a pop of 4; on a
                       CPU with RTM a transaction that does not commit aborts and runs on at the fallback, at once where
                       the microcode forces every transaction to abort (the Emu's); without RTM, #UD. Both pre-date unit
                       fx11 (`m == "ret"` and `m.startswith(("j", "loop"))` before).
  AUD15A_TABLE_OFF     N_xbegin_flow: the same in OWN_ESP's flow, open with OE_TABLE off (OE_FORMS refuses xbegin): K26's
                       shape with an xbegin, the flow's "anything else", returns 0 for the flow and the caller's &L on
                       the CPU (with OWN_ESP off too: OWN_ESP_CASES).
  aud15a_pins()        P_far_walks (open, an expected failure until the walks follow them): callee_pop_walk,
                       callee_pop_read, stack_pop_read and pop_shown on K27R (retf), K27X (xbegin) and K27I (iretd, 12
                       bytes popped), each giving the CPU's pop or none, and entry_fate on edx behind a retf or an xbegin
                       (the CPU keeps it: "written" is wrong).
  AUD15A_PINS          passing, the checks no case pinned (unit aud15a's mutate15 dropped each alone, missed): a
                       callee's loop and jecxz, which the walks follow as branches (G_loop_pop, G_jecxz_pop: loop or
                       jecxz out of BRANCH_KINDS), a callee's far jump, which Func refuses (G_ljmp_pop: with
                       --no-callee-saved the only guard; with CALLEE_SAVED relocsafe's finfo refuses the callee too),
                       and a jecxz or loop on ecx in the function proved, the flags the same on both sides (M_jecxz_cond:
                       build_blocks' refusal, the prover's condition would be one of the flags; M_loop_cond: Exec has no
                       loop, a backup). The Emu since unit aud15a: retf and iretd to EMU_CS, xbegin aborting at once,
                       jecxz, loop and ljmp.
  AUD15A_ASSUMED       G_selfmod_pop (an expected failure in every run until the maintainer accepts it as written or has
                       it checked): a callee that writes its own code, `mov byte [L+1], 8; L: ret 4`, read as a pop of 4
                       from the image's bytes; the Emu decodes from its memory, as the CPU does, and pops 8. In both real
                       images .text is not writable (the write faults; src/ calls no VirtualProtect), but no docstring
                       states that code is not written while it runs, and "memory accesses don't fault" lets the write
                       be done.

Unit fx12's fixes of aud15a's round (each failing on the code before its commit):
  AUD15A_CLOSED        G_retf_pop, G_xbegin_pop, refused in every mode: every walk has a dispatch over every kind (dfequiv's
                       kind_table, no default), and Func's decoding refuses FAR_FLOW (a far transfer, xbegin, a trap),
                       as callee_pop_walk, stack_pop_read and entry_fate do themselves; P_far_walks closed (no XFAIL).
  AUD15A_CLOSED_TABLE_OFF  N_xbegin_flow: Func refuses K28X's xbegin where OWN_ESP's flow decodes it.
  D168_CASES           G_selfmod_pop, ASSUMES: the maintainer's decision 168 (2026-12-31), no code is written while it
                       runs, backed by tools/progress.py's check that .text is not writable in either image.
  fx12_pins()          P_kind_dispatch: the walks registered (FX12_WALKS), each table naming every kind, a table missing
                       one refused when it is made, ikind's kinds over an opcode sweep, every function of dfequiv.py
                       reading a kind asking a table (an AST check), and Func and the walks outside it refusing a callee
                       of each FAR_FLOW kind (FX12_FAR), every table taking each for REFUSE but the three that read it
                       as an end (FX12_FAR_END), the classifier's kind of each, kdo raising on REFUSE, ikind raising on
                       a kind not in IKINDS, and each refusal alone (every other table's taken out): Func's decoding,
                       build_blocks', Func.depths', and over a decoding jt_stack_check's and pop_shown's. P_walk_cut: a pop walk cut short refuses (FX12_LONG, 500 nops
                       on one path; POP_WALK_CAP lowered to 50), and stack_pop_read stepping over an indirect jump
                       (FX12_STEP). P_walk_depth: the pop walks follow esp's depth, 0 at every ret with no pop guessed
                       on the path, 0 or more after a guess (FX12_DEPTH: `push dword ptr [esp]; ret 4`, a pop of 0, a
                       depth below 0 after a guess, a guessed path joined by an unguessed one 4 below, a 16-bit pop, a
                       pop of esp; FX12_DEPTH0, controls whose pop they still read, 0x573f00's shape and 0x558670's,
                       a guessed path and an unguessed one joining at two depths, among them).
                       P_walk_trap: a trap in a callee (FX12_TRAP: sysenter, syscall, int 2e, into, int1, int 3, hlt,
                       ud2, sysexit, bound) refused by Func, the pop walks and entry_fate. P_rd_seg: a callee's `mov
                       ecx, cs`, `mov eax, ds` or `mov ds, eax` makes call_inputs give every register (Exec refuses
                       it), not a KeyError out of it.
  fx8_pins()           P_ebp_callee_leave_pop asks pop_shown and callee_pop_walk alone too, the walk refusing K15A's
                       `leave` itself since fx12 (unit aud15a's mutate12 jtsc_ebp, jt_stack_check's CALL_EBP part, was
                       masked by it).
  --mutants            unit fx5's mutant of enter's write of esp re-pointed at the dispatch: enter taken for an
                       instruction of no kind ('other') in every table at once (ESP_UNLISTED is oe_min_depth's alone
                       now, every other walk refusing enter by its table).

Unit aud16a's counterexamples on worker/fx12 (5675eadc), the audit of unit fx12's fixes (expected failures in every run;
each PROVEN with the rule on and off, its two sides differing concretely, a control each, proved), of one root: a fault's
handler. fx12 refused the traps as transfers "the kernel or a handler goes on where it chooses"; a division's #DE (one of
decision 160's "faults left", modelled for the esp a handler sees only: FAULT_ESP) and an exception raised in a callee
hand the thread to the first handler of the SEH chain too, with the fault's CONTEXT (every register), and a handler that
answers ExceptionContinueExecution resumes it at the CONTEXT's eip and esp, which it may have changed (NtContinue; MSVC's
__except goes on in the function by _except_handler3's jump). Func's decoding and the pop walks follow direct branches
only, and the division marker is taken for the end of the execution ("A division's fault"):
  AUD16A_OPEN          G_de_seh_pop: a callee with its own registration (K29D) divides by its argument; its handler
                       resumes it at a `ret 8` no direct branch reaches, so callee_pop, pop_shown and the pop walks read 4
                       where the CPU pops 8 (G_bnd_jmp_pop's callers). G_de_seh_self: the function proved's own
                       registration, its own #DE, resumed at L behind its ret, code Func does not decode, where the sides
                       differ. G_seh_call_resume: the same after a callee's #DE (a fault at a call: __try/__except's
                       shape; "a call need not return" read as leaving the function). G_de_ctx_dead: a handler the caller
                       installed (CASE_FS0's (offset, handler)) stores the CONTEXT's ebx, which the function proved holds
                       dead (7 / 8) at its division by 0: the marker holds the dividend and the divisor only.
                       N_de_handler_esp: NOCAP's pair, the frame's address kept by that handler from the CONTEXT's
                       esp (it resumes at the division with the divisor set to 1): an escape no instruction makes.
  AUD16A_DATA          G_data_selfmod_pop (after unit aud16b's point: neither image is marked NX_COMPAT, so under the
                       default DEP setting, OptIn, .data and .shr execute): G_selfmod_pop's callee placed in a writable
                       section (DATA_CALLEES: SynthImageJT's .data). Every walk reads a callee's bytes at whatever address
                       the call names (Func's decoding, decode_checked, entry_fate: no section is checked but a jump
                       table's and an EH stub's), so decision 168's wording covers the case and its backing check (no
                       executable section writable) does not. The fix: refuse an address outside a section that is
                       executable and not writable, in either image.
  aud16a_pins()        P_seh_walks (open): callee_pop_walk, callee_pop_read, stack_pop_read, pop_shown and callee_pop give
                       K29D no pop (it pops 4 or 8 by its divisor). P_walk_refusals: two checks of pop_walk no test
                       pinned (a mutant taking each out passed every run): POP_WALK_STATES's refusal (a loop whose
                       depth changes, a `ret 8` left on the work list) and `pop ebp` forgetting ebp's depth.
  The Emu since unit aud16a: #DE dispatched to the SEH chain at fs:[0] as Windows does in user mode (Emu.raise_de,
  de_continue: the CONTEXT and EXCEPTION_RECORD below esp, the handler called with them, ExceptionContinueExecution
  resuming at the CONTEXT), a caller's registration (CASE_FS0's (offset, handler)); an unhandled fault ends the run with
  (0xDE, the global cell).
Unit fx13 (2026-12-31) closed them (AUD16A_OPEN and AUD16A_DATA empty; dfequiv.py "Handlers the code installs", "Faults
handled outside the code read", "Code outside a read-only executable section"). Each case is refused with its fix and an
expected failure with its switch off:
  FX13_SEH             G_de_seh_pop, G_de_seh_self, G_seh_call_resume (SEH_HANDLER; --no-seh-handler). Costs here:
                       SEH_HANDLER_COST (the three controls, whose handlers resume too; two TIB controls), SEH_RESTORE_COST
                       (three TIB controls whose fs:[0] store no rule shows a restore; --no-seh-restore), SEH_TIB_CONTROLS
                       (the earlier units' TIB controls, each refused by its own layer in the default run: their callees
                       set fs:[0] to esp or a register, or store through the TIB's address, refused by SEH_HANDLER in
                       every mode; their cases, refused by it too with their own layer off, show XPASS there).
  FX13_CTX             G_de_ctx_dead, N_de_handler_esp (FAULT_CTX, decision 172; --no-fault-ctx). FAULT_CTX_COST:
                       G0_de_ctx_dead_control (ebx 7 / 8 at a division that may fault); G0_de_ctx_same_control (ebx 7 on
                       both sides) proved.
  FX13_DATA            G_data_selfmod_pop (CODE_RO; --no-code-ro). CODE_RO_COST: its control (the callee in .data).
  FX13_OPEN            G_de_resume_ctx: ebx 0 on both sides at a division by 0, the original returning 0, ours ebx; the
                       caller's handler (K33H) sets the CONTEXT's ebx and ecx to 1 and resumes at the division: PROVEN,
                       the sides differ (0 / 1). What decision 172's check leaves open (the maintainer's decision); its
                       control divides by 1.
  fx13_pins()          P_seh_rules (seh_why's rules, FX13_SEH_RULES, one callee each, asked through seh_gate and Func's
                       decoding), P_seh_stub (a registration of a C++ EH stub accepted, four near misses refused),
                       P_seh_gates (entry_fate, saved_kept, callee_pop_walk and callee_func of a caller of K29D,
                       Exec.i_call, a callee jumping back before its entry), P_ctx_points (FAULT_CTX at an alignment
                       #GP and at divisions, in the block and across an edge), P_code_ro (each decoder refuses a callee
                       in .data), P_push16_depths (Func.depths and, its check out, oe_min_depth refuse a 16-bit push),
                       P_seh_caches (clear_image_caches clears the SEH caches). P_seh_walks closed. fx13_real_pin(): P_seh_real,
                       on the two exes when build/report.json is there (in a process of its own): the five functions that
                       register a C++ EH frame accepted on both sides, CpuDetectFeatures and 0x592590 (try blocks)
                       refused, __SEH_prolog refused by seh_gate.

Unit aud17a's counterexamples on worker/aud17a (fx13's 1092f60d with the integrator's 658876da), the audit of unit
fx13's fixes (expected failures in every run, AUD17A_OPEN; each PROVEN with every switch on, its two sides differing
concretely, a control each, proved and agreeing). Every handler that resumes is installed by the function proved or by
code it calls (G_seh_callee_callee's by a callee's callee no walk reads), none by a caller, the C runtime or the system,
so decision 175 ("no handler outside the code read resumes the code read", naming those three) is not taken to cover
them; AUD17A_CTX's and G_de_fsw's handler is the caller's and resumes nothing.
  AUD17A_SEH           seh_why's reach. G_chain_global: the chain's value (fs:[0]) stored to a global and loaded back
                       (the "@tmem" taint is the TIB's only), the caller's record's handler cell written through it.
                       G_chain_callee: the chain's value handed to a callee, which writes that cell. G_tib_two_levels: the
                       TIB's address returned two levels up (KC reads fs:[0x18], KA returns it: seh_rtib(KA) is empty),
                       F registering through it. G_tib_indirect: the same from a call through a pointer in a direct
                       callee whose pop is shown. G_tib_x87: the same returned on the x87 stack (fild; seh_why and
                       seh_rtib follow the general registers and the stack cells only). G_seh_callee_callee: KB
                       registers a resuming handler in KA's frame and returns; seh_gate(KB) refuses it, seh_gate(KA) is
                       None, KA's pop is guessed and saved_kept(KA) keeps ebx, which the resumption at KA's hidden path
                       sets. G_seh_rec_callee: F registers a verified
                       stub and hands the record's address to a callee, which rewrites its handler cell.
                       G_seh_rec_xchg: F rewrites that cell itself through ebp made by `mov eax, esp; xchg eax, ebp`
                       (seh_why's addr() gives "framex" for esp only; another register it does not know gives "other").
                       G_seh_freed_call: F frees its registered record (`add esp, 8`, fs:[0] still at it) and a call's
                       return address lands on its handler cell (no call's push counts as a write of a record's
                       cell): at the callee's fault F's code after the call runs as the handler.
  AUD17A_ACCESS        seh_why reads an instruction's effects from capstone's operand access and regs_access. G_seh_fistp:
                       `fistp dword ptr fs:[0]` (capstone: a read) registers F's own handler. G_seh_xlat: xlatb (capstone
                       lists no write) turns a registered record's address into another record's, then `mov fs:[0], eax`.
  AUD17A_CTX           FAULT_CTX. G_de_call_slots: fault_point's div_safe scan steps over a call in the block, so
                       find_escape sees no fault point and the slot map swaps two frame cells the caller's handler reads
                       from the CONTEXT's esp. G_de_flags_callee: a callee that faults before writing a flag hands the
                       handler its caller's flags, which the call does not count as read.
  AUD17A_FPSTAT        The whole once more: the x87 status word is state the model does not carry. G_fsw_callee: the
                       original's dead compare (fld1; fldz; fcompp) sets C0, ours has none; a callee returns its
                       caller's status word (fnstsw ax). The sticky exception flags a dead x87 or SSE operation sets
                       (the CRT's _statusfp, a math function's error check) are the same point. G_de_fsw: at a fault
                       point, FAULT_CTX's marker holds the x87 stack, not the status word: the same dead fcompp, then a
                       division by 0; the caller's handler stores the CONTEXT's FloatSave.StatusWord (the tag word and
                       the stale registers of FSAVE's RegisterArea are the same point; MXCSR's flags are not: every
                       SSE instruction that sets one is an effect, sse_mark).
  AUD17A_STUB          G_seh_rec_callee, G_seh_rec_xchg, G_seh_xlat and G_seh_freed_call register a verified C++ EH
                       stub (KF a VC7.1 FuncInfo, KH `mov eax, KF ; jmp KF + 0x40`): check() names the jump's target
                       ___CxxFrameHandler (lib_names and _img_side stood in, as fx13's P_seh_stub does). The stub never
                       runs (its record's handler cell is rewritten, or another record registered, before the fault).
                       G0_seh_stub_control: the registration alone, accepted and proved.
  AUD17A_HOLE_CONTROLS The controls proved only through their case's hole (a handler no rule accepts, a record written
                       through the chain, the slots swapped at a point that may fault): a sound fix refuses them too
                       (its costs' set, as SEH_TIB_CONTROLS). AUD17A_MUST_PROVE: the ones a fix must still prove
                       (G0_seh_stub_control; G0_de_call_slots_safe_control, the divisor set after the call;
                       G0_de_flags_nofault_control, a callee that cannot fault; G0_de_fsw_control, a division div_safe
                       clears).
  aud17a_pins()        Pins for checks of fx13's that no case failed without (unit aud17a's text mutants): P_aud17a_ctx
                       (Exec's marker at a division div_safe does not clear, the x87 stack and an xmm register in the
                       marker), P_aud17a_stub (eh_stub_why's data_ro, magic and stub-section checks), P_aud17a_tibcall
                       (the TIB's address in an argument cell alone at a call).
  The Emu since unit aud17a: fist and fistp m32 (st0 as fild's integer), a call through a register or memory, fld1,
  fldz, fcompp and fnstsw ax (the status word's C0, C2 and C3), the CONTEXT's FloatSave.StatusWord at a #DE.

Unit fx14's fixes of aud17a's holes (2027-01-01; docs/matching.md, round 12):
  FX14_SEH, FX14_CTX   Closed in the default mode: G_chain_global, G_chain_callee, G_tib_two_levels, G_tib_x87,
  FX14_FPSTAT          G_seh_rec_callee, G_seh_rec_xchg, G_seh_freed_call, G_seh_fistp, G_seh_xlat (SEH_HANDLER:
                       seh_why's value class followed everywhere, the fs: forms the chain's load and store only,
                       ins_eff's effects); G_de_call_slots (FAULT_CTX: fault_point's scan ends at a call);
                       G_fsw_callee, G_de_fsw (FPSTAT, --no-fpstat: the x87 status as Exec's history). Each an
                       expected failure with its switch off; G_seh_rec_xchg and G_seh_xlat (FX14_SEH_RESTORE: a
                       write of a registered record's cell) and G_seh_callee_callee with --no-seh-restore too.
  FX14_OUTSIDE,        Closed by a switch each: G_seh_callee_callee (SEH_DEEP, on since the maintainer's decision
  FX14_DEEP,           177; open with --no-seh-deep), G_de_flags_callee (FAULT_DEEP, on since decision 179; open
  FX14_FAULT_DEEP      with --no-fault-deep), G_tib_indirect (SEH_OUTSIDE, off: decision 178 accepted "code
  D178_CASES           outside the code read returns no address of the TIB or of the SEH chain", so it is
                       reported ASSUMES, D178_CASES, unless --seh-outside closes it).
  FX14_*_COST          Their costs in the cases, expected UNPROVEN where the fix is on: aud17a's hole controls, and
                       N0_teb_stack_base_control, N0_tib_absent_join_control, N0_tib_up_left_control (the TIB's other
                       fields, fs:[4] and fs:[0x20], which seh_why's fs: forms refuse). FX14_FPSTAT_RET_COST:
                       G0_fsw_callee_control, G0_de_fsw_control (the dead compare on one side, refused at the ret by
                       FPSTAT's ret half; proved with --no-fpstat-ret). FX14_TIB_CONTROLS: nine earlier
                       TIB controls the fs: forms refuse in every mode, as SEH_TIB_CONTROLS, and
                       SEH_RESTORE_COST's three with --no-seh-restore (SEH_HANDLER's own rule refuses them then).
                       FX14_SEH_RESTORE_COST (G0_seh_xlat_control) and FX14_DEEP_COST: refused by SEH_RESTORE's
                       half only, so proved with --no-seh-restore (unit fx15: unit fx14's two XPASSes there).
  FX15_CASES           Unit fx15's, FPSTAT's canonical model: for each field of the x87 state (C0/C2/C3, the sticky
                       exception flags, TOP, the tag word, an empty register's stale value, FOP, FDP, a call's
                       effect) X_fs_* (two orders that leave different states, the callee reading the field: fnstsw,
                       fnstenv, fnsave; refused) and X0_fs_*_control (two orders that leave the same state, proved;
                       unit fx14's ordered history refused them). The Emu computes the status as the SDM has it
                       (Emu.x87). FX15_UNDEF (X_fs_cc: C0..C3 an instruction leaves undefined read) ASSUMES
                       (D181_CASES: the maintainer's decision 181 accepted FPSTAT_UNDEF's assumption), refused
                       with --no-fpstat-undef; FX15_FOP (X_fs_fop) an expected failure with --no-fpstat-fop; FX15_BAD
                       but X_fs_top (the x87 stack at the call refuses it in every mode) expected failures with
                       --no-fpstat, or --no-fpstat-mask with --no-fpstat-ret (unit fx14's hole: mask_calls masked
                       the status given to a callee with the flags). FX15_CALL_COST: X0_fs_call_control (a call
                       that leaves the state as it was, refused: the state after a call is the call's).
  FX13_SEH_RULES       Under the fs: forms: fs_word4, fs_other_field, fs_movs, tib_field_read refused;
                       tib_returned_ecx is the chain returned in ecx now.
  fx14_pins()          P_fx14_fallend (a listing that falls past its last byte: Func refuses a call, a jcc and a plain
                       fall there), P_fx14_code_span (code_ok refuses bytes past their section's end; aud17a's
                       code_ok_span mutant), P_fx14_stub_rw (is_eh_stub refuses a stub in a writable section named
                       .text; aud17a's eh_stub_code_ok_off, masked by the name check), P_fx14_access (no function of
                       dfequiv.py reads capstone's access or regs_access but the mutant generators), P_fx14_rows
                       (ins_eff's rows for fistp m32, xlatb, fnstsw ax and a call: aud17a's cases are refused by the
                       fs: forms first), P_fx14_fpstat (FPSTAT's ret half, the status across an edge, fnstsw after a
                       call, `test ah` outside 0x45, and its control with 0x41, a tail jump's status, a callee's
                       fnstenv; not run with --no-fpstat, as P_fx14_code_span and P_fx14_stub_rw with --no-code-ro).
                       FX13_SEH_RULES' chain_*: the chain's value in a register a callee reads, at a join, handed on
                       by a tail jump, in esp, returned by a callee and stored through, returned two levels down.

Unit aud18a's counterexamples on worker/aud18a (worker/fx16 334bdd94), the audit of units fx14, fx15 and fx16
(expected failures in every run, AUD18A_OPEN; each PROVEN with every switch on, its two sides differing concretely).
  AUD18A_CASES         Y_fnstsw_mem (Exec's fnstsw writes ax whatever its operand: `fnstsw word ptr [esp]` stores
                       nothing), Y_fs_empty_copy (`fld st(0)` of an empty register pushes the indefinite, which
                       `fstp st(1)` writes back: the model has the register unchanged, the tag word has it valid),
                       Y_fs_callee_fault (a callee's #DE hands the caller's handler the status: fp_reads asks for no
                       fault point), Y_fs_idiom_call (fp_idiom's scan goes past a call that reads eax); the last two
                       on a path with no ret (F loops after the call: the ret's check refuses them otherwise).
                       Y_chain_ctrl (the chain's value rebuilt bit by bit through branches: the value class follows
                       data flow only; the caller's record's handler set to code that resumes F). The Y0_* controls;
                       X_fip_fault_only, X_fs_nested_read, X_fs_emp_read must be refused (each the one case of a
                       check: the marker's ctxfp, fp_reads following calls, fs_emp's atom).
  aud18a_scope_pins()  P_aud18a_scope_*: SEH_SCOPE's frame check on Patched images of the original's 0x5ba0e9, ten
                       mutants that write the registration's cells, resume other code or read another table,
                       accepted: expected failures (XFAIL). P_aud18a_refuse_*: one mutant for each of the frame
                       walk's checks no other test took out, refused (ok).

Unit fx17 (2027-01-01) closed aud18a's five (AUD18A_OPEN empty; each case refused where the model it lives in is on)
and added, each refused with its check on and PROVEN, or the control refused, with it off:
  FX17_CASES           X_fs_push_full (a push onto a register the entry left valid loads the indefinite:
                       FPSTAT_PUSH, off, so an expected failure; FX17_PUSH_COST its harness cost with it on),
                       X_fs_slot_wrap (eight pushes wrap onto the entry st0's register: fs_slot's span),
                       X_fip_pair_order, X_fip_fault_pair, X_fip_pair_block (decision 185: not the paired
                       instruction), X_fip_pair_moved (the same instruction at other offsets: ASSUMES, D185_CASES with
                       fx16's X_fip_ret, X_fip_call, X_fip_fault and aud18a's X_fip_fault_only), X_fs_call_prior (the
                       state after a call a function of the state before it), X0_fs_dirty_control (fp_dirty_in's
                       store before a branch), Y_chain_ctrl_mem (the chain's value tested in a frame cell).
  fx17_pins()          P_fx17_x87_forms (X87_FORMS' refused forms, x87_kind of every escape opcode), P_fx17_fp_reads
                       (fp_read_why on callees: MMX, a division, fincstp, a callee's callee, a trap, the kernel's
                       entries; the controls read none), P_fx17_ctl (FPSTAT_CTL's C1 and C0..C3 after fnstsw),
                       P_fx17_fault_kernel (FAULT_KERNEL: a callee's `mov eax, cr0` or `mov ds, ax` reads the flags).

Unit aud19a's counterexamples on worker/aud19a (worker/fx17 b11305b0), the audit of unit fx17 (expected failures in
every run, AUD19A_OPEN; each PROVEN with every switch on and with the rule off, its two sides differing concretely: a
handler F's code installs in its caller's record, through the chain's value, resumes F behind its ret, as
_aud17a_pair's cases). seh_why's cells hold a value at its exact key only: Z_chain_alias (the chain's value pushed and
reloaded through a copy of esp: a frame-derived address, whose load is no cell's), Z_chain_split (reloaded as two
unaligned halves and rebuilt by shifts and or), Z_chain_popmem (`pop dword ptr [esp]` moves it into the cell below,
a move, but the pop's store leaves the cells as they were), Z_rec_popmem (the same pop with F's own registered
record's address, the verified stub's record: its handler cell rewritten, past SEH_RESTORE), Z_rec_split (the
record's address as two unaligned halves, the same store), Z_rec_split_call (that address handed to a callee that
writes the handler cell: past the check of a frame address at a call). Unit fx17's move-only rule looks at the chain's own class
only: Z_chain_ret (a callee returns fs:[0] in eax: a TIB value, tibt, copied bit by bit as Y_chain_ctrl does).
AUD19A_DECIDE, an expected failure for the maintainer's decision: Z_chain_arg (the caller hands F its live record's
address as an argument and F writes the handler cell through it: an assumption like decision 178's, for what comes
in; decision 187 since, D187_CASES). The Z0_* controls (the same code without the division: the handler never runs) agree and are proved.
  Q_fnstsw_mem_reset   fx17's fnstsw m2 store with nothing of it left in the x87 state after (refused: the store).
  aud19a_open_pins()   P_aud19a_fault_cpuid (an expected failure, not runnable: a callee's cpuid or rdtsc may fault,
                       as ins_may_end has cpuid, but FAULT_KERNEL does not count them: the flags handed not compared).
  aud19a_pins()        P_aud19a_fp_reads (fp_read_why: stmxcsr, fxsave, fnsave, fnstenv, fnstsw to memory, `test ah`
                       with C1 or TOP, sahf with a flag live after; the sahf idiom reads none), P_aud19a_fs_val
                       (fs_val in fxch, `fld st(1)`, `fst st(1)`), P_aud19a_chain_forms (the move-only rule's own
                       refusal for a load through the chain, a store to a global, a push with esp not known).

Unit fx18 (2027-01-01) closed aud19a's seven by construction (seh_why's one memory model for the frame cells, root 1;
chain_read asking the class of every value that may hold the chain's, root 2) and carried out the maintainer's
decisions 186 and 187 and the integrator's cpuid/rdtsc ruling:
  FX18_CLOSED          aud19a's seven Z cases, each refused with SEH_HANDLER on (Z_rec_popmem with SEH_RESTORE too,
                       FX18_RESTORE, as fx18's Z_rec_x87 and Z_rec_halves), an expected failure with it off; their
                       Z0_* controls refused (FX18_CELL_COST: the rebuilt value used, which the move-only rule
                       refuses; the three FX18_RESTORE controls proved with --no-seh-restore, FX18_CELL_RESTORE_COST).
                       With SEH_HANDLER, fx14's G_seh_callee_callee is closed without SEH_DEEP and G_seh_xlat without
                       SEH_RESTORE now (their controls the cost).
  FX18_NEW             holes of the old model, PROVEN on fx17's code: Z_rec_x87 (the registered record's address
                       moved through the x87 registers, `fild`/`fistp`, and its handler cell written through it),
                       Z_chain_callee_arg (a callee stores the chain's value into its argument cell, F uses it); and
                       for fx18's own mutants of root 1's model: Z_chain_qword, Z_rec_halves, Z_chain_callee_frame,
                       Z_chain_callee_cell, Z_chain_alias_or, Z_chain_pop_unknown, Z_rec_below, Z_chain_ret_mem,
                       Z_rec_pop_unknown, Z_chain_vec; their controls refused (FX18_NEW_COST). FX18_MAIN: three of
                       them (Z_chain_pop_unknown, Z_rec_pop_unknown, Z_chain_vec) refused by the main proof too, so
                       refused in every mode, their controls expected failures in every mode (FX18_MAIN_COST).
  D187_CASES           decision 187, reported ASSUMES: Z_chain_arg (aud19a's: the caller hands F its live record's
                       address), Z_rec_caller_esp (aud18a's note: F writes the handler cell of its caller's record
                       through esp above its arguments); Z0_rec_caller_esp_control proved.
  D186_CASES           decision 186, reported ASSUMES: X_fs_push_full (eight registers valid at F's entry, none read
                       by F: no arguments of F's). FX18_PUSH_COST: none (fp_ret's callee summaries).
  FX18_CASES2          refused with FPSTAT_PUSH from decision 186's entry state (the overflow F's own or a callee's):
                       X_fs_callee_full (a callee leaves eight registers valid), X_fs_handed_full (a callee pushes four
                       onto F's four), X_fs_arg_full (F's own x87 argument, st0, read first), X_fs_tail_full (a tail
                       callee's), X_fs_unb_read (a read past what a callee's summary shows); their controls proved;
                       the five expected failures with FPSTAT or FPSTAT_PUSH off (FX18_PUSH_REFUSED).
  FX18_FXCH            fx17's open point, fs_val in fxch (the Emu's fxch now raises #IS, masked, on an empty register):
                       X0_fs_fxch_control (proved only with fs_val in fxch), X_fs_fxch_empty (refused).
  fx18_pins()          P_aud19a_fault_cpuid, aud19a's pin, now run (FAULT_CPUID, the ruling: cpuid and rdtsc in
                       FAULT_KERNEL's list): a callee's cpuid or rdtsc reads the flags handed; its control refused
                       none. With --no-fault-cpuid the pin is aud19a_open_pins()'s expected failure.
The count: an expected-failure pin counts in the total as an expected-failure case does (aud19a's note: "passed" was
one short for each).
fx17's XPASS in the other modes: X_fs_push_full with --no-fpstat-undef is refused there by the fld1's C0, C2 and C3
(each instruction's own symbol then), so no ASSUMES in that mode, and X0_fs_fxch_control an expected failure there;
FX17_CHAIN_CLOSES refused with OE_FLOW off whatever FAULT_CTX (fx17 took them as closed only with both off), set at
the end of the sets; X_fip_fault_pair refused with FAULT_CTX off by FPSTAT_PUSH without decision 186's entry state only.

Unit fx19 (2027-01-02) carried out the maintainer's decision 189: SEH_CALLEE_FRAME on by default (--no-seh-callee-frame
for the comparisons only) and decision 187 read as written (unit fx18's wider reading, that no callee reads or writes
the record fs:[0] holds, gone: seh_why refuses, or follows the callee's access through fs:[0]):
  FX19_CFRAME          a case each way for SEH_CALLEE_FRAME, refused with it on, expected failures with it off:
                       Z_cframe_write (a callee the walk refuses writes fs:[0]'s value into F's cell through an address
                       it builds), Z_cframe_leave (one leaves F's registered record's address in F's cell, handed on to
                       a callee that writes the record's handler cell); their controls the cost (FX19_CFRAME_COST).
  FX19_REFUSED         the cases fx18's reading proved (each PROVEN on fx18's code), refused now: Z_rec_callee_read (a
                       callee reads the registered record's next in its argument cell), Z_rec_callee_arg (a callee
                       writes the record's handler cell as its argument cell), Z_chain_below (a callee leaves fs:[0]'s
                       value below esp, no record of F's registered, F reloads it), Z_chain_below_handed (read by a
                       second callee handed the frame), Z_rec_callee_global (the record written through a frame address
                       left in a global: PROVEN on fx18's code with --no-seh-restore only); their controls the cost
                       (FX19_COST).
  FX19_ABOVE           Z_rec_callee_above: a callee the walk refuses writes F's registered record's handler cell
                       through an address it builds above its own arguments; first ASSUMES (decision 187's last clause
                       read for a callee), refused since the integrator's ruling that the clause covers the code proved
                       only (free in the count), an expected failure with --no-seh-callee-frame; its control the cost
                       (FX19_ABOVE_COST).
  P_seh_real           DynoScene's and ConvexMesh's constructors refused with SEH_CALLEE_FRAME (the cost paid); with
                       --no-seh-callee-frame DynoScene's accepted, the ConvexMesh ones refused (a virtual call's 64
                       argument bytes hold the registered record).
  modes                fx19's sweep of every mode: P_walk_depth an expected failure with --seh-outside (its
                       call-through-a-pointer controls refused by seh_why since fx18's root 1; a failure in fx18's
                       sweep too); with --no-fpstat-ret --no-fpstat-undef decision 186's case ASSUMES again and
                       X0_fs_fxch_control proved (FPSTAT_RET compares at the ret); with --seh-scope the SSE2 frame
                       (P_seh_scope, P_aud18a_scope_control) an expected failure, refused by seh_why's "below" rule
                       (__SEH_prolog leaves fs:[0]'s value below its entry esp, in cells the call does not place), and
                       each of aud18a's holes then refused with it, ok.
"""
import copy
import os
import sys
import types

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone  # noqa: E402
from capstone import x86 as X  # noqa: E402
import dfequiv as D  # noqa: E402

M = 0xFFFFFFFF
BASE = 0x700000
SLOTS = [0x900, 0xa00, 0xb00, 0xc00, 0xd00]
TABLE = 0xe00  # 256 identity bytes
RET_SENTINEL = 0xDEAD0000
EMU_CS = 0x23  # (unit aud15a) the Emu's code segment selector, WoW64's (and 64-bit Linux's) 32-bit user code segment
DISP_RET = 0xDE5E0000  # (unit aud16a) the return address the Emu's exception dispatcher gives an SEH handler it calls
KEEP = []  # images stay alive: caches are keyed by id(image)
OE_GUESS, OE_CHAIN = getattr(D, "OE_GUESS", [True]), getattr(D, "OE_CHAIN", [True])  # (unit fx5's; a dfequiv without them:
# the cases run against an older dfequiv.py, which has neither)


# ---------------------------------------------------------------- a concrete interpreter
def emu_prefixes(ins):
    """(unit aud14a) ins's legacy prefix bytes, read from its bytes (capstone's ins.prefix keeps one of each group), for
    the Emu's own use: not dfequiv's raw_prefixes, so the interpreter does not lean on the code it checks."""
    b = bytes(ins.bytes)
    k = 0
    while k < len(b) and b[k] in (0xF0, 0xF2, 0xF3, 0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67):
        k += 1
    return b[:k]


class Emu:
    """x86-32 for the cases' instructions: mov, lea, movzx, push, pop, add/sub/xor/or/and/shl/shr/test/cmp,
    inc/dec, div, bt, xchg (two registers), je/jne/jb/jae/jmp, sete/setne (a low byte register), call, ret [n],
    rep stosd/movsd;
    (unit aud6a) mul r32, neg, repne scasb, fild qword, fnsave (st0 only, the environment as 0), movd xmm, r32,
    pcmpeqd of a register with itself, maskmovdqu; ZF and CF (a
    shift by 0 leaves them, inc/dec keep CF, div leaves them: the SDM has them undefined, so keeping them is one CPU's
    choice);
    (unit fx9) lodsd;
    (unit aud7a) fxrstor (xmm0-xmm7 only), reads of 16-bit registers (sp among them), fs:[4] (linear 4) the stack's
    base, 0x200000; fld m32/m64 (st0 kept as its bits), fstp st(0), fnstenv (0 but FDP at +20), FDP set by fld and
    fild, stored by fnsave;
    (unit aud14a) a direct call, jmp or jcc with 0x66 (16-bit: EIP's upper half cleared, a call pushes IP, 2 bytes), a
    fetch from the null page (below 0x10000) as a fault that ends the run, (0xAC0E, eip), branches capstone names
    `bnd jmp`, `bnd je`, `notrack jmp` taken as plain ones, ja and jbe, a jmp through a register or memory (16-bit with
    0x66: 2 bytes read);
    (unit aud15a) retf and iretd (a far return to the same privilege level, to EMU_CS: any other selector a #GP that
    ends the run, (0x6B0D, eip)), xbegin (RTM forced to abort: at once to its fallback, eax 0), jecxz, loop, and ljmp to
    EMU_CS;
    (unit aud16a) a division's fault (#DE: a divisor of 0, a quotient that does not fit) dispatched as Windows does in
    user mode (raise_de): the first handler of the SEH chain at fs:[0] called with the EXCEPTION_RECORD, the registration,
    the CONTEXT and a dispatcher context; ExceptionContinueExecution resumes at the CONTEXT's eip, esp and registers
    (NtContinue); no chain, a handler outside the image or any other answer: unhandled, the run ends, (0xDE, the
    global cell: what a handler stored is seen). A case's caller may hold the chain's registration (CASE_FS0's
    (offset, handler): at esp0 + offset, the chain's last).
    (unit aud18a) fld st(i) of an empty register (#IS masked: IE and SF, the QNaN indefinite pushed), fst/fstp st(i) into
    the empty register just past the stack (now valid), fnstsw/fstsw m16, and `jmp $` as the run's end, (0x100B, the
    global cell).
    Memory not written reads as 0xA5 (outside the image)."""
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True

    def __init__(self, img, esp0, args, fs0=None, mem0=None):
        self.img, self.mem, self.zf, self.cf = img, {}, False, False
        self.r = {k: 0x1000 * (i + 1) for i, k in enumerate(["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"])}
        esp = esp0 + 4
        for a in reversed(args):
            esp -= 4
            self.w(esp, 4, a)
        esp -= 4
        self.w(esp, 4, RET_SENTINEL)
        self.r["esp"] = esp
        self.w(0x18, 4, 0)  # (unit fx5: fs: is linear 0 here, so fs:[0x18], the TEB's own address, is 0)
        self.w(0x4, 4, 0x200000)  # (unit aud7a: fs:[4], the stack's base, 64K-aligned above every esp0 run)
        if isinstance(fs0, tuple):  # (unit aud16a: (offset, handler): a caller's registration, the chain's last)
            self.w(0, 4, (esp0 + fs0[0]) & M)
            self.w((esp0 + fs0[0]) & M, 4, M)
            self.w((esp0 + fs0[0] + 4) & M, 4, fs0[1])
        elif fs0 is not None:  # (unit aud12a: fs:[0], an SEH record in the caller's frame at esp0 + fs0; CASE_FS0)
            self.w(0, 4, (esp0 + fs0) & M)
        for at, v in (mem0 or {}).items():  # (unit aud13a: a callers' frame cell, esp0 + at = esp0 + v; CASE_MEM)
            self.w((esp0 + at) & M, 4, (esp0 + v) & M)

    def rb(self, a):
        a &= M
        if a in self.mem:
            return self.mem[a]
        return self.img.read(a, 1)[0] if BASE <= a < BASE + 0x1000 else 0xA5

    def rd(self, a, n):
        return int.from_bytes(bytes(self.rb(a + i) for i in range(n)), "little")

    def w(self, a, n, v):
        for i in range(n):
            self.mem[(a + i) & M] = (v >> (8 * i)) & 0xFF

    def reg(self, ins, r):
        name = ins.reg_name(r)
        if name in self.r:
            return self.r[name]
        if "e" + name in self.r:  # (unit aud7a: a 16-bit register, sp among them)
            return self.r["e" + name] & 0xFFFF
        full = {"al": "eax", "cl": "ecx", "dl": "edx", "bl": "ebx", "ah": "eax", "ch": "ecx", "dh": "edx", "bh": "ebx"}[name]
        return (self.r[full] >> (8 if name.endswith("h") else 0)) & 0xFF

    def ea(self, op):
        m = op.mem
        a = m.disp + (self.r[self.cs.reg_name(m.base)] if m.base else 0)
        if m.index:
            a += self.r[self.cs.reg_name(m.index)] * m.scale
        return a & M

    def val(self, ins, op):
        if op.type == X.X86_OP_REG:
            return self.reg(ins, op.reg)
        if op.type == X.X86_OP_IMM:
            return op.imm & M
        return self.rd(self.ea(op), op.size)

    def put(self, ins, op, v):
        if op.type == X.X86_OP_REG and ins.reg_name(op.reg) in ("al", "cl", "dl", "bl"):
            full = {"al": "eax", "cl": "ecx", "dl": "edx", "bl": "ebx"}[ins.reg_name(op.reg)]
            self.r[full] = (self.r[full] & ~0xFF & M) | (v & 0xFF)
        elif op.type == X.X86_OP_REG:
            self.r[ins.reg_name(op.reg)] = v & M
        else:
            self.w(self.ea(op), op.size, v)

    def push(self, v):
        self.r["esp"] = (self.r["esp"] - 4) & M
        self.w(self.r["esp"], 4, v)

    def pop(self):
        v = self.rd(self.r["esp"], 4)
        self.r["esp"] = (self.r["esp"] + 4) & M
        return v

    # (unit aud16a) the CONTEXT's (x86, WinNT.h) integer registers and their offsets; Eip 0xb8, SegCs 0xbc, EFlags 0xc0
    CTX_REGS = ((0x9C, "edi"), (0xA0, "esi"), (0xA4, "ebx"), (0xA8, "edx"), (0xAC, "ecx"), (0xB0, "eax"),
                (0xB4, "ebp"), (0xC4, "esp"))

    def raise_de(self, eip):
        """(unit aud16a) #DE at eip as Windows dispatches it in user mode (the kernel's trap frame made a CONTEXT and an
        EXCEPTION_RECORD on the user stack, KiUserExceptionDispatcher, RtlDispatchException): the registration at fs:[0]
        (linear 0 here), its handler called, cdecl, with (ExceptionRecord, EstablisherFrame, ContextRecord,
        DispatcherContext) and the return address DISP_RET (de_continue). Returns the handler's address, or the run's end,
        (0xDE, the global cell: what a handler stored is seen), when there is no chain (a registration not written, -1)
        or the handler is not in the image."""
        reg = self.rd(0, 4)
        if reg in (M, 0xA5A5A5A5):
            return 0xDE, self.rd(BASE + 0xf00, 4)
        h = self.rd(reg + 4, 4)
        if not BASE <= h < BASE + 0x1000:
            return 0xDE, self.rd(BASE + 0xf00, 4)
        ctx = (self.r["esp"] - 0x400) & ~3 & M
        er = (ctx - 0x50) & M
        self.w(ctx, 0x2CC, 0)
        self.w(ctx, 4, 0x10007)  # (ContextFlags: CONTEXT_FULL)
        for off, r in self.CTX_REGS:
            self.w(ctx + off, 4, self.r[r])
        self.w(ctx + 0xB8, 4, eip)
        self.w(ctx + 0xBC, 4, EMU_CS)
        self.w(ctx + 0xC0, 4, 2 | (0x40 if self.zf else 0) | (1 if self.cf else 0))
        self.w(ctx + 0x20, 4, self.x87_sw())  # (unit aud17a: FloatSave.StatusWord; unit fx15: the whole word)
        self.w(ctx + 0x28, 4, self.x8()["fip"])  # (unit fx16: FloatSave.ErrorOffset, FIP)
        self.w(er, 0x50, 0)
        self.w(er, 4, 0xC0000094)  # (STATUS_INTEGER_DIVIDE_BY_ZERO)
        self.w(er + 0xC, 4, eip)  # (ExceptionAddress)
        self.r["esp"] = er
        for v in (0, ctx, reg, er):
            self.push(v)
        self.push(DISP_RET)
        self.de_ctx = ctx
        return h

    def de_continue(self):
        """(unit aud16a) the handler's answer (eax): ExceptionContinueExecution (0) resumes at the CONTEXT (NtContinue:
        its eip, esp, integer registers, ZF and CF); any other (ExceptionContinueSearch: the chain's last here) is taken
        as unhandled, the run's end, (0xDE, the global cell)."""
        if self.r["eax"] != 0:
            return 0xDE, self.rd(BASE + 0xf00, 4)
        ctx = self.de_ctx
        for off, r in self.CTX_REGS:
            self.r[r] = self.rd(ctx + off, 4)
        fl = self.rd(ctx + 0xC0, 4)
        self.zf, self.cf = bool(fl & 0x40), bool(fl & 1)
        return self.rd(ctx + 0xB8, 4)

    # (unit fx15) the x87 unit for the cases' instructions, as the SDM has it: eight registers (reg, their values kept
    # after a pop: an empty one's stale value, which fnsave stores), the stack self.fst (top first: its values, the
    # registers from TOP on), TOP, the sticky exception flags (IE 1, DE 2, ZE 4, OE 8, UE 0x10, PE 0x20, SF 0x40;
    # exceptions masked: the operation goes on), C1 (the last instruction's: 1 on a push's overflow or a rounding up,
    # else 0), C0, C2 and C3 (a compare's; left as they were by every other instruction, which the SDM leaves them
    # undefined after: one CPU's choice), FOP (the last non-control instruction's opcode bits, the ModR/M byte among
    # them) and FDP (the last memory operand's address; left as it was by an instruction with none). Values: fld1 and
    # fldz small integers, fild its integer, fld m its bits (the earlier cases' values, as they were), an operation's
    # result a Fraction (or float('inf') / float('nan')), rounded to double precision (the precision control Windows
    # sets, 53 bits)
    def x8(self):
        if not hasattr(self, "_x8"):
            self._x8 = {"reg": [0] * 8, "top": 0, "sticky": 0, "c1": 0, "cc": 0, "fop": 0, "fip": 0}
        return self._x8

    def x87_init(self):  # (fninit, and fnsave after its store: TOP 0, every register empty, the flags 0, FDP 0)
        x = self.x8()
        x.update(top=0, sticky=0, c1=0, cc=0, fop=0, fip=0)  # (unit fx16: FIP 0 too, the SDM's FNINIT)
        self.fst, self.fdp, self.fsw = [], 0, 0

    def x87_sw(self):
        x = self.x8()
        return (x["cc"] & 0x4500) | (x["c1"] << 9) | (x["top"] << 11) | x["sticky"]

    def x87_tags(self):  # the full tag word: two bits a register, 11 empty, 01 zero, 10 special, 00 valid
        x, st, tw = self.x8(), getattr(self, "fst", []), 0
        for i in range(8):
            ph = (x["top"] + i) & 7
            if i >= len(st):
                t = 3
            else:
                v = st[i]
                t = 1 if v == 0 else 2 if isinstance(v, float) else 0
            tw |= t << (2 * ph)
        return tw

    @staticmethod
    def enc80(v):
        """A value as an 80-bit extended real (little-endian int): an integer as the earlier cases had it (its value,
        fnsave's st0), a Fraction or a float by its double's value."""
        import fractions
        import math
        if isinstance(v, int):
            if v <= 0:
                return 0
            return (v << (64 - v.bit_length())) | ((16383 + v.bit_length() - 1) << 64)
        f = float(v)
        if f == 0:
            return 0
        if math.isinf(f) or math.isnan(f):
            return (0x7FFF << 64) | (1 << 63) | ((1 << 62) if math.isnan(f) else 0) | ((1 << 79) if f < 0 else 0)
        m_, e = math.frexp(abs(f))  # abs(f) = m_ * 2**e, 0.5 <= m_ < 1
        sig = int(fractions.Fraction(m_) * (1 << 64))
        return sig | ((16383 + e - 1) << 64) | ((1 << 79) if f < 0 else 0)

    def fpush(self, v):
        x, st = self.x8(), getattr(self, "fst", [])
        x["top"] = (x["top"] - 1) & 7
        if len(st) >= 8:  # (#IS, a stack overflow: SF, IE and C1 set, the QNaN indefinite loaded over ST(7)'s value)
            x["sticky"] |= 0x41
            x["c1"], v, st = 1, float("nan"), st[:7]
        else:
            x["c1"] = 0
        x["reg"][x["top"]] = v
        self.fst = [v] + st

    def fpop(self):
        x, st = self.x8(), getattr(self, "fst", [])
        if not st:  # (#IS, a stack underflow)
            x["sticky"] |= 0x41
        x["top"] = (x["top"] + 1) & 7
        self.fst = st[1:]

    def fset(self, i, v):
        x, st = self.x8(), getattr(self, "fst", [])
        if i >= len(st):
            x["sticky"] |= 0x41  # (#IS: an empty register read; the cases read none)
            return
        st[i] = v
        x["reg"][(x["top"] + i) & 7] = v

    def fnum(self, v):  # a register's value as a number (fld1's, fldz's, fild's integers; an operation's result)
        import fractions
        return fractions.Fraction(v) if isinstance(v, int) else v

    def frnd(self, r):
        """The exact result r (a Fraction) rounded to double precision: (value, the exceptions PE, and C1: rounded
        up)."""
        import fractions
        if not isinstance(r, fractions.Fraction):
            return r, 0, 0
        f = float(r)
        if fractions.Fraction(f) == r:
            return fractions.Fraction(f), 0, 0
        return fractions.Fraction(f), 0x20, int(abs(fractions.Fraction(f)) > abs(r))

    def x87(self, ins, m, ops):
        """(unit fx15) the x87 instructions of the cases; False for one it does not model (the chain goes on)."""
        import fractions
        x = self.x8()
        b = bytes(ins.bytes)
        k = len(emu_prefixes(ins))
        mem = [o for o in ops if o.type == X.X86_OP_MEM]
        control = m in ("fnstsw", "fstsw", "fnstenv", "fstenv", "fninit", "frstor", "fnstcw", "fldcw", "fwait")
        sti = lambda o: int(ins.reg_name(o.reg)[3])

        def num_mem(o):  # a float memory operand's value (m32, m64)
            import struct
            raw = self.rd(self.ea(o), o.size)
            return fractions.Fraction(struct.unpack("<f" if o.size == 4 else "<d", raw.to_bytes(o.size, "little"))[0])
        if m == "fld" and mem:  # (st0 kept as its bits; FDP, the data pointer, recorded)
            self.fpush(self.rd(self.ea(ops[0]), ops[0].size))
        elif m == "fld":
            st_, i_ = getattr(self, "fst", []), sti(ops[0])
            if i_ < len(st_):
                self.fpush(st_[i_])
            else:  # (unit aud18a: an empty register read, #IS masked: IE and SF, the QNaN indefinite pushed, C1 0)
                x["sticky"] |= 0x41
                self.fpush(float("nan"))
        elif m in ("fld1", "fldz"):
            self.fpush(1 if m == "fld1" else 0)
        elif m == "fild" and ops[0].size in (4, 8):  # an integer onto the x87 stack (st0 kept as the integer)
            self.fpush(self.rd(self.ea(ops[0]), ops[0].size))
        elif m in ("fist", "fistp") and mem and ops[0].size in (4, 8):
            # (unit aud17a) st0 stored as a 32-bit integer (st0 holds fild's integer in the cases: exact, no
            # rounding), fistp a pop; a segment prefix is no base here (unit fx18: fistp's 64-bit form too)
            self.w(self.ea(ops[0]), ops[0].size, int(getattr(self, "fst", [0])[0]) & ((1 << 8 * ops[0].size) - 1))
            x["c1"] = 0
            if m == "fistp":
                self.fpop()
        elif m in ("fst", "fstp") and mem and ops[0].size == 10:  # st0's 80 bits stored, a pop
            self.w(self.ea(ops[0]), 10, getattr(self, "fst", [0])[0])
            x["c1"] = 0
            if m == "fstp":
                self.fpop()
        elif m in ("fst", "fstp") and mem and ops[0].size == 4:  # (unit fx15) st0 rounded to a single, stored
            import struct
            if not getattr(self, "fst", []):  # (unit fx17: an empty st0, #IS masked: IE and SF, the indefinite)
                x["sticky"] |= 0x41
                self.fst = [float("nan")]
            v = self.fnum(self.fst[0])
            if isinstance(v, float) and v != v:  # (unit fx17: the QNaN indefinite, a single's, no exception)
                self.w(self.ea(ops[0]), 4, 0xFFC00000)
            else:
                f = struct.unpack("<f", struct.pack("<f", float(v)))[0]
                self.w(self.ea(ops[0]), 4, int.from_bytes(struct.pack("<f", f), "little"))
                x["sticky"] |= 0x20 if fractions.Fraction(f) != v else 0
            x["c1"] = 0
            if m == "fstp":
                self.fpop()
        elif m in ("fst", "fstp") and not mem:  # fst st(i): st0 copied; fstp a pop after it
            st_, i_ = getattr(self, "fst", []), sti(ops[0])
            if st_ and i_ == len(st_) < 8:  # (unit aud18a: into the empty register past the stack: now valid, no #IS)
                st_.append(st_[0])
                x["reg"][(x["top"] + i_) & 7] = st_[0]
            elif st_ and i_ > len(st_):
                raise NotImplementedError(f"Emu: {m} {ins.op_str}: an empty register between")
            else:
                self.fset(i_, self.fst[0])
            x["c1"] = 0
            if m == "fstp":
                self.fpop()
        elif m == "fxch":
            i = sti(ops[-1]) if ops else 1
            st_ = getattr(self, "fst", [])
            if i >= len(st_):
                # (unit fx18) an empty register exchanged: #IS masked (IE and SF, C1 0), the empty register(s) loaded
                # with the QNaN indefinite first, then exchanged (the SDM's FXCH)
                if i > max(len(st_), 1):
                    raise NotImplementedError(f"Emu: {m} {ins.op_str}: an empty register between")
                x["sticky"] |= 0x41
                while len(st_) <= i:
                    st_.append(float("nan"))
                    x["reg"][(x["top"] + len(st_) - 1) & 7] = st_[-1]
                self.fst = st_
            a_, b_ = self.fst[0], self.fst[i]
            self.fset(0, b_)
            self.fset(i, a_)
            x["c1"] = 0
        elif m in ("fadd", "faddp", "fmul", "fmulp", "fsub", "fsubp", "fdiv", "fdivp") and not mem:
            if len(ops) == 2:
                d, s_ = sti(ops[0]), sti(ops[1])
            else:
                d, s_ = (sti(ops[0]), 0) if m.endswith("p") else (0, sti(ops[0]))
            a_, b_ = self.fnum(self.fst[d]), self.fnum(self.fst[s_])
            op = m.rstrip("p") if m != "fsubp" else "fsub"
            exc = 0
            if op == "fdiv" and b_ == 0:
                exc, r = (1, float("nan")) if a_ == 0 else (4, float("inf") if a_ > 0 else float("-inf"))
            elif isinstance(a_, float) or isinstance(b_, float):
                r = {"fadd": float(a_) + float(b_), "fmul": float(a_) * float(b_), "fsub": float(a_) - float(b_),
                     "fdiv": float(a_) / float(b_)}[op]
            else:
                r = {"fadd": a_ + b_, "fmul": a_ * b_, "fsub": a_ - b_, "fdiv": a_ / b_ if b_ else 0}[op]
            r, pe, up = self.frnd(r)
            x["sticky"] |= exc | pe
            x["c1"] = up
            self.fset(d, r)
            if m.endswith("p"):
                self.fpop()
        elif m in ("fcom", "fcomp", "fcompp", "fucom", "fucomp", "fucompp"):
            a_ = self.fnum(self.fst[0]) if self.fst else 0
            if mem:
                b_ = num_mem(ops[0])
            else:
                b_ = self.fnum(self.fst[sti(ops[0]) if ops else 1] if len(self.fst) > 1 else 0)
            x["cc"] = 0x100 if a_ < b_ else 0x4000 if a_ == b_ else 0
            self.fsw = x["cc"]
            x["c1"] = 0
            for _ in range(2 if m.endswith("pp") else 1 if m.endswith("p") else 0):
                self.fpop()
        elif m in ("fnstsw", "fstsw") and ops and ops[0].type == X.X86_OP_REG:
            self.r["eax"] = (self.r["eax"] & ~0xFFFF & M) | self.x87_sw()
        elif m in ("fnstsw", "fstsw") and mem:  # (unit aud18a: the status word stored to its m16 operand)
            self.w(self.ea(ops[0]), 2, self.x87_sw())
        elif m in ("fnstenv", "fstenv"):  # 28 bytes, the 32-bit protected-mode environment: CW and FIP 0 here
            a = self.ea(ops[0])
            self.w(a, 28, 0)
            self.w(a + 4, 4, self.x87_sw())  # (unit fx15: the status word, the tag word, FOP)
            self.w(a + 8, 4, self.x87_tags())
            self.w(a + 12, 4, x["fip"])  # (unit fx16: FIP, the last non-control instruction's address)
            self.w(a + 16, 4, x["fop"] << 16)
            self.w(a + 20, 4, getattr(self, "fdp", 0))
        elif m == "fninit":  # the x87 unit initialised: its stack empty, FDP 0
            self.x87_init()
        elif m == "frstor":  # 108 bytes: FDP from +20, st0 from +28 as its 80 bits (TOP 0 in the cases)
            a = self.ea(ops[0])
            self.x87_init()
            self.fdp = self.rd(a + 20, 4)
            x["reg"][0] = v = self.rd(a + 28, 10)
            self.fst = [v]
        else:
            return False
        if not control:
            x["fop"] = ((b[k] & 7) << 8) | b[k + 1]
            x["fip"] = ins.address  # (unit fx16: FIP, the SDM's FPU instruction pointer: this instruction's offset)
            if mem:
                self.fdp = self.ea(mem[0])
        return True

    def run(self, eip=BASE, limit=5000):
        """eax at the return to the sentinel, and the global cell."""
        for _ in range(limit):
            if eip == RET_SENTINEL:
                if getattr(self, "ret_fip", False):  # (unit fx16, CASE_RETFIP: the caller reads FIP after the ret)
                    return self.r["eax"], self.rd(BASE + 0xf00, 4), self.x8()["fip"]
                return self.r["eax"], self.rd(BASE + 0xf00, 4)
            if eip == DISP_RET:  # (unit aud16a) an SEH handler returned to the dispatcher (raise_de)
                eip = self.de_continue()
                if isinstance(eip, tuple):
                    return eip
                continue
            if eip < 0x10000:  # (unit aud14a: the null page, which no Win32 process maps: a fetch there faults)
                return 0xAC0E, eip
            ins = next(self.cs.disasm(bytes(self.rb(eip + i) for i in range(16)), eip))
            m, ops, nxt = ins.mnemonic, ins.operands, eip + ins.size
            if m == "jmp" and ops and ops[0].type == X.X86_OP_IMM and ops[0].imm & M == eip:
                return 0x100B, self.rd(BASE + 0xf00, 4)  # (unit aud18a: `jmp $`, an endless loop: the run's end)
            if m.startswith(("bnd ", "notrack ")):
                # (unit aud14a: MPX's bnd and CET's notrack prefixes rename a branch in capstone; a CPU without them, or
                # with them off, takes the branch as it is)
                m = m.split(" ", 1)[1]
            o16 = 0x66 in emu_prefixes(ins)  # (unit aud14a: a near branch with 0x66 is 16-bit, EIP's upper half cleared)
            if m in ("je", "jne", "jmp", "jb", "jae", "call") and o16 and ops and ops[0].type == X.X86_OP_IMM:
                if m == "call":  # (the SDM, CALL: OperandSize 16 pushes IP, 2 bytes, and EIP = tempEIP AND 0xFFFF)
                    self.r["esp"] = (self.r["esp"] - 2) & M
                    self.w(self.r["esp"], 2, nxt & 0xFFFF)
                    eip = ops[0].imm & 0xFFFF
                    continue
                taken = m == "jmp" or ((m == "je") == self.zf if m in ("je", "jne") else (m == "jb") == self.cf)
                eip = ops[0].imm & 0xFFFF if taken else nxt  # (JMP, Jcc: EIP = tempEIP AND 0xFFFF)
                continue
            if m in ("mov", "movzx"):
                self.put(ins, ops[0], self.val(ins, ops[1]))
            elif m == "lea":
                self.r[ins.reg_name(ops[0].reg)] = self.ea(ops[1])
            elif m == "push" and ins.prefix[2] == 0x66:  # (unit fx6: a 16-bit push moves esp by 2)
                self.r["esp"] = (self.r["esp"] - 2) & M
                self.w(self.r["esp"], 2, self.val(ins, ops[0]) & 0xFFFF)
            elif m == "push":
                self.push(self.val(ins, ops[0]))
            elif m == "pop":
                self.put(ins, ops[0], self.pop())
            elif m in ("add", "sub", "xor", "or", "and", "shl", "shr", "test", "cmp"):
                a, b = self.val(ins, ops[0]), self.val(ins, ops[1])
                w = 8 * ops[0].size
                a, b = a & ((1 << w) - 1), b & ((1 << w) - 1)
                r = {"add": a + b, "sub": a - b, "cmp": a - b, "xor": a ^ b, "or": a | b, "and": a & b, "test": a & b,
                     "shl": a << (b & 31), "shr": a >> (b & 31)}[m]
                if m in ("shl", "shr"):
                    if b & 31:  # (a count of 0 leaves the flags)
                        self.cf = bool((a >> (w - (b & 31))) & 1) if m == "shl" else bool((a >> ((b & 31) - 1)) & 1)
                        self.zf = r & ((1 << w) - 1) == 0
                else:
                    self.cf = bool(r >> w) if m == "add" else a < b if m in ("sub", "cmp") else False
                    self.zf = r & ((1 << w) - 1) == 0
                if m not in ("test", "cmp"):
                    self.put(ins, ops[0], r & ((1 << w) - 1))
            elif m in ("inc", "dec"):
                r = (self.val(ins, ops[0]) + (1 if m == "inc" else -1)) & M
                self.zf = r == 0
                self.put(ins, ops[0], r)
            elif m == "div" and ops[0].type == X.X86_OP_REG and ops[0].size == 4:
                n, d = (self.r["edx"] << 32) | self.r["eax"], self.val(ins, ops[0])
                if d == 0 or n // d > M:  # (unit aud16a: #DE, the SDM's DIV; dispatched to the SEH chain)
                    nxt = self.raise_de(eip)
                    if isinstance(nxt, tuple):
                        return nxt
                else:
                    self.r["eax"], self.r["edx"] = (n // d) & M, n % d
            elif m == "xchg" and ops[0].type == X.X86_OP_REG and ops[1].type == X.X86_OP_REG:
                a, b = self.val(ins, ops[0]), self.val(ins, ops[1])
                self.put(ins, ops[0], b)
                self.put(ins, ops[1], a)
            elif m == "bt":
                self.cf = bool((self.val(ins, ops[0]) >> (self.val(ins, ops[1]) & 31)) & 1)
            elif m in ("sete", "setne"):
                self.put(ins, ops[0], int((m == "sete") == self.zf))
            elif m == "jmp" and ops[0].type != X.X86_OP_IMM:
                # (unit aud14a: through a register or memory, a table's cell; `jmp word ptr [...]` reads 2 bytes, the
                # 16-bit target zero-extended, the SDM's EIP = tempEIP AND 0xFFFF)
                nxt = self.val(ins, ops[0])
            elif m in ("je", "jne", "jmp"):
                if m == "jmp" or (m == "je") == self.zf:
                    nxt = ops[0].imm
            elif m in ("jb", "jae"):
                if (m == "jb") == self.cf:
                    nxt = ops[0].imm
            elif m in ("ja", "jbe"):  # (unit aud14a: a table's guard)
                if (m == "ja") == (not self.cf and not self.zf):
                    nxt = ops[0].imm
            elif m in ("call", "bnd call", "notrack call"):  # (unit aud9a: a prefix renames it in capstone)
                # (unit aud17a: a call through a register or memory, its target read before the push)
                t = ops[0].imm if ops[0].type == X.X86_OP_IMM else self.val(ins, ops[0])
                self.push(nxt)
                nxt = t
            elif m in ("ret", "repz ret", "bnd ret"):  # (unit aud9a: `rep ret`, `bnd ret`: a ret, renamed)
                nxt = self.pop()
                if ops:
                    self.r["esp"] = (self.r["esp"] + ops[0].imm) & M
            elif m in ("retf", "iretd"):
                # (unit aud15a) a far return to the same privilege level (the SDM, RET: EIP, then CS from a dword, its
                # low 16 bits; IRET: EIP, CS, EFLAGS): to the code segment it runs in, EMU_CS, the same flat segment;
                # any other selector is a #GP here (the execution ends, the same on both sides)
                nxt, sel = self.pop(), self.pop() & 0xFFFF
                if m == "iretd":
                    fl = self.pop()
                    self.zf, self.cf = bool(fl & 0x40), bool(fl & 1)
                if sel != EMU_CS:
                    return 0x6B0D, eip
                if ops:
                    self.r["esp"] = (self.r["esp"] + ops[0].imm) & M
            elif m == "xbegin":
                # (unit aud15a) RTM on a CPU that forces every transaction to abort (Intel's TSX_CTRL.RTM_DISABLE, the
                # microcode's TAA mitigation): XBEGIN aborts at once, EAX the abort status (0: no bit set) and the
                # fallback address the next instruction (the SDM, XBEGIN; RTM abort processing)
                self.r["eax"] = 0
                nxt = ops[0].imm
            elif m == "jecxz":  # (unit aud15a) on ecx, no flag
                if self.r["ecx"] == 0:
                    nxt = ops[0].imm
            elif m == "loop":  # (unit aud15a) ecx counted down, taken while it is not 0; no flag
                self.r["ecx"] = (self.r["ecx"] - 1) & M
                if self.r["ecx"]:
                    nxt = ops[0].imm
            elif m == "ljmp":  # (unit aud15a) a far jump, to EMU_CS's flat segment (any other selector: #GP here)
                if ops[0].imm != EMU_CS:
                    return 0x6B0D, eip
                nxt = ops[1].imm
            elif m == "rep stosd":
                while self.r["ecx"]:
                    self.w(self.r["edi"], 4, self.r["eax"])
                    self.r["edi"], self.r["ecx"] = (self.r["edi"] + 4) & M, self.r["ecx"] - 1
            elif m == "rep movsd":
                while self.r["ecx"]:
                    self.w(self.r["edi"], 4, self.rd(self.r["esi"], 4))
                    self.r["esi"], self.r["edi"] = (self.r["esi"] + 4) & M, (self.r["edi"] + 4) & M
                    self.r["ecx"] -= 1
            # (unit aud6a's cases)
            elif m == "mul" and ops[0].size == 4:  # edx:eax = eax * r/m32; CF (and OF) = the high half is not 0
                p = self.r["eax"] * self.val(ins, ops[0])
                self.r["eax"], self.r["edx"] = p & M, p >> 32
                self.cf = bool(p >> 32)
            elif m == "neg":
                r = (-self.val(ins, ops[0])) & M
                self.cf, self.zf = r != 0, r == 0
                self.put(ins, ops[0], r)
            elif m == "repne scasb":  # scan [edi] for al while ecx is not 0
                while self.r["ecx"]:
                    b = self.rb(self.r["edi"])
                    self.r["edi"], self.r["ecx"] = (self.r["edi"] + 1) & M, (self.r["ecx"] - 1) & M
                    self.zf = b == self.r["eax"] & 0xFF
                    if self.zf:
                        break
            elif m == "fnsave":  # 108 bytes: the environment (28, as 0 here) and st0..st7 as 80-bit reals
                a = self.ea(ops[0])
                self.w(a, 108, 0)
                self.w(a + 20, 4, getattr(self, "fdp", 0))  # (unit aud7a: but the data pointer, FDP, at +20)
                x = self.x8()
                self.w(a + 12, 4, x["fip"])  # (unit fx16: FIP at +12)
                for i in range(8):  # (unit fx15: every register in ST order, an empty one's stale value too)
                    self.w(a + 28 + 10 * i, 10, self.enc80(x["reg"][(x["top"] + i) & 7]))
                self.x87_init()
            elif m == "fxsave":  # 512 bytes (16-byte aligned): the control and status words as 0 here, st0 at +32
                a = self.ea(ops[0])
                if a % 16:
                    return 0x6B0D, 0  # (#GP: the execution ends there, the same on both sides)
                self.w(a, 464, 0)  # (unit aud9a: bytes 464..511 are not written, the SDM's "available to software")
                st = getattr(self, "fst", [])
                if st and isinstance(st[0], int) and st[0] > 0:
                    n = st[0]
                    self.w(a + 32, 8, n << (64 - n.bit_length()))
                    self.w(a + 40, 2, 16383 + n.bit_length() - 1)
                self.x87_init()
            elif m == "leave":
                self.r["esp"] = self.r["ebp"]
                self.r["ebp"] = self.pop()
            # (unit fx5's cases; the direction flag: stosd and scasd step down when it is set)
            elif m == "nop":
                pass
            elif m in ("std", "cld"):
                self.df = m == "std"
            elif m in ("stosd", "stosb") and ins.prefix[3] == 0x67:  # (unit aud9a: a 16-bit address, es:[di], di stepped)
                n = 4 if m == "stosd" else 1
                self.w(self.r["edi"] & 0xFFFF, n, self.r["eax"])
                di = (self.r["edi"] + (-n if getattr(self, "df", False) else n)) & 0xFFFF
                self.r["edi"] = (self.r["edi"] & ~0xFFFF & M) | di
            elif m in ("stosd", "scasd"):
                if m == "stosd":
                    self.w(self.r["edi"], 4, self.r["eax"])
                else:
                    b = self.rd(self.r["edi"], 4)
                    self.zf, self.cf = self.r["eax"] == b, self.r["eax"] < b
                self.r["edi"] = (self.r["edi"] + (-4 if getattr(self, "df", False) else 4)) & M
            elif m == "bts" and ops[0].type == X.X86_OP_MEM:  # a bit string: a register's offset reaches any byte
                a = self.ea(ops[0])
                if ops[1].type == X.X86_OP_REG:
                    o = self.val(ins, ops[1])
                    o = o - (1 << 32) if o >> 31 else o
                    a, bit = (a + (o >> 3)) & M, o & 7
                    b = self.rb(a)
                    self.cf = bool((b >> bit) & 1)
                    self.w(a, 1, b | (1 << bit))
                else:
                    v, bit = self.rd(a, 4), ops[1].imm & 31
                    self.cf = bool((v >> bit) & 1)
                    self.w(a, 4, v | (1 << bit))
            elif m == "lodsb":
                self.r["eax"] = (self.r["eax"] & ~0xFF & M) | self.rb(self.r["esi"])
                self.r["esi"] = (self.r["esi"] + (-1 if getattr(self, "df", False) else 1)) & M
            elif m == "lodsd":  # (unit fx9; a segment prefix is no base here: every segment has base 0)
                self.r["eax"] = self.rd(self.r["esi"], 4)
                self.r["esi"] = (self.r["esi"] + (-4 if getattr(self, "df", False) else 4)) & M
            elif m == "xlatb":
                self.r["eax"] = (self.r["eax"] & ~0xFF & M) | self.rb(self.r["ebx"] + (self.r["eax"] & 0xFF))
            elif m == "lahf":  # ah = SF ZF 0 AF 0 PF 1 CF (only ZF and CF kept here, the rest 0)
                self.r["eax"] = (self.r["eax"] & ~0xFF00 & M) | ((0x40 * self.zf | 2 | self.cf) << 8)
            elif m == "sahf":
                ah = (self.r["eax"] >> 8) & 0xFF
                self.zf, self.cf = bool(ah & 0x40), bool(ah & 1)
            elif m == "cwd":  # dx = ax's sign, edx's high half kept
                self.r["edx"] = (self.r["edx"] & ~0xFFFF & M) | (0xFFFF if self.r["eax"] & 0x8000 else 0)
            elif m == "mul" and ops[0].size == 1:  # ax = al * r/m8; edx kept
                p8 = (self.r["eax"] & 0xFF) * self.val(ins, ops[0])
                self.r["eax"] = (self.r["eax"] & ~0xFFFF & M) | (p8 & 0xFFFF)
                self.cf = bool(p8 >> 8)
            elif m in ("rol", "ror") and ops[1].type == X.X86_OP_IMM and ops[0].size == 4:
                v, c = self.val(ins, ops[0]), ops[1].imm & 31
                v = ((v << c) | (v >> (32 - c))) & M if m == "rol" else ((v >> c) | (v << (32 - c))) & M
                if c:
                    self.cf = bool(v & 1) if m == "rol" else bool(v >> 31)
                self.put(ins, ops[0], v)
            elif m == "cmpxchg" and ops[0].type == X.X86_OP_REG and ops[0].size == 4:
                a, b = self.r["eax"], self.val(ins, ops[0])
                self.zf, self.cf = a == b, a < b
                if self.zf:
                    self.put(ins, ops[0], self.val(ins, ops[1]))
                else:
                    self.r["eax"] = b
            elif m == "enter" and ops[1].imm == 0:  # push ebp; mov ebp, esp; sub esp, n
                self.push(self.r["ebp"])
                self.r["ebp"] = self.r["esp"]
                self.r["esp"] = (self.r["esp"] - ops[0].imm) & M
            elif m == "movd" and ops[0].type == X.X86_OP_REG and ins.reg_name(ops[0].reg).startswith("xmm"):
                self.xmm = dict(getattr(self, "xmm", {}), **{ins.reg_name(ops[0].reg): self.val(ins, ops[1])})
            elif m == "movd" and ops[1].type == X.X86_OP_REG and ins.reg_name(ops[1].reg).startswith("xmm"):
                self.put(ins, ops[0], getattr(self, "xmm", {}).get(ins.reg_name(ops[1].reg), 0) & M)
            elif m == "pcmpeqd" and ops[0].reg == ops[1].reg:  # a register with itself: every bit set
                self.xmm = dict(getattr(self, "xmm", {}), **{ins.reg_name(ops[0].reg): (1 << 128) - 1})
            elif m == "maskmovdqu":  # the bytes of ops[0] whose mask byte (ops[1]) has its top bit set, stored at [edi]
                x = getattr(self, "xmm", {})
                v, k = x.get(ins.reg_name(ops[0].reg), 0), x.get(ins.reg_name(ops[1].reg), 0)
                for i in range(16):
                    if (k >> (8 * i + 7)) & 1:
                        self.w(self.r["edi"] + i, 1, v >> (8 * i))
            # (unit aud7a's, aud17a's and fx6's x87 instructions; unit fx15: the x87 unit as the SDM has it, Emu.x87)
            elif m.startswith("f") and self.x87(ins, m, ops):
                pass
            elif m == "int" and ops[0].imm == 0x2E:  # the kernel: here a NtGetContextThread, esp at [ecx + 0xc4]
                self.w(self.r["ecx"] + 0xC4, 4, self.r["esp"])
            elif m == "stosb":  # al at [edi], edi up (DF clear)
                self.w(self.r["edi"], 1, self.r["eax"])
                self.r["edi"] = (self.r["edi"] + 1) & M
            elif m in ("lfs", "lgs", "lss", "les", "lds"):  # (unit aud9a: a far pointer; the selector's segment
                # not kept: every segment here has base 0, the flat selector's, which the cases load)
                self.put(ins, ops[0], self.rd(self.ea(ops[1]), 4))
            elif m == "fxrstor":  # 512 bytes (16-byte aligned): xmm0..xmm7 from +160 (the rest of the state not kept)
                a = self.ea(ops[0])
                if a % 16:
                    return 0x6B0D, 0  # (#GP: the execution ends there, the same on both sides)
                self.xmm = dict(getattr(self, "xmm", {}), **{f"xmm{i}": self.rd(a + 160 + 16 * i, 16) for i in range(8)})
            else:
                raise NotImplementedError(f"Emu: {m} {ins.op_str} at {eip:#x}")
            eip = nxt
        raise RuntimeError("Emu: no return")


# ---------------------------------------------------------------- images and dfequiv's verdict
# (unit aud16a) callees the synthetic image places in a writable data section (.data, SynthImageJT's writable range;
# not marked executable), as code there runs in both real images: neither is marked NX_COMPAT, so under Windows' default
# DEP setting (OptIn) .data executes
DATA_CALLEES = {"K32D", "K32D0"}


def image(text, callees):
    names = sorted(callees)
    targets = {k: SLOTS[i] for i, k in enumerate(names)}
    chunks = {targets[k]: D.synth_asm(callees[k], at=targets[k], targets=targets) for k in names}
    assert all(len(c) <= 0x100 for c in chunks.values())
    chunks[TABLE] = bytes(range(256))
    code = D.synth_asm(text, targets=targets)
    assert len(code) <= 0x800
    data = [targets[k] for k in names if k in DATA_CALLEES]  # (unit aud16a: a callee in a writable section)
    img = (D.SynthImageJT(BASE, code, chunks, writable=(BASE + min(data), BASE + max(data) + 0x100)) if data
           else D.SynthImageN(BASE, code, chunks))
    sizes = {BASE + at: len(c) for at, c in chunks.items()}
    sizes[BASE] = len(code)
    D.SIZE_OF[id(img)] = sizes.get
    KEEP.append(img)
    return img, len(code)


def prove(o, s, callees, nocap):
    """(PROVEN, why) for the pair, index pairing, with the rule on or off."""
    saved = D.NOCAP[0], D.BISIM[0], list(D.IMAGES)
    D.NOCAP[0], D.BISIM[0] = nocap, False
    (io, no), (is_, ns) = image(o, callees), image(s, callees)
    D.IMAGES[:] = [io, is_]
    D.clear_image_caches()  # (every cache keyed by id(image): a case's image may take a dead one's id)
    D._IN_IMAGE.clear()
    try:
        fo = D.Func(io, BASE, no, "orig", jtab=True)
        fs = D.Func(is_, BASE, ns, "ours", jtab=True)
        D.prove_pair(types.SimpleNamespace(callees=D.SynthCallees()), fo, fs, BASE, BASE)
        return True, ""
    except D.Unproven as e:
        return False, str(e)
    finally:
        D.NOCAP[0], D.BISIM[0] = saved[0], saved[1]
        D.IMAGES[:] = saved[2]
        D._IN_IMAGE.clear()


def concrete(o, s, callees, esp0s=range(0x1fffc0, 0x1fffd0, 4), fs0=None, mem0=None, x87n=0, ret_fip=False):
    """The first entry esp (of a few alignments; CASE_ESP0's for some cases) at which the two sides' (eax, global)
    differ, or None. x87n: registers valid at the entry (unit fx15, CASE_X87). ret_fip: FIP at the return too (unit
    fx16, CASE_RETFIP: the caller's fnstenv after the ret)."""
    io, _ = image(o, callees)
    is_, _ = image(s, callees)

    def emu(img, esp0):
        e = Emu(img, esp0, [0x1234, 0x5678], fs0, mem0)
        e.ret_fip = ret_fip
        for _ in range(x87n):
            e.fpush(1)
        return e
    for esp0 in esp0s:
        ro, rs = emu(io, esp0).run(), emu(is_, esp0).run()
        if ro != rs:
            return esp0, ro, rs
    return None


# ---------------------------------------------------------------- the cases
PRO, END = "sub esp, 0x20", "mov eax, edx; add esp, 0x20; ret"
L0 = "db c7 44 24 10 00 00 00 00"  # mov dword [esp+0x10], 0: L = 0
G = "mov eax, [0x700f00]"  # the pointer, loaded from a global after the call
SW_O = "mov ecx, [esp+0x24]; mov [esp+0x10], ecx; mov edx, [eax]"  # L = arg0, then *p
SW_S = "mov ecx, [esp+0x24]; mov edx, [eax]; mov [esp+0x10], ecx"  # *p, then L = arg0


def pair(body, pre=L0, sw=(SW_O, SW_S)):
    return f"{PRO}; {pre}; {body}; {sw[0]}; {END}", f"{PRO}; {pre}; {body}; {sw[1]}; {END}"


def ebp_frame(head, call, sw_o, sw_s, tail="mov eax, edx; mov esp, ebp; pop ebp; ret"):
    return tuple(f"push ebp; mov ebp, esp; {head}; {call}; {G}; mov ecx, [ebp+8]; {sw}; {tail}" for sw in (sw_o, sw_s))


K1 = "mov eax, [esp+4]; mov [0x700f00], eax; xor eax, eax; ret"  # keeps its argument in the global
KE = "mov [0x700f00], ebp; xor eax, eax; ret"  # keeps ebp in the global
KE0 = "xor eax, eax; ret"
P = ebp_frame("sub esp, 0x20; db c7 45 f0 00 00 00 00", "call KE",
              "mov [ebp-0x10], ecx; mov edx, [eax-0x10]", "mov edx, [eax-0x10]; mov [ebp-0x10], ecx")
PA = ebp_frame("db 83 e4 f0; sub esp, 0x20; db c7 44 24 10 00 00 00 00; xor eax, eax", "call KE",
               "mov [esp+0x10], ecx; mov edx, [eax-0x10]", "mov edx, [eax-0x10]; mov [esp+0x10], ecx")
LAUNDER = ("lea edx, [esp+0x10]; db 0f b6 c2; db 0f b6 80 00 0e 70 00; "  # movzx eax, dl; movzx eax, byte [eax+T]
           "db 0f b6 ce; db 0f b6 89 00 0e 70 00; db c1 e1 08; db 09 c8; "  # byte 1 (dh), shl ecx, 8; or eax, ecx
           "mov ecx, edx; db c1 e9 10; db 0f b6 c9; db 0f b6 89 00 0e 70 00; db c1 e1 10; db 09 c8; "  # byte 2
           "mov ecx, edx; db c1 e9 18; db 0f b6 89 00 0e 70 00; db c1 e1 18; db 09 c8")  # byte 3
LAUNDER0 = LAUNDER.replace("lea edx, [esp+0x10]", "mov edx, [0x700f00]")  # a global's value laundered
KX = ("lea eax, [esp+4]; push eax; call KW; add esp, 4; mov edx, [esp+4]; mov ecx, [esp+8]; mov [edx], ecx; "
      "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KW = "mov eax, [esp+4]; db c7 00 00 0f 70 00; xor eax, eax; ret"  # *(int *)arg = 0x700f00
KX_REP = ("push edi; lea edi, [esp+8]; mov eax, 0x700f00; mov ecx, 1; db f3 ab; pop edi; mov edx, [esp+4]; "
          "mov ecx, [esp+8]; mov [edx], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KX0 = "mov edx, [esp+4]; mov ecx, [esp+8]; mov [edx], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
I_BODY = f"lea edx, [esp+0x10]; lea ecx, [esp+0x14]; push edx; push ecx; call KX; add esp, 8; {G}"
KS = "mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; ret"
IP_BODY = f"lea edx, [esp+0x10]; push edx; push edx; db 8d 3c 24; mov eax, 0x700f00; mov ecx, 1; db f3 ab; call KS; add esp, 8; {G}"
IP0_BODY = f"lea edx, [esp+0x10]; lea ecx, [esp+0x14]; push edx; push ecx; call KS; add esp, 8; {G}"
E2_BODY = f"lea edx, [esp+0x10]; push edx; call KP; add esp, 4; {G}"
KJ = ("mov eax, [esp+8]; test eax, eax; je LJ; db 6a 00; LJ:; mov ecx, [esp+4]; mov [0x700f00], ecx; "
      "test eax, eax; je LR; add esp, 4; ret; LR:; ret")
KJ0 = "mov eax, [esp+8]; test eax, eax; je LJ; db 6a 00; db 83 c4 04; LJ:; mov ecx, [esp+8]; mov [0x700f00], ecx; ret"
E1_BODY = f"lea edx, [esp+0x10]; xor ecx, ecx; push ecx; push edx; call KJ; add esp, 8; {G}"
K0P = "mov eax, [esp+4]; push eax; pop eax; xor eax, eax; ret"  # a copy in its own frame, dead after its ret
S1_BODY = "lea edx, [esp+0x10]; push edx; call K0P; add esp, 4; {alloc}; mov eax, [esp+4]; {free}"
K21 = "{alloc}; mov eax, [esp]; mov [0x700f00], eax; add esp, 8; xor eax, eax; ret"
S2_BODY = f"lea edx, [esp+0x10]; push edx; call K0P; add esp, 4; xor edx, edx; call K21; {G}"
X_BODY = f"lea eax, [esp+0x18]; mov [esp+0x10], eax; push eax; call KC; add esp, 4; {G}"
X_PRE = "db c7 44 24 18 00 00 00 00"  # L2 = 0 (L holds &L2)
X_SW = ("mov ecx, [esp+0x24]; mov [esp+0x18], ecx; mov edx, [eax]", "mov ecx, [esp+0x24]; mov edx, [eax]; mov [esp+0x18], ecx")
KC = "mov eax, [esp+4]; mov ecx, [eax-8]; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # reads L via &L2 - 8
KC0 = "mov eax, [esp+4]; mov ecx, [eax]; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # reads L2

# the address rebuilt bit by bit from branches on it (eax: built from constants only)
REBUILD = ("xor eax, eax; mov ecx, 32; LP:; db d1 e0; db f7 c2 00 00 00 80; je SK; db 83 c8 01; SK:; "  # shl eax, 1;
           "db d1 e2; db 49; jne LP")  # test edx, 0x80000000; or eax, 1; shl edx, 1; dec ecx
KB = f"mov edx, [esp+4]; {REBUILD}; mov [0x700f00], eax; xor eax, eax; xor edx, edx; ret"
KT = "mov eax, [esp+4]; mov [esp+8], eax; xor eax, eax; ret"  # arg0 copied into its arg1 cell
T_BODY = "lea edx, [esp+0x10]; xor ecx, ecx; push ecx; push edx; call KT; mov eax, [esp+4]; add esp, 8"

# a callee whose entry block is a loop (unit dfs1): `LP: mov [ecx], ecx; add ecx, 4; sub edx, 1; jne LP`, given
# &L - 4 and a count of 2, stores &L - 4 and &L; nc_argptr took in(0, ecx) as the entry value on every iteration,
# so only [&L - 4] was a write into the caller's object, and L, holding &L, was clean; its control keeps ecx
KL = "LP:; mov [ecx], ecx; db 83 c1 04; db 83 ea 01; jne LP; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KL0 = "LP:; db 83 ea 01; jne LP; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KL_BODY = f"lea ecx, [esp+0xc]; mov edx, 2; call KL; mov eax, [esp+0x10]; mov [0x700f00], eax; {G}"
# ARGREADS (unit dfs1): a callee's load through its argument's pointer reads the caller's cell, clean when that is;
# each counterexample stores &L in the global through such a read, which one of the checks must refuse
KR = "mov eax, [esp+4]; mov ecx, [eax]; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # *g = *arg0
R1_BODY = f"lea edx, [esp+0x10]; mov [esp+0x14], edx; lea eax, [esp+0x14]; push eax; call KR; add esp, 4; {G}"
KRW = ("mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], eax; mov edx, [ecx]; mov [0x700f00], edx; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # *arg0 = arg0, then *g = *arg1
R2_BODY = f"lea edx, [esp+0x10]; push edx; push edx; call KRW; add esp, 8; {G}"
KO = ("mov eax, [esp+0xc]; mov [esp+8], eax; mov ecx, [esp+4]; mov edx, [ecx]; mov [0x700f00], edx; "
      "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # its arg1 = arg2, then *g = *arg0 (arg0 = &arg1)
R3_BODY = f"lea edx, [esp+0x10]; push edx; db 6a 00; db 8d 04 24; push eax; call KO; add esp, 12; {G}"  # lea eax, [esp]
KBL = ("mov eax, [esp+8]; push eax; mov ecx, [esp+8]; mov edx, [ecx]; mov [0x700f00], edx; pop eax; "
      "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # pushes arg1, then *g = *arg0 (arg0: the cell of that push)
R4_BODY = f"lea edx, [esp+0x10]; push edx; db 8d 44 24 f4; push eax; call KBL; add esp, 8; {G}"  # lea eax, [esp-0xc]
KN = ("mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], eax; push ecx; call KR; add esp, 4; "
      "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # *arg0 = arg0, then KR(arg1)
KN0 = "mov ecx, [esp+8]; push ecx; call KR; add esp, 4; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KTW = "mov eax, [esp+4]; mov [eax], eax; jmp KR3"  # *arg0 = arg0, then a tail jump to KR3 (ecx: still the caller's)
KR3 = "mov edx, [ecx]; mov [0x700f00], edx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"  # *g = *ecx
R6_BODY = f"lea ecx, [esp+0x10]; push ecx; call KTW; add esp, 4; {G}"
KT0 = "mov eax, [esp+4]; jmp KR2"
KR2 = "mov eax, [esp+8]; mov ecx, [eax]; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # *g = *arg1
R0_BODY = f"db c7 44 24 14 00 00 00 00; lea eax, [esp+0x14]; lea edx, [esp+0x10]; push eax; push edx; call {{k}}; add esp, 8; {G}"

# unit aud4a (the audit of worker/dfs1): a callee's write through an argument's pointer is recorded in its writes
# only, so its own tc misses it where that pointer reaches its own view of the frame, [esp0 + 4 ...): ecx = &L,
# edx = the caller's outgoing argument cell (the callee's [esp+4]) or M = [esp+0x14] (the callee's [esp+0x18])
W_BODY = f"lea ecx, [esp+0x10]; db 6a 00; mov edx, esp; call {{k}}; add esp, 4; {G}"  # push 0; edx = &(that cell)
KPW = "mov [edx], ecx; mov eax, [esp+4]; mov [0x700f00], eax; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KPW0 = "mov [edx], ecx; mov eax, [esp+4]; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
WR_BODY = "lea ecx, [esp+0x10]; db 6a 00; mov edx, esp; call {k}; add esp, 4"  # the copy returned in eax
KPR = "mov [edx], ecx; mov eax, [esp+4]; xor ecx, ecx; xor edx, edx; ret"
KPR0 = "mov [edx], ecx; mov eax, 0x700f00; xor ecx, ecx; xor edx, edx; ret"
WL_BODY = f"lea ecx, [esp+0x10]; lea edx, [esp+0x14]; call {{k}}; {G}"
KPL = "mov [edx], ecx; mov eax, [esp+0x18]; mov [0x700f00], eax; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KS2 = "mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; ret"  # *arg0 = arg1
KWN = ("push ecx; push edx; call KS2; add esp, 8; mov eax, [esp+0x18]; mov [0x700f00], eax; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # KS2(&M, &L), then M read back through esp
KWR = ("mov [edx], ecx; lea eax, [esp+0x18]; push eax; call KR; add esp, 4; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # M = &L through edx, then KR(its own view of M)
# aud3's I fix (ESCAPE_ARGS True in a callee's analysis) bypassed by Func.pre_args: Exec.version's arg_cell(a, pre=True)
# ignores ESCAPE_ARGS, so in a callee block before an instruction taking an argument's address (LATE) a store through
# a pointer the caller gave to the callee's own argument cell is not in the reload's version: ver0, the entry value
Q_BODY = f"lea eax, [esp+0x14]; push eax; mov edx, esp; lea ecx, [esp+0x14]; call {{k}}; add esp, 4; {G}"  # &M, &(it), &L
LATE = "jmp X; X:; lea eax, [esp+4]; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KQ = f"db c7 02 00 0f 70 00; mov eax, [esp+4]; mov [eax], ecx; {LATE}"  # *edx = &g; *(arg0 reloaded) = &L
KQ0 = f"mov eax, [esp+4]; mov [eax], ecx; {LATE}"
KQC = "mov eax, [esp+4]; db c7 00 00 0f 70 00; xor eax, eax; ret"  # *arg0 = &g
KQ2 = f"push ecx; push edx; call KQC; add esp, 4; pop ecx; mov eax, [esp+4]; mov [eax], ecx; {LATE}"
KQ3 = "db c7 02 00 0f 70 00; mov eax, [esp+4]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
# unit nc2: the same overwrite by a rep stos through edi = edx (no store in allstores: only the barrier records it)
KQR = (f"push edi; push ecx; mov edi, edx; mov eax, 0x700f00; mov ecx, 1; db f3 ab; pop ecx; pop edi; "
       f"mov eax, [esp+4]; mov [eax], ecx; {LATE}")
# unit nc2: neighbours of W. The caller's pointer below its esp, into the callee's own frame (KBW's uninitialised
# local); after the write into its own argument cell, a callee given nothing tainted reads it (KWA -> KA, its [esp+8]);
# a tail-called target reads it (KWT -> KA2); a rep movs copies it out (KWM); an indexed load reads it (KWI: the index
# a clean load of the table's byte 0)
KBW = ("sub esp, 0x10; mov [edx], ecx; mov eax, [esp+4]; mov [0x700f00], eax; add esp, 0x10; xor eax, eax; "
       "xor ecx, ecx; xor edx, edx; ret")
WB_BODY = f"lea ecx, [esp+0x10]; db 8d 54 24 f0; call KBW; {G}"  # lea edx, [esp-0x10]
KWA = "mov [edx], ecx; xor ecx, ecx; xor edx, edx; call {k}; xor eax, eax; ret"
KA = "mov eax, [esp+8]; mov [0x700f00], eax; xor eax, eax; ret"  # *g = its second argument cell
KA0 = "xor eax, eax; ret"
KWT = "mov [edx], ecx; xor ecx, ecx; xor edx, edx; jmp {k}"
KA2 = "mov eax, [esp+4]; mov [0x700f00], eax; xor eax, eax; ret"  # *g = its first argument cell
KWM = ("mov [edx], ecx; push esi; push edi; lea esi, [esp+0xc]; mov edi, 0x700f00; mov ecx, 1; db f3 a5; pop edi; "
       "pop esi; xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # rep movsd: *g = its first argument cell
KWM2 = KWM.replace("mov ecx, 1", "db 0f b6 0d 01 0e 70 00")  # the count a clean load (movzx ecx, byte [T + 1]: 1)
KWI = ("mov [edx], ecx; db 0f b6 05 00 0e 70 00; db 8b 44 84 04; mov [0x700f00], eax; xor eax, eax; xor ecx, ecx; "
       "xor edx, edx; ret")  # movzx eax, byte [T] (0, a clean load); mov eax, [esp + 4 * eax + 4]
# unit nc2: deep from the caller: an aligned frame stores &L into its own incoming argument cell (the entry region,
# [ebp+8]), which a callee's view reaches at an offset that depends on the alignment (KD's [esp+0x30], at one entry
# esp of four); the callee's tc names the aligned region's cells only. Control: the cell not written.
D_HEAD = ("push ebp; mov ebp, esp; db 83 e4 f0; sub esp, 0x20; db c7 44 24 10 00 00 00 00; lea eax, [esp+0x10]; "
          "{st}lea ecx, [esp+0x14]; call KD; mov eax, [0x700f00]; mov ecx, [ebp+0xc]")
D_SW = ("mov [esp+0x10], ecx; mov edx, [eax]", "mov edx, [eax]; mov [esp+0x10], ecx")
KD = "mov eax, [esp+0x30]; mov [0x700f00], eax; xor eax, eax; xor ecx, ecx; ret"


def aligned_pair(st):
    return tuple(f"{D_HEAD.format(st=st)}; {sw}; mov eax, edx; mov esp, ebp; pop ebp; ret" for sw in D_SW)


# unit wb1: an aligned frame hands KS2 a pointer into its entry frame below the esp the `and` started from (ebp - 0x24,
# at one entry esp of four its local [esp+8]) and &L; KS2 stores &L there, and the frame reads [esp+8] back as the
# pointer. nc_write_target_ok took any entry-region cell while esp is aligned; now only one at or above that esp.
D2_HEAD = ("push ebp; mov ebp, esp; db 83 e4 f0; sub esp, 0x20; db c7 44 24 08 00 00 00 00; "
           "db c7 44 24 10 00 00 00 00; lea ecx, [esp+0x10]; lea edx, [ebp-{o}]; push ecx; push edx; call KS2; "
           "add esp, 8; mov eax, [esp+8]; mov ecx, [ebp+0xc]")


def aligned_pair2(o):
    return tuple(f"{D2_HEAD.format(o=o)}; {sw}; mov eax, edx; mov esp, ebp; pop ebp; ret" for sw in D_SW)


# ARGREADS: the same callee twice, the cell clean at the first call and holding &L at the second (the summary cache)
TW_BODY = ("db c7 44 24 14 00 00 00 00; lea eax, [esp+0x14]; push eax; call KR; add esp, 4; lea edx, [esp+0x10]; "
           "mov [esp+{m}], edx; lea eax, [esp+0x14]; push eax; call KR; add esp, 4; " + G)
KRN = "mov eax, [esp+4]; mov ecx, [eax-8]; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # *g = arg0[-2]
NG_BODY = f"lea edx, [esp+0x10]; mov [esp+0x14], edx; lea eax, [esp+0x1c]; push eax; call KRN; add esp, 4; {G}"
KRP = "mov eax, [esp+4]; mov ecx, [eax+0x14]; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # past the frame
PF_BODY = f"lea edx, [esp+0x10]; mov [esp+0x28], edx; lea eax, [esp+0x14]; push eax; call KRP; add esp, 4; {G}"
RN_BODY = f"lea edx, [esp+0x10]; mov [esp+0x14], edx; lea eax, [esp+0x14]; push eax; push eax; call KN0; add esp, 8; {G}"
KRS = "mov eax, [esp+4]; mov ecx, [eax]; db c1 e9 08; mov [0x700f00], ecx; xor eax, eax; xor ecx, ecx; ret"  # shr 8
RS_BODY = (f"lea edx, [esp+0x10]; mov [esp+0x18], edx; db c7 44 24 14 00 00 00 00; lea eax, [esp+0x17]; push eax; "
           f"call KRS; add esp, 4; {G}")  # [&N - 1] >> 8 is &L (its top byte 0)
KTJ = "mov ecx, [esp+4]; jmp KR3"  # ecx changed to arg0 before the tail jump
RT_BODY = (f"lea edx, [esp+0x10]; mov [esp+0x14], edx; db c7 44 24 18 00 00 00 00; lea eax, [esp+0x14]; "
           f"lea ecx, [esp+0x18]; push eax; call KTJ; add esp, 4; {G}")
KFB = ("mov eax, [esp+4]; mov eax, [eax]; xor eax, eax; sub esp, 4; db c7 04 24 00 00 00 00; lea eax, [esp]; "
       "push eax; call KR; add esp, 8; xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # *arg0 read; KR(&own local)
FB_BODY = f"lea edx, [esp+0x10]; mov [esp+0x14], edx; lea eax, [esp+0x14]; push eax; call KFB; add esp, 4; {G}"


def le(x):
    return " ".join(f"{(x >> (8 * i)) & 0xff:02x}" for i in range(4))


# unit wb1, ARGVALS: a callee's argument values followed across its blocks and through reloads of its own argument
# cells. V_BODY passes arg0 = &M (the local [esp+0x14]) and arg1 = &L; each callee below stores arg1 into what it takes
# for arg0's object. The controls store it into M (the caller taints M): proven with ARGVALS only.
V_BODY = f"lea edx, [esp+0x14]; lea ecx, [esp+0x10]; push ecx; push edx; call {{k}}; add esp, 8; {G}"
VB_BODY = f"lea edx, [esp+0x14]; lea ecx, [esp+0x10]; db 6a 00; push ecx; push edx; call {{k}}; add esp, 0xc; {G}"
KZ = "xor eax, eax; ret"
KV = "call KZ; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KVB = ("mov eax, [esp+4]; mov ecx, [esp+8]; mov edx, [esp+0xc]; test edx, edx; je X; xor edx, edx; X:; mov [eax], ecx; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # the store in a later block (after a clean branch)
KVN = ("mov eax, [esp+4]; test eax, eax; je Z; mov ecx, [esp+8]; mov [eax], ecx; Z:; xor eax, eax; xor ecx, ecx; "
       "xor edx, edx; ret")  # NONNULL too: a null test of arg0 first
# the counterexamples: the cell of arg0 overwritten with &g by a plain store, an indexed store (the index a clean load
# of the table's byte 0); a pointer stepped in a loop that is not the entry block (given &L - 4, it stores &L into L,
# which the caller copies to the global); a register holding arg0 on one path and arg1 (&g) on the other; a read
# through arg1 after a write of &L through arg0 in an earlier block (both &L); a store through the caller's pointer edx
# below its esp, over the cell the callee pushed as a nested callee's argument (KS2(&g, &L) then)
KVS = ("db c7 44 24 04 00 0f 70 00; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; "
       "xor edx, edx; ret")  # mov dword [esp+4], 0x700f00
KVI = ("db 0f b6 05 00 0e 70 00; db c7 44 84 04 00 0f 70 00; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # movzx eax, byte [T]; mov dword [esp + 4 * eax + 4], &g
KLS = ("mov ecx, [esp+4]; mov edx, 2; LP:; mov [ecx], ecx; db 83 c1 04; db 83 ea 01; jne LP; xor eax, eax; "
       "xor ecx, ecx; xor edx, edx; ret")
LS_BODY = f"lea ecx, [esp+0xc]; push ecx; call {{k}}; add esp, 4; mov eax, [esp+0x10]; mov [0x700f00], eax; {G}"
KJA = ("mov eax, [esp+0xc]; test eax, eax; je A; mov ecx, [esp+4]; jmp J; A:; mov ecx, [esp+8]; J:; "
       "mov edx, [esp+0x10]; mov [ecx], edx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret")  # *(arg2 ? arg0 : arg1) = arg3
JA_BODY = (f"lea eax, [esp+0x10]; push eax; db 6a 00; db 68 00 0f 70 00; lea edx, [esp+0x20]; push edx; call KJA; "
           f"add esp, 0x10; {G}")  # (&M, &g, 0, &L)
KRWB = ("mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], eax; jmp X; X:; mov edx, [ecx]; mov [0x700f00], edx; "
        "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KPB = ("mov eax, [esp+4]; mov ecx, [esp+8]; push ecx; push eax; db c7 02 00 0f 70 00; call KS2; add esp, 8; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
PB_BODY = f"lea ecx, [esp+0x10]; lea eax, [esp+0x14]; push ecx; push eax; lea edx, [esp-0xc]; call KPB; add esp, 8; {G}"
# NONNULL: `test p, p; je` on an argument is no branch on a frame-derived value when the caller gives a plain frame
# address (never 0: the object model). KNZ(x, m) ORs m into the global when x != 0; the caller passes &L & (1 << b) and
# 1 << b for every bit, which rebuilds &L in the global (directly, and through KN2, which passes its own arguments on)
KNZ = ("mov eax, [esp+4]; test eax, eax; je Z; mov ecx, [esp+8]; db 09 0d 00 0f 70 00; Z:; xor eax, eax; xor ecx, ecx; "
       "xor edx, edx; ret")  # or [0x700f00], ecx
KN2 = ("mov eax, [esp+4]; mov ecx, [esp+8]; push ecx; push eax; call KNZ; add esp, 8; xor eax, eax; xor ecx, ecx; "
       "xor edx, edx; ret")
N_BODY = ("db c7 05 00 0f 70 00 00 00 00 00; lea esi, [esp+0x10]; " + "; ".join(
    f"mov eax, esi; db 25 {le(1 << b)}; db 68 {le(1 << b)}; push eax; call {{k}}; add esp, 8" for b in range(32))
    + f"; {G}")
N0_BODY = f"lea edx, [esp+0x14]; db 6a 01; push edx; call {{k}}; add esp, 8; {G}"  # (&M, 1)
KNT = "jmp KNZ"  # a tail jump: KNZ's null test is KNT's
# KNB(x, m) ORs m into the global when x & m != 0: a `test` of an argument against another value, no null test
KNB = ("mov eax, [esp+4]; mov ecx, [esp+8]; test eax, ecx; je Z; db 09 0d 00 0f 70 00; Z:; xor eax, eax; "
       "xor ecx, ecx; xor edx, edx; ret")
NB_BODY = ("db c7 05 00 0f 70 00 00 00 00 00; lea esi, [esp+0x10]; " + "; ".join(
    f"db 68 {le(1 << b)}; push esi; call KNB; add esp, 8" for b in range(32)) + f"; {G}")
# ARGVALS's checks at a call. KS4(p, _, q): *q = p. KBN(_, &M) given edx = &its arg0 cell: arg0 := &M (a plain
# store), then *edx = &g over that cell, then KS4(&L, _, its arg0 cell): &L into the global, not into M
KS4 = "mov eax, [esp+4]; mov ecx, [esp+0xc]; mov [ecx], eax; xor eax, eax; xor ecx, ecx; ret"
KBN = ("mov eax, [esp+8]; mov [esp+4], eax; db c7 02 00 0f 70 00; push ecx; call KS4; add esp, 4; xor eax, eax; "
       "xor ecx, ecx; xor edx, edx; ret")
BN_BODY = f"lea ecx, [esp+0x10]; lea eax, [esp+0x14]; push eax; db 6a 00; mov edx, esp; call KBN; add esp, 8; {G}"
# KBC(&M, &L): KS2's arguments pushed, then a store through arg0 (into M, above the pushed cells), then KS2(&M, &L)
KBC = ("mov eax, [esp+4]; mov ecx, [esp+8]; push ecx; push eax; mov [eax], ecx; call KS2; add esp, 8; xor eax, eax; "
       "xor ecx, ecx; xor edx, edx; ret")
# KRL(&M) given edx = &its arg0 cell, ecx = &L: *edx = &g, then arg0 reloaded (now &g) and &L stored through it
KRL = "db c7 02 00 0f 70 00; mov eax, [esp+4]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
RL_BODY = f"lea ecx, [esp+0x10]; lea eax, [esp+0x14]; push eax; mov edx, esp; call KRL; add esp, 4; {G}"
# KUP(&M, &its arg0 cell, &L), ecx = 1: rep stosd of &g through arg1 (a count it does not know), then *arg0 = arg2;
# KUN the same with the rep in a nested KUS(arg1)
KUP = ("push edi; mov edi, [esp+0xc]; mov eax, 0x700f00; db f3 ab; pop edi; mov eax, [esp+4]; mov ecx, [esp+0xc]; "
       "mov [eax], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KUS = "push edi; mov edi, [esp+8]; mov eax, 0x700f00; db f3 ab; pop edi; xor eax, eax; ret"
KUN = ("mov eax, [esp+8]; push eax; call KUS; add esp, 4; mov eax, [esp+4]; mov ecx, [esp+0xc]; mov [eax], ecx; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
# KAA(&M, &L): KW8(&M), which writes &g at its own [esp+0xc] (KAA's arg0 cell, past KW8's one argument), then arg0
# reloaded and &L stored through it; KAT the same with KW8 reached by KJT's tail jump
KW8 = "db c7 44 24 0c 00 0f 70 00; xor eax, eax; ret"  # mov dword [esp+0xc], 0x700f00
KAA = ("mov eax, [esp+4]; push eax; call {k}; add esp, 4; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
# KPW's store in a later block (after a clean branch: the table's first dword is not 0), so deep comes from the meet
KPWB = ("db a1 00 0e 70 00; test eax, eax; je X; mov [edx], ecx; X:; mov eax, [esp+4]; mov [0x700f00], eax; "
        "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
# PB_BODY with the pointer masked (and edx, -4: the same value, as esp is 4-aligned, but no plain frame cell)
PM_BODY = PB_BODY.replace("lea edx, [esp-0xc]", "lea edx, [esp-0xc]; db 83 e2 fc")
RP_BODY = (f"lea eax, [esp+0x10]; lea edx, [esp-0xc]; lea ecx, [esp+0x14]; push eax; push edx; push ecx; "
           f"mov ecx, 1; call {{k}}; add esp, 0xc; {G}")


# bit b of the address selects which of two bytes (0x700f40 + 2b, + 1) gets a 1, then bit b is read back from
# the second byte: the stores' values and the loads' addresses are constants, only the stores' addresses vary
BITS_INIT = "; ".join(f"db c6 05 {le(0x700f41 + 2 * b)} 00" for b in range(32))  # mov byte [T + 2b + 1], 0
BITS_STORE = "; ".join(f"mov ecx, edx; db c1 e9 {b:02x}; db 83 e1 01; db c6 81 {le(0x700f40 + 2 * b)} 01"
                       for b in range(32))  # ecx = (edx >> b) & 1; mov byte [ecx + T + 2b], 1
BITS_READ = "; ".join(f"db 0f b6 0d {le(0x700f41 + 2 * b)}; db c1 e1 {b:02x}; db 09 c8"
                      for b in range(32))  # movzx ecx, byte [T + 2b + 1]; shl ecx, b; or eax, ecx
B_STORE = f"{BITS_INIT}; lea edx, [esp+0x10]; {BITS_STORE}; xor eax, eax; {BITS_READ}"
B_STORE0 = B_STORE.replace("lea edx, [esp+0x10]", "mov edx, [0x700f00]")
# bit b of the address decides whether the byte 0x700f40 + b gets a 1 (a constant stored under a branch on the
# address: test edx, 1 << b; je; mov byte [0x700f40 + b], 1), or whether KST is called to store it (the address
# kept in esi, which the callee leaves alone); the bits are then read back from constant addresses
BR_INIT = "; ".join(f"db c6 05 {le(0x700f40 + b)} 00" for b in range(32))  # mov byte [0x700f40 + b], 0
BR_READ = "; ".join(f"db 0f b6 0d {le(0x700f40 + b)}; db c1 e1 {b:02x}; db 09 c8" for b in range(32))
BR_STORE = (f"{BR_INIT}; lea edx, [esp+0x10]; "
            + "; ".join(f"db f7 c2 {le(1 << b)}; je S{b}; db c6 05 {le(0x700f40 + b)} 01; S{b}:" for b in range(32))
            + f"; xor eax, eax; {BR_READ}")
BR_CALL = (f"{BR_INIT}; lea esi, [esp+0x10]; "
           + "; ".join(f"db f7 c6 {le(1 << b)}; je S{b}; db 6a {b:02x}; call KST; add esp, 4; S{b}:" for b in range(32))
           + f"; xor eax, eax; {BR_READ}")
KST = "mov eax, [esp+4]; db c6 80 40 0f 70 00 01; xor eax, eax; ret"  # mov byte [eax + 0x700f40], 1
# a branch on flags the last instruction may have left as they were: a shift by a count of 0 (the identity
# table's byte 0, loaded) after `test edx, 1 << b`; and `dec esi` (it keeps CF) between
# `cmp ecx, 1` (CF: bit b of the address is 0) and `jb` (both rebuild eax with `or eax, 1 << b`)
BR_SHIFT0 = ("lea edx, [esp+0x10]; xor eax, eax; db 0f b6 0d 00 0e 70 00; "
             + "; ".join(f"db f7 c2 {le(1 << b)}; db d3 e6; je S{b}; db 0d {le(1 << b)}; S{b}:" for b in range(32)))
# the flags model (unit dfs1): a shift by a count of 0 leaves the flags, so `cmp eax, K; shl ebx, cl; je` branches on
# the cmp when cl is 0: K = 0x1234 (the argument) against 0x1235, in one block and across a block boundary (liveness);
# and NOCAP's data flow: setne after such a shift reads the flags of `test edx, 1 << b`, bit b of the address (cl
# loaded before the lea: pre-escape in the rule of 2026-12-15 too), eax rebuilt from the setne bits
SHIFT0_EQ = "mov eax, [esp+4]; db 3d {k} 12 00 00; db 0f b6 0d 00 0e 70 00; {j}db d3 e3; je L; xor eax, eax; L:; ret"
BR_SETCC = ("db 0f b6 0d 00 0e 70 00; lea edx, [esp+0x10]; xor eax, eax; "
            + "; ".join(f"db f7 c2 {le(1 << b)}; db d3 e6; db 0f 95 c3; db 0f b6 db"  # test; shl esi, cl; setne bl; movzx
                        + (f"; db c1 e3 {b:02x}" if b else "") + "; db 09 d8" for b in range(32)))  # shl ebx, b; or eax, ebx
BR_DEC_CF = ("lea edx, [esp+0x10]; xor eax, eax; "
             + "; ".join(f"mov ecx, edx; db 81 e1 {le(1 << b)}; db 83 f9 01; db 4e; db 72 05; db 0d {le(1 << b)}"
                         for b in range(32)))

# The flags after `sub esp, imm` (unit flg1; dfs1's finding): a plain frame kept the older ones, so the je after
# `cmp eax, 0x1234; sub esp, 8` was taken to read the cmp's ZF (on the CPU, sub's)
SUBESP = "mov eax, [esp+4]; {a}; {b}; je L; xor eax, eax; L:; add esp, 8; ret"
CMP_K = "db 3d {k} 12 00 00"  # cmp eax, 0x12{k}: CF and ZF from the argument (0x1234)
# The flags a call or a division left, kept by inc/dec (CF) or a shift by a count that may be 0 (every flag): they were
# the block's entry flags (unit flg1). KFR (`ret 4`) leaves the cmp's flags; `div ecx` too, as the Emu has it
AFTER = "mov eax, [esp+4]; " + CMP_K + "; {mid}; {keep}; {j}{br}; xor eax, eax; ret"
CALL_KFR = "db 6a 01; call KFR"
DIV_ECX = "mov edx, 0; mov ecx, 3; db f7 f1"  # div ecx (no flags written: mov)
INC_JB = ("db 41", "db 72 02")  # inc ecx; jb over the xor
DEC_JB = ("db 4b", "db 72 02")  # dec ebx; jb
SHL0_JE = ("db 0f b6 0d 00 0e 70 00; db d3 e3", "db 74 02")  # movzx ecx, byte [0 in the table]; shl ebx, cl; je
DEC_JNE = ("db 49", "db 75 02")  # dec ecx; jne: ZF is dec's (the control)
KFR = "ret 4"


def after(k, mid, keep, j=""):
    return AFTER.format(k=k, mid=mid, keep=keep[0], br=keep[1], j=j)


# NOCAP and the flags (unit flg1): a callee reads the flags of `test edx, 1 << b` (edx the frame address) with setne
# and ors the bit into the global, given them directly (KFL), through a callee that leaves them as they are (KFN, given
# nothing frame-derived), or from a tail jump of a callee (KFT) that made them; the address rebuilt in the global. The
# control: a callee NOCAP cannot analyse (KFU has a bt, which Exec does not model) that reads no flags, called right
# after `sub esp` with the frame's address made (lea) and gone
GZ = "db c7 05 00 0f 70 00 00 00 00 00"  # mov dword [0x700f00], 0
KFL = "db 0f 95 c0; db 0f b6 c0; mov ecx, [esp+4]; db d3 e0; db 09 05 00 0f 70 00; ret"  # g |= (ZF ? 0 : 1) << arg
KFN = "ret"
KFT = "mov ecx, [esp+4]; mov eax, 1; db d3 e0; test edx, eax; jmp KFL"  # test edx, 1 << arg; jmp KFL
KFU = "db 83 f9 00; db 0f ba e1 00; ret"  # cmp ecx, 0 (every flag written first); bt ecx, 0
FL_BITS = "; ".join(f"lea edx, [esp+0x10]; db f7 c2 {le(1 << b)}; mov edx, 0; db 6a {b:02x}; {{calls}}; add esp, 4"
                    for b in range(32))  # test edx, 1 << b; edx cleared (mov), the flags left; push b; the call(s)
FL_TAIL = "lea edx, [esp+0x10]; " + "; ".join(f"db 6a {b:02x}; call KFT; add esp, 4" for b in range(32))

# unit aud4a's re-check of unit nc2's fixes (worker/fx2): aligned frames. AL: L = 0 at [esp+0x10] in the aligned region,
# then head, the call, the global, ecx = arg1 and L = ecx moved past *p (SWA)
SWA = ("mov [esp+0x10], ecx; mov edx, [eax]", "mov edx, [eax]; mov [esp+0x10], ecx")
AL_TAIL = "mov eax, edx; mov esp, ebp; pop ebp; ret"
AL = ("{pre}push ebp; mov ebp, esp; db 83 e4 f0; sub esp, 0x20; db c7 44 24 10 00 00 00 00; {head}; {call}; "
      f"{G}; mov ecx, [ebp+0xc]; {{sw}}; {AL_TAIL}")


def al_pair(head, call, pre=""):
    return tuple(AL.format(pre=pre, head=head, call=call, sw=sw) for sw in SWA)


# ebp - 0x40 lies below the aligned frame's esp (A - 0x20 >= esp0 - 0x33): KBA's own frame. KBA stores ecx = &L there
# through edx and reads its local [esp] (the same cell at one entry esp of four) into the global
KBA = ("sub esp, 0x10; mov [edx], ecx; mov eax, [esp]; mov [0x700f00], eax; add esp, 0x10; xor eax, eax; "
       "xor ecx, ecx; xor edx, edx; ret")
HBA = "lea ecx, [esp+0x10]; db 8d 55 c0"  # lea edx, [ebp-0x40]
HBA0 = "lea ecx, [esp+0x10]; db 8d 55 08"  # lea edx, [ebp+8]: the control's write lands in the entry region, above esp
# the same from an aligned callee KAC, given ecx = &L by a plain frame
KAC = ("push ebp; mov ebp, esp; db 83 e4 f0; sub esp, 0x20; db 8d 55 c0; call KBA; mov esp, ebp; pop ebp; "
       "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KAC0 = KAC.replace("db 8d 55 c0", "db 8d 55 08")  # its own argument cell, [ebp+8]
# a stale copy of &arg0 at esp0 - 8 (two pushes popped before the frame; push ebp overwrites esp0 - 4), below the
# pre-alignment esp: at one entry esp of four it is A - 4, which KSA reads at [esp+0x20]; it makes &L from it,
# ((p - 8) & -16) - 0x10, and stores that in the global
PRE_STALE = "lea eax, [esp+4]; push eax; push eax; pop eax; pop eax; xor eax, eax; "
KSA = "mov eax, [esp+0x20]; db 83 e8 08; db 83 e0 f0; db 83 e8 10; mov [0x700f00], eax; xor eax, eax; ret"
KSA0 = "mov eax, [esp+0x20]; db 83 e8 08; db 83 e0 f0; db 83 e8 10; xor eax, eax; ret"
# its ARGREADS form: the frame hands KRA a pointer to A - 4 (an A cell, the copy being named (esp0, -8))
KRA = ("mov eax, [esp+4]; mov eax, [eax]; db 83 e8 08; db 83 e0 f0; db 83 e8 10; mov [0x700f00], eax; xor eax, eax; "
       "ret")
KRA0 = "mov eax, [esp+4]; mov eax, [eax]; db 83 e8 08; db 83 e0 f0; db 83 e8 10; xor eax, eax; ret"
HRA = "lea ecx, [esp+0x10]; db 8d 44 24 1c; push eax"  # lea eax, [esp+0x1c]: A - 4
# other writers of the callee's own argument cell M through edx (W_BODY): pop dword [edx]; add [edx], ecx (M = 0)
W_TL = "mov eax, [esp+4]; mov [0x700f00], eax; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
KPM = "push ecx; db 8f 02; " + W_TL
KAM = "db 01 0a; " + W_TL
# KQ (pre_args, LATE) reached through a nested call: KQN pushes a copy of its argument and hands KQ edx = its address
KQN = "mov eax, [esp+4]; push eax; mov edx, esp; call KQ; add esp, 4; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
# a callee given nothing frame-derived returns an address made from its own esp: &L, the caller's [esp+0x10]
KER = "lea eax, [esp+0x14]; ret"
# (unit nc2's second round: its neighbours, refused with OWN_ESP; a nested callee, a tail-called target, esp copied, a
# store; the control returns the address of its own local, which it may: its object, dead after its ret)
KER2 = "lea eax, [esp+0x18]; ret"  # (called from KEN: the same cell)
KEN = "call KER2; ret"
KET = "jmp KER"
KEM = "mov eax, esp; db 83 c0 14; ret"  # mov eax, esp; add eax, 0x14
KES = "lea eax, [esp+0x14]; mov [0x700f00], eax; xor eax, eax; ret"
KEF = "lea eax, [esp-8]; ret"
# the check takes every cell a callee reads through esp for its argument (the existing assumption: a callee reads no
# further than its own arguments), so a callee reading L as its fifth argument may take its address
KEA = "mov eax, [esp+0x14]; lea eax, [esp+0x14]; ret"
# a control: ebp as a register like any other (frame-pointer omission), loaded from an argument cell and returned: not
# its frame pointer (the first OWN_ESP took any write of ebp for one and lost GenSplineFind)
KEB = "push ebp; mov ebp, [esp+8]; mov eax, ebp; pop ebp; ret"
# its frame pointer handed on: KEQ, given KEP's ebp (KEP's esp0 - 4), returns ebp + 0x18, the caller's &L; KEQ builds
# nothing from its own esp, so KEP's push is what the check must see
KEP = "push ebp; mov ebp, esp; push ebp; call KEQ; add esp, 4; pop ebp; ret"
KEQ = "mov eax, [esp+4]; db 83 c0 18; ret"  # add eax, 0x18
# (unit int1, CALLEE_SAVED) a callee that leaves &L, made from its own esp, in a callee-saved register it does not
# restore: ebx (frame-pointer omission's register like any other) and ebp (as __SEH_prolog leaves its caller's frame
# pointer); the control leaves a constant, which the caller may store
KCB = "lea ebx, [esp+0x14]; ret"
KCP = "lea ebp, [esp+0x14]; ret"
KCN = "call KCB; ret"  # (the same through a nested call: KCB's esp is 4 lower, so [esp+0x14] is 4 below L)
KCC = "mov ebx, 5; ret"
# unit nc2's second round, the neighbours of the aligned holes. A_write_below_esp_aligned_offset: edx = ebp + 8 (the entry
# region) and KBO writes &L at [edx - 0x48] = ebp - 0x40, below esp (the offset decides, not the pointer)
KBO = KBA.replace("mov [edx], ecx", "db 89 4a b8")  # mov [edx-0x48], ecx
KBO0 = KBA.replace("mov [edx], ecx", "db 89 4a 00")  # mov [edx+0], ecx: the entry region
# A_stale_after_restore: a push of &M (lea eax, [ebp-0x24]) in the aligned region (A - 0x24), popped; after `mov esp,
# ebp` and `sub esp, 0x40` M is [esp+0x1c], and the frame reads the stale copy through esp as [esp+0x10] (at one entry
# esp of four), the same byte under an entry-esp name; M = arg1 moved past *p
AR = ("push ebp; mov ebp, esp; db 83 e4 f0; sub esp, 0x20; db 8d 45 dc; push eax; pop eax; xor eax, eax; "
      "mov esp, ebp; sub esp, 0x40; {ld}; db c7 44 24 1c 00 00 00 00; mov ecx, [ebp+0xc]; {{sw}}; mov eax, edx; "
      "mov esp, ebp; pop ebp; ret")
AR_SW = ("mov [esp+0x1c], ecx; mov edx, [eax]", "mov edx, [eax]; mov [esp+0x1c], ecx")
# A_padding_wide: `and esp, -64` leaves up to 60 bytes of padding. KXP, given &arg0 in ecx before the frame (so `below`),
# leaves it at esp0 - 0x20, which at one entry esp of four is A + 0x20 in the padding; KPA reads it as its [esp+0x44]
# and makes &L from it, ((p - 8) & -64) - 0x10
KXP = "sub esp, 0x1c; mov [esp], ecx; add esp, 0x1c; xor ecx, ecx; ret"
KPA = "mov eax, [esp+0x44]; db 83 e8 08; db 83 e0 c0; db 83 e8 10; mov [0x700f00], eax; xor eax, eax; ret"
KPA0 = "mov eax, [esp+0x44]; db 83 e8 08; db 83 e0 c0; db 83 e8 10; xor eax, eax; ret"
PRE_KX = "lea ecx, [esp+4]; call KXP; xor ecx, ecx; "
# A0_restore_padding_control: an aligned callee KAL analysed with `below` (its caller's earlier call KZ0 got &L), so its
# padding joins tc; after `mov esp, ebp` its `pop ebp` must not read a tainted byte (the padding lies below the
# pre-alignment esp, never at the saved ebp: KAL would leave ebp tainted, "may keep")
KZ0 = "xor eax, eax; xor ecx, ecx; ret"
KAL = "push ebp; mov ebp, esp; db 83 e4 f0; sub esp, 0x10; mov esp, ebp; pop ebp; xor eax, eax; xor ecx, ecx; ret"


def ar_pair(ld):
    return tuple(AR.format(ld=ld).format(sw=sw) for sw in AR_SW)


def al64_pair(head, call, pre=""):
    return tuple(x.replace("db 83 e4 f0", "db 83 e4 c0") for x in al_pair(head, call, pre))


# unit aud5a (2026-12-29), the audit of ARGVALS, NONNULL, AW, AS2 and OWN_ESP: open counterexamples (AUD5A_OPEN).
# The address after the caller's `call` (PRE, the callees' names): where a callee whose return address was rewritten
# goes on, so that both sides return normally.
def after_call(pre, names):
    tg = {k: SLOTS[i] for i, k in enumerate(sorted(names))}
    return BASE + len(D.synth_asm(pre, targets=tg))


# ARGVALS: KAV2(&M, &L) pops its return address and arg0 (esp = esp0 + 8), so `call KZ` pushes its return address
# (0x700907, the address of `sub esp, 4`) at esp0 + 4, arg0's cell; arg0 reloaded (that address, not &M), &L stored
# through it, into KAV2's code, which the caller reads back from its constant address. KAV0: the control (no pops).
KAV2 = ("pop edx; pop eax; call KZ; db 83 ec 04; push edx; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; "
        "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KAV0 = "call KZ; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
A5_BODY = "lea edx, [esp+0x14]; lea ecx, [esp+0x10]; push ecx; push edx; call {k}; add esp, 8; mov eax, [0x700907]"
# the same with KAV3 popping its arguments too (esp = esp0 + 12): KAVP's own push (&g, its local) lands on arg0's cell
KAV3 = ("pop edx; pop eax; pop ecx; call KAVP; db 83 ec 0c; mov [esp], edx; mov eax, [esp+4]; mov [eax], ecx; "
        "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
KAVP = "db 68 00 0f 70 00; db 83 c4 04; xor eax, eax; ret"  # push 0x700f00; add esp, 4
# NOCAP: a callee's return address rewritten with a clean value, its ret at the entry esp: it goes to K5G, which stores
# ecx (&L) in the global and goes on at the caller's return point. By the caller's pointer edx = esp - 4 (a rep stosd,
# K5RR; a plain store, K5RS: refused with ARGVALS, cw); by its own store (K5MO); by a nested KW given its address (K5MN)
R5_PRE = f"{PRO}; {L0}; lea ecx, [esp+0x10]; lea edx, [esp-4]; call K5RR"
K5G = f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; db 68 {le(after_call(R5_PRE, ['K5G', 'K5RR']))}; ret"
K5G0R = f"xor ecx, ecx; xor eax, eax; db 68 {le(after_call(R5_PRE, ['K5G', 'K5RR']))}; ret"
K5RR = "push edi; mov edi, edx; mov eax, 0x700900; push ecx; mov ecx, 1; db f3 ab; pop ecx; pop edi; xor eax, eax; ret"
K5RS = "db c7 02 00 09 70 00; xor eax, eax; ret"  # mov dword [edx], 0x700900
R5_BODY = f"lea ecx, [esp+0x10]; lea edx, [esp-4]; call K5RR; {G}"
K5MO = "db c7 04 24 00 09 70 00; xor eax, eax; ret"  # mov dword [esp], 0x700900 (K5G)
K5GM = K5G.replace(le(after_call(R5_PRE, ['K5G', 'K5RR'])),
                  le(after_call(f"{PRO}; {L0}; lea ecx, [esp+0x10]; call K5MO", ['K5G', 'K5MO'])))
K5GN = K5G.replace(le(after_call(R5_PRE, ['K5G', 'K5RR'])),
                  le(after_call(f"{PRO}; {L0}; lea ecx, [esp+0x10]; call K5MN", ['K5G', 'K5MN', 'K5WR'])))
K5MN = "mov eax, esp; push ecx; push eax; call K5WR; pop eax; pop ecx; xor eax, eax; ret"  # K5WR(&its return cell)
K5WR = "mov eax, [esp+4]; db c7 00 00 09 70 00; xor eax, eax; ret"  # *(int *)arg0 = 0x700900
# (unit fx4) the same overwrite by an indexed store, [esp + edx] with edx 0 from the caller: no plain cell, so the
# return address cell is among the cells it may write (Exec.nc_ret_hit)
K5IO = "db c7 04 14 00 09 70 00; xor eax, eax; ret"  # mov dword [esp + edx], 0x700900 (K5G)
K5GI = K5G.replace(le(after_call(R5_PRE, ['K5G', 'K5RR'])),
                  le(after_call(f"{PRO}; {L0}; lea ecx, [esp+0x10]; xor edx, edx; call K5IO", ['K5G', 'K5IO'])))
# OWN_ESP: K5N0, given nothing, rewrites its return address with K5ND's (called by nobody), which builds &L from esp
K5N0 = "db c7 04 24 00 0a 70 00; xor eax, eax; ret"  # mov dword [esp], 0x700a00 (K5ND)
K5N_AFTER = le(after_call(f"{PRO}; {L0}; call K5N0", ['K5N0', 'K5ND']))
K5ND = f"lea eax, [esp+0x10]; mov [0x700f00], eax; xor eax, eax; db 68 {K5N_AFTER}; ret"
K5ND0 = f"xor eax, eax; db 68 {K5N_AFTER}; ret"
# (unit fx4) the control: K5N0 writes its own local below the entry esp, not its return address
K5N00 = "db c7 44 24 fc 00 0a 70 00; xor eax, eax; ret"  # mov dword [esp-4], 0x700a00
# (unit fx4) the same rewrite after `and esp, -16`, at [esp+0x10]: the return address cell when (esp0 - 4) % 16 == 12,
# a cell of the caller's frame at the other three alignments; and its control, [esp+0x0c] with 0x0c + 4 <= 4 + 0x0c
# bytes below the entry esp (push ebp; sub esp, 0xc; and esp: at least 0x10 below), the _ftol2 form
K5AW = ("push ebp; mov ebp, esp; db 83 e4 f0; db c7 44 24 10 00 0a 70 00; mov esp, ebp; pop ebp; xor eax, eax; "
        "ret")
K5AW0 = ("push ebp; mov ebp, esp; sub esp, 0xc; db 83 e4 f0; db c7 44 24 0c 00 0a 70 00; mov esp, ebp; pop ebp; "
         "xor eax, eax; ret")

# unit aud5a: cases that pin checks no case pinned (each refused; PROVEN with the check taken out of a copy of dfequiv,
# build/scratch/aud5a/py/mutate.py): OWN_ESP's lea of a frame pointer set from esp, an lea with an index, the frame
# pointer exchanged (`xchg ebp, ecx`: ebp the first operand); AS2's names at `and esp` under every alignment: a copy of
# &arg0 at esp0 - 0x10 only (pushes of 0 above it), read by K5SA as A - 8, which it is when (esp0 - 4) % 16 == 4
K5EL = "push ebp; mov ebp, esp; lea eax, [ebp+0x18]; pop ebp; ret"  # esp0 - 4 + 0x18: the caller's &L
K5IX = "mov ecx, 0x14; db 8d 04 0c; xor ecx, ecx; ret"  # lea eax, [esp + ecx]
K5XE = "push ebp; mov ebp, esp; db 87 cd; mov eax, ecx; db 83 c0 18; xor ecx, ecx; pop ebp; ret"  # xchg ebp, ecx
PRE_D = "lea eax, [esp+4]; db 6a 00; db 6a 00; db 6a 00; push eax; pop eax; pop eax; pop eax; pop eax; xor eax, eax; "
K5SA = "mov eax, [esp+0x1c]; db 83 e8 08; db 83 e0 f0; db 83 e8 10; mov [0x700f00], eax; xor eax, eax; ret"
K5SA0 = "mov eax, [esp+0x1c]; db 83 e8 08; db 83 e0 f0; db 83 e8 10; xor eax, eax; ret"

# unit aud5a: OWN_ESP: an lea of its own cell (below top, accepted) moved onto the caller's frame by arithmetic
K5LP = "lea eax, [esp-4]; db 83 c0 18; ret"  # its own local's address + 0x18: esp0 + 0x14, the caller's &L
K5LP0 = "lea eax, [esp-4]; ret"  # control: its own local's address
K5AP = "mov ecx, [esp+4]; lea eax, [esp+4]; db 83 c0 14; xor ecx, ecx; ret"  # its argument cell's address + 0x14: &L
K5AP0 = "mov ecx, [esp+4]; lea eax, [esp+4]; xor ecx, ecx; ret"
# (unit fx4's F5) the same through a spill to its own frame, through a nested callee given the address (K5NA adds the
# constant and returns it; control K5NA0 returns it as it is), and rebuilt bit by bit from branches on its bits (REBUILD
# reads edx; control: edx a constant)
K5SP = "lea eax, [esp-4]; mov [esp-8], eax; mov ecx, [esp-8]; db 83 c1 18; mov eax, ecx; xor ecx, ecx; ret"
K5NG = "lea eax, [esp-4]; push eax; call K5NA; db 83 c4 04; ret"
K5NA = "mov eax, [esp+4]; db 83 c0 18; ret"
K5NA0 = "mov eax, [esp+4]; ret"
K5RB = f"lea edx, [esp-4]; {REBUILD}; db 83 c0 18; xor ecx, ecx; xor edx, edx; ret"
K5RB0 = f"mov edx, 0x1234; {REBUILD}; db 83 c0 18; xor ecx, ecx; xor edx, edx; ret"
# (and one level down: K5OL returns its own local's address, below its top, which K5OC, its caller, moves to esp0 +
# 0x14, the caller's &L; control K5OC0 returns it as it is)
K5OL = "lea eax, [esp-4]; ret"
K5OC = "call K5OL; db 83 c0 1c; ret"
K5OC0 = "call K5OL; ret"
# (and through memory: K5SA2, called by K5SC with a cell pushed, stores its own local's address into that cell, its
# arg0, which K5SC pops and moves to the caller's &L; control K5SA20 stores 0 there)
K5SA2 = "lea eax, [esp-4]; mov [esp+4], eax; ret"
K5SA20 = "xor eax, eax; mov [esp+4], eax; ret"
K5SC = "xor eax, eax; push eax; call K5SA2; pop eax; db 83 c0 20; ret"
# (and through the dead cells below esp: K5ST leaves its local's address at [esp-8], below its esp at the call, which
# its callee K5SR reads uninitialised ([esp-4]) and moves to the caller's &L; control K5SR0 returns it as it is)
K5ST = "lea eax, [esp-4]; mov [esp-8], eax; call K5SR; ret"
K5SR = "mov eax, [esp-4]; db 83 c0 18; ret"
K5SR0 = "mov eax, [esp-4]; ret"


# unit aud6a (2026-12-30), the audit of unit fx4's F1-F5: open counterexamples (AUD6A_OPEN), the boundary fx4 states
# (AUD6A_ASSUMED) and cases that pin checks no case pinned. The image's unused bytes read as 0xCC ([0x700f04] below).
def slot(names, k):
    """The address of callee k in an image whose callees are names (sorted into SLOTS)."""
    return BASE + SLOTS[sorted(names).index(k)]


def gadget(after, extra=""):
    """Code no one calls, reached by a ret whose return address was rewritten, with esp the caller's after its call:
    &L (esp + 0x10) into the global, then on at after (extra: what puts esp back first)."""
    return f"lea eax, [esp+0x10]; mov [0x700f00], eax; xor eax, eax; {extra}db 68 {le(after)}; ret"


# NOCAP: K6A (given ecx = &L) calls K6B, which writes K5G's address at its [esp+4]: its argument area at the call, K6A's
# return address cell (Exec.nc_argvals_call only kills ak for aa; nc_ret_hit is not asked); control K6B0 at [esp+8]
N6A = ["K5G", "K6A", "K6B"]
K5G6A = f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; db 68 {le(after_call(f'{PRO}; {L0}; lea ecx, [esp+0x10]; call K6A', N6A))}; ret"
K6A = "call K6B; ret"
K6B = f"db c7 44 24 04 {le(slot(N6A, 'K5G'))}; ret"  # mov dword [esp+4], K5G
K6B0 = f"db c7 44 24 08 {le(slot(N6A, 'K5G'))}; ret"
# OWN_ESP: the same, K6C given nothing; the gadget K6G builds &L (_oe_flow hands a nested callee its caller's return
# address cells, rets, only with a given value, and a store through esp is checked against none of them)
N6C = ["K6C", "K6D", "K6G"]
K6C = "call K6D; ret"
K6D = f"db c7 44 24 04 {le(slot(N6C, 'K6G'))}; ret"
K6D0 = f"db c7 44 24 08 {le(slot(N6C, 'K6G'))}; ret"
K6G6C = gadget(after_call(f"{PRO}; {L0}; call K6C", N6C))
# OWN_ESP (F4) and NOCAP: K6F pops 8 bytes on the path taken ([0x700f04] is 0xCCCCCCCC) and none on the other, so callee_pop
# guesses 0 for K6E's call; K6E's ret, at depth 0 by the guess, is 8 bytes above its entry esp and pops the caller's
# second argument, the gadget's address; control K6F0 (`ret` on both paths)
K6E = "call K6F; ret"
K6F = "mov eax, [0x700f04]; test eax, eax; je LJ; ret 8; LJ:; ret"
K6F0 = "mov eax, [0x700f04]; test eax, eax; je LJ; ret; LJ:; ret"
N6E = ["K6E", "K6F", "K6G"]
P6E = f"db 68 {le(slot(N6E, 'K6G'))}; db 6a 00; call K6E"
K6G6E = gadget(after_call(f"{PRO}; {L0}; {P6E}", N6E), "sub esp, 8; ")
N6EC = ["K5G", "K6E", "K6F"]
P6EC = f"lea ecx, [esp+0x10]; db 68 {le(slot(N6EC, 'K5G'))}; db 6a 00; call K6E"
K5G6EC = (f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; sub esp, 8; db 68 {le(after_call(f'{PRO}; {L0}; {P6EC}', N6EC))}; "
          "ret")
# OWN_ESP (F5): K6Q leaves its local's address in its dead frame; K6P lowers esp over it and pops it: _oe_flow's pop
# reads cells.get(-d, E), not the stale value a load gets; control K6P0 (no constant added)
K6P = "call K6Q; sub esp, 8; pop eax; db 83 c4 04; db 83 c0 1c; ret"
K6P0 = "call K6Q; sub esp, 8; pop eax; db 83 c4 04; ret"
K6Q = "lea eax, [esp-4]; mov [esp-4], eax; xor eax, eax; ret"
# OWN_ESP (F5): `mov fs:[0], esp` (allowed: the SEH record) and `mov eax, fs:[0]` (a load through fs: no address)
SEH6 = "db 64 8b 0d 00 00 00 00; db 64 89 25 00 00 00 00; db 64 a1 00 00 00 00; db 64 89 0d 00 00 00 00"
K6S = f"{SEH6}; db 83 c0 14; xor ecx, ecx; ret"
K6S0 = f"{SEH6}; xor ecx, ecx; ret"
# OWN_ESP (F5): the address rebuilt from `mul`'s CF (bit b of the address, isolated, times 2^(32 - b)): mul's flags are
# taken as made from its explicit operand only, not eax; control: ecx a constant
MULRB6 = ("xor ebx, ebx; mov edi, 4; mov esi, 0x40000000; LP:; mov eax, ecx; db 21 f8; db f7 e6; jae SK; db 09 fb; SK:; "
          "db d1 e7; db d1 ee; jne LP; mov eax, ebx; db 83 c0 18; xor ecx, ecx; xor edx, edx; xor esi, esi; xor edi, edi; "
          "xor ebx, ebx; ret")  # and eax, edi; mul esi; or ebx, edi; shl edi, 1; shr esi, 1
# OWN_ESP (F5): ecx after `repne scasb` (the count left: the address minus 1) taken as 0, a known constant
SCAN6 = "mov edi, 0x700f10; mov eax, 0xcc; db f2 ae; db 83 c1 19; mov eax, ecx; xor ecx, ecx; xor edi, edi; ret"
# OWN_ESP (F4/F5): `mov cl, 2` leaves _oe_flow's known ecx at 1 (kc is dropped only on a 32-bit write): the rep stosd is
# taken as 4 bytes from esp0 - 4 and writes 8, over the return address; control `mov cl, 1`
N6K = ["K6G", "K6K"]
REPK6 = "lea edi, [esp-4]; mov eax, {g}; db f3 ab; xor ecx, ecx; xor edi, edi; xor eax, eax; ret".format(g=hex(slot(N6K, "K6G")))
K6G6K = gadget(after_call(f"{PRO}; {L0}; call K6K", N6K))
# OWN_ESP (F5): the difference of two addresses taken as no address when one of them is an address on one path only
# (here eax is 0 at run time: 0 - (esp0 - 4), negated, is the address); control (unit fx5's: aud6a's took the branch
# the other way, which only the global's value tells apart): eax an address on both paths
DIFF6 = ("lea ecx, [esp-4]; xor eax, eax; mov edx, [0x700f04]; test edx, edx; {j} L1; lea eax, [esp-8]; L1:; db 29 c8; "
         "xor edx, edx; db 29 c2; mov eax, edx; db 83 c0 18; xor edx, edx; xor ecx, ecx; ret")  # sub eax, ecx; sub edx, eax
# OWN_ESP (F4): fnsave writes 108 bytes (capstone gives its operand 4): st0's significand, from `fild qword [K6Z]`, lands
# on the return address with fnsave [esp-0x1c]; control fnsave [esp-0x6c], all below the entry esp. The caller's frame
# is 0x80 bytes, L at [esp+0x70], above what fnsave writes (the Emu writes the environment and st1-st7 as 0)
N6N = ["K6G", "K6N", "K6Z"]
PRO6N, L6N = "db 81 ec 80 00 00 00", "db c7 44 24 70 00 00 00 00"  # sub esp, 0x80; mov dword [esp+0x70], 0
K6G6N = (f"lea eax, [esp+0x70]; mov [0x700f00], eax; xor eax, eax; db 68 {le(after_call(f'{PRO6N}; {L6N}; call K6N', N6N))}; "
         "ret")
K6Z = "db " + " ".join(f"{(((1 << 62) | (slot(N6N, 'K6G') >> 1)) >> (8 * i)) & 0xff:02x}" for i in range(8))
K6N = "db df 2d {z}; db dd 74 24 {o}; xor eax, eax; ret"  # fild qword [K6Z]; fnsave [esp + o]


def fnsave_pair(o):
    sw = ("mov ecx, [esp+0x84]; mov [esp+0x70], ecx; mov edx, [eax]", "mov ecx, [esp+0x84]; mov edx, [eax]; mov [esp+0x70], ecx")
    return tuple(f"{PRO6N}; {L6N}; call K6N; {G}; {s}; mov eax, edx; db 81 c4 80 00 00 00; ret" for s in sw) + (
        {"K6N": K6N.format(z=le(slot(N6N, "K6Z")), o=o), "K6G": K6G6N, "K6Z": K6Z},)


# OWN_ESP (F4/F5): maskmovdqu stores at [edi], no operand capstone lists (oe_mem_written sees none, _oe_flow takes it as
# an instruction on no address): edi = esp0, xmm0's low dword the gadget's address; control edi = esp0 - 0x10
N6X = ["K6G", "K6X"]
MASKMOV6 = ("lea edi, [esp{o}]; mov eax, {g}; db 66 0f 6e c0; db 66 0f 76 c9; db 66 0f f7 c1; xor edi, edi; xor eax, eax; "
            "ret")  # movd xmm0, eax; pcmpeqd xmm1, xmm1; maskmovdqu xmm0, xmm1
K6G6X = gadget(after_call(f"{PRO}; {L0}; call K6X", N6X))
# unit fx5: the neighbours of aud6a's cases that it found PROVEN before its fixes (FX5_FIXED below)
# (OE_CHAIN) two levels down: K7C calls K7C2 at its entry esp, which calls K7D at its own; K7D writes K7C's return
# address cell, [esp+8]; NOCAP: the same with K7A given ecx = &L, and K7B; a tail jump in between (K7T, jmp K7D / K7B);
# and in NOCAP's analysis a nested callee given nothing (K7A3 drops ecx: K7D is not analysed, only own_esp_check)
N7C = ["K6G", "K7C", "K7C2", "K7D"]
K7C, K7C2 = "call K7C2; ret", "call K7D; ret"
K7D = f"db c7 44 24 08 {le(slot(N7C, 'K6G'))}; ret"
K7D0 = f"db c7 44 24 0c {le(slot(N7C, 'K6G'))}; ret"
K6G7C = gadget(after_call(f"{PRO}; {L0}; call K7C", N7C))
N7A = ["K5G", "K7A", "K7A2", "K7B"]
K7A, K7A2 = "call K7A2; ret", "call K7B; ret"
K7B = f"db c7 44 24 08 {le(slot(N7A, 'K5G'))}; ret"
K7B0 = f"db c7 44 24 0c {le(slot(N7A, 'K5G'))}; ret"
K5G7A = f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; db 68 {le(after_call(f'{PRO}; {L0}; lea ecx, [esp+0x10]; call K7A', N7A))}; ret"
N7T = ["K6G", "K7D", "K7E", "K7T"]
K7E, K7T = "call K7T; ret", "jmp K7D"
K7DT = f"db c7 44 24 04 {le(slot(N7T, 'K6G'))}; ret"
K7DT0 = f"db c7 44 24 08 {le(slot(N7T, 'K6G'))}; ret"
K6G7T = gadget(after_call(f"{PRO}; {L0}; call K7E", N7T))
N7U = ["K5G", "K7B", "K7F", "K7U"]
K7F, K7U = "call K7U; ret", "jmp K7B"
K7BU = f"db c7 44 24 04 {le(slot(N7U, 'K5G'))}; ret"
K7BU0 = f"db c7 44 24 08 {le(slot(N7U, 'K5G'))}; ret"
K5G7U = f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; db 68 {le(after_call(f'{PRO}; {L0}; lea ecx, [esp+0x10]; call K7F', N7U))}; ret"
N7N = ["K6G", "K7A3", "K7D"]
K7A3 = "xor ecx, ecx; call K7D; ret"
K7DN = f"db c7 44 24 04 {le(slot(N7N, 'K6G'))}; ret"
K7DN0 = f"db c7 44 24 08 {le(slot(N7N, 'K6G'))}; ret"
K6G7N = gadget(after_call(f"{PRO}; {L0}; lea ecx, [esp+0x10]; call K7A3", N7N))
# (OE_CHAIN, an aligned base) K7AL calls K7BL after `and esp, -16`: its return address cell lies at K7BL's [esp + 8 +
# pad], pad the alignment's (0 to 12), which K7BL covers with four stores; NOCAP's nested rets are then a bound (`ge`)
N7AL = ["K5G", "K7AL", "K7BL"]
K7AL = "push ebp; mov ebp, esp; db 83 e4 f0; call K7BL; mov esp, ebp; pop ebp; ret"
K7BL = "; ".join(f"db c7 44 24 {o:02x} {le(slot(N7AL, 'K5G'))}" for o in (8, 0xc, 0x10, 0x14)) + "; ret"
K7BL0 = f"db c7 44 24 04 {le(slot(N7AL, 'K5G'))}; ret"
K5G7AL = (f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; "
          f"db 68 {le(after_call(f'{PRO}; {L0}; lea ecx, [esp+0x10]; call K7AL', N7AL))}; ret")
# (the segment of a memory operand) `mov dword ss:[esp], K6G`: ss:, ds:, es: and cs: are the flat space, but F4 and
# _oe_flow skipped any operand with a segment; and `mov ss:[0x700f00], esp` passed as the SEH record's `mov fs:[0], esp`
N7S = ["K6G", "K7S"]
K6G7S = gadget(after_call(f"{PRO}; {L0}; call K7S", N7S))
K7SE = "db 8d 64 24 14; db 36 89 25 00 0f 70 00; db 8d 64 24 ec; xor eax, eax; ret"  # lea esp,[esp+0x14]; mov ss:[g], esp
K7SE0 = "db 8d 64 24 14; db 8d 64 24 ec; xor eax, eax; ret"
# (the true extent of a write) fxsave writes 512 bytes, capstone gives 4: st0 at +32 lands on the return address with
# fxsave [esp-0x20] (16-byte aligned at the harness's first entry esp); the caller's frame is 0x220 bytes, L above it
N7X = ["K6G", "K6Z", "K7X"]
PRO7X, L7X = "db 81 ec 20 02 00 00", "db c7 84 24 10 02 00 00 00 00 00 00"  # sub esp, 0x220; mov dword [esp+0x210], 0
K6G7X = (f"lea eax, [esp+0x210]; mov [0x700f00], eax; xor eax, eax; db 68 {le(after_call(f'{PRO7X}; {L7X}; call K7X', N7X))}; "
         "ret")
K6Z7X = "db " + " ".join(f"{(((1 << 62) | (slot(N7X, 'K6G') >> 1)) >> (8 * i)) & 0xff:02x}" for i in range(8))
K7X = "db df 2d {z}; db 0f ae 84 24 {o}; xor eax, eax; ret"  # fild qword [K6Z]; fxsave [esp + o]


def fxsave_pair(o):
    sw = ("mov ecx, [esp+0x224]; mov [esp+0x210], ecx; mov edx, [eax]",
          "mov ecx, [esp+0x224]; mov edx, [eax]; mov [esp+0x210], ecx")
    return tuple(f"{PRO7X}; {L7X}; call K7X; {G}; {s}; mov eax, edx; db 81 c4 20 02 00 00; ret" for s in sw) + (
        {"K7X": K7X.format(z=le(slot(N7X, "K6Z")), o=o), "K6G": K6G7X, "K6Z": K6Z7X},)


# (an esp write capstone does not list) `enter 0, 0` pushes ebp, which K7N set to the gadget's address, so the ret,
# which Func.depths and jt_stack_check take at the entry esp, pops it; the gadget gives ebp back from ecx
N7EN = ["K7G", "K7N"]
K7G = f"mov ebp, ecx; lea eax, [esp+0x14]; mov [0x700f00], eax; xor eax, eax; xor ecx, ecx; ret"
K7N = f"mov ecx, ebp; mov ebp, {hex(slot(N7EN, 'K7G'))}; db c8 00 00 00; ret"
K7N0 = f"mov ecx, ebp; mov ebp, {hex(slot(N7EN, 'K7G'))}; mov ebp, ecx; xor ecx, ecx; ret"
# unit fx5's group 2, neighbours of N_mul_flags, N_known_count_subreg and N_seh_reload (each PROVEN on worker/aud6a):
# K8A returns its own esp0 - 4 + 0x18, &L, through an instruction whose implicit operands, partial writes or flags
# _oe_flow missed; each control has a constant where the case has the address (FX5_G2)
FX8 = "mov eax, ebx; db 83 c0 18; xor ecx, ecx; xor edx, edx; xor esi, esi; xor edi, edi; xor ebx, ebx; ret"
K8 = {
    # a nested callee's write of a given address into ebx: _oe_flow took eax, ecx and edx back from it, no other
    "callee_ebx": "{a}lea ecx, [esp-4]; call K8B; mov eax, ebx; db 83 c0 18; xor ebx, ebx; xor ecx, ecx; ret",
    # div's edx (the dividend's high half): edx:eax / 2^30, shifted back
    "div_edx": "{a}lea edx, [esp-4]; xor eax, eax; mov ecx, 0x40000000; db f7 f1; db c1 e8 02; db 83 c0 18; "
               "xor edx, edx; xor ecx, ecx; ret",
    # lahf writes ah only (capstone's ah: the else branch took eax as written whole)
    "lahf_partial": "{a}lea eax, [esp-4]; xor ecx, ecx; db 9f; db 0d 00 ff 00 00; db 83 c0 18; ret",
    # cwd writes dx only (edx was taken as made from eax alone)
    "cwd_partial": "{a}lea edx, [esp-4]; xor eax, eax; db 66 99; db 81 ca 98 ff 00 00; mov eax, edx; db 83 c0 18; "
                   "xor edx, edx; ret",
    # mul r/m8 writes ax only (edx was taken as written)
    "mul8_edx": "{a}lea edx, [esp-4]; mov eax, 2; mov ecx, 3; db f6 e1; mov eax, edx; db 83 c0 18; xor edx, edx; "
                "xor ecx, ecx; ret",
    # lodsb keeps eax's other bytes ([TABLE + 0x98] is 0x98, the address's low byte at esp0 0x1fffc0)
    "lods_partial": "{a}lea eax, [esp-4]; mov esi, " + hex(BASE + TABLE + 0x98) + "; db ac; db 83 c0 18; "
                    "xor esi, esi; ret",
    # xlatb reads [ebx + al], here a cell of its own frame holding the address: its low byte, the rest a constant (the
    # cell cleared before the ret, unit fx6: an address left in the dead frame is refused by DEAD_STALE, which would
    # make the case pin that and not OE_IMPLICIT)
    "xlat_frame": "{a}lea ecx, [esp-4]; mov [esp-8], ecx; lea ebx, [esp-8]; xor eax, eax; db d7; "
                  "db 0d 00 ff 1f 00; db 83 c0 18; db c7 44 24 f8 00 00 00 00; xor ebx, ebx; xor ecx, ecx; ret",
    # flags from implicit operands or writes the old code did not see, the address rebuilt bit by bit as MULRB6
    # does: sahf (ZF from ah), cmpxchg (ZF of eax against edx), scasd (ZF of eax against [edi]), shr by cl (a count
    # that may be 0: its flags were taken as not written)
    "sahf_flags": "{a}lea ecx, [esp-4]; xor ebx, ebx; mov edi, 0x4000; mov esi, 32; LP:; mov eax, ecx; "
                  "db 25 00 40 00 00; db 9e; jne SK; db 09 fb; SK:; db d1 c9; db d1 c7; db 4e; jne LP; " + FX8,
    "cmpxchg_flags": "{a}lea ecx, [esp-4]; xor ebx, ebx; mov edi, 4; xor esi, esi; LP:; mov eax, ecx; db 21 f8; "
                     "xor edx, edx; db 0f b1 f2; je SK; db 09 fb; SK:; db d1 e7; jne LP; " + FX8,
    "scasd_flags": "{a}lea ecx, [esp-4]; db c7 05 10 0f 70 00 00 00 00 00; xor ebx, ebx; mov esi, 4; LP:; "
                   "mov eax, ecx; db 21 f0; mov edi, 0x700f10; db af; je SK; db 09 f3; SK:; db d1 e6; jne LP; " + FX8,
    "shcl_flags": "{a}lea edx, [esp-4]; mov ecx, 1; xor ebx, ebx; mov esi, 4; LP:; mov eax, edx; db 21 f0; "
                  "xor edi, edi; db d3 e8; je SK; db 09 f3; SK:; db d1 e6; jne LP; " + FX8,
}
K8B, K8B0 = "mov ebx, ecx; xor ecx, ecx; ret", "mov ebx, 0x700f10; xor ecx, ecx; ret"
K8C = {"callee_ebx": None, "div_edx": "mov edx, 0x1234", "lahf_partial": "mov eax, 0x1234",
       "cwd_partial": "mov edx, 0x1234", "mul8_edx": "mov edx, 0x1234", "lods_partial": "mov eax, 0x1234",
       "xlat_frame": None, "sahf_flags": "mov ecx, 0x1234", "cmpxchg_flags": "mov ecx, 0x1234",
       "scasd_flags": "mov ecx, 0x1234", "shcl_flags": "mov edx, 0x1234"}


def k8(name, control=False):
    body = K8[name].format(a="")
    if control and name == "xlat_frame":  # (ebx a clean pointer: the table)
        return f"mov ebx, {hex(BASE + TABLE)}; mov eax, 0x34; db d7; db 0d 00 ff 1f 00; db 83 c0 18; xor ebx, ebx; " \
               "xor ecx, ecx; ret"
    if control and K8C[name]:
        lea = body.split(";")[0]
        body = body.replace(lea, K8C[name], 1)
    return body


# std: the second stosd steps down onto its return address, where _oe_flow took it upwards into its argument cells
N8S = ["K6G", "K8S"]
A8S = after_call(f"{PRO}; {L0}; db 6a 00; db 6a 00; call K8S", N8S)
K8S = (f"lea edi, [esp+4]; db fd; mov eax, {hex(slot(N8S, 'K6G'))}; db ab; db ab; db fc; xor edi, edi; xor eax, eax; "
       "ret 8")
K8S0 = f"lea edi, [esp+4]; mov eax, {hex(slot(N8S, 'K6G'))}; db ab; db ab; xor edi, edi; xor eax, eax; ret 8"
# the direction flag across a call: K8D sets it and calls K8S1 (K8S without std), whose stosd steps down onto its
# return address; control: cld before the call. The gadget gives back the four bytes of K8D's frame first
K8S1 = K8S0
K8D = "db fd; db 6a 00; db 6a 00; call K8S1; db fc; xor eax, eax; ret"
K8D0 = "db fd; db 6a 00; db 6a 00; db fc; call K8S1; xor eax, eax; ret"
N8D = ["K6G", "K8D", "K8S1"]
A8D = after_call(f"{PRO}; {L0}; call K8D", N8D)
K6G8D = f"db 83 c4 04; lea eax, [esp+0x10]; mov [0x700f00], eax; xor eax, eax; db 68 {le(A8D)}; ret"
K8S1D = f"lea edi, [esp+4]; mov eax, {hex(slot(N8D, 'K6G'))}; db ab; db ab; xor edi, edi; xor eax, eax; ret 8"
# SEH one level down: K8E installs its record (fs:[0] = its esp), K8F reads it back and stores &L (fs:[0] + 0x18);
# control: no record installed (K8F reads the old one, clean)
SEH8 = "db 64 ff 35 00 00 00 00; db 64 89 25 00 00 00 00; call K8F; db 64 8f 05 00 00 00 00; xor eax, eax; ret"
K8E, K8E0 = SEH8, SEH8.replace("db 64 89 25 00 00 00 00; ", "")
K8F = "db 64 a1 00 00 00 00; db 83 c0 18; mov [0x700f00], eax; xor eax, eax; ret"
# the TEB's own linear address, fs:[0x18]: K8F2 reads the record through it, a flat load (control: no record)
K8F2 = "db 64 a1 18 00 00 00; mov eax, [eax]; db 83 c0 18; mov [0x700f00], eax; xor eax, eax; ret"
# bts with a register bit offset (a bit string) writes [esp-0x20 + offset / 8]: here bits 8 and 11 of its return
# address (F's after-call address, 0x7000..: plus 0x900, into K6G's slot, a sled then the gadget), where
# oe_mem_written took the four bytes at [esp-0x20]; control: bts with immediate offsets (within the dword)
N8T = ["K6G", "K8T"]
K8T = "mov eax, 0x108; db 0f ab 44 24 e0; mov eax, 0x10b; db 0f ab 44 24 e0; xor eax, eax; ret"
K8T0 = "db 0f ba 6c 24 e0 08; db 0f ba 6c 24 e0 0b; xor eax, eax; ret"
K6G8T = "db " + " ".join(["90"] * 0x30) + "; " + gadget(after_call(f"{PRO}; {L0}; call K8T", N8T))
# pins: F1 (KAV4: as KAV2, but its own return address cell left intact, so F2 does not refuse it), F4's push above the
# entry esp, F5's write through a register over the return address, F3's rep through its own esp over it
KAV4 = ("pop edx; pop eax; call KZ; db 83 ec 08; mov eax, [esp+4]; mov ecx, [esp+8]; mov [eax], ecx; "
        "xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
N6U = ["K6G", "K6U"]
K6G6U = gadget(after_call(f"{PRO}; {L0}; call K6U", N6U))
N6T = ["K6G", "K6T"]
K6G6T = gadget(after_call(f"{PRO}; {L0}; call K6T", N6T))
N6W = ["K5G", "K6W"]
K5G6W = f"mov [0x700f00], ecx; xor ecx, ecx; xor eax, eax; db 68 {le(after_call(f'{PRO}; {L0}; lea ecx, [esp+0x10]; call K6W', N6W))}; ret"
REPW6 = ("mov edx, ecx; lea edi, [esp-4]; mov eax, {g}; mov ecx, {n}; db f3 ab; mov ecx, edx; xor edx, edx; xor edi, edi; "
         "xor eax, eax; ret")
# (more pins: F5's store of an address outside the frame, its check of what a tail-called target returns, an address in
# an SSE instruction, a call at a depth not known while holding an address)
K6O = "lea eax, [esp-4]; db 83 c0 18; mov [0x700f00], eax; xor eax, eax; ret"  # its local's address + 0x18 in the global
K6O0 = "lea eax, [esp-4]; db 83 c0 18; xor eax, eax; ret"
K6H = "lea eax, [esp-4]; jmp K6I"
K6J = "lea eax, [esp-4]; db 66 0f 6e c0; db 66 0f 7e c1; db 83 c1 18; mov eax, ecx; xor ecx, ecx; ret"  # movd there and back
K6Y = "push ebp; mov ebp, esp; db 83 e4 f0; lea eax, [ebp-4]; call K6L; mov esp, ebp; pop ebp; ret"  # and esp, -16


# unit aud7a (2026-12-30), the audit of unit fx5's fixes (worker/fx5, 322970c5): open counterexamples (AUD7A_OPEN), two
# boundaries (AUD7A_ASSUMED) and pins of checks no case pinned (AUD7A_PINS). The callers' frame as above: the callee's
# entry esp is the caller's esp - 4, so its esp0 + 0x14 is the caller's &L.
# fxrstor reads 512 bytes, capstone gives its operand 4: _oe_flow's load sees the first cell only, so the address K9F
# stores in xmm0's slot of the image ([esp-0x200] + 160) comes back through `movd eax, xmm0` as no address; + 0x114 is
# the caller's &L (the operand is 16-byte aligned at one esp0 of the four: the Emu ends the others as a #GP, the same
# on both sides). Control: 0 stored in the slot
K9F = ("lea ecx, [esp-0x100]; db 89 8c 24 a0 fe ff ff; xor ecx, ecx; db c7 84 24 18 fe ff ff 80 1f 00 00; "  # [esp-0x160]
       "db 0f ae 8c 24 00 fe ff ff; db 66 0f 7e c0; db 05 14 01 00 00; ret")  # (MXCSR 0x1f80); fxrstor; movd; add 0x114
K9F0 = K9F.replace("lea ecx, [esp-0x100]; db 89 8c 24 a0 fe ff ff; xor ecx, ecx", "db c7 84 24 a0 fe ff ff 00 00 00 00")
# fs:[0x18], the TEB's linear address, loaded before the SEH record is installed (tib_load refuses that load only while
# the fs: cells hold an address); the record read back through it by a flat load; control: no record installed
K9T = ("db 64 a1 18 00 00 00; db 64 8b 15 00 00 00 00; db 64 89 25 00 00 00 00; mov ecx, [eax]; "
       "db 64 89 15 00 00 00 00; db 83 c1 14; mov eax, ecx; xor ecx, ecx; xor edx, edx; ret")
K9T0 = K9T.replace("db 64 89 25 00 00 00 00; ", "")
K9TC = K9T.replace("db 64 a1 18 00 00 00", "xor eax, eax")  # (the TEB's address from anywhere: here linear 0, a constant)
# DEAD_FRAME: K9L leaves its local's address in its dead frame (oe_summary's fourth, which NOCAP's nc_call and
# Func.find_escape do not read); the function proved pops it after `sub esp, 8`, or its next callee K9R reads it as its
# uninitialised local, and adds a constant (its &L). Control: K9L leaves 0 there
K9L = "lea eax, [esp-4]; mov [esp-4], eax; xor eax, eax; ret"
K9L0 = "db c7 44 24 fc 00 00 00 00; xor eax, eax; ret"
K9R = "mov eax, [esp-4]; db 83 c0 18; ret"
# _oe_flow's store of fewer than 4 bytes at a cell's own offset: the cell takes the new bytes' value and loses the old
# one, whose other bytes stay in memory (`mov byte [esp-8], 0xa8` over esp0 - 4 leaves the caller's &L at the first
# esp0: 0x1fffa8); in its own cell, and in a dead cell its callee K9Q left; control: the cell 0 first
K9B = "lea eax, [esp-4]; mov [esp-8], eax; db c6 44 24 f8 a8; mov eax, [esp-8]; ret"
K9B0 = "lea eax, [esp-4]; db c7 44 24 f8 00 00 00 00; db c6 44 24 f8 a8; mov eax, [esp-8]; ret"
K9Q = K9L
K9P = "call K9Q; db c6 44 24 f8 a8; mov eax, [esp-8]; ret"
# _oe_flow's call gives a callee its caller's cells above esp only where `cells` has one: K9A's cells allocated by `sub
# esp, 8` and not written read as stale in K9A (K9L's dead local's address) but as no address in K9C (load_at, o >= 0);
# K9C returns its first argument + 0x1c. Control: K9L0
K9A = "call K9L; sub esp, 8; call K9C; db 83 c4 08; ret"
K9C = "mov eax, [esp+4]; db 83 c0 1c; ret"
# esp's low 16 bits through sp: rd() takes any part of esp as no address, F4 checks ESP and EBP operands only; the high
# 16 bits from the stack's base, fs:[4] (64K-aligned, here 0x200000, with esp less than 64K below it). Control: cx (0)
K9S = ("db 64 8b 0d 04 00 00 00; db 49; db 81 e1 00 00 ff ff; "  # mov ecx, fs:[4]; dec ecx; and ecx, 0xffff0000
       "db 0f b7 c4; db 83 c0 14; db 0f b7 c0; db 09 c8; xor ecx, ecx; ret")  # movzx eax, sp; add eax, 0x14; movzx; or
K9S0 = K9S.replace("db 0f b7 c4", "db 0f b7 c1")
# the /GS idiom one level down: K9G (given nothing) stores esp ^ cookie in its cell C ([esp+4] after `sub esp, 8`),
# which _oe_flow takes as no address (`k in cookie`); its callee K9H, called with no `add esp` after it (so C is in its
# argument area), reads C and the cookie ([0x700f10]) and gets K9G's esp back, + 0x1c the caller's &L. Control: K9H
# returns 0. (The same in the function proved, C_cookie_read_back below, is refused: NOCAP's Exec taints the cell.)
K9G = ("db 83 ec 08; mov eax, [0x700f10]; db 31 e0; mov [esp+4], eax; call K9H; "
       "mov ecx, [esp+4]; db 31 e1; call K9K; db 83 c4 08; ret")
K9H = "mov eax, [esp+8]; db 33 05 10 0f 70 00; db 83 c0 1c; ret"
K9H0 = "mov eax, [esp+8]; db 33 05 10 0f 70 00; xor eax, eax; ret"
K9K = "db 3b 0d 10 0f 70 00; ret"  # cmp ecx, [0x700f10]; ret (__security_check_cookie's first instruction)
COOK9 = "mov eax, [0x700f10]; db 31 e0; mov [esp+0x1c], eax"  # the prologue: C = [esp+0x1c]
EPI9 = "mov ecx, [esp+0x1c]; db 31 e1; call K9K"  # the epilogue
K9J = "mov eax, [esp+0x20]; db 33 05 10 0f 70 00; db 83 c0 10; ret"  # C and the cookie: the caller's esp, + 0x10 its &L


def cookie_pair(k):
    return tuple(f"{PRO}; {COOK9}; {L0}; call K9J; mov [0x700f00], eax; {EPI9}; {G}; {sw}; {END}" for sw in (SW_O, SW_S)) \
        + ({"K9J": k, "K9K": K9K},)


# the boundaries: the stack's base from the TIB (fs:[4]) minus a constant is the caller's &L at the depth the run has
K9V = "db 64 a1 04 00 00 00; db 83 e8 58; ret"
# pins: DF set by a nested callee that returns (K9E: std; ret), then K9D's stosd steps down onto its return address; DF
# set before a tail jump (K9U) to K9W, whose stosd does; a load into cl (`mov cl, [T + 2]`, no handler sets kc: the
# general drop); a callee leaving its SEH record installed (K9X) and the next one reading fs:[0] (K9Y); N_scan_count with
# esi cleared too (the old branch gave esi the count, which refused the case without the fix); a tail-called target
# leaving its own local's address in its argument cell (DEAD_FRAME); an 8-bit write of a register holding an address
N9D = ["K6G", "K9D", "K9E"]
K9D = (f"call K9E; lea edi, [esp+4]; mov eax, {hex(slot(N9D, 'K6G'))}; db ab; db ab; db fc; xor edi, edi; xor eax, eax; "
       "ret 8")
K6G9D = gadget(after_call(f"{PRO}; {L0}; db 6a 00; db 6a 00; call K9D", N9D))
N9U = ["K6G", "K9U", "K9W"]
K9W = f"lea edi, [esp+4]; mov eax, {hex(slot(N9U, 'K6G'))}; db ab; db ab; xor edi, edi; xor eax, eax; ret 8"
K6G9U = gadget(after_call(f"{PRO}; {L0}; db 6a 00; db 6a 00; call K9U", N9U))
K9X = "db 64 89 25 00 00 00 00; xor eax, eax; ret"
K9X0 = "db 64 8b 0d 00 00 00 00; db 64 89 25 00 00 00 00; db 64 89 0d 00 00 00 00; xor ecx, ecx; xor eax, eax; ret"
K9Y = "db 64 a1 00 00 00 00; db 83 c0 14; ret"
SCAN9 = SCAN6.replace("xor edi, edi; ret", "xor edi, edi; xor esi, esi; ret")
K9M, K9N = "jmp K9N", "lea eax, [esp-4]; mov [esp+4], eax; xor eax, eax; ret"
K9N0 = "db c7 44 24 04 00 00 00 00; xor eax, eax; ret"
K9Z, K9Z0 = "lea eax, [esp-4]; db b0 a8; ret", "lea eax, [esp-4]; xor eax, eax; db b0 a8; ret"  # mov al, 0xa8
# the x87 data pointer: `fld dword [esp-4]` records esp0 - 4 in FDP, which fnstenv stores at +20 (fnsave and fxsave
# store it too); read back, + 0x18 the caller's &L. Control: fld from a global, FDP 0x700f04
K9I = ("db c7 44 24 fc 00 00 00 00; db d9 44 24 fc; db d9 74 24 c0; db dd d8; "  # fld [esp-4]; fnstenv [esp-0x40]; fstp
       "mov eax, [esp-0x2c]; db 83 c0 18; ret")
K9I0 = K9I.replace("db d9 44 24 fc", "db d9 05 04 0f 70 00")
K9IN = "db db e3; " + K9I  # (unit fx6: fninit first, FDP 0, then the fld of its local sets it: N_fdp_after_clear)

# unit fx6 (2026-12-30), the neighbours of aud7a's cases. frstor reads 108 bytes, capstone gives 4: K10R puts an address
# in st0's image (+28, with the control word all masked, TOP 0 and every tag valid), frstor, then stores st0 whole and
# reads its low dword back, + 0x114 the caller's &L. Control: 0 in st0's image
FRS10 = ("db c7 44 24 80 7f 03 00 00; db c7 44 24 84 00 00 00 00; db c7 44 24 88 00 00 00 00; "  # CW 0x37f, SW, TW 0
         "db c7 44 24 a0 00 00 00 80; db c7 44 24 a4 ff 3f 00 00; "  # st0's high significand (integer bit) and exponent
         "db dd 64 24 80; db db 7c 24 e0; mov eax, [esp-0x20]; db 05 14 01 00 00; ret")  # frstor; fstp tbyte; + 0x114
K10R = "lea ecx, [esp-0x100]; db 89 4c 24 9c; xor ecx, ecx; " + FRS10  # mov [esp-0x64], ecx (st0's low dword)
K10R0 = "db c7 44 24 9c 00 00 00 00; " + FRS10
# the x87 data pointer from the function proved itself: `fld dword [esp+0x10]` (L), then a callee given nothing stores
# FDP with fnstenv and returns it (its caller's &L); control: fninit before the fnstenv
K10F = "db d9 74 24 c0; mov eax, [esp-0x2c]; ret"
K10F0 = "db db e3; db d9 74 24 c0; mov eax, [esp-0x2c]; ret"
# FDP after a nested call: K10G clears it (fninit), then calls K10H, whose fld of its own local sets FDP to an address of
# its dead frame; fnstenv stores it, + 0x1c the caller's &L. Control: fninit after the call
K10H = "db c7 44 24 fc 00 00 00 00; db d9 44 24 fc; db dd d8; ret"
K10G = "db db e3; call K10H; db d9 74 24 c0; mov eax, [esp-0x2c]; db 83 c0 1c; ret"
K10G0 = "call K10H; db db e3; db d9 74 24 c0; mov eax, [esp-0x2c]; db 83 c0 1c; ret"
# stosb over a cell holding an address: its other bytes stay (N_partial_store_cell through the string branch, which
# set the cell to al's value); control: 0 in the cell first
K10B = ("lea eax, [esp-4]; mov [esp-8], eax; xor eax, eax; db b0 a8; lea edi, [esp-8]; db aa; mov eax, [esp-8]; "
        "xor edi, edi; ret")
K10B0 = K10B.replace("mov [esp-8], eax", "db c7 44 24 f8 00 00 00 00")

# the kernel (int 0x2e, sysenter): code the check cannot read, given esp; here it stores esp in a CONTEXT whose address
# is in ecx (NtGetContextThread's Esp at +0xc4), read back, + 0x14 the caller's &L. Control: no int, the cell 0
K10K = "lea ecx, [esp-0x300]; db cd 2e; mov eax, [esp-0x23c]; db 83 c0 14; xor ecx, ecx; ret"
K10K0 = "db c7 84 24 c4 fd ff ff 00 00 00 00; mov eax, [esp-0x23c]; db 83 c0 14; ret"

# group 2. A /GS callee given nothing leaves its cookie cell, the secret xor its esp, in its dead frame; the function
# proved pops it after `sub esp, 8`, xors the secret back and adds a constant, its &L (DEAD_FRAME's dead cells, with the
# cookie's value followed). Control: the cell written (`push 0`) before the pop
K10C = ("db 83 ec 08; mov eax, [0x700f10]; db 31 e0; mov [esp+4], eax; mov eax, 0; mov ecx, [esp+4]; db 31 e1; "
        "call K9K; db 83 c4 08; ret")
CD10 = "db 83 ec 08; pop eax; db 83 c4 04; db 33 05 10 0f 70 00; db 83 c0 1c; mov [0x700f00], eax"
CD10_0 = "db 6a 00; pop eax; db 33 05 10 0f 70 00; db 83 c0 1c; mov [0x700f00], eax"
# the TIB's address: K10T returns fs:[0x18] to the function proved, which hands it to K10U (given nothing: a clean value
# in NOCAP's terms), which installs an SEH record and reads it back through the pointer (+ 0x14: the caller's &L); and
# one level down, K10V loads it and calls K10W with it in ecx. Controls: fs:[0], a field the table shows holding no
# pointer into the TIB, in its place
K10T = "db 64 a1 18 00 00 00; ret"
K10T0 = "db 64 a1 00 00 00 00; ret"
SEH10 = "db 64 8b 15 00 00 00 00; db 64 89 25 00 00 00 00; mov eax, [ecx]; db 64 89 15 00 00 00 00; "
K10U = SEH10 + "db 83 c0 14; xor ecx, ecx; xor edx, edx; ret"
K10W = SEH10 + "db 83 c0 18; xor ecx, ecx; xor edx, edx; ret"
K10V = "db 64 8b 0d 18 00 00 00; call K10W; ret"
K10V0 = "db 64 8b 0d 00 00 00 00; call K10W; ret"
# "a frame address is never 0" only in the frame: K10Z tests esp - 0x1fff94, 0 at the first esp0, and returns the
# caller's &L when it is; NOCAP's NONNULL the same with the function proved's esp - 0x1fff98 as K10N's argument.
# Controls: esp itself, and &L
K10Z = "db 8d 84 24 6c 00 e0 ff; test eax, eax; jne LZ; mov eax, 0x1fffa8; jmp LE; LZ:; xor eax, eax; LE:; ret"
K10Z0 = K10Z.replace("db 8d 84 24 6c 00 e0 ff", "db 8d 04 24")
K10N = "mov eax, [esp+4]; test eax, eax; jne LZ; mov eax, 0x1fffa8; jmp LE; LZ:; xor eax, eax; LE:; ret"
K10Q = K10Z.replace("test eax, eax", "db 83 f8 00")  # (`cmp eax, 0`: the clause live before unit fx6 too)
# the difference rule at an aligned esp (unit aud7a's point): K10D's esp after `and esp, -16` less its ebp (esp0 - 4)
# is minus esp0's low bits, 0 at the first esp0 only: then it returns the caller's &L; refused before the rule (the
# lea at a depth not known). Control: no alignment (the difference 0 at every esp0), compared with 0x10
K10D = ("push ebp; mov ebp, esp; db 83 e4 f0; db 8d 04 24; db 8d 4d 00; db 29 c8; mov esp, ebp; pop ebp; "
        "xor ecx, ecx; test eax, eax; jne LZ; mov eax, 0x1fffa8; jmp LE; LZ:; xor eax, eax; LE:; ret")
K10D0 = K10D.replace("db 83 e4 f0; ", "").replace("test eax, eax", "db 83 f8 10")
NN10 = "db 8d 8c 24 68 00 e0 ff; push ecx; call K10N; db 83 c4 04; mov [0x700f00], eax"
# the same in an aligned frame (L at the aligned base's [esp+0x10], 0x1fffa0 at the first esp0): esp - 0x1fff90 is 0
# there, K10N2 then returns &L. Control: &L itself (NONNULL's aligned base, LevelManager::FindFinalBossPositions's)
K10N2 = K10N.replace("0x1fffa8", "0x1fffa0")
AL10 = ebp_frame("db 83 e4 f0; sub esp, 0x20; db c7 44 24 10 00 00 00 00",
                 "db 8d 8c 24 70 00 e0 ff; push ecx; call K10N; db 83 c4 04; mov [0x700f00], eax",
                 "mov [esp+0x10], ecx; mov edx, [eax]", "mov edx, [eax]; mov [esp+0x10], ecx")
# the hole (N_stale_above_esp) read by a string move: K10M copies the cell above its entry esp with `rep movsd` and
# reads the copy (the caller's &L after + 0x1c). Control: K9L0 leaves 0 there
K10M = ("push esi; push edi; mov edx, [esp+0xc]; lea esi, [esp+0xc]; lea edi, [esp-8]; mov ecx, 1; db f3 a5; "
        "mov eax, [esp-8]; "
        "db 83 c0 1c; pop edi; pop esi; xor ecx, ecx; xor edx, edx; ret")
K10A = "call K9L; sub esp, 8; call K10M; db 83 c4 08; ret"
# (unit fx10, one reader of cells: a rep's read is load_at's of the bytes its count gives) K22R copies two cells from
# its entry esp, its return address and the hole above it, with `rep movsd` and reads the second copy (the caller's &L
# after + 0x1c); a read of the first unit's bytes alone misses it. Control: K9L0 leaves 0 there
K22R = ("push esi; push edi; lea esi, [esp+8]; lea edi, [esp-0x10]; mov ecx, 2; db f3 a5; mov eax, [esp-0xc]; "
        "db 83 c0 1c; pop edi; pop esi; xor ecx, ecx; ret")
K22RA = "call K9L; sub esp, 8; call K22R; db 83 c4 08; ret"
# a join in the hole: K10J writes the cell above its entry esp on one path only (the global 0), then reads it
# (the caller's &L after + 0x1c; oe_absent's hole at the join; the global 0xCCCCCCCC). Control: K9L0 leaves 0 there
K10J = ("mov ecx, [0x700f04]; test ecx, ecx; jne LS; db c7 44 24 04 00 00 00 00; LS:; mov eax, [esp+4]; db 83 c0 1c; "
        "xor ecx, ecx; ret")
K10H2 = "call K9L; sub esp, 8; call K10J; db 83 c4 08; ret"
# a store through the TIB's address: K10S installs an SEH record by `mov [eax], ecx` with eax fs:[0x18], reads fs:[0]
# back (+ 0x1c, the caller's &L). Control: a constant stored so. K10Y: fs:[0x18] stored (0) on one path only, then the
# record read through it (the join's field not stored on the other path, oe_tib_absent). Control: the record not
# installed
K10S = ("db 64 a1 18 00 00 00; db 64 8b 15 00 00 00 00; lea ecx, [esp-8]; mov [eax], ecx; db 64 8b 0d 00 00 00 00; "
        "db 64 89 15 00 00 00 00; db 83 c1 1c; mov eax, ecx; xor ecx, ecx; xor edx, edx; ret")
K10S0 = K10S.replace("lea ecx, [esp-8]", "mov ecx, 0x1234")
K10Y = ("db 64 8b 15 00 00 00 00; db 64 89 25 00 00 00 00; mov ecx, [0x700f04]; test ecx, ecx; jne LS; "
        "db 64 c7 05 18 00 00 00 00 00 00 00; LS:; db 64 a1 18 00 00 00; mov ecx, [eax]; db 64 89 15 00 00 00 00; "
        "db 83 c1 14; mov eax, ecx; xor ecx, ecx; xor edx, edx; ret")
K10Y0 = K10Y.replace("db 64 89 25 00 00 00 00; ", "")
# K10S2: the record written through it in two 16-bit halves (a store not of a whole cell: the fs: cells not known);
# K10S3: through eax, the TIB's address on the path taken (the global 0xCCCCCCCC) or a local's, at +8, fs:[8] read
# back (+ 0x34, the caller's &L). Controls: a constant
K10S2 = ("db 64 a1 18 00 00 00; db 64 8b 15 00 00 00 00; push edx; lea ecx, [esp-8]; db 66 89 08; db c1 e9 10; "
         "db 66 89 48 02; db 64 8b 0d 00 00 00 00; pop edx; db 64 89 15 00 00 00 00; db 83 c1 20; mov eax, ecx; "
         "xor ecx, ecx; xor edx, edx; ret")
K10S20 = K10S2.replace("lea ecx, [esp-8]", "mov ecx, 0x1234")
K10S3 = ("db 8d 44 24 f0; mov ecx, [0x700f04]; test ecx, ecx; je LJ; db 64 a1 18 00 00 00; LJ:; db 8d 54 24 e0; "
         "mov [eax+8], edx; db 64 8b 0d 08 00 00 00; db 83 c1 34; mov eax, ecx; xor ecx, ecx; xor edx, edx; ret")
K10S30 = K10S3.replace("db 8d 54 24 e0", "mov edx, 0x1234")
# the hole read by a rep compare: K10E scans the byte of the cell above its entry esp (K9L's dead local's address,
# 0x8c at the first esp0) and returns the caller's &L on a match. Control: K9L0 leaves 0 there
K10E = ("push edi; mov edx, [esp+0x10]; lea edi, [esp+8]; mov ecx, 1; mov eax, 0x8c; xor edx, edx; db f2 ae; jne LZ; "
        "mov eax, 0x1fffa8; "
        "jmp LE; LZ:; xor eax, eax; LE:; pop edi; xor ecx, ecx; xor edx, edx; ret")
K10E2 = "call K9L; sub esp, 8; call K10E; db 83 c4 08; ret"
# a pin of tib_store's displacement: a clean store at fs:[0x14] keeps the record fs:[0] holds; read back, + 0x14 the
# caller's &L. Control: the record not installed
K10X = ("db 64 8b 15 00 00 00 00; db 64 89 25 00 00 00 00; db 64 c7 05 14 00 00 00 00 00 00 00; db 64 a1 00 00 00 00; "
        "db 64 89 15 00 00 00 00; db 83 c0 14; xor edx, edx; ret")
K10X0 = K10X.replace("db 64 89 25 00 00 00 00; ", "")

# name: (original, ours, callees, a counterexample (True) or its control (False))
# unit aud9a (2026-12-30), the audit of unit fx6's fixes (worker/fx6, b29940e5): open counterexamples (AUD9A_OPEN). The
# callers' frame as above: a callee's entry esp is its caller's esp - 4 (its esp0 + 0x14 the caller's &L); a gadget
# (K6G) builds &L when a rewritten return address sends a ret to it.
# 1. a nested callee's clean byte store into its own argument cell, which its caller's flow does not see (the call
# leaves `cells` as they were): K11A keeps its own esp0 - 4 in its outgoing argument cell, exact; K11B writes the
# cell's low byte (0x9c: at one esp0 K11A's return address cell); K11A reads it back and writes the gadget through it.
# Control: K11B writes its second argument cell
N11A = ["K11A", "K11B", "K6G"]
K6G11A = gadget(after_call(f"{PRO}; {L0}; call K11A", N11A))
K11A = (f"db 83 ec 08; lea eax, [esp+4]; mov [esp], eax; call K11B; mov eax, [esp]; db c7 00 {le(slot(N11A, 'K6G'))}; "
        "db 83 c4 08; xor eax, eax; ret")
K11B, K11B0 = "db c6 44 24 04 9c; ret", "db c6 44 24 08 9c; ret"
# 2. a segment register loaded with the flat selector (0x23, ss's on Windows; the Emu's segments all have base 0) makes
# fs: flat: F4 skips every fs:/gs: write and _oe_flow's store of a clean value there is a tib_store, so `mov dword
# fs:[esp], K6G` is no write of its return address in the model (lfs, lgs; `pop fs` the stack prover refuses, `mov fs,
# r` only an internal error, Exec.wr_reg's KeyError). Control: fs:[esp-4], a dead cell (unit fx7: and the far pointer
# read by a plain load, as a segment load is refused now in every mode, oe_kernel)
N11F = ["K11F", "K6G"]
K6G11F = gadget(after_call(f"{PRO}; {L0}; call K11F", N11F))
K11F = (f"db 6a 23; db 6a 00; db 0f b4 0c 24; db 83 c4 08; db 64 c7 04 24 {le(slot(N11F, 'K6G'))}; xor eax, eax; "
        "xor ecx, ecx; ret")  # push 0x23; push 0; lfs ecx, [esp]; add esp, 8; mov dword fs:[esp], K6G
K11F0 = K11F.replace("db 64 c7 04 24", "db 64 c7 44 24 fc").replace("db 0f b4 0c 24", "db 8b 0c 24")
K11G = K11F.replace("db 0f b4 0c 24", "db 0f b5 0c 24").replace("db 64 c7 04 24", "db 65 c7 04 24")  # lgs, gs:
# 3. a string instruction with a 16-bit address (0x67: es:[di]): the string branch takes edi whole, so the cell its stosd
# writes in the model (made 0, exact) is not the one it writes ([di], low memory): the address in [esp-8] stays.
# Control: no prefix
K11D = ("lea eax, [esp-4]; mov [esp-8], eax; lea edi, [esp-8]; xor eax, eax; db 67 ab; mov eax, [esp-8]; db 83 c0 18; "
        "xor edi, edi; ret")
K11D0 = K11D.replace("db 67 ab", "db ab")
# 4. the cells below its esp that a function has entries for (two pushes popped: 0) are kept across a call, whose frame
# lies there (K9L leaves its own address over the second): the pop after `sub esp, 8` reads the entry, not stale.
# Control: K9L0
K11C = "db 6a 00; db 6a 00; pop eax; pop eax; call K9L; db 83 ec 08; pop eax; db 83 c4 04; db 83 c0 1c; ret"
# 5. tib_store keeps an exact fs: cell over a clean store of fewer than 4 bytes, or one with a base: K11T installs its
# record at esp0 - 8, writes fs:[0]'s low byte (0x9c: at one esp0 its return address cell), reads fs:[0] back and
# writes the gadget through it, then restores the record. Control: the byte at fs:[4]
N11T = ["K11T", "K6G"]
K6G11T = gadget(after_call(f"{PRO}; {L0}; call K11T", N11T))
K11T = ("db 64 8b 0d 00 00 00 00; db 83 ec 08; db 64 89 25 00 00 00 00; db 64 c6 05 00 00 00 00 9c; "
        f"db 64 a1 00 00 00 00; db c7 00 {le(slot(N11T, 'K6G'))}; db 64 89 0d 00 00 00 00; db 83 c4 08; xor ecx, ecx; "
        "xor eax, eax; ret")
K11T0 = K11T.replace("db 64 c6 05 00 00 00 00 9c", "db 64 c6 05 04 00 00 00 9c")
K11T2 = K11T.replace("db 64 c6 05 00 00 00 00 9c", "push ecx; xor ecx, ecx; db 64 c6 01 9c; pop ecx")  # fs:[ecx]
# 6. the /GS epilogue's rule (C's value xor esp is the secret wherever C may hold esp ^ cookie) is not monotone: C that
# one path overwrote with 0 (rep stosd from [esp], which does not name C), or that a callee given it cleared (its
# argument cell; the caller's cells are not updated, 1.), holds 0 there, and the epilogue's ecx is esp itself: + 0x1c
# after `add esp, 8` the caller's &L. K9K (`cmp ecx, [A]; ret`, unit aud7a's) returns on a mismatch: the idiom checks
# the check's first instruction only (MSVC's __security_check_cookie would end the process). Controls: eax 0
K11K = ("db 83 ec 08; mov eax, [0x700f10]; db 31 e0; mov [esp+4], eax; mov eax, 0; mov ecx, [0x700f04]; test ecx, ecx; "
        "je SK; lea edi, [esp]; mov ecx, 2; db f3 ab; xor edi, edi; SK:; mov ecx, [esp+4]; db 31 e1; call K9K; "
        "db 83 c4 08; mov eax, ecx; db 83 c0 1c; xor ecx, ecx; ret")
K11K0 = K11K.replace("mov eax, ecx; db 83 c0 1c", "mov eax, 0; db 83 c0 1c")
K11L = ("db 83 ec 08; mov eax, [0x700f10]; db 31 e0; mov [esp+4], eax; call K11M; mov ecx, [esp+4]; db 31 e1; call K9K; "
        "db 83 c4 08; mov eax, ecx; db 83 c0 1c; xor ecx, ecx; ret")
K11L0 = K11L.replace("mov eax, ecx; db 83 c0 1c", "mov eax, 0; db 83 c0 1c")
K11M = "db c7 44 24 08 00 00 00 00; xor eax, eax; ret"  # mov dword [esp+8], 0: its second argument's cell, C
# 7. the TIB's address read by a string instruction or xlatb: the string branch's source for an esi that holds an
# address is the frame's cells, never the fs: cells (rep movsd from fs:[0x18]'s address copies the record, esp0:
# OE_TIBP); xlatb's implicit flat read through a clean ebx (the TIB at a constant, linear 0 here) gets no flat_tib
# (TIB_STRICT): four of them rebuild the record. Controls: no record installed
K11R = ("db 64 a1 18 00 00 00; db 64 8b 15 00 00 00 00; db 64 89 25 00 00 00 00; mov esi, eax; lea edi, [esp-8]; "
        "mov ecx, 1; db f3 a5; db 64 89 15 00 00 00 00; mov eax, [esp-8]; db 83 c0 14; xor esi, esi; xor edi, edi; "
        "xor edx, edx; ret")
K11R0 = K11R.replace("db 64 89 25 00 00 00 00; ", "")
K11X = ("db 64 8b 0d 00 00 00 00; db 64 89 25 00 00 00 00; xor ebx, ebx; "
        "mov eax, 3; db d7; db 0f b6 d0; db c1 e2 08; mov eax, 2; db d7; db 08 c2; db c1 e2 08; mov eax, 1; db d7; "
        "db 08 c2; db c1 e2 08; mov eax, 0; db d7; db 08 c2; db 64 89 0d 00 00 00 00; mov eax, edx; db 83 c0 14; "
        "xor ecx, ecx; xor edx, edx; ret")  # (xlatb; movzx edx, al; shl edx, 8; ...; or dl, al)
K11X0 = K11X.replace("db 64 89 25 00 00 00 00; ", "")
# 8. an offset is no residue mod 2^32: `sub eax, 0xfffffffc` (capstone's immediate 4294967292) is `add eax, 4`; the
# offset believed is esp0 - 2^32 (a dead cell), the address esp0, its return address cell. Control (unit fx7: aud9a's,
# esp0 + 4, is a write above its bound, which the residue refuses rightly): from esp0 - 8, esp0 - 4, a dead cell
N11W = ["K11W", "K6G"]
K6G11W = gadget(after_call(f"{PRO}; {L0}; call K11W", N11W))
K11W = f"lea eax, [esp-4]; db 2d fc ff ff ff; db c7 00 {le(slot(N11W, 'K6G'))}; xor eax, eax; ret"
K11W0 = K11W.replace("lea eax, [esp-4]", "lea eax, [esp-8]")
# 9. TIB_STRICT's OE_UP decays on its way up: oe_unmap steps its tag to OE_UP_TAG - 1, which oe_up(), oe_framey() and
# oe_dead_left() do not see, so K9V (unit aud7a's N_teb_stack_base) one level further down is clean for the function
# proved. Control: fs:[0x20] (the client id, OE_TIB_NOSTACK)
K11U = "call K9V; ret"
K9V0 = "db 64 a1 20 00 00 00; db 83 e8 58; ret"
# 10. maskmovdqu writes only the bytes its mask selects (xmm1, 0 here: none); OE_WRITE_EDI's store makes its four cells
# E, and nothing loads [edi] first (capstone lists no memory operand): the address at [esp-0x10] stays. Control: eax 0
K11Q = ("lea eax, [esp-4]; mov [esp-0x10], eax; lea edi, [esp-0x10]; db 66 0f f7 c1; mov eax, [esp-0x10]; db 83 c0 18; "
        "xor edi, edi; ret")
K11Q0 = K11Q.replace("mov eax, [esp-0x10]", "db c7 44 24 f0 00 00 00 00; mov eax, [esp-0x10]")  # (unit fx7: the
# cell cleared after it, which holds the address with every mask bit clear: DEAD_STALE refused aud9a's, rightly)
# 11. fxsave does not write bytes 464..511 of its area (the SDM: available to software); OE_WRITE_SIZE's 512 makes those
# cells E too: the address at [esp-0x30], 464 bytes into [esp-0x200], stays (fninit first: FDP 0; the operand is
# 16-byte aligned at one esp0 of the four, a #GP at the others). Control: eax 0
K11V = ("lea eax, [esp-4]; mov [esp-0x30], eax; db db e3; db 0f ae 84 24 00 fe ff ff; mov eax, [esp-0x30]; db 83 c0 18; "
        "ret")
K11V0 = K11V.replace("mov eax, [esp-0x30]", "mov eax, 0")
# 12. unit aud3's A_table_launder one level down: load_at reads the frame's cells for an address made from esp at an
# offset not known (here none holds an address), but bits of esp (`movzx ecx, cl` of esp0 - 4's bytes) plus the identity
# table's address read table[byte], the byte: K11N rebuilds esp0 - 4 in ebx, a register its address never was in.
# Control: a constant laundered
TB11 = "db 0f b6 b1 00 0e 70 00"  # movzx esi, byte [ecx + T]
K11N = ("push ebx; push esi; lea edx, [esp+4]; xor ebx, ebx; "
        f"mov ecx, edx; db 0f b6 c9; {TB11}; db 09 f3; "
        f"mov ecx, edx; db c1 e9 08; db 0f b6 c9; {TB11}; db c1 e6 08; db 09 f3; "
        f"mov ecx, edx; db c1 e9 10; db 0f b6 c9; {TB11}; db c1 e6 10; db 09 f3; "
        f"mov ecx, edx; db c1 e9 18; {TB11}; db c1 e6 18; db 09 f3; "
        "mov eax, ebx; db 83 c0 18; pop esi; pop ebx; xor ecx, ecx; xor edx, edx; ret")
K11N0 = K11N.replace("lea edx, [esp+4]", "mov edx, 0x700f00")
# 14. a pin, not a hole: OE_FRAME0's upper bound on an aligned base (nc_in_frame: below the arguments' end plus the
# alignment's depth), which no case at the harness's esp0 pins (an offset past it reaches 0 only on a stack above 2 GB):
# `lea ecx, [esp+0x7ffffff0]` on the aligned base A is 0 at A = 0x80000010 (CASE_ESP0: the case run at entry esps from
# 2 GB), where K11H (K10N's, given 0) returns &L, A + 0x10. Control: &L itself
K11H = K10N.replace("0x1fffa8", "0x80000020")
AL11 = ebp_frame("db 83 e4 f0; sub esp, 0x20; db c7 44 24 10 00 00 00 00",
                 "db 8d 8c 24 f0 ff ff 7f; push ecx; call K11H; db 83 c4 04; mov [0x700f00], eax",
                 "mov [esp+0x10], ecx; mov edx, [eax]", "mov edx, [eax]; mov [esp+0x10], ecx")
# 13. (TIB_STRICT off) OE_TIBP decays the same way one level up (its tag OE_TIB_TAG - 1, no TIB pointer): K10T one level
# further down, its result given to K10U as nothing (with TIB_STRICT it is OE_UP there, framey)
K11E = "call K10T; ret"

# unit fx7's own (2026-12-30), found while closing aud9a's: a value set says what a pointer may hold, and E is in every
# set, so one path's frame address joined with another's clean pointer (a global's) is the frame address alone: K12J
# stores the caller's &L (its esp0 - 4 + 0x18) through such an eax, into its own cell in the model, into the global on
# the path taken. Control: a constant pointer (another global's) stored so
K12J = ("mov ecx, [0x700f04]; test ecx, ecx; je LA; mov eax, 0x700f00; jmp LB; LA:; lea eax, [esp-8]; LB:; "
        "lea edx, [esp-4]; db 83 c2 18; mov [eax], edx; xor eax, eax; xor ecx, ecx; xor edx, edx; ret")
K12J0 = K12J.replace("lea edx, [esp-4]; db 83 c2 18", "mov edx, 0x700f08")
# and a neighbour of aud9a's N_tib_partial_base (a pin of tib_write's base and of tib_at's mixed read, which
# N_tib_partial_base's fs:[ecx] with ecx 0 does not tell from the displacement): K12U puts esp0 (its return address
# cell) at fs:[0], stores 0xffffffe0 at fs:[edx] with edx 0x18, so the TIB's address it loads from fs:[0x18] is -0x20,
# and reads [that + 0x20], fs:[0], believed fs:[0x20] (a field holding no address), writing the gadget through it.
# Control: the store at fs:[0x1c], a known displacement, and no record installed (else TIB_STRICT's flat_tib takes the
# read for one of fs:[0]'s address)
K12U = ("db 64 8b 0d 00 00 00 00; db 64 89 25 00 00 00 00; db ba 18 00 00 00; db b8 e0 ff ff ff; db 64 89 02; "
        f"db 64 a1 18 00 00 00; db 83 c0 20; db 8b 00; db c7 00 {le(slot(N11T, 'K6G'))}; "
        "db 64 89 0d 00 00 00 00; db 31 c0; db 64 a3 18 00 00 00; xor ecx, ecx; xor edx, edx; ret")
# and two neighbours of aud9a's N_arg_byte_exact: the nested callee reached by a tail jump (K12C: `jmp K11B`, whose
# writes to its argument cells are K12C's, given to K11A), and a clean byte store at a depth not known (K12W, K11A's
# layout in an ebp frame: after `and esp, -16`, `mov byte [esp], 0x9c` is at one esp0 the cell's low byte, a store
# F4 bounds below the entry esp), which may write any of its cells in part; it clears the cell before its ret (the pop
# of ebp after the aligned part reads every cell). Controls: K11B0 (its second argument's cell), the byte stored into a
# global
N12A = ["K11A", "K11B", "K11C", "K6G"]
K6G12A = gadget(after_call(f"{PRO}; {L0}; call K11A", N12A))
K12A = K11A.replace("call K11B", "call K11C").replace(le(slot(N11A, "K6G")), le(slot(N12A, "K6G")))
K12C = "jmp K11B"
K12W = ("push ebp; db 89 e5; db 83 ec 08; lea eax, [esp+4]; mov [esp], eax; db 83 e4 f0; db c6 04 24 9c; "
        f"db 8b 45 f8; db c7 00 {le(slot(N11A, 'K6G'))}; db c7 45 f8 00 00 00 00; db 89 ec; pop ebp; xor eax, eax; "
        "ret")
K12W0 = K12W.replace("db c6 04 24 9c", "db c6 05 08 0f 70 00 9c")
# and a pin of a store through the TIB's address at an offset not known (tib_write's None): K12S stores the caller's
# &L at [fs:[0x18] + ecx], ecx 0, so fs:[0], which the function proved reads after the call and stores into the global.
# Control: a constant stored so
K12S = ("lea edx, [esp-4]; db 83 c2 18; db 64 a1 18 00 00 00; xor ecx, ecx; db 89 14 08; xor eax, eax; xor edx, edx; "
        "ret")
K12S0 = K12S.replace("lea edx, [esp-4]; db 83 c2 18", "mov edx, 0x700f08")
# and a pin of the string read's dead cells (seen()'s stale): K12N leaves the caller's &L in its dead frame, which
# K12M's rep movsd copies from below its esp into its own cell and returns. Control: K12N leaves a constant
K12N = "lea eax, [esp-4]; db 83 c0 24; push eax; pop eax; xor eax, eax; ret"
K12N0 = K12N.replace("lea eax, [esp-4]; db 83 c0 24", "mov eax, 0x700f08")
K12M = ("db 83 ec 08; call K12N; lea esi, [esp-8]; lea edi, [esp]; mov ecx, 1; db f3 a5; mov eax, [esp]; "
        "db c7 04 24 00 00 00 00; db 83 c4 08; xor ecx, ecx; xor esi, esi; xor edi, edi; ret")
K12U0 = K12U.replace("db 64 89 02", "db 64 a3 1c 00 00 00").replace("db 64 89 25 00 00 00 00",
                                                                       "db 90 90 90 90 90 90 90")

# unit aud10a (2026-12-31), the audit of unit fx7's fixes (worker/fx7, 17463da6): open counterexamples (AUD10A_OPEN).
# 1. The TIB's self pointer, fs:[0x18], across a call. _oe_flow takes a load of fs:[0x18] as the TIB's address on every
# path (must, unit fx7) while the function has not stored fs:[0x18] itself, so a store through it is a strong write of
# the fs: cells; but a callee's clean store to fs:[0x18] does not come back to its caller (tib is not touched at a call),
# and a caller's clean store is not handed down (g carries the fs: cells that hold an address only). K13B stores a
# global's address at fs:[0x18] (linear 0x18 here). K13A installs its esp0 at fs:[0], calls K13B, loads fs:[0x18] (the
# global, believed the TIB) and clears [it]: the model's fs:[0] is clean now, the real one still holds esp0, which K13A
# reads back and returns plus 0x14, the caller's &L. K13C stores &L through that pointer at -0x40, into the global, and
# clears fs:[-0x40] (which the model took the store for). K13E stores the global's address at fs:[0x18] itself and
# installs its esp0 at fs:[0]; its callee K13F does what K13A does after its call. Controls: K13B0 stores nothing; K13E0
# makes no store at fs:[0x18] (the TIB's address is then linear 0, fs:[0] is cleared, as the model has it)
K13B = "mov eax, 0x700f40; db 64 a3 18 00 00 00; xor eax, eax; ret"  # mov fs:[0x18], eax
K13B0 = "xor eax, eax; ret"
K13A = ("db 64 89 25 00 00 00 00; call K13B; db 64 8b 0d 18 00 00 00; db c7 01 00 00 00 00; db 64 a1 00 00 00 00; "
        "db 83 c0 14; xor ecx, ecx; ret")
K13C = ("call K13B; db 64 8b 0d 18 00 00 00; lea eax, [esp-4]; db 83 c0 18; mov [ecx-0x40], eax; xor edx, edx; "
        "db 64 89 15 c0 ff ff ff; xor eax, eax; xor ecx, ecx; ret")
K13E = ("mov eax, 0x700f40; db 64 a3 18 00 00 00; db 64 89 25 00 00 00 00; call K13F; db 83 c0 14; xor edx, edx; "
        "db 64 89 15 00 00 00 00; ret")
K13E0 = K13E.replace("mov eax, 0x700f40; db 64 a3 18 00 00 00; ", "")
K13F = "db 64 8b 0d 18 00 00 00; db c7 01 00 00 00 00; db 64 a1 00 00 00 00; xor ecx, ecx; ret"
# 2. A frame pointer across a direct call. Func.depths keeps ebp's depth across every call (a direct callee is taken to
# keep ebp), and F4's OE_RET check of a write through the frame pointer takes its offset from that depth; _oe_flow, which
# knows what the callee left in ebp, leaves the function's own return address cell (rets 0) to F4. K13H leaves ebp
# holding its argument cell's address (`mov ebp, eax`: not set from esp, so no sets_ebp and no saved_kept check of its
# own; below its bound, so oe_leaves lets it go): K13G's `mov dword [ebp+8], K13I` is at esp0 + 4 for F4 and its own
# return address cell in fact, and its ret goes to K13I, the gadget (as N_ret_gadget's). relocsafe's frame walk shows
# K13G keeping ebp (its pop). Control: K13H0 keeps ebp, the store is at esp0 + 4
N13G = ["K13G", "K13H", "K13I"]
K13I = gadget(after_call(f"{PRO}; {L0}; call K13G", N13G))
K13H = "mov ecx, [esp+4]; lea eax, [esp+4]; mov ebp, eax; xor eax, eax; xor ecx, ecx; ret"
K13H0 = "mov ecx, [esp+4]; xor eax, eax; xor ecx, ecx; ret"
K13G = (f"push ebp; mov ebp, esp; db 6a 00; call K13H; db 83 c4 04; db c7 45 08 {le(slot(N13G, 'K13I'))}; pop ebp; "
        "xor eax, eax; ret")
# 3. (pins, closed: unit aud10a's text mutants of fx7's checks found no case that failed without each) A store
# through a register that may hold the TIB's address, fs:[0x18] loaded on one path and a global's on the other (the
# path taken, [0x700f04] being 0xCCCCCCCC), is a weak write of the fs: cells (tib_write's weak): K14W installs its esp0
# at fs:[0] (after its branch: with a record installed, a global's load may read it, TIB_STRICT, and the branch on it is
# refused), clears [ecx] (the global) and returns fs:[0] plus 0x14, the caller's &L. K14R stores the joined pointer at
# fs:[0x18] itself and loads it back (a load of fs:[0x18] is the TIB's address on every path only while the function
# has not stored there). K14M hands the pointer to K14N with its esp0 in edx (the must registers handed down at a
# call: ecx is not one), which installs edx at fs:[0], clears [ecx] and returns fs:[0]; K14T and K14U the same at a
# tail jump. Controls: a clean fs:[0] (0 stored there, or edx 0)
_K14J = "mov eax, [0x700f04]; test eax, eax; jne LG; db 64 8b 0d 18 00 00 00; jmp LB; LG:; mov ecx, 0x700f40; LB:"
_K14X = "db 64 a1 00 00 00 00; db 83 c0 14; xor edx, edx; db 64 89 15 00 00 00 00"  # eax = fs:[0] + 0x14; fs:[0] = 0
K14W = f"{_K14J}; db 64 89 25 00 00 00 00; db c7 01 00 00 00 00; {_K14X}; xor ecx, ecx; ret"
K14R = (f"{_K14J}; db 64 89 25 00 00 00 00; db 64 89 0d 18 00 00 00; db 64 8b 15 18 00 00 00; db c7 02 00 00 00 00; "
        f"{_K14X}; xor ecx, ecx; ret")
K14W0, K14R0 = (k.replace("db 64 89 25 00 00 00 00; ", "xor edx, edx; db 64 89 15 00 00 00 00; ") for k in (K14W, K14R))
K14M = f"lea edx, [esp]; {_K14J}; call K14N; db 83 c0 14; xor ecx, ecx; ret"
K14N = ("db 64 89 15 00 00 00 00; db c7 01 00 00 00 00; db 64 a1 00 00 00 00; xor edx, edx; "
        "db 64 89 15 00 00 00 00; xor ecx, ecx; ret")
K14T = f"lea edx, [esp]; {_K14J}; jmp K14U"
K14U = f"db 64 89 15 00 00 00 00; db c7 01 00 00 00 00; {_K14X}; xor ecx, ecx; ret"
K14M0, K14T0 = (k.replace("lea edx, [esp]", "xor edx, edx") for k in (K14M, K14T))

# unit fx8 (2026-12-31), the fixes of unit aud10a's counterexamples: aud10a's unbuilt variant of N_ebp_callee_ret, esp
# restored from a frame pointer its callee changed (CALL_EBP). K15A pushes the gadget's address and the caller's ebp
# again, then calls K13H, which leaves ebp at its argument cell, the second push; Func.depths and jt_stack_check took
# ebp's depth across the call (4), so `leave` (K15A) or `mov esp, ebp; pop ebp` (K15B) put esp back at the entry esp
# for them, while it is 8 bytes lower in fact: the ret pops the gadget's address. K15G, the gadget, finds esp 8 bytes
# below its caller's after its call. Controls: K13H0 keeps ebp, the ret is at the entry esp
N15A, N15B = ["K15A", "K13H", "K15G"], ["K15B", "K13H", "K15G"]
K15G = (f"lea eax, [esp+0x18]; mov [0x700f00], eax; xor eax, eax; db 83 c4 08; "
        f"db 68 {le(after_call(f'{PRO}; {L0}; call K15A', N15A))}; ret")
K15A = f"push ebp; mov ebp, esp; db 68 {le(slot(N15A, 'K15G'))}; db ff 75 00; call K13H; db c9; ret"  # (db c9: leave)
K15B = f"push ebp; mov ebp, esp; db 68 {le(slot(N15B, 'K15G'))}; db ff 75 00; call K13H; mov esp, ebp; pop ebp; ret"
# (unit fx8) the fs: cells across a call, the family of aud10a's N_tib_self_* (TIB_GIVEN). N_tib_clean_given: K16B stores
# 0 at fs:[0] (a clean cell, which a caller handed down only when it held an address), calls K16C, which copies the
# stack's base (fs:[4], OE_UP with TIB_STRICT) there: given nothing at fs:[0], its ret may leave there what the TIB
# held (OE_UP); K16B reads fs:[0] back as its own clean 0 and returns it minus 0x58, the caller's &L. Control: K16C0
# leaves 0 there. N_tib_tail_leaves: K16D installs its esp0 at fs:[0] and tail-jumps to K16E (`ret`), whose ret leaves
# the record it was given; no check of the fs: cells at a tail jump took it for K16D's: the function proved's next
# callee, K16F, returns fs:[0] plus 0x14, the caller's &L (a hole with TIB_STRICT off, where K16F reads fs:[0] as clean;
# with it on, OE_UP). Control: K16D0 installs nothing. N_tib_self_sibling: K13B, called by the function proved, stores a
# global's address at fs:[0x18]; its next callee K16H, given nothing, takes fs:[0x18] for the TIB's address on every
# path (K13A without its call): its store through it is the model's clear of fs:[0], whose real value (K16H's esp0) it
# returns plus 0x14. Control: K13B0
K16B = ("xor edx, edx; db 64 89 15 00 00 00 00; call K16C; db 64 a1 00 00 00 00; db 83 e8 58; xor edx, edx; "
        "db 64 89 15 00 00 00 00; ret")
K16C = "db 64 a1 04 00 00 00; db 64 a3 00 00 00 00; xor eax, eax; ret"  # mov eax, fs:[4]; mov fs:[0], eax
K16C0 = "xor eax, eax; db 64 a3 00 00 00 00; ret"
K16D = "db 64 89 25 00 00 00 00; jmp K16E"  # mov fs:[0], esp
K16D0 = "jmp K16E"
K16E = "xor eax, eax; ret"
K16F = "db 64 a1 00 00 00 00; db 83 c0 14; xor edx, edx; db 64 89 15 00 00 00 00; ret"
K16H = ("db 64 89 25 00 00 00 00; db 64 8b 0d 18 00 00 00; db c7 01 00 00 00 00; db 64 a1 00 00 00 00; db 83 c0 14; "
        "xor ecx, ecx; xor edx, edx; db 64 89 15 00 00 00 00; ret")
# The same through a tail jump: N_tib_clean_tail, K16J calls K16I, which clears fs:[0] and tail-jumps to K16C (the
# clean cell handed to a tail-called target too; with DEAD_FRAME on its summary's fs: cells refuse it as well);
# N_tib_self_stale_tail, N_tib_self_stale's K13A calling K16K, which tail-jumps to K13B (the target's fs: cells are
# the jumping function's at its exit). Controls: K16C0, K13B0
K16I = "xor edx, edx; db 64 89 15 00 00 00 00; jmp K16C"
K16J = K16B.replace("call K16C", "call K16I")
K16K = "jmp K13B"
K16L = K13A.replace("call K13B", "call K16K")
# Pins of TIB_GIVEN's own parts (its text mutants found no case without them). N_tib_absent_join: K16N stores 0 at fs:[4]
# on one path only (ecx not 0 skips it), each path its own ret; its summary's fs:[4] joins the other path's, what the field held (OE_UP): K16P
# reads fs:[4] after the call and returns it minus 0x58, the caller's &L (a hole if the join took the stored value
# only). Control: K16P0 reads nothing (an OE_UP back from a callee with its bound stepped up is what the field held,
# tib_left). N_tib_clean_tail_own: N_tib_clean_tail with K16M storing nothing before its call (so K16I's own exit
# check, which compares with what it was given, sees no change: the clean cell K16I hands its tail-called target is
# what refuses it; with DEAD_FRAME off, where K16M's read of OE_UP is accepted, the only guard). Control: K16C0
K16N = "db 85 c9; jne SK; xor edx, edx; db 64 89 15 04 00 00 00; xor eax, eax; ret; SK:; xor eax, eax; ret"
K16P = "call K16N; db 64 a1 04 00 00 00; db 83 e8 58; ret"
K16P0 = "call K16N; xor eax, eax; ret"
K16M = "call K16I; db 64 a1 00 00 00 00; db 83 e8 58; xor edx, edx; db 64 89 15 00 00 00 00; ret"


# unit aud12a (2026-12-31), the audit of unit fx8's fixes (worker/fx8, e05203fd): counterexamples (AUD12A_OPEN,
# AUD12A_ASSUMED). 1. The TIB's self pointer through a flat store. _oe_flow takes a load of fs:[0x18] as the TIB's
# address on every path (must, unit fx7) while its flow has seen no store at fs:[0x18]; unit fx8's TIB_GIVEN follows
# the fs: stores across calls, but the field is ordinary memory (dfequiv's "fs: operands": the TEB's own linear address,
# "which ordinary stores can alias"), and a store through a clean pointer ("a clean pointer reaches no frame": the TIB
# is no frame) changes it unseen. Here the TIB is at linear 0 (the Emu's fs:), so fs:[0x18] is linear 0x18: the
# function proved stores the global's address there (a constant address, or a pointer from the table: _K17P), then calls
# K16H, which installs its esp0 at fs:[0], clears [fs:[0x18]] (the global, taken for fs:[0]: a strong write) and returns
# fs:[0] (its esp0, the model's 0) plus 0x14, the caller's &L. The same store in the callee itself before K16H's body
# (K17A: a constant pointer; K17B: a byte loaded from the table), or in a sibling callee (K17C). Controls: the store at
# linear 0x1c (fs:[0x1c], no pointer)
_K17P = "db 0f b6 0d 18 0e 70 00; db c7 01 40 0f 70 00; xor ecx, ecx"  # movzx ecx, byte [T + 0x18]; mov [ecx], &g + 0x40
K17A = "mov eax, 0x18; db c7 00 40 0f 70 00; " + K16H
K17B = "db 0f b6 05 18 0e 70 00; db c7 00 40 0f 70 00; " + K16H  # movzx eax, byte [T + 0x18]
K17A0 = K17A.replace("mov eax, 0x18", "mov eax, 0x1c")
K17C = "mov eax, 0x18; db c7 00 40 0f 70 00; xor eax, eax; ret"
K17C0 = K17C.replace("mov eax, 0x18", "mov eax, 0x1c")
# 2. A caller's frame address left at fs:[0]. With TIB_STRICT a field the callee has not stored that may hold a stack
# address reads OE_UP, an address of its callers' frames at an offset not known (N_teb_stack_base), frame-derived for the
# function proved in a register or its dead frame (oe_framey); tib_left takes OE_UP left at fs:[0] as "what the field
# held" (oe_tib_absent), a kind, not the value: K17U stores fs:[4] - 0x58 (the stack's base minus a constant, the
# function proved's &L) at fs:[0], and the function proved reads fs:[0] back, which NOCAP's Exec takes as clean
# (nc_load_clean: fs:[0] holds a frame address only after the function stored one there, an escape). Control: K17U0 does
# not store it
K17U = "db 64 a1 04 00 00 00; db 83 e8 58; db 64 a3 00 00 00 00; xor eax, eax; ret"  # fs:[0] = fs:[4] - 0x58
K17U0 = "db 64 a1 04 00 00 00; db 83 e8 58; xor eax, eax; ret"
# The same from the record itself (N_tib_rec_left): the caller's record at fs:[0] (CASE_FS0: at esp0 + 0x40 in the Emu,
# the harness's frame) minus 0x58 is the function proved's &L, which K17V leaves at fs:[0]. Control: K17V0
K17V = "db 64 a1 00 00 00 00; db 83 e8 58; db 64 a3 00 00 00 00; xor eax, eax; ret"  # fs:[0] = fs:[0] - 0x58
K17V0 = "db 64 a1 00 00 00 00; db 83 e8 58; xor eax, eax; ret"
# And through a partial store (N_tib_overlap_left): K17W stores 0xa8 at fs:[0] and (fs:[4] - 0x58) >> 8 at fs:[1], whose
# bytes over fs:[0]'s make it &L (tib_write's mix of the two is OE_UP at an offset not known, taken as the record).
# Control: K17W0 stores the second at fs:[8] (unit fx9: K17WK, now N0_tib_field_kind_control, TIB_EXACT_COST: what it
# leaves at fs:[8] is an address of its callers' frames, not what fs:[8] held; K17W0 keeps the second in ecx)
K17W = ("mov eax, 0xa8; db 64 a3 00 00 00 00; db 64 8b 0d 04 00 00 00; db 83 e9 58; db c1 e9 08; "
        "db 64 89 0d 01 00 00 00; xor eax, eax; xor ecx, ecx; ret")
K17WK = K17W.replace("db 64 89 0d 01 00 00 00", "db 64 89 0d 08 00 00 00")
K17W0 = K17W.replace("db 64 89 0d 01 00 00 00; ", "")
# 3. The stack's base through a flat load. TIB_STRICT's OE_UP is given to a load of fs:[4] and to a flat load through the
# TIB's address read from fs:[0x18] (OE_TIBP); a flat load through any other pointer reads E for every field the flow
# has not stored (flat_tib: only the cells it stored), though the TIB is ordinary memory a clean pointer may reach (the
# boundary aud7a's N_teb_const_seh named for the SEH record): K17S loads [4] (a constant pointer: fs:[4], the stack's
# base, here), K17T through a byte loaded from the table, and each returns it minus 0x58, the caller's &L. Control: K17S0
# loads a global. The function proved itself (A_teb_flat_base_self, PROVEN with the rule off too, on main as well):
# Exec's load through a clean pointer is clean ("it is no frame address: the object model")
K17S = "mov eax, 4; db 8b 00; db 83 e8 58; ret"  # mov eax, [eax]
K17T = "db 0f b6 05 04 0e 70 00; db 8b 00; db 83 e8 58; ret"  # movzx eax, byte [T + 4]; mov eax, [eax]
K17S0 = K17S.replace("mov eax, 4", "mov eax, 0x700f00")

# unit fx9 (2026-12-31): TIB_EXACT's family (aud12a's root 2: a kind of value taken for the value a field held). K19A
# leaves the stack's base itself at fs:[0] (OE_UP, of fs:[0]'s kind, before TIB_EXACT), which the function proved makes
# its &L (minus 0x58; Exec reads fs:[0] as clean); K19B the same through the TIB's address read from fs:[0x18] (a flat
# load of [TIB + 4], a flat store at [TIB]); K19C stores fs:[4] - 0x58 at fs:[ecx], a displacement not known (ecx 0 from
# the table): refused by TIB_GIVEN's top-level check, and with it off (where at fs: a callee was given nothing the old
# rule took OE_UP for what the TIB held) by TIB_EXACT. Controls: K19A0 and K19B0 restore fs:[0] as they found it, K19C0
# stores 0 (TIB_GIVEN_COST: refused by TIB_GIVEN's top-level check)
K19A = "db 64 a1 04 00 00 00; db 64 a3 00 00 00 00; xor eax, eax; ret"  # fs:[0] = fs:[4]
K19A0 = K19A.replace("db 64 a1 04 00 00 00", "db 64 a1 00 00 00 00")
K19B = "db 64 8b 0d 18 00 00 00; db 8b 41 04; db 89 01; xor eax, eax; xor ecx, ecx; ret"  # [TIB] = [TIB + 4]
K19B0 = K19B.replace("db 8b 41 04", "db 8b 01")
K19C = ("db 0f b6 0d 00 0e 70 00; db 64 a1 04 00 00 00; db 83 e8 58; db 64 89 01; xor eax, eax; xor ecx, ecx; "
        "ret")  # fs:[ecx] = fs:[4] - 0x58
K19C0 = K19C.replace("db 64 a1 04 00 00 00; db 83 e8 58", "xor eax, eax")
# A weak store through the TIB's address (N_tib_maskmov_keeps): K19M installs its esp0 at fs:[0] (as K16H), then
# maskmovdqu with a mask of 0 at [edi], edi the TIB's address read from fs:[0x18]: it writes no byte, but the flow took
# it as a store of 16 clean bytes over fs:[0..16) (a store through the TIB's address dropped the weak store's flag:
# OE_WRITE_EDI's and OE_WRITE_SIZE's bytes it may not write keep their values), and K19M returns fs:[0] plus 0x14, the
# caller's &L (off the table: OE_FORMS has no maskmovdqu). Control: K19M0 clears fs:[0] and stores through a global's
# address instead (the weak store over fs:[4..16) through the TIB's address makes those fields a mix, refused)
K19M = ("db 64 89 25 00 00 00 00; db 64 8b 3d 18 00 00 00; xor eax, eax; db 66 0f 6e c8; db 66 0f f7 c1; "
        "db 64 a1 00 00 00 00; db 83 c0 14; xor edi, edi; xor edx, edx; db 64 89 15 00 00 00 00; ret")
K19M0 = K19M.replace("db 64 89 25 00 00 00 00; db 64 8b 3d 18 00 00 00",
                     "xor edx, edx; db 64 89 15 00 00 00 00; mov edi, 0x700f00")
# Through maskmovdqu's own segment (N_tib_maskmov_fs, CASE_FS0: the caller's record at esp0 + 0x40): `fs: maskmovdqu`
# stores at fs:[edi], edi 0, which oe_mem_written took for a flat [edi] (a clean pointer: nothing written in the flow's
# fs: cells); its mask selects fs:[0]'s low three bytes, which it makes 0x1fffa8's: with the record's fourth, fs:[0] is
# then the function proved's &L (at esp0 0x1fffc0), a mix of the record's bytes and constant ones, which the flow took
# for the record as it found it. Control: K19F0 the same through a global's address, no prefix
K19F = ("xor edi, edi; mov eax, 0x1fffa8; db 66 0f 6e c0; mov eax, 0x808080; db 66 0f 6e c8; db 64 66 0f f7 c1; "
        "xor eax, eax; ret")  # movd xmm0, eax; movd xmm1, eax; fs: maskmovdqu xmm0, xmm1
K19F0 = K19F.replace("xor edi, edi", "mov edi, 0x700f00").replace("db 64 66 0f f7 c1", "db 66 0f f7 c1")
# A string instruction's own segment (N_tib_lods_fs): `fs: lodsd` with esi 4 reads fs:[4], the stack's base, which the
# flow took for a flat load through a clean pointer (only the fs: cells it stored, flat_tib), and K19L returns it minus
# 0x58, the caller's &L (off the table: OE_FORMS takes no fs: on lodsd). Control: K19L0 loads a global, no prefix
K19L = "mov esi, 4; db 64 ad; db 83 e8 58; xor esi, esi; ret"
K19L0 = K19L.replace("mov esi, 4; db 64 ad", "mov esi, 0x700f00; db ad")

# 4. (pins, refused: CALL_EBP's neighbours) N_ebp_callee_ret with K13H reached through a tail jump (K18T: `jmp K13H`,
# whose ebp relocsafe's walk follows into its target) and through a nested call (K18N, which does not write ebp itself:
# saved_kept takes its callee's FrameInfo). Each refused by F4 with CALL_EBP and by the flow; PROVEN with both off, as
# N_ebp_callee_ret. Controls: K13H0
N18T, N18N = ["K18G", "K18T", "K13H", "K18I"], ["K18H", "K18N", "K13H", "K18J"]
K18I = gadget(after_call(f"{PRO}; {L0}; call K18G", N18T))
K18J = gadget(after_call(f"{PRO}; {L0}; call K18H", N18N))
K18T, K18T0 = "jmp K13H", "jmp K13H0"
K18N = "push eax; call K13H; db 83 c4 04; ret"
K18N0 = K18N.replace("K13H", "K13H0")
K18G = (f"push ebp; mov ebp, esp; db 6a 00; call K18T; db 83 c4 04; db c7 45 08 {le(slot(N18T, 'K18I'))}; pop ebp; "
        "xor eax, eax; ret")
K18H = f"push ebp; mov ebp, esp; call K18N; db c7 45 0c {le(slot(N18N, 'K18J'))}; pop ebp; xor eax, eax; ret"

# unit aud13a (2026-12-31), the audit of unit fx9's fixes (worker/fx9, 76aa1cc2): counterexamples (AUD13A_OPEN, expected
# failures). Each runs with the caller's SEH record at fs:[0] (CASE_FS0: R = esp0 + 0x40 in the Emu) whose first cell,
# the next record's address, is N = esp0 + 0x60 (CASE_MEM), and N - 0x78 is the function proved's &L. A string read's
# value, _oe_flow's seen() with a rep: the kind of every cell of the callee's frame, the stale and the hole, the fs:
# cells through the TIB's address, and the elements at OE_ANY of the pointer, but no OE_UP for a pointer into the
# callers' frames, which load_at gives ("unit fx6: TIB_STRICT, its callers' cells"). Before TIB_EXACT a load of fs:[0]
# was OE_UP itself, at OE_ANY, which the last term kept; now it is the field's own element, oe_fs(0), at no OE_ANY, and
# what `rep movsd` copies from the record is clean. K20A copies N into its frame, reads it back, and leaves N - 0x78 at
# fs:[0]: clean, which tib_left lets pass. Control: K20A0, no store at fs:[0]
K20A = ("db 64 8b 35 00 00 00 00; db 8d 7c 24 f0; mov ecx, 1; db f3 a5; db 8b 44 24 f0; db c7 44 24 f0 00 00 00 00; "
        "db 2d 78 00 00 00; db 64 a3 00 00 00 00; xor eax, eax; xor ecx, ecx; xor esi, esi; xor edi, edi; ret")
# mov esi, fs:[0]; lea edi, [esp-0x10]; rep movsd; mov eax, [esp-0x10]; mov dword [esp-0x10], 0; sub eax, 0x78;
# mov fs:[0], eax
K20A0 = K20A.replace("db 64 a3 00 00 00 00; ", "")
# The same through an index (N_tib_up_add_rep): esi = fs:[0] plus a table byte (0, a value the flow does not know), the
# field's element at OE_ADD, which d6350165's oe_kind keeps (fe7c32b8's made it OE_ANY, which the last term reads:
# refused with fe7c32b8's oe_kind). With TIB_EXACT off both are PROVEN through unit aud12a's N_tib_up_left instead
# (OE_UP at fs:[0] taken for the record). Control: K20B0, no store at fs:[0]
K20B = K20A.replace("db 64 8b 35 00 00 00 00; ", "db 64 8b 35 00 00 00 00; db 0f b6 0d 00 0e 70 00; db 01 ce; ")
K20B0 = K20B.replace("db 64 a3 00 00 00 00; ", "")  # (movzx ecx, byte [T]; add esi, ecx)
# The copy returned in eax (N_tib_up_rep_ret): no fs: store, tib_left not involved; refused with TIB_EXACT off (the
# record's address OE_UP at OE_ANY, which the last term keeps): fe7c32b8's own. Control: K20E0 returns a global's
# address
K20E = K20A.replace("db 64 a3 00 00 00 00; xor eax, eax; ", "")
K20E0 = K20E.replace("db 2d 78 00 00 00; ", "db 2d 78 00 00 00; mov eax, 0x700f00; ")
# (a pin, refused) The same read with a mov (N_tib_up_load): load_at gives a load through an address of the callers'
# frames OE_UP, which TIB_EXACT's tib_left refuses at fs:[0]; no case pinned that rule (aud13a's load_up mutant).
# Expected failures where FX9_TIB_EXACT's are. Control: K20C0, no store at fs:[0]
K20C = "db 64 8b 35 00 00 00 00; db 8b 06; db 2d 78 00 00 00; db 64 a3 00 00 00 00; xor eax, eax; xor esi, esi; ret"
K20C0 = K20C.replace("db 64 a3 00 00 00 00; ", "")  # (mov esi, fs:[0]; mov eax, [esi]; sub eax, 0x78; mov fs:[0], eax)
# unit fx10 (STALE_ANY, after unit aud13a's notes, its py/cases.py): a stale value's bytes overwritten in part by a
# callee's store at another alignment, read back from the gap no cell covers. Before, the 4 bytes gave the stale set
# whole, its elements exact, which DEAD_STALE alone refused (at the function proved: with --no-dead-stale both PROVEN).
# N_stale_mix_left: K22A keeps fs:[0]'s value (the caller's record R, CASE_FS0) at [esp0-0x10], calls K22W, which
# writes 0xffa80000 at its [esp-0xe] (K22A's [esp0-0x12], over the copy's low half), reads the copy back and stores it
# at fs:[0], which tib_left took for the field's own value. Control: K22W0, the store at [esp-0x20], no overlap
K22A = "db 64 a1 00 00 00 00; db 89 44 24 f0; call K22W; db 8b 44 24 f0; db 64 a3 00 00 00 00; xor eax, eax; ret"
# N_stale_mix_join: K22J so, with a store of 0 over the copy on one path (the global, 0xCCCCCCCC, skips it), so the
# read is the join's cell, oe_absent's stale on the other path (unit fx10, a pin of oe_absent's STALE_ANY)
K22J = ("db 64 a1 00 00 00 00; db 89 44 24 f0; call K22W; mov ecx, [0x700f04]; test ecx, ecx; jne LJ; "
        "db c7 44 24 f0 00 00 00 00; LJ:; db 8b 44 24 f0; db 64 a3 00 00 00 00; xor eax, eax; xor ecx, ecx; ret")
K22W = "db c7 44 24 f2 00 00 a8 ff; ret"
K22W0 = "db c7 44 24 e0 00 00 a8 ff; ret"
# N_stale_mix_esp: the two sides' frames differ (0x20, 0x30); K22D keeps V = its esp0 - 0x10 at [esp0-0x20], K22X
# writes 0f 70 00 00 at K22D's [esp0-0x1f], over V's three high bytes; the copy read back, V exactly for the flow, is
# stored through: into its own dead frame for the flow, at the global on the side where V's low byte is 0 (CASE_ESP0).
# Control: K22X0, the store at [esp-0x40], no overlap
K22D = ("db 8d 44 24 f0; db 89 44 24 e0; call K22X; db 8b 4c 24 e0; db c7 01 01 00 00 00; xor eax, eax; xor ecx, ecx; "
        "ret")
K22X = "db c7 44 24 e5 0f 70 00 00; ret"
K22X0 = "db c7 44 24 c0 0f 70 00 00; ret"
SMIX_O = "sub esp, 0x20; call K22D; add esp, 0x20; xor ecx, ecx; mov eax, [0x700f00]; ret"
SMIX_S = "sub esp, 0x30; call K22D; add esp, 0x30; xor ecx, ecx; mov eax, [0x700f00]; ret"
# unit aud14a (2026-12-31), the audit of unit fx10's fixes (worker/fx10, a5d7e37c): counterexamples (AUD14A_OPEN, expected
# failures) and a pin (AUD14A_PINS).
# The function proved, a near branch with an operand-size prefix (0x66): the CPU takes it as 16-bit (the SDM, CALL, JMP,
# Jcc: OperandSize 16, EIP = tempEIP AND 0xFFFF; a call pushes IP, 2 bytes), so it lands in the null page; capstone
# gives the target untruncated (`66 e8 fc 08` at 0x700000 is `call 0x700900`) and removing the 0x66 changes the size,
# so prefix_hidden passes it, and neither i_call nor the prover's branch targets read it. Controls: the rel32 forms
A14_JO = "db 8b 44 24 04; db 3d 34 12 00 00; db 74 03; db 31 c0; ret; db b8 01 00 00 00; ret"  # je on arg0 == 0x1234
A14_J16 = A14_JO.replace("db 74 03", "db 66 0f 84 03 00")  # je rel16, to 0x700011 in capstone, 0x0011 on the CPU
A14_J32 = A14_JO.replace("db 74 03", "db 0f 84 03 00 00 00")
# (the same in a table jump) `jmp word ptr [eax*4 + T]` (66 ff 24 85): the CPU reads a word, the target zero-extended;
# Func.find_table and jt_prove read the cell's address, not its size, so the table's dwords are the targets. Control:
# the dword table jump with a nop for the 0x66
A14_TO = ("db 8b 44 24 04; db 83 e0 01; db 83 f8 01; db 77 13; db ff 24 85 22 00 70 00; db b8 0a 00 00 00; ret; "
          "db b8 0b 00 00 00; ret; db 31 c0; ret; db 13 00 70 00 19 00 70 00")  # T at 0x700022: 0x700013, 0x700019
A14_T16 = ("db 8b 44 24 04; db 83 e0 01; db 83 f8 01; db 77 14; db 66 ff 24 85 23 00 70 00; db b8 0a 00 00 00; ret; "
           "db b8 0b 00 00 00; ret; db 31 c0; ret; db 14 00 70 00 1a 00 70 00")  # T at 0x700023: 0x700014, 0x70001a
A14_T32 = A14_T16.replace("db 66 ff 24 85", "db 90; db ff 24 85")  # (the control: a nop for the 0x66, the same layout)
K25C = "mov eax, 7; ret"
# A callee's branch that capstone renames by its prefix, `bnd jmp` (f2 eb; MPX's BND, which a CPU without MPX, or with
# it off, ignores), `bnd je`, `notrack jmp` (3e eb; CET's NOTRACK, on a direct branch a segment prefix, a hint): Func's
# decoding and om.callee_pop's walk read "bnd jmp" as no branch (m.startswith("j") fails), so pop_shown and callee_pop
# take the fall-through's `ret 4` where the CPU takes `ret 8`. The function proved reads [esp+4] after the call (the
# original) or [ebp-8] (ours): one cell with a pop of 4, two different cells with the real 8. prefix_hidden passes them
# (the prefix shows, in the mnemonic); jt_stack_check refuses `bnd ret`, `repz ret`, `bnd call` and `notrack call` (an
# unmodelled write of esp), not a renamed jump. Control: three nops for the jump (a pop of 4 on the CPU too)
K25B = "db f2 eb 03; ret 4; ret 8"
K25J = "xor eax, eax; db f2 74 03; ret 4; ret 8"
K25T = "db 3e eb 03; ret 4; ret 8"
K25B0 = "db 90; db 90; db 90; ret 4; ret 8"
K25J0 = "xor eax, eax; db 90; db 90; db 90; ret 4; ret 8"
A14_POP = ("push ebp; db 89 e5; db 83 ec 08; db c7 04 24 05 00 00 00; db c7 44 24 04 06 00 00 00; db 6a 00; db 6a 00; "
           "call K25B")
A14_POP_O = f"{A14_POP}; mov eax, [esp+4]; db 89 ec; pop ebp; ret"
A14_POP_S = f"{A14_POP}; mov eax, [ebp-8]; db 89 ec; pop ebp; ret"
# (the pin) a pop at a depth Func.depths does not know, which unit fx10 found no shape for: an aligned callee with a
# frame pointer, which the depth walk accepts (jt_stack_check follows the aligned base; Func.depths is None from the
# `and` on). K25P pops the cell above its entry esp, the hole K25A hands down (K9L's dead local's address), and returns
# it + 0x1c, the caller's &L. Refused: the pop's load_at at an offset not known reads stale (fx10's pop_dnone, which
# leaves the hole out, is equivalent: the hole is made from stale at every call and tail jump and stale only grows, so
# its elements are stale's). Control: K9L0 leaves 0 there
K25P = "push ebp; db 89 e5; db 83 e4 f0; db 8d 65 08; pop eax; db 83 c0 1c; db 89 ec; pop ebp; ret"
K25A = "call K9L; sub esp, 8; call K25P; db 83 c4 08; ret"
# (the same root off the table) OWN_ESP's flow takes K26's `bnd jmp` for no branch (its "anything else" branch) and F4
# has no check for it, so with OE_TABLE off the callee returns 0 for the flow and the caller's &L on the CPU
# (AUD14A_TABLE_OFF; OE_FORMS refuses `bnd jmp` with the table on). Control: three nops for the jump
K26 = "db f2 eb 03; xor eax, eax; ret; lea eax, [esp+0x14]; ret"
K260 = "db 90; db 90; db 90; xor eax, eax; ret; lea eax, [esp+0x14]; ret"
# unit aud15a (2026-12-31), the audit of unit fx11's fixes (worker/fx11, b8ece2cf): counterexamples (AUD15A_OPEN,
# AUD15A_TABLE_OFF; expected failures). A callee's transfer that no walk follows, though ikind names the first by its
# bytes: Func's decoding ends a path at a 'ret' (c3, c2) or a branch (BRANCH_KINDS) only, so a far return, `retf` (cb,
# ca; ikind 'retf') or `iretd` ('iret'), falls through into the bytes behind it (build_blocks: a 'fall' block), and
# capstone lists no write of esp for it, so jt_stack_check takes it for no stack operation; callee_pop_walk and
# stack_pop_read go on past it too (they stop at 'ret' only). On the CPU a far return to the same privilege level
# pops EIP and CS, 8 bytes (the SDM, RET: a dword for CS in 32-bit code), here to the code segment it runs in (the
# Emu's EMU_CS). K27R sets its first argument cell to that selector and runs `retf` (a pop of 4 for its caller) over a
# `ret 8` that pop_shown and callee_pop_walk read: the caller's [esp] after the call (the original) and [ebp-8] (ours)
# are one cell in the model and two on the CPU. Control: a nop for the retf (the `ret 8` runs)
A15_POP = A14_POP.replace("call K25B", "call K27R")
A15_POP_O = f"{A15_POP}; mov eax, [esp]; db 89 ec; pop ebp; ret"
A15_POP_S = f"{A15_POP}; mov eax, [ebp-8]; db 89 ec; pop ebp; ret"
K27R = "db c7 44 24 04 23 00 00 00; db cb; ret 8"  # mov dword [esp+4], 0x23; retf; ret 8
K27R0 = "db c7 44 24 04 23 00 00 00; db 90; ret 8"
# `xbegin rel32` (c7 f8), RTM's, a branch to its fallback when the transaction aborts, is of no kind (ikind 'other';
# capstone groups it 'jump', 'branch_relative'; relocsafe takes it for a jcc): Func's decoding, callee_pop_walk and
# stack_pop_read take it for no branch. On a CPU with RTM a transaction that does not commit aborts, its effects rolled
# back, and runs on at the fallback (one whose microcode forces every transaction to abort, Intel's TSX_CTRL
# RTM_DISABLE, at once: the Emu's); without RTM it is #UD. K27X: `xbegin L; ret 4; L: ret 8`, read as a pop of 4 where
# the CPU pops 8 (G_bnd_jmp_pop's callers). Control: six nops for the xbegin
K27X = "db c7 f8 03 00 00 00; ret 4; ret 8"
K27X0 = "db 90; db 90; db 90; db 90; db 90; db 90; ret 4; ret 8"
# (the same in OWN_ESP's flow, AUD15A_TABLE_OFF) K26's shape with an xbegin: the flow's "anything else", no branch, so with
# OE_TABLE off it returns 0 for the flow and the caller's &L on the CPU; OE_FORMS refuses xbegin with the table on
K28X = "db c7 f8 03 00 00 00; xor eax, eax; ret; lea eax, [esp+0x14]; ret"
K28X0 = "db 90; db 90; db 90; db 90; db 90; db 90; xor eax, eax; ret; lea eax, [esp+0x14]; ret"
# (unit aud15a's pins, AUD15A_PINS, passing: fx11's and the earlier checks no case pinned; each mutant that drops one is
# caught by its pin) a callee's loop (ecx 2: taken) and jecxz (ecx 0: taken), whose targets Func's decoding and the walks
# follow as branches (BRANCH_KINDS; build_blocks then refuses them, "not modelled"), and a far jump (ea), which Func
# refuses: `ret 4` on the path the CPU leaves, `ret 8` on its; each refused at the guessed pop. In the function proved, a
# jecxz or loop on ecx with the flags the same on both sides (build_blocks' refusal: the prover's condition would be one
# of the flags)
K27L = "xor ecx, ecx; db 41; db 41; db e2 03; ret 4; ret 8"
K27E = "xor ecx, ecx; db e3 03; ret 4; ret 8"
K27J = "db ea 0a 09 70 00 23 00; ret 4; ret 8"  # ljmp 0x23:0x70090a (the ret 8)
A15_JO = "xor ecx, ecx; db 39 c0; db e3 06; db b8 01 00 00 00; ret; db b8 02 00 00 00; ret"  # cmp eax, eax; jecxz
A15_JS = A15_JO.replace("xor ecx, ecx", "db b9 01 00 00 00")
A15_LO = "db b9 02 00 00 00; db 39 c0; db e2 06; db b8 01 00 00 00; ret; db b8 02 00 00 00; ret"  # loop: taken
A15_LS = A15_LO.replace("db b9 02 00 00 00", "db b9 01 00 00 00")  # not taken
# (unit aud15a, AUD15A_ASSUMED) a callee that writes its own code: `mov byte [L+1], 8; L: ret 4` is read as a pop of 4
# (every walk decodes the image's bytes), and pops 8 once the write is done (the Emu decodes from its memory). In both
# real images .text is not writable, so the write faults there, and src/ calls no VirtualProtect; that no code is written
# while it runs is stated nowhere (memory accesses don't fault, read as written, lets the write be done)
K27M = f"db c6 05 {(BASE + SLOTS[0] + 8).to_bytes(4, 'little').hex(' ')} 08; ret 4"
K27M0 = "db c6 05 00 0f 70 00 08; ret 4"  # the same store to a global
# unit aud16a (2026-12-31), the audit of unit fx12's fixes (worker/fx12, 5675eadc): counterexamples (AUD16A_OPEN,
# expected failures). One root: a fault's handler, which no walk follows and nothing compares. Unit fx12 refused the
# traps as "the kernel or a handler goes on where it chooses"; a division's #DE does the same (decision 160 keeps it
# among "the faults left", modelled for the esp a handler sees only, FAULT_ESP), and so does an exception raised in a
# callee. Windows hands the first handler of the SEH chain (fs:[0]) the CONTEXT of the fault, every register in it; a
# handler that answers ExceptionContinueExecution resumes the thread at the CONTEXT's eip and esp, which it may have
# changed (NtContinue), and MSVC's __except goes on in the function by its own route (_except_handler3 restores esp from
# the frame and jumps to the __except block). Func's decoding and the pop walks follow direct branches only, and the
# division marker is taken for the end of the execution ("A division's fault"), so the code a handler resumes is read
# by no walk and what the CONTEXT shows is compared nowhere. The Emu dispatches #DE as Windows does (Emu.raise_de).
# K29D, a callee with its own registration: its handler K29H sets the CONTEXT's eip to L, a `ret 8` no direct branch
# reaches (esp the fault's: the registration's), so a divisor of 0 (the caller's `push 0`) pops 8 where callee_pop,
# pop_shown, stack_pop and callee_pop_walk read 4 (relocsafe's finfo too sees the `ret 4` path only, every register kept).
# The function proved reads [esp+4] after the call (the original) or [ebp-8] (ours), G_bnd_jmp_pop's callers: one cell
# with a pop of 4, two with the CPU's 8. Control: two nops for the division (the `ret 4` runs)
K29D = ("db 64 8b 0d 00 00 00 00; db 68 00 0a 70 00; db 51; db 64 89 25 00 00 00 00; "  # ecx = fs:[0]; push K29H; push ecx;
        "db 31 d2; db b8 01 00 00 00; db 8b 4c 24 0c; db f7 f1; "  # fs:[0] = esp; edx = 0; eax = 1; ecx = its arg; div ecx
        "db 8b 0c 24; db 64 89 0d 00 00 00 00; db 83 c4 08; db c2 04 00; "  # unregistered; ret 4
        "db 8b 0c 24; db 64 89 0d 00 00 00 00; db 83 c4 08; db c2 08 00")  # L (0x700931): unregistered; ret 8
K29H = "db 8b 44 24 0c; db c7 80 b8 00 00 00 31 09 70 00; db 31 c0; db c3"  # the CONTEXT's eip = L; ContinueExecution
K29D0 = K29D.replace("db f7 f1; ", "db 90; db 90; ")
A16_POP = A14_POP.replace("call K25B", "call K29D")
A16_POP_O = f"{A16_POP}; mov eax, [esp+4]; db 89 ec; pop ebp; ret"
A16_POP_S = f"{A16_POP}; mov eax, [ebp-8]; db 89 ec; pop ebp; ret"
# The function proved's own registration: its handler K29J resumes it at L, behind its ret, code Func does not decode,
# where the two sides differ (eax 1 / 2), after its own division by 0 (G_de_seh_self) or its callee's, K29Z's, a fault at
# a call (G_seh_call_resume: the shape of `__try { f(); } __except (1) { ... }`, and of a catch; "a call need not return"
# is read as leaving the function, not as going on in it elsewhere). K29J sets the CONTEXT's eip to L and its esp to the
# registration (EstablisherFrame), as _except_handler3 restores the frame. Controls: no division (ecx 1 and a nop for
# `div ecx`, the same length): the ret runs, L never does
A16_REG = "db 64 8b 0d 00 00 00 00; db 68 00 09 70 00; db 51; db 64 89 25 00 00 00 00"  # registration, handler 0x700900
A16_UNREG = "db 8b 0c 24; db 64 89 0d 00 00 00 00; db 83 c4 08"
A16_SELF = f"{A16_REG}; db 31 d2; db b8 01 00 00 00; db 31 c9; db f7 f1; {A16_UNREG}; db c3"  # ecx = 0; div ecx; ret
A16_CALL = f"{A16_REG}; call K29Z; {A16_UNREG}; db 31 c0; db c3"
A16_TAIL_O, A16_TAIL_S = (f"{A16_UNREG}; db b8 0{v} 00 00 00; db c3" for v in (1, 2))  # L: unregistered; eax = 1 / 2; ret


def k29j(head):
    """(unit aud16a) the handler resuming head's function at L, the byte behind head: eip = L, esp = the registration
    (its EstablisherFrame); ExceptionContinueExecution."""
    at = BASE + len(D.synth_asm(head, targets={"K29Z": SLOTS[1]}))
    return (f"db 8b 44 24 0c; db c7 80 b8 00 00 00 {at.to_bytes(4, 'little').hex(' ')}; db 8b 4c 24 08; "
            "db 89 88 c4 00 00 00; db 31 c0; db c3")


K29Z = "db 31 d2; db b8 01 00 00 00; db 31 c9; db f7 f1; db c3"  # a division by 0
K29Z0 = K29Z.replace("db f7 f1", "db 41; db 90")  # (ecx 1, a nop: no division)
# A handler the caller installed (CASE_FS0's (offset, handler): the chain's last registration, in the caller's frame)
# sees the CONTEXT, every register: K30H stores its ebx in the global and answers ExceptionContinueSearch (the fault then
# unhandled, the process ends: a crash report's shape). The function proved holds 7 (the original) or 8 (ours) in ebx,
# dead (restored before its ret), when its division by 0 faults: PROVEN, the marker holding the dividend and divisor
# only (FAULT_ESP compares esp, in a callee's own-esp analysis). Control: the divisor its argument (0x1234: no fault)
K30H = "db 8b 44 24 0c; db 8b 80 a4 00 00 00; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"
A16_CTX = "push ebx; db bb 0{v} 00 00 00; db 31 c9; db 31 d2; db b8 06 00 00 00; db f7 f1; db 31 c9; pop ebx; ret"
A16_CTX0 = A16_CTX.replace("db 31 c9; db 31 d2", "db 8b 4c 24 08; db 31 d2")
# (unit aud16a, after unit aud16b's point: neither image is marked NX_COMPAT, so under the default DEP setting .data
# and .shr execute) G_selfmod_pop's callee placed in .data (DATA_CALLEES): every walk reads a callee's bytes at any
# address the call names, a writable section's included, where decision 168's backing check (no executable section
# writable) does not reach: the store into the callee's code does not fault there. Control: the store to a global
K32D, K32D0 = K27M, K27M0
A16_DPOP_O, A16_DPOP_S = (t.replace("call K25B", "call K32D") for t in (A14_POP_O, A14_POP_S))
# NOCAP's own pair (SW_O / SW_S: L = arg0 and *p in two orders) after a #DE in the function proved: the caller's handler
# K31H keeps the CONTEXT's esp + 0x10 (&L, the frame's address) in the global, sets the CONTEXT's ecx (the divisor) to 1
# and resumes at the division; p, loaded from the global, is &L. The frame's address escapes through the CONTEXT, which
# NOCAP's scan does not see (no instruction of the function hands it on). Control: ecx 1 before the division (no fault)
K31H = ("db 8b 44 24 0c; db 8b 88 c4 00 00 00; db 83 c1 10; db 89 0d 00 0f 70 00; "
        "db c7 80 ac 00 00 00 01 00 00 00; db 31 c0; db c3")
A16_DIV = "db 31 c9; db 31 d2; db b8 01 00 00 00; db f7 f1"  # ecx = 0; edx = 0; eax = 1; div ecx
# unit fx13 (2026-12-31): decision 172's check (FAULT_CTX) makes a handler outside the code read see the same CONTEXT on
# both sides; it does not cover the handler resuming the code with a CONTEXT it changed. G_de_resume_ctx: ebx 0 at the
# division by 0 on both sides (every register, the flags and the frame the same there), the original then returns 0,
# ours ebx: the same while ebx is 0. The caller's handler K33H (CASE_FS0) sets the CONTEXT's ebx and ecx to 1 and resumes
# at the division: the original returns 0, ours 1. PROVEN with the check, differs: the open point the maintainer decides
# (FX13_OPEN). Control: ecx 1 before the division (no fault). G0_de_ctx_same_control: G_de_ctx_dead with ebx 7 on both
# sides at the division by 0 (the handler then sees the same ebx): proved with the check, agrees
K33H = ("db 8b 44 24 0c; db c7 80 ac 00 00 00 01 00 00 00; db c7 80 a4 00 00 00 01 00 00 00; db 31 c0; db c3")
A13_RES = "push ebx; db 31 db; db 31 c9; db 31 d2; db b8 01 00 00 00; db f7 f1; {tail}; db 31 c9; pop ebx; ret"
A13_RES_O, A13_RES_S = (A13_RES.format(tail=t) for t in ("db b8 00 00 00 00", "db 89 d8"))


CASES = {
    "P_ebp_to_global": P + ({"KE": KE}, True),
    "P0_control": P + ({"KE": KE0}, False),
    "PA_aligned_ebp": PA + ({"KE": KE}, True),
    "PA0_control": PA + ({"KE": KE0}, False),
    "A_table_launder": pair(LAUNDER) + ({}, True),
    "A0_control": pair(LAUNDER0) + ({}, False),
    "I_own_arg_nested": pair(I_BODY) + ({"KX": KX, "KW": KW}, True),
    "I_own_arg_rep": pair(I_BODY) + ({"KX": KX_REP}, True),
    "I0_control": pair(I_BODY) + ({"KX": KX0}, False),
    "IP_out_arg_rep": pair(IP_BODY) + ({"KS": KS}, True),
    "IP0_control": pair(IP0_BODY) + ({"KS": KS}, False),
    "E2_push_ret": pair(E2_BODY) + ({"K1": K1, "KP": "db 68 00 09 70 00; ret"}, True),  # push 0x700900 (K1); ret
    "E20_control": pair(E2_BODY) + ({"K1": K1, "KP": "xor eax, eax; ret"}, False),
    "E1_join_depth": pair(E1_BODY) + ({"KJ": KJ}, True),
    "E10_control": pair(E1_BODY) + ({"KJ": KJ0}, False),
    "S1_add_esp_neg": pair(S1_BODY.format(alloc="db 83 c4 f0", free="db 83 c4 10")) + ({"K0P": K0P}, True),
    "S1s_sub_caught": pair(S1_BODY.format(alloc="sub esp, 0x10", free="add esp, 0x10")) + ({"K0P": K0P}, True),
    "S2_callee_add_esp_neg": pair(S2_BODY) + ({"K0P": K0P, "K21": K21.format(alloc="db 83 c4 f8")}, True),
    "S2s_sub_caught": pair(S2_BODY) + ({"K0P": K0P, "K21": K21.format(alloc="sub esp, 8")}, True),
    "S20_control": pair(S2_BODY) + ({"K0P": K0P, "K21": K21.format(alloc="db 83 c4 f8").replace("[esp]", "[esp+8]")}, False),
    "X_argx_container_of": pair(X_BODY, X_PRE, X_SW) + ({"KC": KC}, True),
    "X0_control": pair(X_BODY, X_PRE, X_SW) + ({"KC": KC0}, False),
    # caught on esc1's code; each fails when the check it names is taken out (aud3's mutants, see below)
    "C_branch_bits": pair(f"lea edx, [esp+0x10]; push edx; call KB; add esp, 4; {G}") + ({"KB": KB}, True),
    "C_arg_bytes": pair(T_BODY) + ({"KT": KT}, True),
    # on main too (the pre-escape rule of 2026-12-15): no callee; eax rebuilt from branches on the address
    "B_branch_rebuild": pair(f"lea edx, [esp+0x10]; {REBUILD}") + ({}, True),
    "B_store_address": pair(B_STORE) + ({}, True),
    "B0_control": pair(B_STORE0) + ({}, False),
    # control dependence (esc1b, 2026-12-29: IMPLICIT): the bits carried out of a branch on the address by a
    # constant stored under it, or by a call under it; and the controls: a loop whose counter is not
    # frame-derived reloading the pointer, a branch on the address with the pointer loaded after the join
    "B_branch_store": pair(BR_STORE) + ({}, True),
    "B_branch_call": pair(BR_CALL) + ({"KST": KST}, True),
    "B0_counter_control": pair(f"lea edx, [esp+0x10]; mov ecx, 3; LP:; {G}; db 49; jne LP") + ({}, False),
    "B_branch_shift0": pair(BR_SHIFT0) + ({}, True),
    "B_branch_dec_cf": pair(BR_DEC_CF) + ({}, True),
    "B0_join_control": pair(f"lea edx, [esp+0x10]; db f7 c2 00 00 00 80; je SK; xor ecx, ecx; SK:; {G}; jmp N; N:")
    + ({}, False),
    # the flags after a shift by a count that may be 0 (unit dfs1)
    "F_shift0_flags": (SHIFT0_EQ.format(k="34", j=""), SHIFT0_EQ.format(k="35", j=""), {}, True),
    "F_shift0_flags_block": (SHIFT0_EQ.format(k="34", j="jmp X; X:; "), SHIFT0_EQ.format(k="35", j="jmp X; X:; "), {}, True),
    "B_setcc_shift0": pair(BR_SETCC) + ({}, True),
    # an entry block that a loop enters again (unit dfs1): its entry values are not the arguments' on the second pass
    "I_entry_loop": pair(KL_BODY) + ({"KL": KL}, True),
    "I0_entry_loop_control": pair(KL_BODY) + ({"KL": KL0}, False),
    # ARGREADS (unit dfs1): the reads through an argument a callee may take as the caller's clean cells
    "R_read_tainted_cell": pair(R1_BODY) + ({"KR": KR}, True),
    "R_read_after_write": pair(R2_BODY) + ({"KRW": KRW}, True),
    "R_read_own_arg": pair(R3_BODY) + ({"KO": KO}, True),
    "R_read_below_esp": pair(R4_BODY) + ({"KBL": KBL}, True),
    "R_nested_after_write": pair(R2_BODY.replace("KRW", "KN")) + ({"KN": KN, "KR": KR}, True),
    "R_tail_after_write": pair(R6_BODY) + ({"KTW": KTW, "KR3": KR3}, True),
    "R0_nested_control": pair(R0_BODY.format(k="KN0")) + ({"KN0": KN0, "KR": KR}, False),
    "R0_tail_control": pair(R0_BODY.format(k="KT0")) + ({"KT0": KT0, "KR2": KR2}, False),
    # mov [esp + 4 * ecx + 0x14], ecx; inc ecx; cmp ecx, 3: a local array of three filled, then the pointer loaded
    "B0_array_control": pair(f"xor ecx, ecx; LP:; db 89 4c 8c 14; db 41; db 83 f9 03; jne LP; {G}") + ({}, False),
    # unit aud4a: a write through an argument's pointer into the callee's own view of the frame (open: AUD4A_OPEN)
    "W_ptr_own_arg": pair(W_BODY.format(k="KPW")) + ({"KPW": KPW}, True),
    "W0_control": pair(W_BODY.format(k="KPW")) + ({"KPW": KPW0}, False),
    "W_ptr_own_arg_ret": pair(WR_BODY.format(k="KPR")) + ({"KPR": KPR}, True),
    "W0_ret_control": pair(WR_BODY.format(k="KPR")) + ({"KPR": KPR0}, False),
    "W_ptr_caller_local": pair(WL_BODY.format(k="KPL")) + ({"KPL": KPL}, True),
    "W_ptr_nested": pair(WL_BODY.format(k="KWN")) + ({"KWN": KWN, "KS2": KS2}, True),
    "R_nested_own_view": pair(WL_BODY.format(k="KWR")) + ({"KWR": KWR, "KR": KR}, True),
    # unit nc2: neighbours of W (each PROVEN on 8faada0e)
    "W_ptr_below_esp": pair(WB_BODY) + ({"KBW": KBW}, True),
    "W_nested_unanalysed": pair(W_BODY.format(k="KWA")) + ({"KWA": KWA.format(k="KA"), "KA": KA}, True),
    "W0_nested_control": pair(W_BODY.format(k="KWA")) + ({"KWA": KWA.format(k="KA0"), "KA0": KA0}, False),
    "W_tail_target": pair(W_BODY.format(k="KWT")) + ({"KWT": KWT.format(k="KA2"), "KA2": KA2}, True),
    "W0_tail_control": pair(W_BODY.format(k="KWT")) + ({"KWT": KWT.format(k="KA0"), "KA0": KA0}, False),
    "W_rep_source": pair(W_BODY.format(k="KWM")) + ({"KWM": KWM}, True),
    "W_rep_source_count": pair(W_BODY.format(k="KWM2")) + ({"KWM2": KWM2}, True),
    "W_indexed_load": pair(W_BODY.format(k="KWI")) + ({"KWI": KWI}, True),
    "D_aligned_entry_region": aligned_pair("mov [ebp+8], eax; ") + ({"KD": KD}, True),
    "D0_aligned_control": aligned_pair("") + ({"KD": KD}, False),
    "D_aligned_below_entry": aligned_pair2("0x24") + ({"KS2": KS2}, True),
    # unit aud4a: aud3's I fix bypassed by Func.pre_args (open); without the later lea it holds (I_own_arg_no_late_lea)
    "I_own_arg_pre_args": pair(Q_BODY.format(k="KQ")) + ({"KQ": KQ}, True),
    "I0_pre_args_control": pair(Q_BODY.format(k="KQ")) + ({"KQ": KQ0}, False),
    "I_own_arg_pre_args_nested": pair(Q_BODY.format(k="KQ2")) + ({"KQ2": KQ2, "KQC": KQC}, True),
    "I_own_arg_no_late_lea": pair(Q_BODY.format(k="KQ3")) + ({"KQ3": KQ3}, True),
    "I_own_arg_pre_args_rep": pair(Q_BODY.format(k="KQR")) + ({"KQR": KQR}, True),
    # unit aud4a: ARGREADS cases its own R cases leave out (each refused today)
    "R_twice_cache": pair(TW_BODY.format(m="0x14")) + ({"KR": KR}, True),
    "R0_twice_control": pair(TW_BODY.format(m="0x18")) + ({"KR": KR}, False),
    "R_negative_offset": pair(NG_BODY) + ({"KRN": KRN}, True),
    "R_past_frame": pair(PF_BODY) + ({"KRP": KRP}, True),
    "R_nested_tainted_cell": pair(RN_BODY) + ({"KN0": KN0, "KR": KR}, True),
    "R_read_straddle": pair(RS_BODY) + ({"KRS": KRS}, True),
    "R_tail_changed_arg": pair(RT_BODY) + ({"KTJ": KTJ, "KR3": KR3}, True),
    "F0_fallback_nested_control": pair(FB_BODY) + ({"KFB": KFB, "KR": KR}, False),
    # unit aud4a: IMPLICIT scopes (each closed by IMPLICIT; with --no-implicit expected failures)
    "B_loop_count": pair("lea edx, [esp+0x10]; mov eax, 0x1fff00; LP:; db 39 d0; je DONE; db 83 c0 04; jmp LP; DONE:")
    + ({}, True),  # cmp eax, edx; add eax, 4: the counter that leaves the loop is the address
    "B_branch_flags_block": pair("lea edx, [esp+0x10]; xor eax, eax; " + "; ".join(
        f"db f7 c2 {le(1 << b)}; jmp N{b}; N{b}:; je S{b}; db 0d {le(1 << b)}; S{b}:" for b in range(32))) + ({}, True),
    "B_rejoin_at_call": pair("lea edx, [esp+0x10]; xor eax, eax; " + "; ".join(
        f"db f7 c2 {le(1 << b)}; je S{b}; db 0d {le(1 << b)}; S{b}:; push eax; call K0; pop eax" for b in range(32)))
    + ({"K0": "xor ecx, ecx; ret"}, True),
    "B_nested_clean_inner": pair("lea edx, [esp+0x10]; xor eax, eax; mov ecx, 1; " + "; ".join(
        f"db f7 c2 {le(1 << b)}; je S{b}; test ecx, ecx; je S{b}; db 0d {le(1 << b)}; S{b}:" for b in range(32)))
    + ({}, True),
    "B0_unchanged_control": pair(f"lea edx, [esp+0x10]; {G}; db f7 c2 00 00 00 80; je SK; xor ecx, ecx; SK:") + ({}, False),
    # unit wb1: ARGVALS, argument values across a callee's blocks and through reloads of its own argument cells
    "V0_reload_control": pair(V_BODY.format(k="KV")) + ({"KV": KV, "KZ": KZ}, False),
    "V0_block_control": pair(VB_BODY.format(k="KVB")) + ({"KVB": KVB}, False),
    "V_own_store_reload": pair(V_BODY.format(k="KVS")) + ({"KVS": KVS}, True),
    "V_indexed_store_reload": pair(V_BODY.format(k="KVI")) + ({"KVI": KVI}, True),
    "V_loop_step": pair(LS_BODY.format(k="KLS")) + ({"KLS": KLS}, True),
    "V_join_two_args": pair(JA_BODY) + ({"KJA": KJA}, True),
    "V_read_after_write_block": pair(R2_BODY.replace("KRW", "KRWB")) + ({"KRWB": KRWB}, True),
    "V_ptr_below_esp_push": pair(PB_BODY) + ({"KPB": KPB, "KS2": KS2}, True),
    # unit wb1: NONNULL, a callee's null test of an argument its caller gives as a plain frame address
    "N0_nonnull_control": pair(V_BODY.format(k="KVN")) + ({"KVN": KVN}, False),
    "N0_nested_control": pair(N0_BODY.format(k="KN2")) + ({"KN2": KN2, "KNZ": KNZ}, False),
    "N_masked_arg": pair(N_BODY.format(k="KNZ")) + ({"KNZ": KNZ}, True),
    "N_masked_nested": pair(N_BODY.format(k="KN2")) + ({"KN2": KN2, "KNZ": KNZ}, True),
    "N_masked_tail": pair(N_BODY.format(k="KNT")) + ({"KNT": KNT, "KNZ": KNZ}, True),
    "N_test_mask": pair(NB_BODY) + ({"KNB": KNB}, True),
    # unit wb1: ARGVALS's checks at a call
    "V0_below_control": pair(V_BODY.format(k="KBC")) + ({"KBC": KBC, "KS2": KS2}, False),
    "V_ptr_own_arg_nested": pair(BN_BODY) + ({"KBN": KBN, "KS4": KS4}, True),
    "V_reload_after_ptr_store": pair(RL_BODY) + ({"KRL": KRL}, True),
    "V_rep_reload": pair(RP_BODY.format(k="KUP")) + ({"KUP": KUP}, True),
    "V_rep_nested_reload": pair(RP_BODY.format(k="KUN")) + ({"KUN": KUN, "KUS": KUS}, True),
    "V_ptr_masked_below_push": pair(PM_BODY) + ({"KPB": KPB, "KS2": KS2}, True),
    "W_ptr_own_arg_block": pair(W_BODY.format(k="KPWB")) + ({"KPWB": KPWB}, True),
    "V_nested_writes_arg_cell": pair(V_BODY.format(k="KAA")) + ({"KAA": KAA.format(k="KW8"), "KW8": KW8}, True),
    "V_tail_writes_arg_cell": pair(V_BODY.format(k="KAA")) + ({"KAA": KAA.format(k="KJT"), "KJT": "jmp KW8",
                                                                "KW8": KW8}, True),
    # the flags model (unit flg1): `sub esp, imm` in a plain frame; the flags a call or a division left
    "F_sub_esp_flags": (SUBESP.format(a=CMP_K.format(k="34"), b="sub esp, 8"),
                        SUBESP.format(a="sub esp, 8", b=CMP_K.format(k="34")), {}, True),
    "F_call_inc_cf": (after("34", CALL_KFR, INC_JB), after("35", CALL_KFR, INC_JB), {"KFR": KFR}, True),
    "F_call_inc_cf_block": (after("34", CALL_KFR, INC_JB, "jmp X; X:; "), after("35", CALL_KFR, INC_JB, "jmp X; X:; "),
                            {"KFR": KFR}, True),
    "F_div_dec_cf": (after("34", DIV_ECX, DEC_JB), after("35", DIV_ECX, DEC_JB), {}, True),
    "F_call_shift0": (after("34", CALL_KFR, SHL0_JE), after("35", CALL_KFR, SHL0_JE), {"KFR": KFR}, True),
    "F0_call_dec_zf_control": (after("34", CALL_KFR, DEC_JNE), after("35", CALL_KFR, DEC_JNE), {"KFR": KFR}, False),
    # NOCAP and the flags (unit flg1)
    "C_flags_callee": pair(f"{GZ}; {FL_BITS.format(calls='call KFL')}; {G}") + ({"KFL": KFL}, True),
    "C_flags_passthrough": pair(f"{GZ}; {FL_BITS.format(calls='call KFN; call KFL')}; {G}")
    + ({"KFL": KFL, "KFN": KFN}, True),
    "C_flags_tail": pair(f"{GZ}; {FL_TAIL}; {G}") + ({"KFL": KFL, "KFT": KFT}, True),
    "C0_flags_unread_control": pair(f"lea edx, [esp+0x10]; mov edx, 0; mov ecx, 2; call KFU; {G}")
    + ({"KFU": KFU}, False),
    # unit aud4a's re-check of nc2 (worker/fx2): aligned frames (open: AUD4A_OPEN)
    "A_write_below_esp_aligned": al_pair(HBA, "call KBA") + ({"KBA": KBA}, True),
    "A0_write_below_esp_aligned_control": al_pair(HBA0, "call KBA") + ({"KBA": KBA}, False),
    "A_write_below_esp_aligned_callee": pair(f"lea ecx, [esp+0x10]; call KAC; {G}") + ({"KAC": KAC, "KBA": KBA}, True),
    "A0_write_below_esp_aligned_callee_control": pair(f"lea ecx, [esp+0x10]; call KAC0; {G}")
    + ({"KAC0": KAC0, "KBA": KBA}, False),
    "A_stale_below_align": al_pair("lea ecx, [esp+0x10]", "call KSA", PRE_STALE) + ({"KSA": KSA}, True),
    "A0_stale_below_align_control": al_pair("lea ecx, [esp+0x10]", "call KSA0", PRE_STALE) + ({"KSA0": KSA0}, False),
    "A_stale_below_align_read": al_pair(HRA, "call KRA; add esp, 4", PRE_STALE) + ({"KRA": KRA}, True),
    "A0_stale_below_align_read_control": al_pair(HRA, "call KRA0; add esp, 4", PRE_STALE) + ({"KRA0": KRA0}, False),
    # the re-check's neighbours that nc2's fixes close (each PROVEN on 24a7a22f)
    "W_pop_mem": pair(W_BODY.format(k="KPM")) + ({"KPM": KPM}, True),
    "W_add_mem": pair(W_BODY.format(k="KAM")) + ({"KAM": KAM}, True),
    "I_pre_args_callee_nested": pair(Q_BODY.format(k="KQN")) + ({"KQN": KQN, "KQ": KQ}, True),
    # an assumption both rules make (PROVEN with the rule off too: AUD4A_ASSUMED)
    "N_given_nothing_esp_ret": pair(f"call KER; mov [0x700f00], eax; {G}") + ({"KER": KER}, True),
    "N_nested": pair(f"call KEN; mov [0x700f00], eax; {G}") + ({"KEN": KEN, "KER2": KER2}, True),
    "N_tail": pair(f"call KET; mov [0x700f00], eax; {G}") + ({"KET": KET, "KER": KER}, True),
    "N_esp_copied": pair(f"call KEM; mov [0x700f00], eax; {G}") + ({"KEM": KEM}, True),
    "N_store": pair(f"call KES; {G}") + ({"KES": KES}, True),
    "N_frame_pointer_pushed": pair(f"call KEP; mov [0x700f00], eax; {G}") + ({"KEP": KEP, "KEQ": KEQ}, True),
    "N0_ebp_register_control": pair(f"call KEB; mov [0x700f00], eax; {G}") + ({"KEB": KEB}, False),
    "N0_own_frame_control": pair(f"call KEF; mov [0x700f00], eax; {G}") + ({"KEF": KEF}, False),
    "N_read_as_argument": pair(f"call KEA; mov [0x700f00], eax; {G}") + ({"KEA": KEA}, True),
    "N_callee_leaves_ebx": pair(f"call KCB; mov [0x700f00], ebx; {G}") + ({"KCB": KCB}, True),
    "N_callee_leaves_ebp": pair(f"call KCP; mov [0x700f00], ebp; {G}") + ({"KCP": KCP}, True),
    "N_callee_leaves_ebx_nested": pair(f"call KCN; db 83 c3 04; mov [0x700f00], ebx; {G}")  # add ebx, 4
    + ({"KCN": KCN, "KCB": KCB}, True),
    "N0_callee_saved_constant_control": pair(f"call KCC; mov [0x700f00], ebx; {G}") + ({"KCC": KCC}, False),
    # unit nc2's second round: the aligned holes' neighbours
    "A_write_below_esp_aligned_offset": al_pair(HBA0, "call KBO") + ({"KBO": KBO}, True),
    "A0_write_below_esp_aligned_offset_control": al_pair(HBA0, "call KBO0") + ({"KBO0": KBO0}, False),
    "A_stale_after_restore": ar_pair("mov eax, [esp+0x10]") + ({}, True),
    "A0_stale_after_restore_control": ar_pair(G) + ({}, False),
    "A_padding_wide": al64_pair("lea ecx, [esp+0x10]", "call KPA", PRE_KX) + ({"KXP": KXP, "KPA": KPA}, True),
    "A0_restore_padding_control": pair(f"lea ecx, [esp+0x10]; call KZ0; lea ecx, [esp+0x10]; call KAL; {G}")
    + ({"KZ0": KZ0, "KAL": KAL}, False),
    "A0_padding_wide_control": al64_pair("lea ecx, [esp+0x10]", "call KPA0", PRE_KX) + ({"KXP": KXP, "KPA0": KPA0}, False),
    # unit aud5a: open counterexamples (AUD5A_OPEN; each PROVEN, the sides differing): ARGVALS's own argument cells
    # written by a call made with esp above the entry esp; NOCAP's and OWN_ESP's return address rewritten
    "V_call_above_entry": pair(A5_BODY.format(k="KAV2")) + ({"KAV2": KAV2, "KZ": KZ}, True),
    "V0_call_above_entry_control": pair(A5_BODY.format(k="KAV0")) + ({"KAV0": KAV0, "KZ": KZ}, False),
    "V_nested_local_above_entry": pair(V_BODY.format(k="KAV3")) + ({"KAV3": KAV3, "KAVP": KAVP}, True),
    "C_ret_redirect_rep": pair(R5_BODY) + ({"K5G": K5G, "K5RR": K5RR}, True),
    # (unit fx4: the control is a rep through an argument's pointer to a cell of the caller at or above its esp, still
    # taken, recorded in cw; until then it passed K5RR the same esp - 4 with K5G storing nothing, a return address
    # rewritten all the same, which F3 refuses)
    "C0_ret_redirect_rep_control": pair(R5_BODY.replace("lea edx, [esp-4]", "lea edx, [esp+8]"))
    + ({"K5G": K5G0R, "K5RR": K5RR}, False),
    "C_ret_redirect_store": pair(R5_BODY.replace("K5RR", "K5RS")) + ({"K5G": K5G.replace(
        le(after_call(R5_PRE, ['K5G', 'K5RR'])), le(after_call(R5_PRE.replace("K5RR", "K5RS"), ['K5G', 'K5RS']))),
        "K5RS": K5RS}, True),
    "C_own_ret_overwrite": pair(f"lea ecx, [esp+0x10]; call K5MO; {G}") + ({"K5G": K5GM, "K5MO": K5MO}, True),
    "C0_own_ret_control": pair(f"lea ecx, [esp+0x10]; call K5MO; {G}") + ({"K5G": K5GM, "K5MO": KZ}, False),
    "C_nested_ret_overwrite": pair(f"lea ecx, [esp+0x10]; call K5MN; {G}") + ({"K5G": K5GN, "K5MN": K5MN, "K5WR": K5WR}, True),
    "C_indexed_ret_overwrite": pair(f"lea ecx, [esp+0x10]; xor edx, edx; call K5IO; {G}")
    + ({"K5G": K5GI, "K5IO": K5IO}, True),  # (unit fx4)
    "N_ret_gadget": pair(f"call K5N0; {G}") + ({"K5N0": K5N0, "K5ND": K5ND}, True),
    # (unit fx4: the control writes a local of K5N0's below its entry esp; until then K5N0 itself, which rewrites its
    # return address, and F4 refuses that whatever K5ND does)
    "N0_ret_gadget_control": pair(f"call K5N0; {G}") + ({"K5N0": K5N00, "K5ND": K5ND0}, False),
    "N_aligned_ret_write": pair(f"call K5AW; {G}") + ({"K5AW": K5AW, "K5ND": K5ND}, True),  # (unit fx4)
    "N0_aligned_write_control": pair(f"call K5AW; {G}") + ({"K5AW": K5AW0, "K5ND": K5ND0}, False),
    "N_own_local_plus_const": pair(f"call K5LP; mov [0x700f00], eax; {G}") + ({"K5LP": K5LP}, True),
    "N0_own_local_control": pair(f"call K5LP; mov [0x700f00], eax; {G}") + ({"K5LP": K5LP0}, False),
    "N_own_arg_plus_const": pair(f"push ecx; call K5AP; db 83 c4 04; mov [0x700f00], eax; {G}") + ({"K5AP": K5AP}, True),
    "N0_own_arg_control": pair(f"push ecx; call K5AP; db 83 c4 04; mov [0x700f00], eax; {G}") + ({"K5AP": K5AP0}, False),
    # (unit fx4's F5)
    "N_spill_plus_const": pair(f"call K5SP; mov [0x700f00], eax; {G}") + ({"K5SP": K5SP}, True),
    "N_nested_given_plus_const": pair(f"call K5NG; mov [0x700f00], eax; {G}") + ({"K5NG": K5NG, "K5NA": K5NA}, True),
    "N0_nested_given_control": pair(f"call K5NG; mov [0x700f00], eax; {G}") + ({"K5NG": K5NG, "K5NA": K5NA0}, False),
    "N_nested_own_plus_const": pair(f"call K5OC; mov [0x700f00], eax; {G}") + ({"K5OC": K5OC, "K5OL": K5OL}, True),
    "N0_nested_own_control": pair(f"call K5OC; mov [0x700f00], eax; {G}") + ({"K5OC": K5OC0, "K5OL": K5OL}, False),
    "N_nested_store_arg": pair(f"call K5SC; mov [0x700f00], eax; {G}") + ({"K5SC": K5SC, "K5SA2": K5SA2}, True),
    "N0_nested_store_control": pair(f"call K5SC; mov [0x700f00], eax; {G}") + ({"K5SC": K5SC, "K5SA2": K5SA20}, False),
    "N_stale_below_esp": pair(f"call K5ST; mov [0x700f00], eax; {G}") + ({"K5ST": K5ST, "K5SR": K5SR}, True),
    "N0_stale_below_control": pair(f"call K5ST; mov [0x700f00], eax; {G}") + ({"K5ST": K5ST, "K5SR": K5SR0}, False),
    "N_branch_rebuild_own": pair(f"call K5RB; mov [0x700f00], eax; {G}") + ({"K5RB": K5RB}, True),
    "N0_branch_rebuild_control": pair(f"call K5RB; mov [0x700f00], eax; {G}") + ({"K5RB": K5RB0}, False),
    "N_ebp_lea": pair(f"call K5EL; mov [0x700f00], eax; {G}") + ({"K5EL": K5EL}, True),
    "N_lea_index": pair(f"call K5IX; mov [0x700f00], eax; {G}") + ({"K5IX": K5IX}, True),
    "N_xchg_ebp": pair(f"call K5XE; mov [0x700f00], eax; {G}") + ({"K5XE": K5XE}, True),
    "A_stale_below_align_delta": al_pair("lea ecx, [esp+0x10]", "call K5SA", PRE_D) + ({"K5SA": K5SA}, True),
    "A0_stale_below_align_delta_control": al_pair("lea ecx, [esp+0x10]", "call K5SA0", PRE_D) + ({"K5SA0": K5SA0}, False),
    # unit aud6a: open counterexamples (AUD6A_OPEN; each PROVEN, the sides differing)
    "C_nested_arg_area_ret": pair(f"lea ecx, [esp+0x10]; call K6A; {G}") + ({"K5G": K5G6A, "K6A": K6A, "K6B": K6B}, True),
    "C0_nested_arg_area_control": pair(f"lea ecx, [esp+0x10]; call K6A; {G}")
    + ({"K5G": K5G6A, "K6A": K6A, "K6B": K6B0}, False),
    "N_nested_arg_area_ret": pair(f"call K6C; {G}") + ({"K6C": K6C, "K6D": K6D, "K6G": K6G6C}, True),
    "N0_nested_arg_area_control": pair(f"call K6C; {G}") + ({"K6C": K6C, "K6D": K6D0, "K6G": K6G6C}, False),
    "N_guessed_pop_ret": pair(f"{P6E}; add esp, 8; {G}") + ({"K6E": K6E, "K6F": K6F, "K6G": K6G6E}, True),
    "N0_guessed_pop_control": pair(f"{P6E}; add esp, 8; {G}") + ({"K6E": K6E, "K6F": K6F0, "K6G": K6G6E}, False),
    "C_guessed_pop_ret": pair(f"{P6EC}; add esp, 8; {G}") + ({"K5G": K5G6EC, "K6E": K6E, "K6F": K6F}, True),
    "C0_guessed_pop_control": pair(f"{P6EC}; add esp, 8; {G}") + ({"K5G": K5G6EC, "K6E": K6E, "K6F": K6F0}, False),
    "N_pop_stale": pair(f"call K6P; mov [0x700f00], eax; {G}") + ({"K6P": K6P, "K6Q": K6Q}, True),
    "N0_pop_stale_control": pair(f"call K6P; mov [0x700f00], eax; {G}") + ({"K6P": K6P0, "K6Q": K6Q}, False),
    "N_seh_reload": pair(f"call K6S; mov [0x700f00], eax; {G}") + ({"K6S": K6S}, True),
    "N0_seh_reload_control": pair(f"call K6S; mov [0x700f00], eax; {G}") + ({"K6S": K6S0}, False),
    "N_mul_flags": pair(f"call K6M; mov [0x700f00], eax; {G}") + ({"K6M": f"lea ecx, [esp-4]; {MULRB6}"}, True),
    "N0_mul_flags_control": pair(f"call K6M; mov [0x700f00], eax; {G}") + ({"K6M": f"mov ecx, 0x1234; {MULRB6}"}, False),
    "N_scan_count": pair(f"call K6R; mov [0x700f00], eax; {G}") + ({"K6R": f"lea ecx, [esp-4]; {SCAN6}"}, True),
    "N0_scan_count_control": pair(f"call K6R; mov [0x700f00], eax; {G}") + ({"K6R": f"mov ecx, 0x1234; {SCAN6}"}, False),
    "N_known_count_subreg": pair(f"call K6K; {G}") + ({"K6K": f"mov ecx, 1; db b1 02; {REPK6}", "K6G": K6G6K}, True),
    "N0_known_count_control": pair(f"call K6K; {G}") + ({"K6K": f"mov ecx, 1; db b1 01; {REPK6}", "K6G": K6G6K}, False),
    "N_may_address_diff": pair(f"call K6V; mov [0x700f00], eax; {G}") + ({"K6V": DIFF6.format(j="jne")}, True),
    "N0_may_address_diff_control": pair(f"call K6V; mov [0x700f00], eax; {G}")
    + ({"K6V": DIFF6.replace("xor eax, eax", "lea eax, [esp-0xc]").format(j="jne")}, False),
    "N_fnsave_ret": fnsave_pair("e4") + (True,),
    "N0_fnsave_control": fnsave_pair("94") + (False,),
    "N_maskmov_ret": pair(f"call K6X; {G}") + ({"K6X": MASKMOV6.format(o="", g=hex(slot(N6X, "K6G"))), "K6G": K6G6X}, True),
    "N0_maskmov_control": pair(f"call K6X; {G}")
    + ({"K6X": MASKMOV6.format(o="-0x10", g=hex(slot(N6X, "K6G"))), "K6G": K6G6X}, False),
    # unit fx5: neighbours of aud6a's cases, PROVEN before fx5's fixes (FX5_FIXED)
    "N_nested2_arg_area_ret": pair(f"call K7C; {G}") + ({"K7C": K7C, "K7C2": K7C2, "K7D": K7D, "K6G": K6G7C}, True),
    "N0_nested2_arg_area_control": pair(f"call K7C; {G}") + ({"K7C": K7C, "K7C2": K7C2, "K7D": K7D0, "K6G": K6G7C}, False),
    "C_nested2_arg_area_ret": pair(f"lea ecx, [esp+0x10]; call K7A; {G}")
    + ({"K5G": K5G7A, "K7A": K7A, "K7A2": K7A2, "K7B": K7B}, True),
    "C0_nested2_arg_area_control": pair(f"lea ecx, [esp+0x10]; call K7A; {G}")
    + ({"K5G": K5G7A, "K7A": K7A, "K7A2": K7A2, "K7B": K7B0}, False),
    "N_nested_tail_arg_area_ret": pair(f"call K7E; {G}") + ({"K7E": K7E, "K7T": K7T, "K7D": K7DT, "K6G": K6G7T}, True),
    "N0_nested_tail_arg_area_control": pair(f"call K7E; {G}")
    + ({"K7E": K7E, "K7T": K7T, "K7D": K7DT0, "K6G": K6G7T}, False),
    "C_nested_tail_arg_area_ret": pair(f"lea ecx, [esp+0x10]; call K7F; {G}")
    + ({"K5G": K5G7U, "K7F": K7F, "K7U": K7U, "K7B": K7BU}, True),
    "C0_nested_tail_arg_area_control": pair(f"lea ecx, [esp+0x10]; call K7F; {G}")
    + ({"K5G": K5G7U, "K7F": K7F, "K7U": K7U, "K7B": K7BU0}, False),
    "C_nested_given_nothing_ret": pair(f"lea ecx, [esp+0x10]; call K7A3; {G}")
    + ({"K7A3": K7A3, "K7D": K7DN, "K6G": K6G7N}, True),
    "C0_nested_given_nothing_control": pair(f"lea ecx, [esp+0x10]; call K7A3; {G}")
    + ({"K7A3": K7A3, "K7D": K7DN0, "K6G": K6G7N}, False),
    "C_aligned_nested_arg_area_ret": pair(f"lea ecx, [esp+0x10]; call K7AL; {G}")
    + ({"K5G": K5G7AL, "K7AL": K7AL, "K7BL": K7BL}, True),
    "C0_aligned_nested_arg_area_control": pair(f"lea ecx, [esp+0x10]; call K7AL; {G}")
    + ({"K5G": K5G7AL, "K7AL": K7AL, "K7BL": K7BL0}, False),
    "N_ss_prefix_ret": pair(f"call K7S; {G}") + ({"K7S": f"db 36 c7 04 24 {le(slot(N7S, 'K6G'))}; xor eax, eax; ret",
                                                  "K6G": K6G7S}, True),
    "N0_ss_prefix_control": pair(f"call K7S; {G}")
    + ({"K7S": f"db 36 c7 44 24 fc {le(slot(N7S, 'K6G'))}; xor eax, eax; ret", "K6G": K6G7S}, False),
    "N_ss_esp_store": pair(f"call K7SE; {G}") + ({"K7SE": K7SE}, True),
    "N0_ss_esp_store_control": pair(f"call K7SE; {G}") + ({"K7SE": K7SE0}, False),
    "N_fxsave_ret": fxsave_pair("e0 ff ff ff") + (True,),
    "N0_fxsave_control": fxsave_pair("00 fe ff ff") + (False,),
    "N_enter_ret": pair(f"call K7N; {G}") + ({"K7N": K7N, "K7G": K7G}, True),
    "N0_enter_control": pair(f"call K7N; {G}") + ({"K7N": K7N0, "K7G": K7G}, False),
    **{f"N_{k}": pair(f"call K8A; mov [0x700f00], eax; {G}") + ({"K8A": k8(k), "K8B": K8B}, True) for k in K8},
    **{f"N0_{k}_control": pair(f"call K8A; mov [0x700f00], eax; {G}")
       + ({"K8A": k8(k, True), "K8B": K8B0 if k == "callee_ebx" else K8B}, False) for k in K8},
    "N_std_ret": pair(f"db 6a 00; db 6a 00; call K8S; {G}") + ({"K8S": K8S, "K6G": gadget(A8S)}, True),
    "N0_std_control": pair(f"db 6a 00; db 6a 00; call K8S; {G}") + ({"K8S": K8S0, "K6G": gadget(A8S)}, False),
    "N_seh_nested": pair(f"call K8E; {G}") + ({"K8E": K8E, "K8F": K8F}, True),
    "N_bts_ret": pair(f"call K8T; {G}") + ({"K8T": K8T, "K6G": K6G8T}, True),
    "N_teb_alias": pair(f"call K8E; {G}") + ({"K8E": K8E, "K8F": K8F2}, True),
    "N0_teb_alias_control": pair(f"call K8E; {G}") + ({"K8E": K8E0, "K8F": K8F2}, False),
    "N_std_call": pair(f"call K8D; {G}") + ({"K8D": K8D, "K8S1": K8S1D, "K6G": K6G8D}, True),
    "N0_std_call_control": pair(f"call K8D; {G}") + ({"K8D": K8D0, "K8S1": K8S1D, "K6G": K6G8D}, False),
    "N0_bts_control": pair(f"call K8T; {G}") + ({"K8T": K8T0, "K6G": K6G8T}, False),
    "N0_seh_nested_control": pair(f"call K8E; {G}") + ({"K8E": K8E0, "K8F": K8F}, False),
    # (the boundary unit fx4 states, AUD6A_ASSUMED: the function proved adds a constant to the address of its callee's
    # dead local, returned in eax, or left in its outgoing argument cell, and reaches its own L)
    "N_dead_frame_plus_const": pair(f"call K5LP; db 83 c0 18; mov [0x700f00], eax; {G}") + ({"K5LP": K5LP0}, True),
    "N_dead_frame_arg_plus_const": pair(f"db 6a 00; call K5SA2; pop eax; db 83 c0 1c; mov [0x700f00], eax; {G}")
    + ({"K5SA2": K5SA2}, True),
    # unit aud6a: checks no case pinned (each refused; PROVEN with the check taken out of a copy of dfequiv.py,
    # build/scratch/aud6a/py/mutate.py of unit aud6a)
    "V_call_above_entry_intact": pair(A5_BODY.format(k="KAV4")) + ({"KAV4": KAV4, "KZ": KZ}, True),
    "N_push_above_entry": pair(f"call K6U; {G}") + ({"K6U": f"db 83 c4 04; db 68 {le(slot(N6U, 'K6G'))}; ret", "K6G": K6G6U},
                                                    True),  # add esp, 4; push K6G; ret
    "N0_push_above_entry_control": pair(f"call K6U; {G}") + ({"K6U": "db 83 c4 04; db 83 ec 04; ret", "K6G": K6G6U}, False),
    "N_ret_through_reg": pair(f"call K6T; {G}")
    + ({"K6T": f"lea eax, [esp]; db c7 00 {le(slot(N6T, 'K6G'))}; xor eax, eax; ret", "K6G": K6G6T}, True),
    "N0_ret_through_reg_control": pair(f"call K6T; {G}")
    + ({"K6T": f"lea eax, [esp-4]; db c7 00 {le(slot(N6T, 'K6G'))}; xor eax, eax; ret", "K6G": K6G6T}, False),
    "C_rep_own_ret": pair(f"lea ecx, [esp+0x10]; call K6W; {G}")
    + ({"K5G": K5G6W, "K6W": REPW6.format(g=hex(slot(N6W, "K5G")), n=2)}, True),
    "C0_rep_own_ret_control": pair(f"lea ecx, [esp+0x10]; call K6W; {G}")
    + ({"K5G": K5G6W, "K6W": REPW6.format(g=hex(slot(N6W, "K5G")), n=1)}, False),
    "N_store_outside_plus_const": pair(f"call K6O; {G}") + ({"K6O": K6O}, True),
    "N0_store_outside_control": pair(f"call K6O; {G}") + ({"K6O": K6O0}, False),
    "N_tail_returns_plus_const": pair(f"call K6H; mov [0x700f00], eax; {G}")
    + ({"K6H": K6H, "K6I": "db 83 c0 18; ret"}, True),
    "N0_tail_returns_control": pair(f"call K6H; mov [0x700f00], eax; {G}") + ({"K6H": K6H, "K6I": "ret"}, False),
    "N_movd_roundtrip": pair(f"call K6J; mov [0x700f00], eax; {G}") + ({"K6J": K6J}, True),
    "N_call_unknown_depth": pair(f"call K6Y; mov [0x700f00], eax; {G}") + ({"K6Y": K6Y, "K6L": "db 83 c0 1c; ret"}, True),
    # (unit aud7a) open counterexamples, AUD7A_OPEN
    "N_fxrstor_launder": pair(f"call K9F; mov [0x700f00], eax; {G}") + ({"K9F": K9F}, True),
    "N0_fxrstor_control": pair(f"call K9F; mov [0x700f00], eax; {G}") + ({"K9F": K9F0}, False),
    "N_teb_before_seh": pair(f"call K9T; mov [0x700f00], eax; {G}") + ({"K9T": K9T}, True),
    "N0_teb_before_seh_control": pair(f"call K9T; mov [0x700f00], eax; {G}") + ({"K9T": K9T0}, False),
    "N_dead_frame_stale": pair(f"call K9L; sub esp, 8; pop eax; db 83 c4 04; db 83 c0 18; mov [0x700f00], eax; {G}")
    + ({"K9L": K9L}, True),
    "N0_dead_frame_stale_control": pair(f"call K9L; sub esp, 8; pop eax; db 83 c4 04; db 83 c0 18; mov [0x700f00], eax; "
                                        f"{G}") + ({"K9L": K9L0}, False),
    "N_dead_frame_next_callee": pair(f"call K9L; call K9R; mov [0x700f00], eax; {G}") + ({"K9L": K9L, "K9R": K9R}, True),
    "N0_dead_frame_next_control": pair(f"call K9L; call K9R; mov [0x700f00], eax; {G}") + ({"K9L": K9L0, "K9R": K9R},
                                                                                           False),
    "N_partial_store_cell": pair(f"call K9B; mov [0x700f00], eax; {G}") + ({"K9B": K9B}, True),
    "N0_partial_store_control": pair(f"call K9B; mov [0x700f00], eax; {G}") + ({"K9B": K9B0}, False),
    "N_partial_store_stale": pair(f"call K9P; mov [0x700f00], eax; {G}") + ({"K9P": K9P, "K9Q": K9Q}, True),
    "N_stale_above_esp": pair(f"call K9A; mov [0x700f00], eax; {G}") + ({"K9A": K9A, "K9L": K9L, "K9C": K9C}, True),
    "N0_stale_above_control": pair(f"call K9A; mov [0x700f00], eax; {G}") + ({"K9A": K9A, "K9L": K9L0, "K9C": K9C},
                                                                           False),
    "N_sp_low_bits": pair(f"call K9S; mov [0x700f00], eax; {G}") + ({"K9S": K9S}, True),
    "N0_sp_low_bits_control": pair(f"call K9S; mov [0x700f00], eax; {G}") + ({"K9S": K9S0}, False),
    "N_cookie_read_back": pair(f"call K9G; mov [0x700f00], eax; {G}") + ({"K9G": K9G, "K9H": K9H, "K9K": K9K}, True),
    "N0_cookie_read_control": pair(f"call K9G; mov [0x700f00], eax; {G}") + ({"K9G": K9G, "K9H": K9H0, "K9K": K9K}, False),
    "C_cookie_read_back": cookie_pair(K9J) + (True,),
    "N_fdp_launder": pair(f"call K9I; mov [0x700f00], eax; {G}") + ({"K9I": K9I}, True),
    "N0_fdp_launder_control": pair(f"call K9I; mov [0x700f00], eax; {G}") + ({"K9I": K9I0}, False),
    # (unit fx6) neighbours of aud7a's cases
    "N_frstor_launder": pair(f"call K10R; mov [0x700f00], eax; {G}") + ({"K10R": K10R}, True),
    "N0_frstor_control": pair(f"call K10R; mov [0x700f00], eax; {G}") + ({"K10R": K10R0}, False),
    "N_fdp_after_clear": pair(f"call K9I; mov [0x700f00], eax; {G}") + ({"K9I": K9IN}, True),
    "N_fdp_from_caller": pair(f"db d9 44 24 10; db dd d8; call K10F; mov [0x700f00], eax; {G}") + ({"K10F": K10F}, True),
    "N0_fdp_from_caller_control": pair(f"db d9 44 24 10; db dd d8; call K10F; mov [0x700f00], eax; {G}")
    + ({"K10F": K10F0}, False),
    "N_fdp_after_call": pair(f"call K10G; mov [0x700f00], eax; {G}") + ({"K10G": K10G, "K10H": K10H}, True),
    "N0_fdp_after_call_control": pair(f"call K10G; mov [0x700f00], eax; {G}") + ({"K10G": K10G0, "K10H": K10H}, False),
    "N_stosb_partial": pair(f"call K10B; mov [0x700f00], eax; {G}") + ({"K10B": K10B}, True),
    "N0_stosb_partial_control": pair(f"call K10B; mov [0x700f00], eax; {G}") + ({"K10B": K10B0}, False),
    "N_kernel_esp": pair(f"call K10K; mov [0x700f00], eax; {G}") + ({"K10K": K10K}, True),
    "N0_kernel_esp_control": pair(f"call K10K; mov [0x700f00], eax; {G}") + ({"K10K": K10K0}, False),
    "N_cookie_dead": pair(f"call K10C; {CD10}; {G}") + ({"K10C": K10C, "K9K": K9K}, True),
    "N0_cookie_dead_control": pair(f"call K10C; {CD10_0}; {G}") + ({"K10C": K10C, "K9K": K9K}, False),
    "N_teb_from_callee": pair(f"call K10T; mov ecx, eax; call K10U; mov [0x700f00], eax; {G}")
    + ({"K10T": K10T, "K10U": K10U}, True),
    "N0_teb_from_callee_control": pair(f"call K10T; mov ecx, eax; call K10U; mov [0x700f00], eax; {G}")
    + ({"K10T": K10T0, "K10U": K10U}, False),
    "N_teb_given_down": pair(f"call K10V; mov [0x700f00], eax; {G}") + ({"K10V": K10V, "K10W": K10W}, True),
    "N0_teb_given_down_control": pair(f"call K10V; mov [0x700f00], eax; {G}") + ({"K10V": K10V0, "K10W": K10W}, False),
    "N_never0_out_of_frame": pair(f"call K10Z; mov [0x700f00], eax; {G}") + ({"K10Z": K10Z}, True),
    "N0_never0_control": pair(f"call K10Z; mov [0x700f00], eax; {G}") + ({"K10Z": K10Z0}, False),
    "N_never0_cmp_out_of_frame": pair(f"call K10Z; mov [0x700f00], eax; {G}") + ({"K10Z": K10Q}, True),
    "N_diff_aligned": pair(f"call K10D; mov [0x700f00], eax; {G}") + ({"K10D": K10D}, True),
    "N0_diff_exact_control": pair(f"call K10D; mov [0x700f00], eax; {G}") + ({"K10D": K10D0}, False),
    "N_nonnull_out_of_frame": pair(f"{NN10}; {G}") + ({"K10N": K10N}, True),
    "N0_nonnull_frame_control": pair(f"{NN10.replace('db 8d 8c 24 68 00 e0 ff', 'lea ecx, [esp+0x10]')}; {G}")
    + ({"K10N": K10N}, False),
    "N_hole_string_move": pair(f"call K10A; mov [0x700f00], eax; {G}")
    + ({"K10A": K10A, "K9L": K9L, "K10M": K10M}, True),
    "N0_hole_string_control": pair(f"call K10A; mov [0x700f00], eax; {G}")
    + ({"K10A": K10A, "K9L": K9L0, "K10M": K10M}, False),
    "N_hole_rep_count": pair(f"call K22RA; mov [0x700f00], eax; {G}")
    + ({"K22RA": K22RA, "K9L": K9L, "K22R": K22R}, True),  # (unit fx10)
    "N0_hole_rep_count_control": pair(f"call K22RA; mov [0x700f00], eax; {G}")
    + ({"K22RA": K22RA, "K9L": K9L0, "K22R": K22R}, False),
    # (unit fx6: a 16-bit push moves esp by 2, once taken as 4: two of them and a pop give eax both words, 0x10002, which
    # the model had as the last push's value, 2, as ours's two 32-bit pushes give; the pin of op16)
    "N_push16": ("push ebp; mov ebp, esp; db 66 6a 01; db 66 6a 02; pop eax; mov esp, ebp; pop ebp; ret",
                 "push ebp; mov ebp, esp; db 6a 01; db 6a 02; pop eax; mov esp, ebp; pop ebp; ret", {}, True),
    # (unit fx10: capstone decodes `66 6a 01` as `push 1`, so prefix_hidden refuses N_push16 first; `66 68 imm16` it
    # shows by its length, the pin of op16 now)
    "N_push16_imm": ("push ebp; mov ebp, esp; db 66 68 01 00; db 66 68 02 00; pop eax; mov esp, ebp; pop ebp; ret",
                     "push ebp; mov ebp, esp; db 6a 01; db 6a 02; pop eax; mov esp, ebp; pop ebp; ret", {}, True),
    # (unit fx6: K9X leaves its record at fs:[0] and the function proved reads it, + 0x14 its &L: the pin of unit fx5's
    # check at a callee's ret, which TIB_STRICT makes the only guard of the function proved's own reads)
    "N_seh_left_proved": pair(f"call K9X; db 64 a1 00 00 00 00; db 83 c0 14; mov [0x700f00], eax; {G}")
    + ({"K9X": K9X}, True),
    "N0_seh_left_proved_control": pair(f"call K9X; db 64 a1 00 00 00 00; db 83 c0 14; mov [0x700f00], eax; {G}")
    + ({"K9X": K9X0}, False),
    "N_teb_store": pair(f"call K10S; mov [0x700f00], eax; {G}") + ({"K10S": K10S}, True),
    "N0_teb_store_control": pair(f"call K10S; mov [0x700f00], eax; {G}") + ({"K10S": K10S0}, False),
    "N_teb_store_half": pair(f"call K10S; mov [0x700f00], eax; {G}") + ({"K10S": K10S2}, True),
    "N0_teb_store_half_control": pair(f"call K10S; mov [0x700f00], eax; {G}") + ({"K10S": K10S20}, False),
    "N_teb_store_mixed": pair(f"call K10S; mov [0x700f00], eax; {G}") + ({"K10S": K10S3}, True),
    "N0_teb_store_mixed_control": pair(f"call K10S; mov [0x700f00], eax; {G}") + ({"K10S": K10S30}, False),
    "N_teb_join": pair(f"call K10Y; mov [0x700f00], eax; {G}") + ({"K10Y": K10Y}, True),
    "N0_teb_join_control": pair(f"call K10Y; mov [0x700f00], eax; {G}") + ({"K10Y": K10Y0}, False),
    "N_hole_scan": pair(f"call K10E2; mov [0x700f00], eax; {G}") + ({"K10E2": K10E2, "K9L": K9L, "K10E": K10E}, True),
    "N0_hole_scan_control": pair(f"call K10E2; mov [0x700f00], eax; {G}")
    + ({"K10E2": K10E2, "K9L": K9L0, "K10E": K10E}, False),
    "N_hole_join": pair(f"call K10H2; mov [0x700f00], eax; {G}") + ({"K10H2": K10H2, "K9L": K9L, "K10J": K10J}, True),
    "N0_hole_join_control": pair(f"call K10H2; mov [0x700f00], eax; {G}")
    + ({"K10H2": K10H2, "K9L": K9L0, "K10J": K10J}, False),
    "N_nonnull_aligned_out_of_frame": AL10 + ({"K10N": K10N2}, True),
    "N0_nonnull_aligned_control": tuple(x.replace("db 8d 8c 24 70 00 e0 ff", "lea ecx, [esp+0x10]") for x in AL10)
    + ({"K10N": K10N2}, False),
    "N_tib_store_disp": pair(f"call K10X; mov [0x700f00], eax; {G}") + ({"K10X": K10X}, True),
    "N0_tib_store_disp_control": pair(f"call K10X; mov [0x700f00], eax; {G}") + ({"K10X": K10X0}, False),
    # (unit aud7a) the boundaries, AUD7A_ASSUMED
    "N_teb_const_seh": pair(f"call K9T; mov [0x700f00], eax; {G}") + ({"K9T": K9TC}, True),
    "N_teb_stack_base": pair(f"call K9V; mov [0x700f00], eax; {G}") + ({"K9V": K9V}, True),
    # (unit aud7a) pins, AUD7A_PINS
    "N_std_callee_ret": pair(f"db 6a 00; db 6a 00; call K9D; {G}") + ({"K9D": K9D, "K9E": "db fd; ret", "K6G": K6G9D}, True),
    "N0_std_callee_ret_control": pair(f"db 6a 00; db 6a 00; call K9D; {G}") + ({"K9D": K9D, "K9E": "db fc; ret",
                                                                                "K6G": K6G9D}, False),
    "N_std_tail": pair(f"db 6a 00; db 6a 00; call K9U; {G}") + ({"K9U": "db fd; jmp K9W", "K9W": K9W, "K6G": K6G9U}, True),
    "N0_std_tail_control": pair(f"db 6a 00; db 6a 00; call K9U; {G}") + ({"K9U": "db fd; db fc; jmp K9W", "K9W": K9W,
                                                                          "K6G": K6G9U}, False),
    "N_known_count_load8": pair(f"call K6K; {G}") + ({"K6K": f"mov ecx, 1; db 8a 0d 02 0e 70 00; {REPK6}", "K6G": K6G6K},
                                                     True),
    "N_seh_left": pair(f"call K9X; call K9Y; mov [0x700f00], eax; {G}") + ({"K9X": K9X, "K9Y": K9Y}, True),
    "N0_seh_left_control": pair(f"call K9X; call K9Y; mov [0x700f00], eax; {G}") + ({"K9X": K9X0, "K9Y": K9Y}, False),
    "N_scan_count_esi": pair(f"call K6R; mov [0x700f00], eax; {G}") + ({"K6R": f"lea ecx, [esp-4]; {SCAN9}"}, True),
    "N_dead_frame_tail_arg": pair(f"db 6a 00; call K9M; pop eax; db 83 c0 1c; mov [0x700f00], eax; {G}")
    + ({"K9M": K9M, "K9N": K9N}, True),
    "N0_dead_frame_tail_control": pair(f"db 6a 00; call K9M; pop eax; db 83 c0 1c; mov [0x700f00], eax; {G}")
    + ({"K9M": K9M, "K9N": K9N0}, False),
    "N_partial_reg_write": pair(f"call K9Z; mov [0x700f00], eax; {G}") + ({"K9Z": K9Z}, True),
    "N0_partial_reg_control": pair(f"call K9Z; mov [0x700f00], eax; {G}") + ({"K9Z": K9Z0}, False),
    # (unit aud9a) open counterexamples, AUD9A_OPEN
    "N_may_join_store": pair(f"call K12J; {G}") + ({"K12J": K12J}, True),
    "N_arg_byte_tail": pair(f"call K11A; {G}") + ({"K11A": K12A, "K11B": K11B, "K11C": K12C, "K6G": K6G12A}, True),
    "N0_arg_byte_tail_control": pair(f"call K11A; {G}") + ({"K11A": K12A, "K11B": K11B0, "K11C": K12C, "K6G": K6G12A},
                                                           False),
    "N_unknown_offset_byte": pair(f"call K11A; {G}") + ({"K11A": K12W, "K11B": K11B, "K6G": K6G11A}, True),
    "N0_unknown_offset_byte_control": pair(f"call K11A; {G}") + ({"K11A": K12W0, "K11B": K11B, "K6G": K6G11A}, False),
    "N_tib_unknown_store": pair(f"call K12S; db 64 a1 00 00 00 00; mov [0x700f00], eax; {G}") + ({"K12S": K12S}, True),
    "N0_tib_unknown_store_control": pair(f"call K12S; db 64 a1 00 00 00 00; mov [0x700f00], eax; {G}") + (
        {"K12S": K12S0}, False),
    "N_string_stale": pair(f"call K12M; mov [0x700f00], eax; {G}") + ({"K12M": K12M, "K12N": K12N}, True),
    "N0_string_stale_control": pair(f"call K12M; mov [0x700f00], eax; {G}") + ({"K12M": K12M, "K12N": K12N0}, False),
    "N_tib_unknown_self": pair(f"call K11T; {G}") + ({"K11T": K12U, "K6G": K6G11T}, True),
    "N0_tib_unknown_self_control": pair(f"call K11T; {G}") + ({"K11T": K12U0, "K6G": K6G11T}, False),
    "N0_may_join_store_control": pair(f"call K12J; {G}") + ({"K12J": K12J0}, False),
    "N_arg_byte_exact": pair(f"call K11A; {G}") + ({"K11A": K11A, "K11B": K11B, "K6G": K6G11A}, True),
    "N0_arg_byte_control": pair(f"call K11A; {G}") + ({"K11A": K11A, "K11B": K11B0, "K6G": K6G11A}, False),
    "N_seg_lfs": pair(f"call K11F; {G}") + ({"K11F": K11F, "K6G": K6G11F}, True),
    "N_seg_lgs": pair(f"call K11F; {G}") + ({"K11F": K11G, "K6G": K6G11F}, True),
    "N0_seg_control": pair(f"call K11F; {G}") + ({"K11F": K11F0, "K6G": K6G11F}, False),
    "N_stos_addr16": pair(f"call K11D; mov [0x700f00], eax; {G}") + ({"K11D": K11D}, True),
    "N0_stos_addr16_control": pair(f"call K11D; mov [0x700f00], eax; {G}") + ({"K11D": K11D0}, False),
    "N_below_cells_after_call": pair(f"call K11C; mov [0x700f00], eax; {G}") + ({"K11C": K11C, "K9L": K9L}, True),
    "N0_below_cells_control": pair(f"call K11C; mov [0x700f00], eax; {G}") + ({"K11C": K11C, "K9L": K9L0}, False),
    "N_tib_partial_store": pair(f"call K11T; {G}") + ({"K11T": K11T, "K6G": K6G11T}, True),
    "N_tib_partial_base": pair(f"call K11T; {G}") + ({"K11T": K11T2, "K6G": K6G11T}, True),
    "N0_tib_partial_control": pair(f"call K11T; {G}") + ({"K11T": K11T0, "K6G": K6G11T}, False),
    "N_cookie_join": pair(f"call K11K; mov [0x700f00], eax; {G}") + ({"K11K": K11K, "K9K": K9K}, True),
    "N0_cookie_join_control": pair(f"call K11K; mov [0x700f00], eax; {G}") + ({"K11K": K11K0, "K9K": K9K}, False),
    "N_cookie_callee_clears": pair(f"call K11L; mov [0x700f00], eax; {G}")
    + ({"K11L": K11L, "K11M": K11M, "K9K": K9K}, True),
    "N0_cookie_callee_control": pair(f"call K11L; mov [0x700f00], eax; {G}")
    + ({"K11L": K11L0, "K11M": K11M, "K9K": K9K}, False),
    "N_teb_rep_movs": pair(f"call K11R; mov [0x700f00], eax; {G}") + ({"K11R": K11R}, True),
    "N0_teb_rep_movs_control": pair(f"call K11R; mov [0x700f00], eax; {G}") + ({"K11R": K11R0}, False),
    "N_teb_xlat_const": pair(f"call K11X; mov [0x700f00], eax; {G}") + ({"K11X": K11X}, True),
    "N0_teb_xlat_control": pair(f"call K11X; mov [0x700f00], eax; {G}") + ({"K11X": K11X0}, False),
    "N_offset_wrap": pair(f"call K11W; {G}") + ({"K11W": K11W, "K6G": K6G11W}, True),
    "N0_offset_wrap_control": pair(f"call K11W; {G}") + ({"K11W": K11W0, "K6G": K6G11W}, False),
    "N_teb_stack_base_nested": pair(f"call K11U; mov [0x700f00], eax; {G}") + ({"K11U": K11U, "K9V": K9V}, True),
    "N0_teb_stack_base_control": pair(f"call K11U; mov [0x700f00], eax; {G}") + ({"K11U": K11U, "K9V": K9V0}, False),
    "N_maskmov_keeps": pair(f"call K11Q; mov [0x700f00], eax; {G}") + ({"K11Q": K11Q}, True),
    "N0_maskmov_keeps_control": pair(f"call K11Q; mov [0x700f00], eax; {G}") + ({"K11Q": K11Q0}, False),
    "N_fxsave_keeps": pair(f"call K11V; mov [0x700f00], eax; {G}") + ({"K11V": K11V}, True),
    "N0_fxsave_keeps_control": pair(f"call K11V; mov [0x700f00], eax; {G}") + ({"K11V": K11V0}, False),
    "N_table_launder": pair(f"call K11N; mov [0x700f00], eax; {G}") + ({"K11N": K11N}, True),
    "N0_table_launder_control": pair(f"call K11N; mov [0x700f00], eax; {G}") + ({"K11N": K11N0}, False),
    # (unit aud10a) open counterexamples, AUD10A_OPEN
    "N_tib_self_stale": pair(f"call K13A; mov [0x700f00], eax; {G}") + ({"K13A": K13A, "K13B": K13B}, True),
    "N0_tib_self_stale_control": pair(f"call K13A; mov [0x700f00], eax; {G}") + ({"K13A": K13A, "K13B": K13B0}, False),
    "N_tib_self_stale_store": pair(f"call K13C; {G}") + ({"K13C": K13C, "K13B": K13B}, True),
    "N0_tib_self_stale_store_control": pair(f"call K13C; {G}") + ({"K13C": K13C, "K13B": K13B0}, False),
    "N_tib_self_given": pair(f"call K13E; mov [0x700f00], eax; {G}") + ({"K13E": K13E, "K13F": K13F}, True),
    "N0_tib_self_given_control": pair(f"call K13E; mov [0x700f00], eax; {G}") + ({"K13E": K13E0, "K13F": K13F},
                                                                                  False),
    "N_ebp_callee_ret": pair(f"call K13G; {G}") + ({"K13G": K13G, "K13H": K13H, "K13I": K13I}, True),
    "N0_ebp_callee_ret_control": pair(f"call K13G; {G}") + ({"K13G": K13G, "K13H": K13H0, "K13I": K13I}, False),
    # (unit aud10a) pins of the TIB's may pointers (tib_write's weak; the must registers handed down; the self pointer
    # rewritten)
    "N_tib_may_store": pair(f"call K14W; mov [0x700f00], eax; {G}") + ({"K14W": K14W}, True),
    "N0_tib_may_store_control": pair(f"call K14W; mov [0x700f00], eax; {G}") + ({"K14W": K14W0}, False),
    "N_tib_may_given": pair(f"call K14M; mov [0x700f00], eax; {G}") + ({"K14M": K14M, "K14N": K14N}, True),
    "N0_tib_may_given_control": pair(f"call K14M; mov [0x700f00], eax; {G}") + ({"K14M": K14M0, "K14N": K14N},
                                                                                False),
    "N_tib_may_tail": pair(f"call K14T; mov [0x700f00], eax; {G}") + ({"K14T": K14T, "K14U": K14U}, True),
    "N0_tib_may_tail_control": pair(f"call K14T; mov [0x700f00], eax; {G}") + ({"K14T": K14T0, "K14U": K14U}, False),
    "N_tib_self_rewritten": pair(f"call K14R; mov [0x700f00], eax; {G}") + ({"K14R": K14R}, True),
    "N0_tib_self_rewritten_control": pair(f"call K14R; mov [0x700f00], eax; {G}") + ({"K14R": K14R0}, False),
    # (unit fx8) esp restored from a frame pointer a callee changed (CALL_EBP)
    "N_ebp_callee_leave": pair(f"call K15A; {G}") + ({"K15A": K15A, "K13H": K13H, "K15G": K15G}, True),
    "N0_ebp_callee_leave_control": pair(f"call K15A; {G}") + ({"K15A": K15A, "K13H": K13H0, "K15G": K15G}, False),
    "N_ebp_callee_mov_esp": pair(f"call K15B; {G}") + ({"K15B": K15B, "K13H": K13H, "K15G": K15G}, True),
    "N0_ebp_callee_mov_esp_control": pair(f"call K15B; {G}") + ({"K15B": K15B, "K13H": K13H0, "K15G": K15G}, False),
    # (unit fx8) the fs: cells across a call (TIB_GIVEN)
    "N_tib_clean_given": pair(f"call K16B; mov [0x700f00], eax; {G}") + ({"K16B": K16B, "K16C": K16C}, True),
    "N0_tib_clean_given_control": pair(f"call K16B; mov [0x700f00], eax; {G}") + ({"K16B": K16B, "K16C": K16C0}, False),
    "N_tib_tail_leaves": pair(f"call K16D; call K16F; mov [0x700f00], eax; {G}")
    + ({"K16D": K16D, "K16E": K16E, "K16F": K16F}, True),
    "N0_tib_tail_leaves_control": pair(f"call K16D; call K16F; mov [0x700f00], eax; {G}")
    + ({"K16D": K16D0, "K16E": K16E, "K16F": K16F}, False),
    "N_tib_clean_tail": pair(f"call K16J; mov [0x700f00], eax; {G}") + ({"K16J": K16J, "K16I": K16I, "K16C": K16C}, True),
    "N0_tib_clean_tail_control": pair(f"call K16J; mov [0x700f00], eax; {G}")
    + ({"K16J": K16J, "K16I": K16I, "K16C": K16C0}, False),
    "N_tib_self_stale_tail": pair(f"call K16L; mov [0x700f00], eax; {G}")
    + ({"K16L": K16L, "K16K": K16K, "K13B": K13B}, True),
    "N0_tib_self_stale_tail_control": pair(f"call K16L; mov [0x700f00], eax; {G}")
    + ({"K16L": K16L, "K16K": K16K, "K13B": K13B0}, False),
    "N_tib_absent_join": pair(f"call K16P; mov [0x700f00], eax; {G}") + ({"K16P": K16P, "K16N": K16N}, True),
    "N0_tib_absent_join_control": pair(f"call K16P; mov [0x700f00], eax; {G}") + ({"K16P": K16P0, "K16N": K16N}, False),
    "N_tib_clean_tail_own": pair(f"call K16M; mov [0x700f00], eax; {G}")
    + ({"K16M": K16M, "K16I": K16I, "K16C": K16C}, True),
    "N0_tib_clean_tail_own_control": pair(f"call K16M; mov [0x700f00], eax; {G}")
    + ({"K16M": K16M, "K16I": K16I, "K16C": K16C0}, False),
    "N_tib_self_sibling": pair(f"call K13B; call K16H; mov [0x700f00], eax; {G}") + ({"K13B": K13B, "K16H": K16H}, True),
    "N0_tib_self_sibling_control": pair(f"call K13B; call K16H; mov [0x700f00], eax; {G}")
    + ({"K13B": K13B0, "K16H": K16H}, False),
    # (unit aud12a) counterexamples, AUD12A_OPEN and AUD12A_ASSUMED
    "N_tib_self_flat": pair(f"db c7 05 18 00 00 00 40 0f 70 00; call K16H; mov [0x700f00], eax; {G}")
    + ({"K16H": K16H}, True),
    "N0_tib_self_flat_control": pair(f"db c7 05 1c 00 00 00 40 0f 70 00; call K16H; mov [0x700f00], eax; {G}")
    + ({"K16H": K16H}, False),
    "N_tib_self_flat_reg": pair(f"{_K17P}; call K16H; mov [0x700f00], eax; {G}") + ({"K16H": K16H}, True),
    "N_tib_self_flat_callee": pair(f"call K17A; mov [0x700f00], eax; {G}") + ({"K17A": K17A}, True),
    "N_tib_self_flat_load": pair(f"call K17B; mov [0x700f00], eax; {G}") + ({"K17B": K17B}, True),
    "N0_tib_self_flat_callee_control": pair(f"call K17A0; mov [0x700f00], eax; {G}") + ({"K17A0": K17A0}, False),
    "N_tib_self_flat_sibling": pair(f"call K17C; call K16H; mov [0x700f00], eax; {G}") + ({"K17C": K17C, "K16H": K16H}, True),
    "N0_tib_self_flat_sibling_control": pair(f"call K17C0; call K16H; mov [0x700f00], eax; {G}")
    + ({"K17C0": K17C0, "K16H": K16H}, False),
    "N_tib_up_left": pair("call K17U; db 64 a1 00 00 00 00") + ({"K17U": K17U}, True),
    "N_tib_rec_left": pair("call K17V; db 64 a1 00 00 00 00") + ({"K17V": K17V}, True),
    "N0_tib_rec_left_control": pair("call K17V; db 64 a1 00 00 00 00") + ({"K17V": K17V0}, False),
    "N_tib_overlap_left": pair("call K17W; db 64 a1 00 00 00 00") + ({"K17W": K17W}, True),
    "N0_tib_overlap_left_control": pair("call K17W; db 64 a1 00 00 00 00") + ({"K17W": K17W0}, False),
    "N0_tib_field_kind_control": pair("call K17W; db 64 a1 00 00 00 00") + ({"K17W": K17WK}, False),
    # (unit fx9) TIB_EXACT's family
    "N_tib_base_left": pair("call K19A; db 64 a1 00 00 00 00; db 83 e8 58") + ({"K19A": K19A}, True),
    "N0_tib_base_left_control": pair("call K19A; db 64 a1 00 00 00 00; db 83 e8 58") + ({"K19A": K19A0}, False),
    "N_tib_base_left_tibp": pair("call K19B; db 64 a1 00 00 00 00; db 83 e8 58") + ({"K19B": K19B}, True),
    "N0_tib_base_left_tibp_control": pair("call K19B; db 64 a1 00 00 00 00; db 83 e8 58")
    + ({"K19B": K19B0}, False),
    "N_tib_unknown_up_left": pair("call K19C; db 64 a1 00 00 00 00") + ({"K19C": K19C}, True),
    "N0_tib_unknown_up_left_control": pair("call K19C; db 64 a1 00 00 00 00") + ({"K19C": K19C0}, False),
    "N_tib_maskmov_keeps": pair(f"call K19M; mov [0x700f00], eax; {G}") + ({"K19M": K19M}, True),
    "N0_tib_maskmov_keeps_control": pair(f"call K19M; mov [0x700f00], eax; {G}") + ({"K19M": K19M0}, False),
    "N_tib_maskmov_fs": pair("call K19F; db 64 a1 00 00 00 00") + ({"K19F": K19F}, True),
    "N0_tib_maskmov_fs_control": pair("call K19F; db 64 a1 00 00 00 00") + ({"K19F": K19F0}, False),
    "N_tib_lods_fs": pair("call K19L") + ({"K19L": K19L}, True),
    "N0_tib_lods_fs_control": pair("call K19L") + ({"K19L": K19L0}, False),
    "N0_tib_up_left_control": pair("call K17U0; db 64 a1 00 00 00 00") + ({"K17U0": K17U0}, False),
    "N_teb_flat_base": pair("call K17S") + ({"K17S": K17S}, True),
    "N_teb_flat_base_load": pair("call K17T") + ({"K17T": K17T}, True),
    "N0_teb_flat_base_control": pair("call K17S0") + ({"K17S0": K17S0}, False),
    "A_teb_flat_base_self": pair("db 0f b6 0d 04 0e 70 00; db 8b 01; db 83 e8 58") + ({}, True),
    "A0_teb_flat_base_self_control": pair("db 0f b6 0d 04 0e 70 00; db 8b 81 00 0f 70 00; db 83 e8 58") + ({}, False),
    "N_ebp_callee_tail": pair(f"call K18G; {G}") + ({"K18G": K18G, "K18T": K18T, "K13H": K13H, "K18I": K18I}, True),
    "N0_ebp_callee_tail_control": pair(f"call K18G; {G}")
    + ({"K18G": K18G, "K18T": K18T0, "K13H0": K13H0, "K18I": K18I}, False),
    "N_ebp_callee_nested": pair(f"call K18H; {G}") + ({"K18H": K18H, "K18N": K18N, "K13H": K13H, "K18J": K18J}, True),
    "N0_ebp_callee_nested_control": pair(f"call K18H; {G}")
    + ({"K18H": K18H, "K18N": K18N0, "K13H0": K13H0, "K18J": K18J}, False),
    # (unit aud9a) a pin of OE_FRAME0's aligned upper bound, run at entry esps above 2 GB (CASE_ESP0)
    "N_nonnull_aligned_high": AL11 + ({"K11H": K11H}, True),
    "N0_nonnull_aligned_high_control": tuple(x.replace("db 8d 8c 24 f0 ff ff 7f", "lea ecx, [esp+0x10]") for x in AL11)
    + ({"K11H": K11H}, False),
    # (unit aud9a) a hole only with TIB_STRICT off (AUD9A_NO_STRICT)
    "N_teb_from_callee_nested": pair(f"call K11E; mov ecx, eax; call K10U; mov [0x700f00], eax; {G}")
    + ({"K11E": K11E, "K10T": K10T, "K10U": K10U}, True),
    # (unit aud13a) counterexamples, AUD13A_OPEN
    "N_tib_up_rep": pair("call K20A; db 64 a1 00 00 00 00") + ({"K20A": K20A}, True),
    "N0_tib_up_rep_control": pair("call K20A; db 64 a1 00 00 00 00") + ({"K20A": K20A0}, False),
    "N_tib_up_add_rep": pair("call K20B; db 64 a1 00 00 00 00") + ({"K20B": K20B}, True),
    "N0_tib_up_add_rep_control": pair("call K20B; db 64 a1 00 00 00 00") + ({"K20B": K20B0}, False),
    "N_tib_up_rep_ret": pair("call K20E") + ({"K20E": K20E}, True),
    "N0_tib_up_rep_ret_control": pair("call K20E") + ({"K20E": K20E0}, False),
    "N_tib_up_load": pair("call K20C; db 64 a1 00 00 00 00") + ({"K20C": K20C}, True),
    "N0_tib_up_load_control": pair("call K20C; db 64 a1 00 00 00 00") + ({"K20C": K20C0}, False),
    # (unit fx10) STALE_ANY's cases, aud13a's two pairs PROVEN with --no-dead-stale
    "N_stale_mix_left": pair("call K22A; db 64 a1 00 00 00 00") + ({"K22A": K22A, "K22W": K22W}, True),
    "N0_stale_mix_left_control": pair("call K22A; db 64 a1 00 00 00 00") + ({"K22A": K22A, "K22W": K22W0}, False),
    "N_stale_mix_join": pair("call K22J; db 64 a1 00 00 00 00") + ({"K22J": K22J, "K22W": K22W}, True),
    "N0_stale_mix_join_control": pair("call K22J; db 64 a1 00 00 00 00") + ({"K22J": K22J, "K22W": K22W0}, False),
    "N_stale_mix_esp": (SMIX_O, SMIX_S) + ({"K22D": K22D, "K22X": K22X}, True),
    "N0_stale_mix_esp_control": (SMIX_O, SMIX_S) + ({"K22D": K22D, "K22X": K22X0}, False),
    # (unit aud14a) counterexamples, AUD14A_OPEN: 16-bit near branches in the function proved, a callee's renamed jump
    "M_call16": ("call K25C; ret", "db 66 e8 fc 08; ret", {"K25C": K25C}, True),
    "M0_call16_control": ("call K25C; ret", "db e8 fb 08 00 00; ret", {"K25C": K25C}, False),
    "M_jmp16": ("jmp K25C", "db 66 e9 fc 08", {"K25C": K25C}, True),
    "M0_jmp16_control": ("jmp K25C", "db e9 fb 08 00 00", {"K25C": K25C}, False),
    "M_jcc16": (A14_JO, A14_J16, {}, True),
    "M0_jcc16_control": (A14_JO, A14_J32, {}, False),
    "M_jtab16": (A14_TO, A14_T16, {}, True),
    "M0_jtab16_control": (A14_TO, A14_T32, {}, False),
    "G_bnd_jmp_pop": (A14_POP_O, A14_POP_S, {"K25B": K25B}, True),
    "G0_bnd_jmp_pop_control": (A14_POP_O, A14_POP_S, {"K25B": K25B0}, False),
    "G_bnd_jcc_pop": (A14_POP_O, A14_POP_S, {"K25B": K25J}, True),
    "G0_bnd_jcc_pop_control": (A14_POP_O, A14_POP_S, {"K25B": K25J0}, False),
    "G_notrack_jmp_pop": (A14_POP_O, A14_POP_S, {"K25B": K25T}, True),
    # (unit aud14a) the pin, AUD14A_PINS: a pop at a depth not known, in OWN_ESP's value flow
    "N_hole_pop_unknown": pair(f"call K25A; mov [0x700f00], eax; {G}") + ({"K25A": K25A, "K9L": K9L, "K25P": K25P}, True),
    "N0_hole_pop_unknown_control": pair(f"call K25A; mov [0x700f00], eax; {G}")
    + ({"K25A": K25A, "K9L": K9L0, "K25P": K25P}, False),
    # (unit aud14a) AUD14A_TABLE_OFF: a callee's `bnd jmp` in OWN_ESP's flow, open with OE_TABLE off
    "N_bnd_jmp_flow": pair(f"call K26; mov [0x700f00], eax; {G}") + ({"K26": K26}, True),
    "N0_bnd_jmp_flow_control": pair(f"call K26; mov [0x700f00], eax; {G}") + ({"K26": K260}, False),
    # (unit aud15a) counterexamples, AUD15A_OPEN: a callee's far return and xbegin, which no walk follows
    "G_retf_pop": (A15_POP_O, A15_POP_S, {"K27R": K27R}, True),
    "G0_retf_pop_control": (A15_POP_O, A15_POP_S, {"K27R": K27R0}, False),
    "G_xbegin_pop": (A14_POP_O, A14_POP_S, {"K25B": K27X}, True),
    "G0_xbegin_pop_control": (A14_POP_O, A14_POP_S, {"K25B": K27X0}, False),
    # (unit aud15a) AUD15A_TABLE_OFF: xbegin in OWN_ESP's flow, open with OE_TABLE off
    "N_xbegin_flow": pair(f"call K28X; mov [0x700f00], eax; {G}") + ({"K28X": K28X}, True),
    "N0_xbegin_flow_control": pair(f"call K28X; mov [0x700f00], eax; {G}") + ({"K28X": K28X0}, False),
    # (unit aud15a) pins, AUD15A_PINS (passing): loop, jecxz and a far jump in a callee, jecxz and loop in the function
    # proved
    "G_loop_pop": (A14_POP_O, A14_POP_S, {"K25B": K27L}, True),
    "G_jecxz_pop": (A14_POP_O, A14_POP_S, {"K25B": K27E}, True),
    "G_ljmp_pop": (A14_POP_O, A14_POP_S, {"K25B": K27J}, True),
    "M_jecxz_cond": (A15_JO, A15_JS, {}, True),
    "M_loop_cond": (A15_LO, A15_LS, {}, True),
    # (unit aud15a) AUD15A_ASSUMED: a callee writing its own code
    "G_selfmod_pop": (A14_POP_O, A14_POP_S, {"K25B": K27M}, True),
    "G0_selfmod_pop_control": (A14_POP_O, A14_POP_S, {"K25B": K27M0}, False),
    # (unit aud16a) counterexamples, AUD16A_OPEN: a fault's handler, which no walk follows and nothing compares
    "G_de_seh_pop": (A16_POP_O, A16_POP_S, {"K29D": K29D, "K29H": K29H}, True),
    "G0_de_seh_pop_control": (A16_POP_O, A16_POP_S, {"K29D": K29D0, "K29H": K29H}, False),
    "G_de_seh_self": (A16_SELF + "; " + A16_TAIL_O, A16_SELF + "; " + A16_TAIL_S, {"K29J": k29j(A16_SELF)}, True),
    "G0_de_seh_self_control": tuple(A16_SELF.replace("db 31 c9; db f7 f1", "db 31 c9; db 41; db 90") + "; " + t
                                    for t in (A16_TAIL_O, A16_TAIL_S)) + ({"K29J": k29j(A16_SELF)}, False),
    "G_seh_call_resume": (A16_CALL + "; " + A16_TAIL_O, A16_CALL + "; " + A16_TAIL_S,
                          {"K29J": k29j(A16_CALL), "K29Z": K29Z}, True),
    "G0_seh_call_resume_control": (A16_CALL + "; " + A16_TAIL_O, A16_CALL + "; " + A16_TAIL_S,
                                   {"K29J": k29j(A16_CALL), "K29Z": K29Z0}, False),
    "G_de_ctx_dead": (A16_CTX.format(v=7), A16_CTX.format(v=8), {"K30H": K30H}, True),
    "G0_de_ctx_dead_control": (A16_CTX0.format(v=7), A16_CTX0.format(v=8), {"K30H": K30H}, False),
    "G_data_selfmod_pop": (A16_DPOP_O, A16_DPOP_S, {"K32D": K32D}, True),
    "G0_data_selfmod_pop_control": (A16_DPOP_O.replace("K32D", "K32D0"), A16_DPOP_S.replace("K32D", "K32D0"),
                                    {"K32D0": K32D0}, False),
    "N_de_handler_esp": pair(f"{A16_DIV}; {G}") + ({"K31H": K31H}, True),
    "N0_de_handler_esp_control": pair(f"{A16_DIV.replace('db 31 c9', 'db 31 c9; db 41')}; {G}") + ({"K31H": K31H}, False),
    # (unit fx13) FX13_OPEN: a handler outside the code read resuming it with a CONTEXT it changed; and FAULT_CTX's control
    "G_de_resume_ctx": (A13_RES_O, A13_RES_S, {"K33H": K33H}, True),
    "G0_de_resume_ctx_control": tuple(t.replace("db 31 c9; db 31 d2", "db 31 c9; db 41; db 31 d2")
                                      for t in (A13_RES_O, A13_RES_S)) + ({"K33H": K33H}, False),
    "G0_de_ctx_same_control": (A16_CTX.format(v=7), A16_CTX.format(v=7), {"K30H": K30H}, False),
}
# unit wb1: the controls that need ARGVALS (with --no-argvals expected failures), and NONNULL
NEED_ARGVALS = {"V0_reload_control", "V0_block_control", "V0_below_control", "N0_nonnull_control",
                "V0_call_above_entry_control"}
NEED_NONNULL = {"N0_nonnull_control", "N0_nested_control", "N0_nonnull_frame_control", "N0_nonnull_aligned_control"}
# The counterexamples dfequiv proves on esc1's code (worker/esc1, c3509a66): none may count until fixed.
# X0_control: proven only through the argx exemption, given up with it (aud3 X; esc1, 2026-12-29)
XFAIL = {"X0_control", "B_branch_rebuild", "B_branch_store", "B_branch_call", "B_branch_shift0", "B_branch_dec_cf"}
# Expected failures with the rule off as well (the pre-escape rule's own gap; main has it): not checked off.
PRE_EXISTING = {"B_branch_rebuild", "B_branch_shift0", "B_branch_dec_cf"}
# With IMPLICIT on (dfequiv's default since 2026-12-29: "Control dependence" in dfequiv.py) the control-dependence
# counterexamples are UNPROVEN with the rule on and off, and the controls beside them still prove.
XFAIL_IMPLICIT = {"X0_control"}
# ARGREADS (dfequiv's default since 2026-12-29, unit dfs1: "A callee's reads through its arguments") proves X0_control
# again; the controls of the R cases need it (with --no-argreads they are expected failures)
XFAIL_ARGREADS = {"X0_control"}
NEED_ARGREADS = {"X0_control", "R0_nested_control", "R0_tail_control", "F0_fallback_nested_control",
                 "R0_twice_control"}
# Unit aud4a's counterexamples on worker/dfs1 (8faada0e), open until dfequiv is fixed: expected failures in every run
# (R_nested_own_view needs ARGREADS: with --no-argreads it passes). Each is PROVEN with the rule on, UNPROVEN off.
# All seven fixed by unit nc2 (W: Exec.nc_argw and its neighbours; PA: Exec.version uses no pre_args in a callee).
# aud4a's re-check of nc2 (worker/fx2, 016c0ea0): four in aligned frames, open (each PROVEN on 24a7a22f too;
# A_stale_below_align_read needs ARGREADS: with --no-argreads it passes).
# All four fixed by nc2's second round (AW: Exec.nc_write_target_ok's aligned bound; AS2: Exec.nc_rebase and the padding).
AUD4A_OPEN = set()
# An assumption the pre-escape rule and NOCAP share (PROVEN with the rule on and off): a callee given nothing
# frame-derived builds no address of its caller's frame from its own esp. Expected failures in every run until it is
# stated as an assumption or closed.
# Closed by nc2's second round with OWN_ESP on (dfequiv --own-esp, DFEQUIV_OWN_ESP=1, this harness's --own-esp; off by
# default, its cost: docs/matching.md round 11): expected failures with it off, checked with it on.
AUD4A_ASSUMED = set()
OWN_ESP_CASES = {"N_given_nothing_esp_ret", "N_nested", "N_tail", "N_esp_copied", "N_store", "N_frame_pointer_pushed",
                 "N_callee_leaves_ebx", "N_callee_leaves_ebp", "N_callee_leaves_ebx_nested",
                 "N_ebp_lea", "N_lea_index", "N_xchg_ebp",  # (unit aud5a)
                 "N_ret_gadget", "N_aligned_ret_write",  # (unit fx4's F4)
                 "N_own_local_plus_const", "N_own_arg_plus_const", "N_spill_plus_const", "N_nested_given_plus_const",
                 "N_branch_rebuild_own", "N_nested_own_plus_const",
                 "N_nested_store_arg", "N_stale_below_esp"}  # (unit fx4's F5)
# (unit int1) refused only with CALLEE_SAVED too: OWN_ESP's check takes `mov ebp, esp` / `lea ebp, [esp+n]` for the
# callee's frame pointer, which it gives back, only when its code is shown to restore ebp (dfequiv's saved_kept)
CALLEE_SAVED_CASES = {"N_callee_leaves_ebp"}
# (unit fx4) F4 and F5 in OWN_ESP's check (dfequiv's OE_RET, OE_FLOW): expected failures with the switch off. F5 refuses
# N_callee_leaves_ebp too (ebp at its ret holds an address made from its esp), with CALLEE_SAVED off as well.
OE_RET_CASES = {"N_ret_gadget", "N_aligned_ret_write"}
OE_FLOW_CASES = {"N_own_local_plus_const", "N_own_arg_plus_const", "N_spill_plus_const", "N_nested_given_plus_const",
                 "N_branch_rebuild_own", "N_nested_own_plus_const",
                 "N_nested_store_arg", "N_stale_below_esp"}
# (unit fx4) controls CALLEE_SAVED refuses: K5AW0 sets ebp from esp in an aligned frame, whose restore of ebp
# relocsafe's walk does not show (saved_kept; _ftol2's case, the cost of CALLEE_SAVED, docs/matching.md round 12)
CALLEE_SAVED_COST = {"N0_aligned_write_control"}
# What the OWN_ESP check assumes (expected failures in every run): a cell a callee reads through esp is its argument.
NC2_ASSUMED = {"N_read_as_argument"}
# aud4a's control-dependence cases: closed by IMPLICIT; three are main's gap too (PROVEN with the rule off, IMPLICIT off)
AUD4A_IMPLICIT = {"B_loop_count", "B_branch_flags_block", "B_rejoin_at_call", "B_nested_clean_inner"}
XFAIL |= AUD4A_IMPLICIT
PRE_EXISTING |= {"B_loop_count", "B_branch_flags_block", "B_nested_clean_inner"}
PRE_EXISTING_IMPLICIT = set()
# Unit aud5a's counterexamples (worker/aud5a: worker/wb1 with worker/nc2 merged), open until dfequiv is fixed: expected
# failures in every run. V_call_above_entry and V_nested_local_above_entry are ARGVALS's (refused with --no-argvals); the
# C cases are NOCAP's since unit esc1 (PROVEN on worker/nc2 too); N_ret_gadget is OWN_ESP's (and the pre-escape rule's:
# PROVEN with the rule off), and so are N_own_local_plus_const and N_own_arg_plus_const. C_ret_redirect_store: NOCAP's too, closed by ARGVALS (cw): an expected failure with
# --no-argvals only.
# (unit fx4's F2 closed C_own_ret_overwrite and C_nested_ret_overwrite: a callee's store that may write its return address
# cell, its own or a nested callee's through an argument's pointer, is refused, Exec.nc_ret_hit)
# (unit fx4's F3 closed C_ret_redirect_rep: a rep string through an argument's pointer is recorded in cw for the caller
# to check, and one that may run over the return address cell is refused; its F4 N_ret_gadget: own_esp_check refuses
# a write of the return address cell, OWN_ESP on)
# (and its F5 N_own_local_plus_const and N_own_arg_plus_const: OWN_ESP's value flow follows the lea's result)
AUD5A_OPEN = set()
# (unit fx4's F1 closed V_call_above_entry and V_nested_local_above_entry: a callee's call with esp above its entry esp
# is refused, Exec.nc_call)
AUD5A_ARGVALS = set()  # (expected failures unless --no-argvals)
# (closed with --no-argvals too by unit fx4's F2: cw, every store through an argument's pointer, is recorded and checked
# with ARGVALS off as well)
AUD5A_NO_ARGVALS = set()
PRE_EXISTING |= {"N_ret_gadget", "N_own_local_plus_const", "N_own_arg_plus_const", "N_aligned_ret_write",
                 "N_spill_plus_const", "N_nested_given_plus_const", "N_branch_rebuild_own", "N_nested_own_plus_const",
                 "N_nested_store_arg", "N_stale_below_esp"}
PRE_EXISTING_IMPLICIT |= {"N_ret_gadget", "N_own_local_plus_const", "N_own_arg_plus_const", "N_aligned_ret_write",
                          "N_spill_plus_const", "N_nested_given_plus_const", "N_branch_rebuild_own",
                          "N_nested_own_plus_const", "N_nested_store_arg", "N_stale_below_esp"}
# Unit aud6a's counterexamples on worker/fx4 (c690e350), open until dfequiv is fixed: expected failures in every run.
# Each is PROVEN with every switch on and the two sides differ concretely (the N ones with the rule off too: own_esp_check
# is also what Func.find_escape asks). All twelve closed by unit fx5 (2026-12-30): C_nested_arg_area_ret and
# N_nested_arg_area_ret by OE_CHAIN, N_guessed_pop_ret and C_guessed_pop_ret by OE_GUESS, N_fnsave_ret and N_maskmov_ret
# by OE_WRITE_SIZE and OE_WRITE_EDI; in _oe_flow (no switch) N_known_count_subreg (every register written drops its
# known constant), N_pop_stale (pop reads as a load), N_seh_reload (the fs: cells followed), N_mul_flags (implicit
# operands, oe_regs; the flags it may write, oe_flags_may), N_scan_count (the count left and the pointers after a rep
# compare) and N_may_address_diff (the registers that hold an address on every path)
AUD6A_OPEN = set()
# Unit fx5's neighbours of them, each PROVEN on worker/aud6a (e3fd5712) and closed by the same fixes (FX5_FIXED); the
# ones needing a switch are expected failures with it off (OE_GUESS_CASES, OE_CHAIN_CASES; the N ones with OWN_ESP off
# too, OWN_ESP_CASES, and N_maskmov_ret with OE_FLOW off: F4 reads no write through a register)
FX5_FIXED = {"N_nested2_arg_area_ret", "C_nested2_arg_area_ret", "N_nested_tail_arg_area_ret", "C_nested_tail_arg_area_ret",
             "C_nested_given_nothing_ret", "C_aligned_nested_arg_area_ret", "N_ss_prefix_ret", "N_ss_esp_store",
             "N_fxsave_ret", "N_enter_ret"}
# group 2 (_oe_flow, no switch): K8's cases, N_std_ret (std: string instructions step down) and N_seh_nested (a nested
# callee reads its caller's SEH record back from fs:[0]); group 3: N_std_call (the direction flag across a call),
# N_teb_alias (the record read through fs:[0x18]) and, F4's, N_bts_ret
FX5_G2 = {f"N_{k}" for k in K8} | {"N_std_ret", "N_std_call", "N_seh_nested", "N_teb_alias"}
FX5_FIXED |= FX5_G2 | {"N_bts_ret"}
OWN_ESP_CASES |= {"N_bts_ret"}
OE_RET_CASES |= {"N_bts_ret"}  # (F4's: a bit string's write over its return address cell, oe_bit_string)
# (F5's, every one: with OWN_ESP or OE_FLOW off expected failures, aud6a's six of them too)
OWN_ESP_CASES |= FX5_G2 | {"N_pop_stale", "N_seh_reload", "N_mul_flags", "N_scan_count", "N_known_count_subreg",
                           "N_may_address_diff"}
OE_FLOW_CASES |= FX5_G2 | {"N_pop_stale", "N_seh_reload", "N_mul_flags", "N_scan_count", "N_known_count_subreg",
                           "N_may_address_diff"}
OE_GUESS_CASES = {"N_guessed_pop_ret", "C_guessed_pop_ret"}
OE_CHAIN_CASES = {"C_nested_arg_area_ret", "N_nested_arg_area_ret", "N_nested2_arg_area_ret", "C_nested2_arg_area_ret",
                  "N_nested_tail_arg_area_ret", "C_nested_tail_arg_area_ret", "C_nested_given_nothing_ret",
                  "C_aligned_nested_arg_area_ret"}
OWN_ESP_CASES |= {"N_nested_arg_area_ret", "N_guessed_pop_ret", "N_fnsave_ret", "N_maskmov_ret", "N_nested2_arg_area_ret",
                  "N_nested_tail_arg_area_ret", "C_nested_given_nothing_ret", "N_ss_prefix_ret", "N_ss_esp_store",
                  "N_fxsave_ret", "N_enter_ret"}
OE_FLOW_CASES |= {"N_maskmov_ret"}
OE_RET_CASES |= {"N_fnsave_ret", "N_fxsave_ret", "N_ss_prefix_ret"}  # (F4's: a write of its own return address cell)
# The boundary unit fx4 states in OE_FLOW's docstring (the function proved's use of an address of its callee's dead
# frame: the object model), expected failures in every run until the maintainer accepts it as written or has it checked
AUD6A_ASSUMED = {"N_dead_frame_plus_const", "N_dead_frame_arg_plus_const"}
# unit fx5's DEAD_FRAME (on by default since 2026-12-30, measured free; --no-dead-frame) refuses them, and with them the controls in which the function
# proved stores in the global an address its callee returns of its own dead frame or arguments (or leaves in one),
# which only the object model tells from the cases; and N_read_as_argument (KEA returns its argument cell's address)
DEAD_FRAME_COST = {"N0_own_frame_control", "N0_own_local_control", "N0_own_arg_control", "N0_nested_given_control",
                   "N0_nested_own_control", "N0_stale_below_control", "N0_pop_stale_control", "N0_seh_reload_control",
                   "N0_tail_returns_control"}
DEAD_FRAME_CLOSES = {"N_read_as_argument"}
# unit aud6a's pins of OWN_ESP's checks: with OWN_ESP, OE_RET or OE_FLOW off they are expected failures
OWN_ESP_CASES |= {"N_push_above_entry", "N_ret_through_reg", "N_store_outside_plus_const", "N_tail_returns_plus_const",
                  "N_movd_roundtrip", "N_call_unknown_depth"}
OE_RET_CASES |= {"N_push_above_entry"}
OE_FLOW_CASES |= {"N_ret_through_reg", "N_store_outside_plus_const", "N_tail_returns_plus_const", "N_movd_roundtrip",
                  "N_call_unknown_depth"}
# Unit aud7a's counterexamples on worker/fx5 (322970c5), open until dfequiv is fixed: expected failures in every run.
# Each is PROVEN with every switch on (and with the rule off: own_esp_check is also what Func.find_escape asks) and the
# two sides differ concretely; each has a control (N0_*), proved
AUD7A_OPEN = set()
# Two boundaries: N_teb_const_seh, the TEB reached through
# a pointer that is not fs:[0x18] (dfequiv's "fs: operands": fs:[0] a separate address space, ASSUMED for the function
# proved; whether that covers a callee's flat loads), and N_teb_stack_base, the stack's base read from the TIB (fs:[4])
# minus a constant (the object model: whether a pointer read from the TIB reaches no frame). Unit fx6: closed by
# TIB_STRICT, on (measured free): expected failures with --no-tib-strict only
AUD7A_ASSUMED = {"N_teb_const_seh", "N_teb_stack_base"}
# Its pins of checks no case pinned (each caught its text mutant: see the docstring), expected failures with OWN_ESP or
# OE_FLOW off; N_dead_frame_tail_arg with DEAD_FRAME off too
AUD7A_PINS = {"N_std_callee_ret", "N_std_tail", "N_known_count_load8", "N_seh_left", "N_scan_count_esi",
              "N_dead_frame_tail_arg", "N_partial_reg_write"}
OWN_ESP_CASES |= AUD7A_PINS
OE_FLOW_CASES |= AUD7A_PINS
AUD7A_DEAD_FRAME = {"N_dead_frame_tail_arg"}
# Unit fx6 (2026-12-30): aud7a's open cases closed, each fix its own commit (the case failing on the commit before it),
# and the neighbours found, each PROVEN on the merge of worker/aud7a and worker/rs1 (6597a2d5), a control each (N0_*).
# FX6_OPEN: expected failures until their fix (empty at the end). FX6_FIXED: closed; each a callee's, given nothing, so
# an expected failure with OWN_ESP off, and with OE_FLOW off the ones only the value flow (_oe_flow) refuses
FX6_OPEN = set()
FX6_FIXED = {"N_teb_before_seh", "N_dead_frame_stale", "N_dead_frame_next_callee", "N_cookie_read_back",
             "N_cookie_dead", "N_teb_from_callee", "N_teb_given_down", "N_never0_out_of_frame",
             "N_never0_cmp_out_of_frame", "N_fxrstor_launder", "N_frstor_launder", "N_partial_store_cell",
             "N_partial_store_stale", "N_stosb_partial", "N_stale_above_esp", "N_sp_low_bits", "N_fdp_launder",
             "N_fdp_from_caller", "N_fdp_after_clear", "N_hole_join", "N_hole_string_move", "N_tib_store_disp",
             "N_teb_store", "N_teb_join", "N_teb_store_half", "N_teb_store_mixed", "N_seh_left_proved", "N_hole_scan",
             "N_fdp_after_call", "N_kernel_esp"}
# (unit fx6) the cases each of its switches closes (expected failures with it off), and the controls TIB_STRICT costs:
# each returns or stores the record it found at fs:[0] at its entry, or the stack's base, plus a constant, which
# TIB_STRICT takes as an address of its callers' frames (sound, and what it costs: see dfequiv's "A callee's own esp")
FX6_SWITCH_CASES = {"DEAD_STALE": {"N_dead_frame_stale", "N_dead_frame_next_callee", "N_cookie_dead"},
                    "COOKIE_FLOW": {"N_cookie_read_back", "N_cookie_dead", "N_cookie_callee_clears", "N_cookie_join"},
                    "COOKIE_EXACT": {"N_cookie_join"},  # (unit fx7's switch)
                    "OE_FRAME0": {"N_never0_out_of_frame", "N_never0_cmp_out_of_frame", "N_nonnull_out_of_frame",
                                  "N_nonnull_aligned_out_of_frame"}}
TIB_STRICT_COST = {"N0_teb_alias_control", "N0_seh_nested_control", "N0_teb_before_seh_control",
                   "N0_sp_low_bits_control", "N0_teb_from_callee_control", "N0_teb_given_down_control",
                   "N0_tib_store_disp_control", "N0_seh_left_control", "N0_teb_join_control",
                   "N0_teb_store_half_control", "N0_teb_store_mixed_control",
                   "N0_teb_rep_movs_control"}  # (unit fx7: aud9a's control copies the record found at fs:[0])
# with DEAD_FRAME off: the controls TIB_STRICT's value flow still refuses (a flat load reading the record, OE_UP given
# down), and N_teb_stack_base, whose OE_UP the function proved takes as clean then
TIB_STRICT_NO_DEAD = {"N0_teb_alias_control", "N0_seh_nested_control", "N0_teb_from_callee_control",
                      "N0_teb_given_down_control", "N_teb_stack_base"}
# (unit fx6) closed in NOCAP's nc_call's DEAD_FRAME branch and own_esp_dead: expected failures with DEAD_FRAME off
FX6_DEAD_FRAME = {"N_dead_frame_stale", "N_dead_frame_next_callee", "N_cookie_dead", "N_teb_from_callee"}
FX6_F4 = {"N_sp_low_bits", "N_diff_aligned"}  # (F4's: refused with OE_FLOW off too)
OWN_ESP_CASES |= FX6_FIXED | FX6_F4
OE_FLOW_CASES |= FX6_FIXED - FX6_F4


# Unit aud9a's counterexamples on worker/fx6 (b29940e5), open until dfequiv is fixed: expected failures in every run.
# Each is PROVEN with every switch on (most with the rule off too) and the two sides differ concretely; each has a
# control (N0_*), proved
AUD9A_OPEN = set()
# PROVEN with TIB_STRICT off (or without what it acts in: OWN_ESP, OE_FLOW): OE_TIBP's own decay
AUD9A_NO_STRICT = set()
# Unit fx7 (2026-12-31): aud9a's open cases closed, each fix its own commit (the case an expected failure on the commit
# before it), and the neighbours found, each PROVEN on worker/int2 merged with worker/aud9a (2aa026cd), a control each.
# FX7_FIXED: closed; each a callee's, given nothing, so an expected failure with OWN_ESP off, and with OE_FLOW off the
# ones only the value flow (_oe_flow) refuses (FX7_FIXED - FX7_F4)
FX7_FIXED = {"N_offset_wrap", "N_teb_stack_base_nested", "N_teb_from_callee_nested", "N_tib_partial_store",
             "N_tib_partial_base", "N_below_cells_after_call", "N_arg_byte_exact", "N_cookie_callee_clears",
             "N_teb_rep_movs", "N_table_launder", "N_cookie_join", "N_may_join_store",
             "N_tib_unknown_self", "N_arg_byte_tail", "N_unknown_offset_byte", "N_tib_unknown_store",
             "N_string_stale"}
FX7_F4 = {"N_seg_lfs", "N_seg_lgs", "N_stos_addr16"}  # (refused by F4 or the table: with OE_FLOW off too)
# (OE_TABLE's, unit fx7: OE_FORMS refuses them; with it off, the flow's own models: the xlatb load, the weak stores
# of maskmovdqu and fxsave, so expected failures with both OE_FLOW and OE_TABLE off)
FX7_TABLE_FLOW = {"N_teb_xlat_const", "N_maskmov_keeps", "N_fxsave_keeps"}
# (with the table off, the flow's xlatb load reads the TIB at a constant through flat_tib, TIB_STRICT's: an expected
# failure with both off, as aud7a's N_teb_const_seh)
FX7_TABLE_STRICT = {"N_teb_xlat_const"}
# the controls OE_TABLE costs: each holds an instruction or form no callee in either image uses (not on OE_FORMS), so
# the checks they pin are reached with it off only (their runs: --no-oe-table, the mutants)
OE_TABLE_COST = {"C0_flags_unread_control", "N0_scan_count_control", "N0_fnsave_control", "N0_maskmov_control",
                 "N0_ss_prefix_control", "N0_fxsave_control", "N0_lahf_partial_control", "N0_cwd_partial_control",
                 "N0_mul8_edx_control", "N0_lods_partial_control", "N0_xlat_frame_control", "N0_sahf_flags_control",
                 "N0_cmpxchg_flags_control", "N0_scasd_flags_control", "N0_std_control", "N0_std_call_control",
                 "N0_bts_control", "N0_fxrstor_control", "N0_fdp_launder_control", "N0_frstor_control",
                 "N0_fdp_from_caller_control", "N0_fdp_after_call_control", "N0_hole_scan_control",
                 "N0_std_callee_ret_control", "N0_std_tail_control", "N0_stos_addr16_control", "N0_tib_partial_control",
                 "N0_teb_xlat_control", "N0_maskmov_keeps_control", "N0_fxsave_keeps_control", "N0_seg_control",
                 "N0_teb_alias_control", "N0_seh_nested_control", "N0_teb_join_control", "N0_tib_store_disp_control"}
# (unit fx7's FAULT_ESP) the controls it costs: a callee's division may raise #DE, whose handler gets its esp
FAULT_ESP_COST = {"N0_div_edx_control"}
# and the counterexamples it refuses before the check that closed each (N_div_edx: oe_regs' div, OE_FLOW's)
FAULT_ESP_REFUSES = {"N_div_edx"}
# the counterexamples OE_TABLE refuses before the check that closed each (with that check's switch off, OE_FLOW's,
# OE_RET's: not expected failures with it on)
OE_TABLE_REFUSES = {"N_scan_count", "N_maskmov_ret", "N_lahf_partial", "N_cwd_partial", "N_mul8_edx", "N_lods_partial",
                    "N_xlat_frame", "N_sahf_flags", "N_cmpxchg_flags", "N_scasd_flags", "N_std_ret", "N_seh_nested",
                    "N_teb_alias", "N_std_call", "N_movd_roundtrip", "N_fxrstor_launder", "N_fdp_launder",
                    "N_frstor_launder", "N_fdp_after_clear", "N_fdp_from_caller", "N_fdp_after_call", "N_teb_join", "N_hole_scan", "N_tib_store_disp", "N_std_callee_ret", "N_std_tail",
                    "N_scan_count_esi", "N_tib_partial_store", "N_tib_partial_base", "N_fnsave_ret", "N_ss_prefix_ret",
                    "N_fxsave_ret", "N_bts_ret"}
# (TIB_STRICT's, through DEAD_FRAME: aud7a's N_teb_stack_base one level down, an expected failure with either off, as
# that one is)
FX7_STRICT = {"N_teb_stack_base_nested"}
OWN_ESP_CASES |= FX7_FIXED | FX7_F4 | FX7_TABLE_FLOW
OE_FLOW_CASES -= {"N_kernel_esp"}  # (unit fx7: F4 refuses the kernel too, oe_kernel)
OE_FLOW_CASES |= FX7_FIXED - FX7_F4
# Unit aud10a's counterexamples on worker/fx7 (17463da6), open until dfequiv is fixed: expected failures in every run.
# Each is PROVEN with every switch on (and with the rule off: own_esp_check is what Func.find_escape asks too) and the
# two sides differ concretely; each has a control (N0_*), proved
AUD10A_OPEN = set()  # (unit fx8: closed, FX8_EBP and FX8_TIB_GIVEN)
# (unit aud10a's pins of the TIB's may pointers: refused by the value flow, so expected failures without it)
AUD10A_PINS = {"N_tib_may_store", "N_tib_may_given", "N_tib_may_tail", "N_tib_self_rewritten"}
OWN_ESP_CASES |= AUD10A_PINS
OE_FLOW_CASES |= AUD10A_PINS
# Unit fx8 (2026-12-31): aud10a's open cases closed and their neighbours, each fix its own commit (each case an expected
# failure on the commit before its fix, or with its check taken out), a control each. FX8_EBP: a frame pointer across a
# direct call (CALL_EBP: Func.depths and jt_stack_check keep ebp's depth across a call only where saved_kept shows the
# callee keeps ebp; the value flow checks its own return address cell, and esp restored from ebp, with what it knows its
# callees left in ebp): callees given nothing (expected failures with OWN_ESP off; with CALLEE_SAVED off, which turns
# CALL_EBP off, and OE_FLOW off, CALLEE_SAVED_CASES). N_ebp_callee_ret is refused by F4 with CALL_EBP and by the flow,
# so an expected failure with both off (FX8_EBP_RET); the other two by saved_kept's check of a callee that sets ebp
# from esp first (its walk does not see ebp restored), then by jt_stack_check (CALL_EBP, pinned by fx8_pins) and the flow
FX8_EBP = {"N_ebp_callee_ret", "N_ebp_callee_leave", "N_ebp_callee_mov_esp"}
FX8_EBP_RET = {"N_ebp_callee_ret"}
# (the flow's check of its own return address cell refuses these F4's too, a write through esp at a known offset over it:
# expected failures with OE_RET off only with OE_FLOW off as well)
FX8_FLOW_RET = {"N_ret_gadget", "N_push_above_entry"}
OWN_ESP_CASES |= FX8_EBP
CALLEE_SAVED_CASES |= FX8_EBP
CALL_EBP = getattr(D, "CALL_EBP", [False])  # (unit fx8's; an older dfequiv has none)
# FX8_TIB_GIVEN: the fs: cells across a call (TIB_GIVEN: every fs: cell handed down, clean too; the callee's fs: cells
# back in its summary; a tail jump's exit checked as a ret; no store at fs:[0x18] or at a displacement not known left by
# a callee of the function proved): expected failures with it off (N_tib_tail_leaves only with TIB_STRICT or DEAD_FRAME
# off too: with both on, its next callee reads fs:[0] as OE_UP, frame-derived), with OE_FLOW or OWN_ESP off;
# N_tib_clean_given and N_tib_clean_tail with TIB_STRICT off too (without it the stack's base read from fs:[4] is
# clean). Its cost here, TIB_GIVEN_COST: aud10a's and fx7's controls
# whose callee, called by the function proved, stores at fs:[0x18] or at a displacement not known (so their pins,
# N_tib_unknown_store, N_tib_unknown_self, N_tib_self_rewritten, are refused by it first: their own checks are pinned
# with --no-tib-given)
FX8_TIB_GIVEN = {"N_tib_self_stale", "N_tib_self_stale_store", "N_tib_self_given", "N_tib_clean_given",
                 "N_tib_self_sibling", "N_tib_clean_tail", "N_tib_self_stale_tail"}
FX8_TIB_GIVEN_STRICT = {"N_tib_tail_leaves"}
FX8_TIB_STRICT = {"N_tib_clean_given", "N_tib_clean_tail", "N_tib_absent_join", "N_tib_clean_tail_own"}
# (unit fx8) pins of TIB_GIVEN's own parts: N_tib_absent_join (the summary's join of a field not stored on some path),
# N_tib_clean_tail_own (a clean cell handed to a tail-called target); with DEAD_FRAME off the first is
# N_teb_stack_base's (accepted there), the second too with TIB_GIVEN off; TIB_GIVEN_GAIN: its control, refused with
# TIB_GIVEN off (K16M reads back the fs:[0] K16I stored, which K16I's summary does not give back without it)
FX8_TIB_JOIN = {"N_tib_absent_join", "N_tib_clean_tail_own"}
TIB_GIVEN_GAIN = {"N0_tib_clean_tail_own_control"}
TIB_GIVEN_COST = {"N0_tib_unknown_store_control", "N0_tib_unknown_self_control", "N0_tib_self_rewritten_control",
                  "N0_teb_store_mixed_control", "N0_seg_control",
                  "N0_teb_join_control"}  # (the last three TIB_STRICT_COST's or OE_TABLE_COST's too)
# (unit fx8's FAULT_ALIGN) the controls it costs (with the table off; OE_TABLE_COST's with it on): fxsave and fxrstor
# raise #GP on an operand not 16-aligned, whose handler gets esp
FAULT_ALIGN_COST = {"N0_fxsave_control", "N0_fxrstor_control", "N0_fxsave_keeps_control"}
# and the cases it refuses whatever the switch that closed each (with the table and the flow off)
FAULT_ALIGN_REFUSES = {"N_fxrstor_launder", "N_fxsave_keeps"}
TIB_STRICT_COST |= {"N0_tib_tail_leaves_control"}
OWN_ESP_CASES |= FX8_TIB_GIVEN | FX8_TIB_GIVEN_STRICT | FX8_TIB_JOIN
OE_FLOW_CASES |= FX8_TIB_GIVEN | FX8_TIB_GIVEN_STRICT | FX8_TIB_JOIN
TIB_GIVEN = getattr(D, "TIB_GIVEN", [False])
# Unit aud12a's counterexamples on worker/fx8 (e05203fd): expected failures in every run. Each is PROVEN with every
# switch on (and with the rule off) and its two sides differ concretely; each has a control (N0_*, A0_*), proved.
# AUD12A_OPEN, holes: the TIB's self pointer changed by a flat store (fs:[0x18]'s must), and an address of the callers'
# frames made from the TIB (TIB_STRICT's OE_UP) left at fs:[0]. AUD12A_ASSUMED, boundaries until the maintainer
# decides: the stack's base read through a flat pointer not made from fs:, in a callee and in the function proved
AUD12A_OPEN = set()  # (unit fx9: closed, FX9_TIB_EXACT and FX9_TIB_SELF)
AUD12A_ASSUMED = {"N_teb_flat_base", "N_teb_flat_base_load", "A_teb_flat_base_self"}
# (unit aud12a's pins of CALL_EBP's neighbours, refused as FX8_EBP_RET's: a tail jump and a nested call to K13H)
AUD12A_EBP = {"N_ebp_callee_tail", "N_ebp_callee_nested"}
OWN_ESP_CASES |= AUD12A_EBP
CALLEE_SAVED_CASES |= AUD12A_EBP
# (unit fx9) TIB_EXACT, aud12a's root 2 as a family (a kind of value taken for the value a field held): aud12a's three
# (N_tib_up_left, N_tib_rec_left, N_tib_overlap_left) and fx9's, the stack's base itself left at fs:[0] (N_tib_base_left,
# and through the TIB's address, N_tib_base_left_tibp) and fs:[4] - 0x58 at a displacement not known
# (N_tib_unknown_up_left, refused by TIB_GIVEN's top-level check first). Expected failures with TIB_EXACT off (the last
# with TIB_GIVEN off too), with TIB_STRICT off (no field then reads as an address of the callers' frames: the stack's
# base is clean, AUD7A_ASSUMED's N_teb_stack_base), with OWN_ESP or OE_FLOW off. Its cost here, TIB_EXACT_COST:
# aud12a's old control, leaving (fs:[4] - 0x58) >> 8 at fs:[8] (of fs:[8]'s kind, not its value), and with the table
# off (OE_TABLE_COST's with it on) fx7's N0_tib_partial_control, a byte stored at fs:[4] (the stack's base changed,
# no longer what the field held). FX9_GIVEN_EXACT: fx8's two cases TIB_EXACT refuses with TIB_GIVEN off too (a clean
# fs:[0] left holding the stack's base, fs:[4]'s value), N_tib_clean_tail_own the same with DEAD_FRAME off
FX9_TIB_EXACT = {"N_tib_up_left", "N_tib_rec_left", "N_tib_overlap_left", "N_tib_base_left", "N_tib_base_left_tibp"}
FX9_TIB_EXACT_GIVEN = {"N_tib_unknown_up_left"}
TIB_EXACT_COST = {"N0_tib_field_kind_control", "N0_tib_partial_control"}
FX9_GIVEN_EXACT = {"N_tib_clean_given", "N_tib_clean_tail"}
OWN_ESP_CASES |= FX9_TIB_EXACT | FX9_TIB_EXACT_GIVEN
OE_FLOW_CASES |= FX9_TIB_EXACT | FX9_TIB_EXACT_GIVEN
TIB_GIVEN_COST |= {"N0_tib_unknown_up_left_control"}
TIB_EXACT = getattr(D, "TIB_EXACT", [False])
# (unit fx9) TIB_SELF, aud12a's root 1: a load of fs:[0x18] is no must (a flat store the flow cannot place may have
# changed it), so a store through the address read there is weak: aud12a's five N_tib_self_flat*, expected failures
# with it off (and with OWN_ESP or OE_FLOW off). Each reaches the TIB through a pointer not made from fs: (a constant,
# one loaded from the table), which decision 162 rules out: with TIB_SELF off they are reported as resting on it
# (ASSUMES). Its cost here, TIB_SELF_COST: the controls whose callee stores a clean value at fs:[0] through the TIB's
# address (a constant, 0, the field's own value: K16H's clear, after it installed its own record, among them), refused
# now (the store may go elsewhere, fs:[0] then keeps what it held); their cases are refused by it first, their own checks pinned with --no-tib-self. Two of them
# only with TIB_STRICT on (TIB_SELF_COST_STRICT: what they restore or clear is fs:[0]'s value at their entry, clean
# without it), N0_teb_store_control with DEAD_FRAME on too. FX9_SELF_CLOSES: cases TIB_SELF refuses as well as the
# check that closed each (TIB_GIVEN: unit aud10a's and unit fx8's stale self pointer, the store through it weak now;
# TIB_EXACT: N_tib_base_left_tibp, with TIB_STRICT on), expected failures with that check off only while TIB_SELF is
# off too
FX9_TIB_SELF = {"N_tib_self_flat", "N_tib_self_flat_reg", "N_tib_self_flat_callee", "N_tib_self_flat_load",
                "N_tib_self_flat_sibling"}
TIB_SELF_COST = {"N0_teb_store_control", "N0_tib_self_stale_control", "N0_tib_self_stale_store_control",
                 "N0_tib_self_given_control", "N0_tib_self_stale_tail_control", "N0_tib_self_sibling_control",
                 "N0_tib_self_flat_control", "N0_tib_self_flat_callee_control", "N0_tib_self_flat_sibling_control",
                 "N0_tib_base_left_tibp_control"}
OWN_ESP_CASES |= FX9_TIB_SELF
OE_FLOW_CASES |= FX9_TIB_SELF
TIB_SELF_COST_STRICT = {"N0_teb_store_control", "N0_tib_base_left_tibp_control"}
FX9_SELF_CLOSES = {"N_tib_self_stale", "N_tib_self_stale_store", "N_tib_self_given", "N_tib_self_stale_tail",
                   "N_tib_self_sibling", "N_tib_base_left_tibp"}
# (unit fx9, oe_may_fault's OE_FAULT_NOXMM) fxrstor raises #GP on a reserved MXCSR bit too, so FAULT_ESP refuses it
# with FAULT_ALIGN off as well: its control is FAULT_ESP_COST's, its case FAULT_ESP_REFUSES'
if hasattr(D, "OE_FAULT_NOXMM"):
    FAULT_ALIGN_COST -= {"N0_fxrstor_control"}
    FAULT_ESP_COST |= {"N0_fxrstor_control"}
    FAULT_ALIGN_REFUSES -= {"N_fxrstor_launder"}
    FAULT_ESP_REFUSES |= {"N_fxrstor_launder"}
TIB_SELF = getattr(D, "TIB_SELF", [False])
# (unit fx9) the TIB's cells written or read where the flow did not see it: a weak store through the TIB's address
# (N_tib_maskmov_keeps: the bytes maskmovdqu may not write kept their values everywhere but there) and an implicit
# operand's fs: segment (N_tib_maskmov_fs, N_tib_lods_fs: refused now as xlatb's is). Off the table only (OE_FORMS
# refuses each first), so with the table on refused by it, with it off by the flow; expected failures with both off,
# as FX7_TABLE_FLOW; their controls OE_TABLE_COST's
FX9_TIB_UNSEEN = {"N_tib_maskmov_keeps", "N_tib_maskmov_fs", "N_tib_lods_fs"}
FX7_TABLE_FLOW |= FX9_TIB_UNSEEN
OWN_ESP_CASES |= FX9_TIB_UNSEEN
OE_TABLE_COST |= {"N0_tib_maskmov_keeps_control", "N0_tib_maskmov_fs_control", "N0_tib_lods_fs_control"}
# (unit fx9) the cases that rest on an assumption the maintainer accepted, with it (as tools/dfequiv_audit_test.py and
# tools/relocsafe_test.py report theirs): where a run expects one to fail (an expected failure here) it is reported as
# ASSUMES, counted neither passed nor failed; where a check refuses it anyway (N_teb_const_seh with TIB_STRICT on:
# flat_tib) it is an ordinary case, which pins that check. Decision 162 (2026-12-31): code reaches the TIB only through
# fs: operands and the self pointer read from fs:[0x18] (compiled code never knows the TEB's address otherwise: it
# differs per thread), extending dfequiv's "fs: operands": aud12a's AUD12A_ASSUMED and aud7a's N_teb_const_seh, each
# reaching the TIB through a pointer not made from fs:
D162 = ("the maintainer's decision 162: code reaches the TIB only through fs: operands and the self pointer read from "
        "fs:[0x18]")
ASSUMES = {n: D162 for n in AUD12A_ASSUMED | FX9_TIB_SELF | {"N_teb_const_seh"}}
# the entry esps a case runs at in place of the harness's four (its pin of OE_FRAME0's aligned upper bound: above 2 GB)
CASE_ESP0 = {n: range(0x80000000, 0x80000100, 4) for n in ("N_nonnull_aligned_high", "N0_nonnull_aligned_high_control")}
# (unit aud12a) the cases whose Emu starts with an SEH record in the caller's frame, fs:[0] = esp0 + this
CASE_FS0 = {"N_tib_rec_left": 0x40, "N0_tib_rec_left_control": 0x40, "N_tib_maskmov_fs": 0x40,
            "N0_tib_maskmov_fs_control": 0x40}
# (unit aud13a) holes, expected failures: a rep string read through an address of the callers' frames gives no OE_UP
# (seen(): N_tib_up_rep, fs:[0]'s own element since TIB_EXACT; N_tib_up_add_rep, the same at OE_ADD since d6350165;
# N_tib_up_rep_ret, the copy returned). PROVEN in every mode the harness runs (with TIB_EXACT off through aud12a's
# N_tib_up_left; with TIB_STRICT off no load of fs:[0] is OE_UP) but AUD13A_EXACT's with TIB_EXACT off and its guards
# on (TIB_STRICT, DEAD_FRAME, OWN_ESP, OE_FLOW): refused there, fs:[0] read as OE_UP at OE_ANY
AUD13A_OPEN = set()  # (closed by unit fx10: seen() reads through load_at; AUD13A_CLOSED)
# (unit fx10) closed: seen() reads through load_at, which gives OE_UP for a pointer into the callers' frames
# (TIB_STRICT), so each is refused in OWN_ESP's value flow (with TIB_STRICT, OWN_ESP or OE_FLOW off, an expected
# failure). N_tib_up_rep and N_tib_up_add_rep with TIB_EXACT off are PROVEN through aud12a's N_tib_up_left (an OE_UP
# left at fs:[0] taken for the record), expected failures there; N_tib_up_rep_ret, the copy returned in eax, is
# refused by DEAD_FRAME's branch for the function proved (with DEAD_FRAME off an expected failure)
AUD13A_CLOSED = {"N_tib_up_rep", "N_tib_up_add_rep", "N_tib_up_rep_ret"}
AUD13A_CLOSED_DEAD = {"N_tib_up_rep_ret"}
# (unit fx10) a pin of the one reader: N_hole_rep_count, refused on worker/aud13a too (its seen() read every cell
# upwards), PROVEN if a rep's read is load_at's of its first unit alone; like N_hole_string_move, OWN_ESP's value flow's
FX10_ONE_READER = {"N_hole_rep_count"}
OWN_ESP_CASES |= FX10_ONE_READER
OE_FLOW_CASES |= FX10_ONE_READER
AUD13A_PINS = {"N_tib_up_load"}  # (refused: expected failures where FX9_TIB_EXACT's are)
# (unit aud13a) the cases whose Emu starts with cells of the callers' frames written, {esp0 + at: esp0 + v}
CASE_MEM = {n: {0x40: 0x60} for n in ("N_tib_up_rep", "N0_tib_up_rep_control", "N_tib_up_add_rep",
                                      "N0_tib_up_add_rep_control", "N_tib_up_load", "N0_tib_up_load_control",
                                      "N_tib_up_rep_ret", "N0_tib_up_rep_ret_control")}
CASE_FS0.update({n: 0x40 for n in CASE_MEM})
CASE_FS0.update({n: 0x30 for n in ("N_stale_mix_left", "N0_stale_mix_left_control", "N_stale_mix_join",
                                    "N0_stale_mix_join_control")})  # (unit fx10)
CASE_ESP0.update({n: range(0x1fff3c, 0x1fff40, 4) for n in ("N_stale_mix_esp", "N0_stale_mix_esp_control")})
# (unit fx10) STALE_ANY's: refused by it, and by DEAD_STALE at the function proved; with both off expected failures.
# Their controls (FX10_STALE_COST) are refused by either too: DEAD_STALE refuses every shape aud13a tried (the copy is
# in the callee's dead frame at its ret), and STALE_ANY reads the copy at an offset not known whether the callee wrote
# over it or not (stale has no places); each keeps a value below its esp across a call, which MSVC's code does not
FX10_STALE = {"N_stale_mix_left", "N_stale_mix_esp", "N_stale_mix_join"}
FX10_STALE_COST = {"N0_stale_mix_left_control", "N0_stale_mix_esp_control", "N0_stale_mix_join_control"}
# (unit fx10) STALE_ANY's cost with DEAD_FRAME off (with it on DEAD_FRAME refuses both): K5SR reads its caller's cell
# below the call's esp, K6P pops its callee's dead frame, each an own address read back from stale exactly before
FX10_STALE_COST_NODEAD = {"N0_stale_below_control", "N0_pop_stale_control"}
# (unit fx10) OE_UNMASK's cost off the table (with FAULT_ESP on): frstor may unmask an x87 exception; and what it and
# prefix_hidden refuse whatever the switch that closed each (N_tib_maskmov_fs's fs: on maskmovdqu is one capstone does
# not show: Func refuses the callee where OWN_ESP decodes it)
FX10_UNMASK_COST = {"N0_frstor_control"}
FX10_UNMASK_REFUSES = {"N_frstor_launder"}
FX10_PREFIX_REFUSES = {"N_tib_maskmov_fs"}
STALE_ANY = getattr(D, "STALE_ANY", [False])
# (unit aud14a) counterexamples on worker/fx10 (a5d7e37c), expected failures in every run: each PROVEN, its two sides
# differing concretely (with the rule on and off: the main proof's, not NOCAP's), a control each, proved.
# M_*: a near call, jmp, jcc or table jump with 0x66 in the function proved, 16-bit on the CPU (into the null page), the
# 32-bit one in the proof. G_*: a callee's `bnd jmp`, `bnd je` or `notrack jmp`, which Func's decoding and om.callee_pop do not
# follow, so callee_pop reads the pop of the path the CPU does not take (G_notrack_jmp_pop shares
# G0_bnd_jmp_pop_control)
AUD14A_OPEN = set()  # (closed by unit fx11: prefix_hidden's kind_why; AUD14A_CLOSED)
# (unit fx11) closed, each refused by Func's prefix_hidden (kind_why): the M_* by "a 16-bit transfer" (0x66 on a call,
# jmp, jcc or table jump), the G_* by "a prefix capstone reads into the name" (the callee's renamed branch: callee_pop's
# walk and pop_shown's decoding no longer take its fall-through), in every mode
AUD14A_CLOSED = {"M_call16", "M_jmp16", "M_jcc16", "M_jtab16", "G_bnd_jmp_pop", "G_bnd_jcc_pop", "G_notrack_jmp_pop"}
# (unit aud14a) a pin, passing: N_hole_pop_unknown, the pop at a depth not known (unit fx10's pop fix) reached, refused
# through stale; like FX10_ONE_READER, OWN_ESP's value flow's
AUD14A_PINS = {"N_hole_pop_unknown"}
OWN_ESP_CASES |= AUD14A_PINS
OE_FLOW_CASES |= AUD14A_PINS
# (unit aud14a) a counterexample open with OE_TABLE off only (OE_FORMS refuses `bnd jmp`): N_bnd_jmp_flow, G_bnd_jmp_pop's
# root in OWN_ESP's flow, which reads the renamed jump as no branch
AUD14A_TABLE_OFF = set()  # (closed by unit fx11: Func refuses K26's `bnd jmp` where OWN_ESP decodes it)
AUD14A_CLOSED_TABLE_OFF = {"N_bnd_jmp_flow"}
OWN_ESP_CASES |= AUD14A_CLOSED_TABLE_OFF  # (with OWN_ESP off nothing reads the callee's own esp)
# Unit aud15a's counterexamples on worker/fx11 (b8ece2cf), the audit of unit fx11's fixes (expected failures in every
# run; each PROVEN with the rule on and off, its two sides differing concretely, a control each, proved): a callee's
# transfer that Func's decoding, jt_stack_check, callee_pop_walk and stack_pop_read do not follow, so pop_shown and
# callee_pop read a `ret N` the CPU does not run: a far return (`retf`, ikind 'retf', a 'fall' block in Func; an 8-byte
# pop of EIP and CS on the CPU) and xbegin (c7 f8, ikind 'other'; a branch to its fallback on a CPU with RTM)
AUD15A_OPEN = set()  # (closed by unit fx12: every walk's dispatch; AUD15A_CLOSED)
# (unit fx12) closed, each refused in every mode: Func's decoding refuses a far return and xbegin by its dispatch
# (K_FUNC: "a transfer no walk follows"), and callee_pop_walk, stack_pop_read and entry_fate refuse them by theirs
AUD15A_CLOSED = {"G_retf_pop", "G_xbegin_pop"}
# (unit aud15a) the second root in OWN_ESP's flow, open with OE_TABLE off (OE_FORMS refuses xbegin): N_xbegin_flow
AUD15A_TABLE_OFF = set()  # (closed by unit fx12: Func refuses K28X's xbegin where OWN_ESP decodes it)
AUD15A_CLOSED_TABLE_OFF = {"N_xbegin_flow"}
OWN_ESP_CASES |= AUD15A_CLOSED_TABLE_OFF  # (with OWN_ESP off nothing reads the callee's own esp)
# (unit aud15a) pins, passing: the kinds' handling no case pinned (unit aud15a's mutate15: Func's far-jump refusal, loop and
# jecxz out of BRANCH_KINDS, build_blocks' jecxz refusal, each dropped alone, missed)
AUD15A_PINS = {"G_loop_pop", "G_jecxz_pop", "G_ljmp_pop", "M_jecxz_cond", "M_loop_cond"}
# (unit aud15a) what the walks assume and no docstring states (expected failures in every run until the maintainer accepts
# it as written or has it checked): no code is written while it runs (a callee's walks read the image's bytes)
AUD15A_ASSUMED = set()  # (accepted: the maintainer's decision 168; D168_CASES, ASSUMES)
# (unit fx12) the cases resting on the maintainer's decision 168 (2026-12-31), written into dfequiv's "Proof discipline and
# assumptions": no code is written while it runs, backed by tools/progress.py's check that .text is not writable in
# either image (a store to code faults, and the no-fault assumption rules the fault out). Expected failures in every
# run, reported ASSUMES
D168 = ("the maintainer's decision 168: no code is written while it runs (.text not writable in either image, "
        "tools/progress.py's check)")
D168_CASES = {"G_selfmod_pop"}
ASSUMES.update({n: D168 for n in D168_CASES})
# (unit aud16a) counterexamples on worker/fx12 (5675eadc), expected failures in every run (each PROVEN with the rule on
# and off, its two sides differing concretely, a control each, proved), one root: a fault's handler. A handler the code
# installs itself resumes it where no walk goes (G_de_seh_pop: a callee's `ret 8`, its pop read as 4; G_de_seh_self, the
# function proved's own #DE; G_seh_call_resume, a callee's #DE, the function proved's __except shape); a handler its
# caller installed reads a register the CONTEXT shows, dead in the function proved (G_de_ctx_dead), or keeps the frame's
# address from the CONTEXT's esp, NOCAP's pair then proved (N_de_handler_esp)
AUD16A_OPEN = {"G_de_seh_pop", "G_de_seh_self", "G_seh_call_resume", "G_de_ctx_dead", "N_de_handler_esp"}
# (unit aud16a, after unit aud16b's point: neither image is marked NX_COMPAT) a callee in a writable section, its code
# written as it runs: decision 168's wording covers it, its backing check (no executable section writable) does not, so
# it is reported as an expected failure, not ASSUMES, until the maintainer rules (a fix: every walk refuses an address
# outside a section that is executable and not writable)
AUD16A_DATA = {"G_data_selfmod_pop"}
CASE_FS0.update({n: (0x40, BASE + SLOTS[0]) for n in ("G_de_ctx_dead", "G0_de_ctx_dead_control", "N_de_handler_esp",
                                                       "N0_de_handler_esp_control")})
# (unit fx13, 2026-12-31) aud16a's cases closed: AUD16A_OPEN and AUD16A_DATA empty. Each fails on the code without its
# fix (expected failures with its switch off) and is refused with it on:
#   FX13_SEH (SEH_HANDLER, seh_why: a registration whose handler is not a C++ EH stub with no try blocks is refused, in
#     the function proved and in every walk that reads a callee)
#   FX13_CTX (FAULT_CTX, decision 172: every register, the flags and the frame at a point that may fault)
#   FX13_DATA (CODE_RO: code outside a section that is executable and not writable is refused)
# Their costs here, controls refused by construction: SEH_HANDLER_COST (a registration of a handler that may resume, or
# of a record whose handler is not known), SEH_RESTORE_COST (fs:[0] set to a value no registration or restore shows:
# earlier units' TIB controls, whose callees store a register at fs:[0]), FAULT_CTX_COST (G0_de_ctx_dead_control:
# ebx 7 / 8 at a division that may fault: refused, rightly; with ebx the same, G0_de_ctx_same_control, proved),
# CODE_RO_COST (G0_data_selfmod_pop_control: its callee in .data).
# FX13_OPEN: the point decision 172's check leaves open (G_de_resume_ctx: a handler resuming with a CONTEXT it changed)
AUD16A_CLOSED = AUD16A_OPEN | AUD16A_DATA
AUD16A_OPEN, AUD16A_DATA = set(), set()
FX13_SEH = {"G_de_seh_pop", "G_de_seh_self", "G_seh_call_resume"}
FX13_CTX = {"G_de_ctx_dead", "N_de_handler_esp"}
FX13_DATA = {"G_data_selfmod_pop"}
assert FX13_SEH | FX13_CTX | FX13_DATA == AUD16A_CLOSED
SEH_HANDLER_COST = {"G0_de_seh_pop_control", "G0_de_seh_self_control", "G0_seh_call_resume_control",
                    "N0_seh_left_proved_control", "N0_tib_overlap_left_control"}
SEH_RESTORE_COST = {"N0_tib_clean_given_control", "N0_tib_clean_tail_control", "N0_tib_clean_tail_own_control"}
# The earlier units' TIB controls (OWN_ESP's TIB_STRICT, TIB_GIVEN, TIB_EXACT, TIB_SELF, DEAD_FRAME, OE_FLOW, ...; each
# refused by its own layer in the default run, an expected failure there, and expected to pass with that layer off):
# each callee sets fs:[0] to esp or a register that no registration of a stub shows (a record whose next is not the
# chain, or whose handler is a return address or not known), or stores through the TIB's address: SEH_HANDLER refuses
# them in every mode, by construction (N0_teb_given_down_control: its callee refused, its eax at ret not shown;
# N0_teb_join_control: its callee stores 0 to the self pointer fs:[0x18]). Their cases (N_*) are refused by
# SEH_HANDLER too with their own layer off: a second layer, shown as XPASS there
SEH_TIB_CONTROLS = {
    "N0_seg_control", "N0_seh_left_control", "N0_seh_reload_control", "N0_stale_mix_join_control",
    "N0_teb_from_callee_control", "N0_teb_given_down_control", "N0_teb_store_control", "N0_teb_store_half_control",
    "N0_tib_field_kind_control", "N0_tib_maskmov_keeps_control", "N0_tib_partial_control",
    "N0_tib_self_flat_callee_control", "N0_tib_self_flat_control", "N0_tib_self_flat_sibling_control",
    "N0_tib_self_given_control", "N0_tib_self_rewritten_control", "N0_tib_self_sibling_control",
    "N0_tib_self_stale_control", "N0_tib_self_stale_tail_control", "N0_tib_tail_leaves_control",
    "N0_tib_unknown_store_control", "N0_tib_unknown_up_left_control", "N0_teb_store_mixed_control",
    "N0_tib_unknown_self_control", "N0_tib_may_store_control", "N0_tib_may_given_control", "N0_tib_may_tail_control",
    "N0_teb_join_control"}
FAULT_CTX_COST = {"G0_de_ctx_dead_control"}
CODE_RO_COST = {"G0_data_selfmod_pop_control"}
FX13_OPEN = set()  # (accepted: the maintainer's decision 175; D175_CASES, ASSUMES)
# (the integrator, decision 175, 2026-12-31) the case resting on "no handler outside the code read resumes the code
# read" (FAULT_CTX kept on, its two paid): expected failure in every run, reported ASSUMES
D175 = ("the maintainer's decision 175: no exception handler outside the code read resumes the code read "
        "(FAULT_CTX checks what it is handed)")
D175_CASES = {"G_de_resume_ctx"}
ASSUMES.update({n: D175 for n in D175_CASES})
CASE_FS0.update({n: (0x40, BASE + SLOTS[0]) for n in ("G_de_resume_ctx", "G0_de_resume_ctx_control",
                                                       "G0_de_ctx_same_control")})


# ---------------------------------------------------------------- unit aud17a (2026-12-31)
# Counterexamples on worker/aud17a (worker/fx13 1092f60d and the integrator's 658876da), the audit of unit fx13's
# SEH_HANDLER, SEH_RESTORE, CODE_RO and FAULT_CTX: each PROVEN with every switch on, its two sides differing concretely,
# a control each (no fault, or the thing the case needs taken out: both sides agree, proved). Expected failures in every
# run (AUD17A_OPEN). Each handler that resumes is installed by the code read (the function proved or a callee a walk
# reads), so decision 175 ("no exception handler outside the code read resumes the code read": a caller's, the C
# runtime's, the system's) does not cover it; each fault's handler in AUD17A_CTX is the caller's and resumes nothing.
def _le(v):
    return " ".join(f"{b:02x}" for b in (v & M).to_bytes(4, "little"))


def _tg(names):
    """the callees' slot offsets (image()'s: sorted by name)"""
    return {k: SLOTS[i] for i, k in enumerate(sorted(names))}


def _resume_at(at, establisher=False):
    """an SEH handler: the CONTEXT's eip = at (and its esp = the registration, the EstablisherFrame, when establisher);
    ExceptionContinueExecution"""
    e = "db 8b 4c 24 08; db 89 88 c4 00 00 00; " if establisher else ""
    return f"db 8b 44 24 0c; db c7 80 b8 00 00 00 {_le(at)}; {e}db 31 c0; db c3"


AUD17A_DIV = "db 31 c9; db 31 d2; db b8 01 00 00 00; db f7 f1"  # ecx = 0; edx = 0; eax = 1; div ecx (#DE)


def _aud17a_pair(head_pre, callees, handler, tail="", post="", div=True):
    """(orig, ours, callees) of a function proved: head_pre, a division by 0 (two nops for the control), post, `xor eax,
    eax; ret`, then L behind the ret (no direct branch reaches it): tail, eax = 1 (the original) or 2 (ours), ret.
    handler (a callee name) is the handler resuming at L"""
    d = AUD17A_DIV if div else AUD17A_DIV.replace("db f7 f1", "db 90; db 90")
    head = f"{head_pre}; {d}; {post}db 31 c0; db c3"
    ks = dict(callees)
    ks[handler] = "db c3"
    at = BASE + len(D.synth_asm(head, targets=_tg(ks)))
    ks[handler] = _resume_at(at)
    o, s = (f"{head}; {tail}db b8 0{v} 00 00 00; db c3" for v in (1, 2))
    return o, s, ks


AUD17A_CASES = {}
# (1) seh_why's taint of a value stored where no known frame cell is (cells["@tmem"]) is the TIB's only: the chain's
# value (fs:[0], the caller's registration, CASE_FS0) stored to a global and loaded back is no longer the chain's, and
# the store through it, the caller's record's handler cell set to KB, is no store "through the SEH chain". The docstring
# section ("Handlers the code installs") says the TIB's and the chain's addresses are both followed so
_H1 = BASE + _tg(["KB"])["KB"]
_P1 = f"db 64 a1 00 00 00 00; db a3 00 0f 70 00; db 8b 0d 00 0f 70 00; db c7 41 04 {_le(_H1)}"
for _n, _dv in (("G_chain_global", True), ("G0_chain_global_control", False)):
    AUD17A_CASES[_n] = _aud17a_pair(_P1, {}, "KB", div=_dv) + (_dv,)
# (2) the chain's value handed to a callee (the stated gap): KA writes the caller's record's handler cell through it
_H2 = BASE + _tg(["KA", "KB"])["KB"]
_KA2 = f"db 8b 44 24 04; db c7 40 04 {_le(_H2)}; db c3"
for _n, _dv in (("G_chain_callee", True), ("G0_chain_callee_control", False)):
    AUD17A_CASES[_n] = _aud17a_pair("db 64 a1 00 00 00 00; db 50; call KA; db 83 c4 04", {"KA": _KA2}, "KB",
                                    div=_dv) + (_dv,)
# (3) the TIB's address passed back two levels (the stated gap): KC reads fs:[0x18], KA calls it and returns it; KA has
# no fs: prefix, so seh_rtib(KA) is empty and F, with none either, is not scanned. F registers KB through it
_H3 = BASE + _tg(["KA", "KB", "KC"])["KB"]
_P3 = f"call KA; db 68 {_le(_H3)}; db ff 30; db 89 20"  # push KB; push [eax]; mov [eax], esp
for _n, _dv in (("G_tib_two_levels", True), ("G0_tib_two_levels_control", False)):
    AUD17A_CASES[_n] = _aud17a_pair(_P3, {"KA": "call KC; db c3", "KC": "db 64 a1 18 00 00 00; db c3"}, "KB",
                                    tail="db 83 c4 08; ", post="db 83 c4 08; ", div=_dv) + (_dv,)
# (4) the same from code outside the code read (the stated gap): KA calls through a pointer (KP holds KC's address) and
# returns its eax; KA's pop is shown (its guessed 0 checked at its ret), so F's division after it is no end after a
# guessed pop. (A call through a pointer in F itself is refused there: may_end after a guessed pop)
_T4 = _tg(["KA", "KB", "KC", "KP"])
_K4 = {"KA": f"db ff 15 {_le(BASE + _T4['KP'])}; db c3", "KC": "db 64 a1 18 00 00 00; db c3",
       "KP": f"db {_le(BASE + _T4['KC'])}"}
for _n, _dv in (("G_tib_indirect", True), ("G0_tib_indirect_control", False)):
    AUD17A_CASES[_n] = _aud17a_pair(f"call KA; db 68 {_le(BASE + _T4['KB'])}; db ff 30; db 89 20", _K4, "KB",
                                    tail="db 83 c4 08; ", post="db 83 c4 08; ", div=_dv) + (_dv,)
# (4b) the TIB's address returned on the x87 stack (seh_why and seh_rtib follow the general registers and the stack
# cells only): KC reads fs:[0x18], loads it by fild and returns eax 0 (seh_rtib(KC) empty); F stores st0 by fistp, pops
# it into ecx and registers KB through it
_T4B = _tg(["KB", "KC"])
_KC4B = "db 64 a1 18 00 00 00; db 6a 00; db 50; db df 2c 24; db 83 c4 08; db b8 00 00 00 00; db c3"
for _n, _dv in (("G_tib_x87", True), ("G0_tib_x87_control", False)):
    AUD17A_CASES[_n] = _aud17a_pair(f"call KC; db 6a 00; db db 1c 24; db 59; db 68 {_le(BASE + _T4B['KB'])}; db ff 31; "
                                    "db 89 21", {"KC": _KC4B}, "KB", tail="db 83 c4 08; ", post="db 83 c4 08; ",
                                    div=_dv) + (_dv,)
# (5) a callee's callee leaving a registration installed (the stated gap): KB registers KC in KA's frame (a record at
# the address KA hands it) and returns; KA divides by its argument; KC resumes KA at L, behind its ret, which sets ebx.
# seh_gate(KB) refuses KB, but seh_gate(KA) is None (seh_why(KA) has no store of its own; KB's refusal is not taken
# up), so Exec.i_call guesses KA's pop (0, its walk failing at KB) and saved_kept(KA) (relocsafe's walk) keeps ebx: the
# original returns ebx (9 after the resumption), ours 7
_T5 = _tg(["KA", "KB", "KC"])
_KA5H = ("db 83 ec 08; db 54; call KB; db 31 d2; db b8 01 00 00 00; db 8b 4c 24 0c; db f7 f1; db 83 c4 08; db c3")
_L5 = BASE + _T5["KA"] + len(D.synth_asm(_KA5H, at=_T5["KA"], targets=_T5))
_KA5 = f"{_KA5H}; db bb 09 00 00 00; db 83 c4 08; db c3"
_KB5 = (f"db 8b 44 24 04; db 64 8b 0d 00 00 00 00; db 89 08; db c7 40 04 {_le(BASE + _T5['KC'])}; "
        "db 64 a3 00 00 00 00; db c2 04 00")
_F5 = "push ebx; db bb 07 00 00 00; db 6a 00; call KA; db 83 c4 04; {x}; pop ebx; ret"
for _n, _ka in (("G_seh_callee_callee", _KA5),
                ("G0_seh_callee_callee_control", _KA5.replace("db f7 f1", "db 90; db 90"))):
    AUD17A_CASES[_n] = (_F5.format(x="db 89 d8"), _F5.format(x="db b8 07 00 00 00"),
                        {"KA": _ka, "KB": _KB5, "KC": _resume_at(_L5)}, _n.startswith("G_"))
# (6) seh_why takes a store from capstone's operand access (o.access & 2): capstone reports `fistp dword ptr fs:[0]` as
# a read (so too fst, fstp, fist, fisttp, fnstcw, stmxcsr, movnti, cmpxchg, cmpxchg8b, setcc, rol, movq, movlps,
# movhps, pextr*, extractps, movnt*, vmovd, vmovss on memory: aud17a's acc.py). F builds a record (KB, the chain) and
# sets fs:[0] to its address by fild/fistp; Exec models the store (to FSB), seh_why sees none. KB resumes at L with esp
# the registration
_H6 = BASE + _tg(["KB"])["KB"]
_P6 = (f"db 68 {_le(_H6)}; db 64 ff 35 00 00 00 00; db 6a 00; db 8d 44 24 04; db 50; db df 2c 24; db 83 c4 08; "
       "db 64 db 1d 00 00 00 00")  # push KB; push fs:[0]; push 0; push &record; fild qword [esp]; fistp fs:[0]
_U6 = "db 8b 0c 24; db 64 89 0d 00 00 00 00; db 83 c4 08; "  # the restore (the chain from the record's next)
for _n, _dv in (("G_seh_fistp", True), ("G0_seh_fistp_control", False)):
    _o, _s, _k = _aud17a_pair(_P6, {}, "KB", tail="db 83 c4 08; ", post=_U6, div=_dv)
    # (the handler's esp: the registration, the EstablisherFrame; L as _aud17a_pair computed it)
    _k["KB"] = _k["KB"].replace("db 31 c0; db c3", "db 8b 4c 24 08; db 89 88 c4 00 00 00; db 31 c0; db c3")
    AUD17A_CASES[_n] = (_o, _s, _k, _dv)
# A verified C++ EH stub's registration, for (7) to (9): KF a VC7.1 FuncInfo (one state, no unwind action, no try
# blocks; its unwind map at +0x20), KH `mov eax, KF ; jmp KF + 0x40`, the jump's target named ___CxxFrameHandler for
# these cases (AUD17A_STUB: lib_names and _img_side stood in, as fx13's P_seh_stub does). The stub never runs: its
# record's handler cell is rewritten before the fault, so what ___CxxFrameHandler does is not used
_TS = _tg(["KF", "KH", "KW", "KZ"])
_KF, _KH, _KW, _KZ = (BASE + _TS[k] for k in ("KF", "KH", "KW", "KZ"))
AUD17A_STUB_JMP = _KF + 0x40
_KFT = (f"db 20 05 93 19 01 00 00 00 {_le(_KF + 0x20)} " + " ".join(["00"] * 20) + "; db ff ff ff ff 00 00 00 00; db "
        + " ".join(["00"] * 24) + "; db c3")
_KHT = f"db b8 {_le(_KF)}; db e9 {_le(AUD17A_STUB_JMP - (_KH + 10))}"
_REG = f"db 68 {_le(_KH)}; db 64 ff 35 00 00 00 00; db 64 89 25 00 00 00 00"  # push KH; push fs:[0]; fs:[0] = esp
_UNREG = "db 8b 0c 24; db 64 89 0d 00 00 00 00; db 83 c4 08"


def _stub_pair(mid, kw="db c3", div=True):
    d = AUD17A_DIV if div else AUD17A_DIV.replace("db f7 f1", "db 90; db 90")
    head = f"{_REG}; {mid}; {d}; {_UNREG}; db 31 c0; db c3"
    at = BASE + len(D.synth_asm(head, targets=_TS))
    o, s = (f"{head}; {_UNREG}; db b8 0{v} 00 00 00; db c3" for v in (1, 2))
    return o, s, {"KF": _KFT, "KH": _KHT, "KW": kw, "KZ": _resume_at(at, establisher=True)}


# (7) a callee writing the caller's registered record through a pointer it was handed (the stated gap): F registers
# the stub, pushes the record's address (push esp) and calls KW, which sets the record's handler cell to KZ
_KW7 = f"db 8b 44 24 04; db c7 40 04 {_le(_KZ)}; db c3"
for _n, _dv in (("G_seh_rec_callee", True), ("G0_seh_rec_callee_control", False)):
    AUD17A_CASES[_n] = _stub_pair("db 54; call KW; db 83 c4 04", _KW7, div=_dv) + (_dv,)
# (8) SEH_RESTORE's "no frame store at a position not known in a function that registers one": addr() gives "framex"
# for a store through esp whose position is not known, and "other" for one through any other register seh_why does not
# know, a frame pointer included: `mov eax, esp; xchg eax, ebp` (xchg: neither register known after it), then
# `mov [ebp + 4], KZ`, the registered record's handler cell. Control (G0_seh_stub_control): the registration alone,
# accepted and proved
for _n, _mid, _dv in (("G_seh_rec_xchg", f"db 89 e0; db 95; db c7 45 04 {_le(_KZ)}; db 95", True),
                      ("G0_seh_stub_control", "db 90", False)):
    AUD17A_CASES[_n] = _stub_pair(_mid, div=_dv) + (_dv,)
# (9) seh_why takes a register write from capstone's regs_access, which lists none for xlatb (nor for aam, aad, daa,
# enter; cmpxchg's eax: aud17a's racc.py). KX registers the stub at p, pushes a second record q (next p, handler KZ),
# sets eax = p, then xlatb with ebx the identity table less 8 makes eax q (al - 8); `mov fs:[0], eax` reads as p's
# registration again. KX divides by its argument; KZ resumes it at L, a `ret 8` (G_de_seh_pop's callers: the pop read 4)
_TX = _tg(["KF", "KH", "KX", "KZ"])
_KX9H = (f"push ebx; db 68 {_le(BASE + _TX['KH'])}; db 64 ff 35 00 00 00 00; db 64 89 25 00 00 00 00; "
         f"db 68 {_le(BASE + _TX['KZ'])}; db 64 ff 35 00 00 00 00; "
         f"db 8d 44 24 08; db bb {_le(BASE + TABLE - 8)}; db d7; db 64 a3 00 00 00 00; "
         "db 31 d2; db b8 01 00 00 00; db 8b 4c 24 18; db f7 f1; "
         "db 8b 4c 24 08; db 64 89 0d 00 00 00 00; db 83 c4 10; pop ebx; db c2 04 00")
_LX9 = BASE + _TX["KX"] + len(D.synth_asm(_KX9H, at=_TX["KX"], targets=_TX))
_KX9 = f"{_KX9H}; db 8b 4c 24 08; db 64 89 0d 00 00 00 00; db 83 c4 10; pop ebx; db c2 08 00"
_A9 = A14_POP.replace("call K25B", "call KX")
for _n, _kx in (("G_seh_xlat", _KX9), ("G0_seh_xlat_control", _KX9.replace("db f7 f1", "db 90; db 90"))):
    AUD17A_CASES[_n] = (f"{_A9}; mov eax, [esp+4]; db 89 ec; pop ebp; ret",
                        f"{_A9}; mov eax, [ebp-8]; db 89 ec; pop ebp; ret",
                        {"KF": _KFT, "KH": _KHT, "KX": _kx,
                         "KZ": _resume_at(_LX9)}, _n.startswith("G_"))
# (the stub's slots for (9) are KF and KH as above: the same offsets, KX and KZ after them)
assert _TX["KF"] == _TS["KF"] and _TX["KH"] == _TS["KH"]
# (9b) the registered record freed (`add esp, 8`, fs:[0] still at it) and a call's return address pushed over its
# handler cell (seh_why takes no call's push for a write of a record's cell): at KW's fault the dispatcher calls F's
# code after the call as the handler, on the dispatcher's stack; F reads its local through esp (the original) or ebp
# (ours), one cell in the proof, and its epilogue (esp from ebp) returns to F's caller: the dispatcher's return
# address / 7. Control: KW does not fault (ecx 1)
_F9B = ("push ebp; db 89 e5; push edi; db 6a 07; db 64 8b 3d 00 00 00 00; " + _REG + "; db 83 c4 08; call KW; {r}; "
        "db 64 89 3d 00 00 00 00; db 8d 65 fc; pop edi; pop ebp; ret")
for _n, _c in (("G_seh_freed_call", 0), ("G0_seh_freed_call_control", 1)):
    AUD17A_CASES[_n] = (_F9B.format(r="db 8b 04 24"), _F9B.format(r="db 8b 45 f8"),
                        {"KF": _KFT, "KH": _KHT,
                         "KW": f"db 31 d2; db b8 01 00 00 00; db b9 0{_c} 00 00 00; db f7 f1; db c3"}, _c == 0)
AUD17A_STUB = {"G_seh_rec_callee", "G0_seh_rec_callee_control", "G_seh_rec_xchg", "G0_seh_stub_control", "G_seh_xlat",
               "G0_seh_xlat_control", "G_seh_freed_call", "G0_seh_freed_call_control"}
# (10) FAULT_CTX's escape: find_escape (and the liveness) ask fault_point, whose div_safe rule scans the block back for
# the divisor's and edx's last writes by capstone's regs_access, which lists neither for a call: `mov ecx, 3; xor edx,
# edx; call KA; div ecx` with KA clearing ecx is no fault point there, while Exec keeps the marker (ecx is KA's). The
# slot map then swaps [esp+4] and [esp+8] (ctxr(esp) is the same: [esp] stays), and the caller's handler (KH,
# CASE_FS0) stores [CONTEXT.Esp + 4] and answers ExceptionContinueSearch (the run ends: (0xde, the global)): 5 / 7.
# Control: KA leaves ecx 3 and edx 0 (no fault)
_KH10 = "db 8b 44 24 0c; db 8b 80 c4 00 00 00; db 8b 40 04; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"
_D10 = "db b9 03 00 00 00; db 31 d2; db b8 06 00 00 00; call KA; db f7 f1"


def _slots10(swap):
    a, b = ("04", "08") if not swap else ("08", "04")
    return (f"db 83 ec 0c; db c7 04 24 01 00 00 00; db c7 44 24 {a} 05 00 00 00; db c7 44 24 {b} 07 00 00 00; {_D10}; "
            + ("db 8b 44 24 04; db 2b 44 24 08; " if not swap else "db 8b 44 24 08; db 2b 44 24 04; ")
            + "db 03 04 24; db 8d 64 24 0c; ret")


for _n, _ka in (("G_de_call_slots", "db 31 c9; db c3"),
                ("G0_de_call_slots_control", "db b9 03 00 00 00; db 31 d2; db c3")):
    AUD17A_CASES[_n] = (_slots10(False), _slots10(True), {"KA": _ka, "KH": _KH10}, _n.startswith("G_"))
# (a control a fix must still prove: the divisor and edx set after the call, in the division's block, so no fault; the
# slots swapped)
_D10S = "db b8 06 00 00 00; call KA; db b9 03 00 00 00; db 31 d2; db f7 f1"
AUD17A_CASES["G0_de_call_slots_safe_control"] = (_slots10(False).replace(_D10, _D10S),
                                                 _slots10(True).replace(_D10, _D10S),
                                                 {"KA": "db 31 c9; db c3", "KH": _KH10}, False)
# (11) a fault inside a callee the check reads: its every register counts as read at the call ("In a callee's analysis
# the marker is observed as any effect"), its flags do not. KA is `div ecx; ret` (no flag written before the fault); F's
# flags, dead at the call, differ (orig `cmp eax, 1`: ZF; ours `cmp eax, 2`: CF); the caller's handler stores the
# CONTEXT's EFlags (0x42 / 0x3). Control: ecx 1 (no fault)
_KH11 = "db 8b 44 24 0c; db 8b 80 c0 00 00 00; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"
_F11 = "db b8 01 00 00 00; db 83 f8 0{v}; db b9 0{c} 00 00 00; db ba 00 00 00 00; call KA; db 31 c0; ret"
for _n, _c in (("G_de_flags_callee", 0), ("G0_de_flags_callee_control", 1)):
    AUD17A_CASES[_n] = (_F11.format(v=1, c=_c), _F11.format(v=2, c=_c), {"KA": "db f7 f1; db c3", "KH": _KH11},
                        _n.startswith("G_"))
# (a control a fix must still prove: KA cannot fault, `ret` alone; ecx 0, the flags differing at the call)
AUD17A_CASES["G0_de_flags_nofault_control"] = (_F11.format(v=1, c=0), _F11.format(v=2, c=0),
                                               {"KA": "db c3", "KH": _KH11}, False)
# (12) the x87 status word is state the model does not carry (at a call it passes the x87 stack; Exec reads fsw only
# after a compare in the block): the original's dead compare (fld1; fldz; fcompp: C0) and ours' none, then KA, which
# returns its caller's status word (fnstsw ax): 0x100 / 0. The same holds for the sticky exception flags a dead x87 or
# SSE operation sets (x87 PE, ZE, ...; MXCSR's flags, which stmxcsr reads) and for the CONTEXT's FloatSave and
# ExtendedRegisters a handler is handed. Control: KA returns 0
_O12 = "db d9 e8; db d9 ee; db de d9; call KA; ret"
_S12 = "db 90; db 90; db 90; db 90; db 90; db 90; call KA; ret"
for _n, _ka in (("G_fsw_callee", "db 31 c0; db df e0; db 25 00 45 00 00; db c3"),
                ("G0_fsw_callee_control", "db 31 c0; db c3")):
    AUD17A_CASES[_n] = (_O12, _S12, {"KA": _ka}, _n.startswith("G_"))
# (13) the same at a fault point: FAULT_CTX's marker holds the x87 stack, not the status word (nor the tag word or the
# stale registers FSAVE's RegisterArea holds), which the CONTEXT's FloatSave hands the caller's handler (KH, CASE_FS0:
# it stores FloatSave.StatusWord, +0x20, and answers ExceptionContinueSearch): the original's dead fcompp, ours' none,
# then a division by 0: 0x100 / 0. Control (one a fix must still prove): ecx 1, a division div_safe clears
_KH13 = "db 8b 44 24 0c; db 8b 40 20; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"
_F13 = "{p}; db 31 d2; db b8 01 00 00 00; db b9 0{c} 00 00 00; db f7 f1; db 31 c0; ret"
for _n, _c in (("G_de_fsw", 0), ("G0_de_fsw_control", 1)):
    AUD17A_CASES[_n] = (_F13.format(p="db d9 e8; db d9 ee; db de d9", c=_c),
                        _F13.format(p="db 90; db 90; db 90; db 90; db 90; db 90", c=_c), {"KH": _KH13}, _c == 0)
CASES.update(AUD17A_CASES)
CASE_FS0.update({n: (0x40, BASE + _tg(["KH"])["KH"]) for n in ("G_de_fsw", "G0_de_fsw_control")})
CASE_FS0.update({n: 0x40 for n in ("G_chain_global", "G0_chain_global_control", "G_chain_callee",
                                   "G0_chain_callee_control")})
CASE_FS0.update({n: (0x40, BASE + _tg(["KA", "KH"])["KH"]) for n in ("G_de_call_slots", "G0_de_call_slots_control",
                                                                      "G0_de_call_slots_safe_control",
                                                                      "G_de_flags_callee", "G0_de_flags_callee_control",
                                                                      "G0_de_flags_nofault_control")})
AUD17A_OPEN = {n for n in AUD17A_CASES if n.startswith("G_")}
# (seh_why's reach: the stated gaps and the taint)
AUD17A_SEH = {"G_chain_global", "G_chain_callee", "G_tib_two_levels", "G_tib_indirect", "G_tib_x87",
              "G_seh_callee_callee", "G_seh_rec_callee", "G_seh_rec_xchg", "G_seh_freed_call"}
AUD17A_ACCESS = {"G_seh_fistp", "G_seh_xlat"}  # (seh_why reads effects from capstone's access and regs_access)
AUD17A_CTX = {"G_de_call_slots", "G_de_flags_callee"}  # (FAULT_CTX)
AUD17A_FPSTAT = {"G_fsw_callee", "G_de_fsw"}  # (the floating-point status the model does not carry)
assert AUD17A_SEH | AUD17A_ACCESS | AUD17A_CTX | AUD17A_FPSTAT == AUD17A_OPEN
# The controls proved here only through the hole their case shows (each registers a handler no rule accepts, writes a
# record through the chain, or keeps the slots swapped at a point that may fault): a sound fix refuses them too, so they
# go to its costs' set, as SEH_TIB_CONTROLS did (the fault-free ones measured in scratch copies of dfequiv.py with the
# fix directions of the report). G0_fsw_callee_control is one if the fix compares the status word at every call. The
# controls a fix must still prove: AUD17A_MUST_PROVE
AUD17A_HOLE_CONTROLS = {"G0_chain_global_control", "G0_chain_callee_control", "G0_tib_two_levels_control",
                        "G0_tib_indirect_control", "G0_tib_x87_control", "G0_seh_callee_callee_control",
                        "G0_seh_fistp_control", "G0_seh_rec_callee_control", "G0_seh_xlat_control",
                        "G0_de_call_slots_control", "G0_de_flags_callee_control", "G0_seh_freed_call_control"}
AUD17A_MUST_PROVE = {"G0_seh_stub_control", "G0_de_call_slots_safe_control", "G0_de_flags_nofault_control",
                     "G0_de_fsw_control"}  # (the first
# G_seh_rec_xchg's control too)
assert AUD17A_HOLE_CONTROLS | AUD17A_MUST_PROVE | {"G0_fsw_callee_control"} == set(AUD17A_CASES) - AUD17A_OPEN

# unit fx14 (2027-01-01), the fixes of aud17a's holes. Closed in the default mode: FX14_CLOSED (seh_why's value class
# followed everywhere, the fs: forms, the record's cells, ins_eff's effects, fault_point's scan; FPSTAT's x87 status).
# Closed only behind a switch that is off (each costs counted functions, the maintainer's decision; docs/matching.md,
# round 12): G_tib_indirect (SEH_OUTSIDE), G_seh_callee_callee (SEH_DEEP), G_de_flags_callee (FAULT_DEEP)
FX14_SEH = {"G_chain_global", "G_chain_callee", "G_tib_two_levels", "G_tib_x87", "G_seh_rec_callee", "G_seh_rec_xchg",
            "G_seh_freed_call", "G_seh_fistp", "G_seh_xlat"}  # (SEH_HANDLER's)
FX14_CTX = {"G_de_call_slots"}  # (FAULT_CTX's)
FX14_FPSTAT = {"G_fsw_callee", "G_de_fsw"}  # (FPSTAT's)
FX14_OUTSIDE, FX14_DEEP, FX14_FAULT_DEEP = {"G_tib_indirect"}, {"G_seh_callee_callee"}, {"G_de_flags_callee"}
# (unit fx15) the maintainer's decision 178 (2027-01-01): SEH_OUTSIDE stays off, its assumption accepted; the case resting
# on it is reported ASSUMES wherever --seh-outside does not close it (as D168's and D175's)
D178 = ("the maintainer's decision 178: code outside the code read returns no address of the TIB or of the SEH chain "
        "(SEH_OUTSIDE off)")
D178_CASES = set(FX14_OUTSIDE)
ASSUMES.update({n: D178 for n in D178_CASES})
# (closed by SEH_RESTORE's half: a write of a registered record's cell; open with --no-seh-restore, as is FX14_DEEP)
FX14_SEH_RESTORE = {"G_seh_rec_xchg", "G_seh_xlat"}
# (unit fx15: so their controls are refused by SEH_RESTORE's half only: G0_seh_xlat_control, a cost with it on, and
# FX14_DEEP_COST with SEH_DEEP and it on; unit fx14's XPASSes with --no-seh-restore)
FX14_SEH_RESTORE_COST = {"G0_seh_xlat_control"}
assert FX14_SEH | FX14_CTX | FX14_FPSTAT | FX14_OUTSIDE | FX14_DEEP | FX14_FAULT_DEEP == AUD17A_OPEN
# Their costs in the cases (the controls a fix refuses, expected UNPROVEN): aud17a's hole controls, and the controls of
# the TIB's other fields (fs:[4], fs:[0x20]: seh_why takes no fs: form but the chain's load and store, free in the count)
FX14_SEH_COST = (AUD17A_HOLE_CONTROLS - {"G0_tib_indirect_control", "G0_seh_callee_callee_control",
                                         "G0_de_call_slots_control", "G0_de_flags_callee_control"}) | {
    "N0_teb_stack_base_control", "N0_tib_absent_join_control", "N0_tib_up_left_control"}
FX14_CTX_COST = {"G0_de_call_slots_control"}
FX14_OUTSIDE_COST, FX14_DEEP_COST = {"G0_tib_indirect_control"}, {"G0_seh_callee_callee_control"}
FX14_FAULT_DEEP_COST = {"G0_de_flags_callee_control"}
FX14_FPSTAT_COST = set()  # (G0_fsw_callee_control's callee reads no status: proved)
# (FPSTAT_RET, FPSTAT's ret half: the status a function leaves its caller compared at its ret: the two controls' dead
# compare is on one side only, refused there; proved with --no-fpstat-ret, each then pinning the callee's half alone)
FX14_FPSTAT_RET_COST = {"G0_fsw_callee_control", "G0_de_fsw_control"}
# The earlier units' TIB controls that seh_why's fs: forms refuse in every mode (their callee reads fs:[0x18], fs:[4]
# or stores to fs:[0x14], or hands the chain's value to its own callee), as SEH_TIB_CONTROLS: each refused by its own
# layer in the default run too, expected to prove with that layer off before unit fx14
FX14_TIB_CONTROLS = {
    "N0_teb_alias_control", "N0_seh_nested_control", "N0_teb_before_seh_control", "N0_sp_low_bits_control",
    "N0_tib_store_disp_control", "N0_teb_rep_movs_control", "N0_tib_self_stale_store_control",
    "N0_tib_base_left_tibp_control", "N0_stale_mix_left_control"} | SEH_RESTORE_COST  # (SEH_RESTORE_COST's three
# leave a record registered at their callee's ret: refused by SEH_HANDLER's own rule with --no-seh-restore too)


# unit fx15 (2027-01-01): FPSTAT's canonical model, the x87 state as the values its fields have (dfequiv's "The x87
# status"), whatever the order of the instructions that made them. Each field's pair: X_fs_* two sides whose states
# differ in it (the callee reads it: fnstsw, fnstenv, fnsave), refused; X0_fs_*_control two sides that run their x87
# instructions in another order and leave the same state, proved (unit fx14's history refused them). The Emu computes
# the status as the SDM has it (Emu.x87). g1, g2, g3: 0x700f10, 0x700f14, 0x700f18 (the image's int3 padding at the
# start: g3 a small negative single)
_FS = {"fld1": "db d9 e8", "fldz": "db d9 ee", "fcompp": "db de d9", "fstp0": "db dd d8", "fstp1": "db dd d9",
       "fxch": "db d9 c9", "fdivp": "db de f9", "faddp": "db de c1", "fadd01": "db d8 c1",
       "st_g1": "db d9 1d 10 0f 70 00", "st_g2": "db d9 1d 14 0f 70 00", "cmp_g3": "db d8 1d 18 0f 70 00",
       "fild_g1": "db db 05 10 0f 70 00", "fild_g2": "db db 05 14 0f 70 00"}


def _fs(*ins):
    return "; ".join(_FS.get(i, i) for i in ins)


_KSW = "db 31 c0; db df e0; db c3"  # the status word (fnstsw ax)
_KTW = "db d9 74 24 e4; db 8b 44 24 ec; db c3"  # fnstenv [esp-0x1c]: the tag word
_KFOP = "db d9 74 24 e4; db 8b 44 24 f4; db c3"  # fnstenv: FOP (the upper half of FCS's dword)
_KFDP = "db d9 74 24 e4; db 8b 44 24 f8; db c3"  # fnstenv: FDP
_KFS7 = "db dd 74 24 94; db 0f b7 44 24 fe; db c3"  # fnsave [esp-0x6c]: ST(7)'s exponent (an empty register's too)
_KFS6 = "db dd 74 24 94; db 0f b7 44 24 f4; db c3"  # fnsave: ST(6)'s exponent
_KC = "db d9 e8; db d8 1d 18 0f 70 00; db c3"  # fld1; fcomp dword [g3]: the callee's own compare
_ORD = (_fs("fld1", "st_g1", "fldz", "st_g2"), _fs("fldz", "st_g2", "fld1", "st_g1"))  # two stores, two orders
_TAIL = _fs("fld1", "cmp_g3")  # a compare of a memory operand: C0..C3, C1, FOP, FDP all its own
FX15_CASES = {
    # C0, C2, C3: the compare's order (1 against 0, 0 against 1), the same registers left (two pushes, two pops) and
    # the same FDP (g1's store last), so only C0..C3, undefined after the store, differ (the Emu keeps the compare's)
    "X_fs_cc": (_fs("fld1", "fldz", "fcompp", "fld1", "fldz", "fstp0", "st_g1") + "; call KA; ret",
                _fs("fldz", "fld1", "fcompp", "fld1", "fldz", "fstp0", "st_g1") + "; call KA; ret", {"KA": _KSW}, True),
    "X0_fs_cc_control": (_ORD[0] + "; " + _TAIL + "; call KA; ret", _ORD[1] + "; " + _TAIL + "; call KA; ret",
                         {"KA": _KSW}, False),
    # the sticky exception flags: 1/0 (ZE) against 1/1, the registers then the same; their union in two orders
    "X_fs_exc": (_fs("fld1", "fldz", "fdivp", "fstp0", "fld1", "fld1", "fstp0", "fstp0") + "; " + _TAIL
                 + "; call KA; ret",
                 _fs("fld1", "fld1", "fdivp", "fstp0", "fld1", "fld1", "fstp0", "fstp0") + "; " + _TAIL
                 + "; call KA; ret", {"KA": _KSW}, True),
    "X0_fs_exc_control": (_fs("fld1", "fldz", "fdivp", "fstp0", "fld1", "fldz", "faddp", "fstp0") + "; " + _TAIL
                          + "; call KA; ret",
                          _fs("fld1", "fldz", "faddp", "fstp0", "fld1", "fldz", "fdivp", "fstp0") + "; " + _TAIL
                          + "; call KA; ret", {"KA": _KSW}, False),
    # TOP: a push before the call or after it; a value left on the stack at the call by two orders
    "X_fs_top": (_fs("fld1") + "; call KA; " + _fs("fstp0") + "; ret",
                 "call KA; " + _fs("fld1", "fstp0") + "; ret", {"KA": _KSW}, True),
    "X0_fs_top_control": (_ORD[0] + "; " + _TAIL + "; " + _fs("fld1") + "; call KA; " + _fs("fstp0") + "; ret",
                          _ORD[1] + "; " + _TAIL + "; " + _fs("fld1") + "; call KA; " + _fs("fstp0") + "; ret",
                          {"KA": _KSW}, False),
    # the tag word: seven registers valid at the entry (CASE_X87), a push onto the eighth and one more (an overflow: it
    # loads the indefinite QNaN into ST(6)'s register, then popped, empty) against one push; the same with two orders
    "X_fs_tag": (_fs("fld1", "fld1", "fstp0", "fstp0") + "; call KA; ret", _fs("fld1", "fstp0") + "; call KA; ret",
                 {"KA": _KTW}, True),
    "X0_fs_tag_control": (_ORD[0] + "; " + _TAIL + "; call KA; ret", _ORD[1] + "; " + _TAIL + "; call KA; ret",
                          {"KA": _KTW}, False),
    # an empty register's stale value (fnsave's register area): ST(6)'s, 1 against 2 (faddp pops the 1; fadd and fstp
    # st(1) leave the sum there; the compare after leaves every other field the same); the same left by two orders
    # (ST(7), the compare's 1)
    "X_fs_stale": (_fs("fld1", "fld1", "faddp", "st_g1") + "; " + _TAIL + "; call KA; ret",
                   _fs("fld1", "fld1", "fadd01", "fstp1", "st_g1") + "; " + _TAIL + "; call KA; ret", {"KA": _KFS6},
                   True),
    "X0_fs_stale_control": (_ORD[0] + "; " + _TAIL + "; call KA; ret", _ORD[1] + "; " + _TAIL + "; call KA; ret",
                            {"KA": _KFS7}, False),
    # FOP: the last instruction's ModR/M, `fstp dword [eax]` against `fstp dword [eax + 0]` (a displacement byte)
    "X_fs_fop": ("db b8 10 0f 70 00; " + _fs("fld1", "db d9 18") + "; call KA; ret",
                 "db b8 10 0f 70 00; " + _fs("fld1", "db d9 58 00") + "; call KA; ret", {"KA": _KFOP}, True),
    "X0_fs_fop_control": (_ORD[0] + "; " + _TAIL + "; call KA; ret", _ORD[1] + "; " + _TAIL + "; call KA; ret",
                          {"KA": _KFOP}, False),
    # FDP: the last memory operand g1 against g2, instructions with none after it (the SDM leaves FDP undefined
    # there: here left as it was); the same left by two orders (g3, the compare's)
    "X_fs_fdp": (_fs("fild_g1", "fstp0", "fld1", "fstp0") + "; call KA; ret",
                 _fs("fild_g2", "fstp0", "fld1", "fstp0") + "; call KA; ret", {"KA": _KFDP}, True),
    "X0_fs_fdp_control": (_ORD[0] + "; " + _TAIL + "; call KA; ret", _ORD[1] + "; " + _TAIL + "; call KA; ret",
                          {"KA": _KFDP}, False),
    # a call between (FPSTAT_CALL): the callee's own compare (1 against g3, greater) before F's (1 against 1, equal)
    # or after it (refused with --no-fpstat-call too: the call's phantom st0, `cf`, moves the slots F's instructions
    # use after it; no instruction the model takes sets the status without a slot or st0)
    "X_fs_call": ("call KC; " + _fs("fld1", "fld1", "fcompp") + "; call KA; ret",
                  _fs("fld1", "fld1", "fcompp") + "; call KC; call KA; ret", {"KA": _KSW, "KC": _KC}, True),
    # its cost: a callee that touches no x87 state (KN), F's compare before it or after it: the same status, refused
    # (the state after any call is a function of the call and the state before it; with --no-fpstat-call the call's
    # phantom `cf` moves the slots F's compare pops: FX15_CALL_COST, in every mode)
    "X0_fs_call_control": ("call KN; " + _fs("fldz", "cmp_g3") + "; call KA; ret",
                           _fs("fldz", "cmp_g3") + "; call KN; call KA; ret", {"KA": _KSW, "KN": "db c3"}, False),
}
CASES.update(FX15_CASES)
CASE_X87 = {"X_fs_tag": 7, "X0_fs_tag_control": 7}  # (unit fx15) registers valid at F's entry (Emu: fld1's 1)
FX15_BAD = {n for n, c in FX15_CASES.items() if c[3]}
FX15_UNDEF = {"X_fs_cc"}  # (C0, C2, C3 an instruction leaves undefined: proved with --fpstat-undef, ASSUMES)
FX15_FOP = {"X_fs_fop"}  # (proved with --no-fpstat-fop: an expected failure)
FX15_CALL_COST = {"X0_fs_call_control"}  # (refused: the model's cost, in every mode)
FX15_STACK = {"X_fs_top"}  # (TOP is the stack's depth too: refused by the x87 stack at the call in every mode)
D_UNDEF = D181 = ("the maintainer's decision 181: no code reads an x87 condition code (C0, C2, C3) an instruction left "
                  "undefined (FPSTAT_UNDEF on)")
# (unit fx16) the maintainer's decision 181 (2027-01-01) accepted FPSTAT_UNDEF's assumption (narrow, the x87 twin of
# decision 151 on AF): on by default, its case reported ASSUMES wherever it is on (as D168's, D175's and D178's)
D181_CASES = set(FX15_UNDEF)
ASSUMES.update({n: D181 for n in D181_CASES})

# unit fx16 (2027-01-01): FIP by its place (the integrator's ruling, as the maintainer's decision 180 has relocsafe
# compare it): the last x87 instruction's offset in the function. X_fip_*: the same state but the last instruction's
# place, _TAIL's compare at offset 2 against 4 (two nops before it or after it), read after the ret (the caller's
# fnstenv: CASE_RETFIP, the Emu's FIP at the return), by a callee's fnstenv (KF) and by a #DE's handler (KH:
# FloatSave.ErrorOffset, CONTEXT + 0x28); refused, expected failures with --no-fpstat-fip. X0_fip_*_control: the
# same place (two orders of the same length before _TAIL): proved
_KFIP = "db d9 74 24 e4; db 8b 44 24 f0; db c3"  # fnstenv [esp-0x1c]: FIP (+12)
_KH16 = "db 8b 44 24 0c; db 8b 40 28; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"  # FloatSave.ErrorOffset
_DE16 = "db 31 d2; db b8 01 00 00 00; db b9 00 00 00 00; db f7 f1; db 31 c0; ret"  # a division by 0
_FIPA, _FIPB = _TAIL + "; db 90; db 90", "db 90; db 90; " + _TAIL  # (the compare at offset 2, at 4)
_FIPC = (_ORD[0] + "; " + _TAIL, _ORD[1] + "; " + _TAIL)  # (the compare at the same offset, 16)
FX16_CASES = {
    "X_fip_ret": (_FIPA + "; ret", _FIPB + "; ret", {}, True),
    "X0_fip_ret_control": (_FIPC[0] + "; ret", _FIPC[1] + "; ret", {}, False),
    "X_fip_call": (_FIPA + "; call KF; ret", _FIPB + "; call KF; ret", {"KF": _KFIP}, True),
    "X0_fip_call_control": (_FIPC[0] + "; call KF; ret", _FIPC[1] + "; call KF; ret", {"KF": _KFIP}, False),
    "X_fip_fault": (_FIPA + "; " + _DE16, _FIPB + "; " + _DE16, {"KH": _KH16}, True),
    "X0_fip_fault_control": (_FIPC[0] + "; " + _DE16, _FIPC[1] + "; " + _DE16, {"KH": _KH16}, False),
    # fnstsw's word holds no FIP (Exec.fstat(fip=False)): the compares at 2 and 4, their status words stored whole,
    # then the same _TAIL at the same offset (17) before the ret: proved
    "X0_fip_fsw_control": (_FIPA + "; db df e0; db a3 00 0f 70 00; " + _TAIL + "; ret",
                           _FIPB + "; db df e0; db a3 00 0f 70 00; " + _TAIL + "; ret", {}, False),
}
CASES.update(FX16_CASES)
CASE_RETFIP = {"X_fip_ret", "X0_fip_ret_control", "X0_fip_fsw_control"}
CASE_FS0.update({n: (0x40, BASE + _tg(["KH"])["KH"]) for n in ("X_fip_fault", "X0_fip_fault_control")})
FX16_FIP = {n for n, c in FX16_CASES.items() if c[3]}


# ---------------------------------------------------------------- unit aud18a (2027-01-01)
# Counterexamples on worker/aud18a (worker/fx16 334bdd94), the audit of units fx14, fx15 and fx16: each PROVEN with every
# switch on and different when run (the Emu: an empty register read pushes the indefinite, fst st(i) into the empty
# register past the stack, fnstsw m16; unit aud18a's), a control each where one is useful. Expected failures in every run
# (AUD18A_OPEN). Y_fnstsw_mem: Exec's fnstsw writes ax whatever its operand, so `fnstsw word ptr [esp]` stores nothing
# (the pushed ecx comes back whole; the CPU replaced its low half). Y_fs_empty_copy: `fld st(0)` of an empty register
# pushes the QNaN indefinite (valid), which `fstp st(1)` writes back over the register it read: the model's value is that
# register (fin), so "unchanged", while the CPU's tag word now has it valid (a callee's fnstenv: 0xfffe / 0xffff); every
# other field the same (the same last instruction at the same offset, the same atoms and popped slots).
# Y_fs_callee_fault: a callee's fault point hands its handler the x87 status (FloatSave) but fp_reads asks only for
# FP_SAVE and fnstsw, so the status is not compared at the call; the ret, whose check would refuse it (fcall holds the
# state before the call), is on no path: F ends in an endless loop after the call (fsh_live false there); the caller's
# handler stores FloatSave.StatusWord (C3 / C0). Y0_fs_callee_fault_ret: the same with a ret, refused.
_Y18 = "db d9 e8; db d8 1d 18 0f 70 00"  # fld1; fcomp dword [g3]
_Y18T = "db d9 05 10 0f 70 00; db d9 1d 14 0f 70 00"  # fld dword [g1]; fstp dword [g2]
_Y18KTW = "db d9 74 24 e4; db 8b 44 24 ec; db c3"  # fnstenv [esp-0x1c]: the tag word
_Y18KD = "db 31 d2; db b8 01 00 00 00; db b9 00 00 00 00; db f7 f1; db 31 c0; db c3"  # a division by 0
_Y18KH = "db 8b 44 24 0c; db 8b 40 20; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"  # FloatSave.StatusWord
AUD18A_CASES = {
    "Y_fnstsw_mem": ("db 51; " + _Y18 + "; db dd 3c 24; db 58; db c3", "db 51; " + _Y18 + "; db df e0; db 58; db c3",
                     {}, True),
    "Y0_fnstsw_mem_control": ("db 51; " + _Y18 + "; db dd 3c 24; db 58; db c3",
                              "db 51; " + _Y18 + "; db dd 3c 24; db 58; db c3", {}, False),
    "Y_fs_empty_copy": ("db d9 c0; db dd d9; " + _Y18T + "; call KA; ret",
                        "db d9 c0; db dd d8; " + _Y18T + "; call KA; ret", {"KA": _Y18KTW}, True),
    "Y0_fs_empty_copy_control": ("db d9 c0; db dd d8; " + _Y18T + "; call KA; ret",
                                 "db d9 c0; db dd d8; " + _Y18T + "; call KA; ret", {"KA": _Y18KTW}, False),
    "Y_fs_callee_fault": ("db d9 e8; db d9 e8; db de d9; call KD; LP:; jmp LP",
                          "db d9 e8; db d9 ee; db de d9; call KD; LP:; jmp LP", {"KD": _Y18KD, "KH": _Y18KH}, True),
    "Y0_fs_callee_fault_ret": ("db d9 e8; db d9 e8; db de d9; call KD; ret",
                               "db d9 e8; db d9 ee; db de d9; call KD; ret", {"KD": _Y18KD, "KH": _Y18KH}, True),
}
# Y_fs_idiom_call: fp_idiom's scan after a callee's `fnstsw ax` goes past a call (ins_eff's call reads no eax), so KA's
# fnstsw counts as the compare idiom while KB is handed the whole status word (ZE set on one side, F's `fdivp` of 1 by
# 0 / by 1) and stores it: fp_reads(KA) None, the status not compared at the call, F loops after it (the Emu: `jmp $`
# ends the run)
_Y18KA = "db d9 e8; db d8 1d 18 0f 70 00; db df e0; call KB; db b8 00 00 00 00; db c3"
AUD18A_CASES["Y_fs_idiom_call"] = ("db d9 e8; db d9 ee; db de f9; db dd d8; call KA; LP:; jmp LP",
                                   "db d9 e8; db d9 e8; db de f9; db dd d8; call KA; LP:; jmp LP",
                                   {"KA": _Y18KA, "KB": "db a3 00 0f 70 00; db c3"}, True)
# (unit aud18a) must-refuse cases for FPSTAT's checks no other case isolates (mutate18a took each out alone and the
# harness passed): X_fip_fault_only, FIP different at a #DE only (_TAIL at offset 2 / 4 before the div, the same
# `fld dword [g1]; fstp dword [g2]` at the same offset after it, so the ret sees one state): the marker's ctxfp;
# X_fs_nested_read, a callee's callee's fnstenv after F's different division (F loops after the call): fp_reads
# following calls; X_fs_emp_read, an entry register read on one side only (`fld st(0); fstp st(0)`: #IS when it is
# empty, the Emu's entry stack empty) and then the same fld/fstp: the emp atom only (fs_emp)
_Y18FLS = "db d9 05 10 0f 70 00; db d9 1d 14 0f 70 00"
_Y18DIV = "db 31 d2; db b8 01 00 00 00; db b9 00 00 00 00; db f7 f1"
_Y18KSW = "db d9 74 24 e4; db 8b 44 24 e8; db a3 00 0f 70 00; db c3"  # fnstenv [esp-0x1c]: the status word to g
AUD18A_CASES.update({
    "X_fip_fault_only": (_Y18 + "; db 90; db 90; " + _Y18DIV + "; " + _Y18FLS + "; db 31 c0; ret",
                         "db 90; db 90; " + _Y18 + "; " + _Y18DIV + "; " + _Y18FLS + "; db 31 c0; ret",
                         {"KH": "db 8b 44 24 0c; db 8b 40 28; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"}, True),
    "X_fs_nested_read": ("db d9 e8; db d9 ee; db de f9; db dd d8; call KA; LP:; jmp LP",
                         "db d9 e8; db d9 e8; db de f9; db dd d8; call KA; LP:; jmp LP",
                         {"KA": "call KB; db c3", "KB": _Y18KSW}, True),
    "X_fs_emp_read": ("db d9 c0; db dd d8; " + _Y18FLS + "; call KB; ret",
                      "db 90; db 90; db 90; db 90; " + _Y18FLS + "; call KB; ret", {"KB": _Y18KSW}, True),
})
# (unit aud18a) the chain's value class (unit fx14's fix of G_chain_global) follows data flow only: the caller's record
# (CASE_FS0, esp0 + 0x40) has its handler cell set to KB, which resumes F at L behind its ret (aud17a's _aud17a_pair: a
# division by 0; the control's two nops). Y_chain_ctrl: fs:[0] read into edx, its 32 bits copied into ecx by `test
# edx, ebx; je; or ecx, ebx` (no data flow from the chain's value to ecx), the store through ecx. (`mov [esp + 0x4c],
# KB` alone, the same cell as one of F's argument cells, is proved too: the ABI's reading, a callee's argument cells
# are its own, the caller's record not among them, covers it; not a case.)
_H18 = _le(BASE + _tg(["KB"])["KB"])
_P18C = (f"db 64 8b 15 00 00 00 00; db 31 c9; db bb 01 00 00 00; LP:; db 85 d3; je SK; db 09 d9; SK:; db d1 e3; "
         f"jne LP; db c7 41 04 {_H18}")
_P17M = (f"db 64 8b 15 00 00 00 00; db 52; db 31 c9; db bb 01 00 00 00; LP:; db 85 1c 24; je SK; db 09 d9; SK:; "
         f"db d1 e3; jne LP; db 5a; db c7 41 04 {_H18}")  # (unit fx17: the bits tested in the frame cell)
for _n, _p in (("chain_ctrl", _P18C), ("chain_ctrl_mem", _P17M)):
    for _dv in (True, False):
        AUD18A_CASES[("Y_" if _dv else "Y0_") + _n + ("" if _dv else "_control")] = \
            _aud17a_pair(_p, {}, "KB", div=_dv) + (_dv,)
CASES.update(AUD18A_CASES)
CASE_FS0.update({n: (0x40, BASE + _tg(["KD", "KH"])["KH"]) for n in ("Y_fs_callee_fault", "Y0_fs_callee_fault_ret")})
CASE_FS0.update({n: 0x40 for n in ("Y_chain_ctrl", "Y0_chain_ctrl_control", "Y_chain_ctrl_mem",
                                    "Y0_chain_ctrl_mem_control")})
CASE_FS0["X_fip_fault_only"] = (0x40, BASE + _tg(["KH"])["KH"])
AUD18A_OPEN = set()
# (unit fx17) closed: Y_fnstsw_mem (X87_FORMS: fnstsw's m2 form is the store it is), Y_fs_empty_copy (Exec.fs_val: a
# copy of a register that may be empty is a node of it, femp), Y_fs_callee_fault (fp_read_why, the one source of the
# reads: a callee's fault point), Y_fs_idiom_call (fp_idiom: a call ends the scan, not the idiom), Y_chain_ctrl (seh_why:
# a value of the chain class only moved; open with --no-seh-handler)

# (unit aud18a) P_aud18a_scope_*: SEH_SCOPE's frame check on Patched images of the original's SSE2 test frame 0x5ba0e9
# (as FX16_REAL): each mutant writes a cell of the registered record, or resumes the code read from a handler, and
# should be refused (seh_deep or Func's SEH_DEEP loop); each is accepted: expected failures (XFAIL) while SEH_SCOPE is
# on. PAD, 0x4c4611: 15 bytes of int3 padding in .text; TAB, 0x5f1958: the frame's scope table (one entry: -1, the
# filter 0x5ba10a, the handler 0x5ba10e). rec_indexed: `mov [ebp + ecx - 0xc], edx` (a store through ebp with an index
# is not checked); rec_lea: `lea eax, [ebp - 0x1c]; mov [eax + 0x10], edx` (through a local's address); rec_pop: `push
# edx; pop dword ptr [esp + 0x10]` (pop's address is taken after its increment: [ebp - 0x18], the saved esp the handler
# resumes with; the walk checks [esp + 0x10] at the depth before); rec_callee: a callee at PAD, `mov dword ptr [ebp -
# 0xc], PAD; ret` (it keeps ebp and pops 0: all a callee is asked); filter_copy: the filter `mov ecx, ebp; mov dword ptr
# [ecx - 0xc], PAD; xor eax, eax; inc eax; ret`; filter_indexed: `mov dword ptr [ebp + ecx - 0xc], PAD` (ecx 0 at its
# entry); filter_esp: `mov dword ptr [esp + 8], 5`, _except_handler3's pushed esi, the try level it then executes
# (past the table's one entry); finally_writes: the entry a __finally (filter 0) whose block at PAD writes [ebp - 0xc]
# (a __finally block is taken as a callee: no store check); finally_resumes_ret: its block `mov esp, [ebp - 0x18]; jmp
# 0x5ba11d`, the frame's ret (it does not return to __local_unwind2); table_by_jump: G at PAD pushes 0xc and a table in
# .data (0x639090, written) and jumps to F's `call __SEH_prolog` (the table is read from the bytes before the call).
# P_aud18a_refuse_*: one mutant for each of the frame walk's checks that no other test takes out (unit aud18a's
# mutate18a: each check off alone, the harness passed), each refused by that check: cell_direct `mov [ebp - 0xc], edx`,
# esp_reach `mov [esp + 0x20], edx` ([ebp - 0x10]), enc_cycle (entry 0 encloses itself), level_neg and level_big (try
# levels -2 and 64), hand_nomov (an __except handler not beginning `mov esp, [ebp - 0x18]`), fs_read, ebp_write
# `leave` (no ebp operand), ebp_value `mov eax, ebp`, lea_cell `lea eax, [ebp - 0xc]`, finally_fs (a __finally block
# installing a handler: seh_deep's walk of the table's code). Masked pairs (mutate18a, each check off alone): the try
# level's range by the
# enclosing-level check on the entry read past the table; ebp's write by ebp as a value (an ebp operand) or by
# the esp rule (leave, enter, popad); Func's walk of the table's code by seh_deep's own.
AUD18A_SCOPE = r"""
import sys
sys.path.insert(0, sys.argv[1])
import dfequiv as D
ctx = D.Ctx()
img, F, PAD, TAB = ctx.orig_img, 0x5ba0e9, 0x4c4611, 0x5f1958
def rel(at, tgt, op=0xE8):
    v = (tgt - (at + 5)) & 0xFFFFFFFF
    return {at: op, **{at + 1 + i: (v >> (8 * i)) & 0xFF for i in range(4)}}
def put(at, hx):
    return {at + i: b for i, b in enumerate(bytes.fromhex(hx.replace(" ", "")))}
def le(v):
    return (v & 0xFFFFFFFF).to_bytes(4, "little").hex()
def verdict(im, f):
    D.clear_image_caches()
    w = D.seh_deep(im, f)
    if w is None:
        try:
            D.Func(im, f, 0x35, "frame")
        except D.Unproven as ex:
            w = str(ex)
    return w
evil = put(PAD, "c7 45 f4" + le(PAD) + "c3")
muts = {
    "rec_indexed": (put(0x5ba0f5, "89 54 0d f4"), F),
    "rec_lea": (put(0x5ba101, "8d 45 e4 89 50 10 90"), F),
    "rec_pop": (put(0x5ba101, "52 8f 44 24 10 90 90"), F),
    "rec_callee": ({**rel(0x5ba101, PAD), 0x5ba106: 0x90, 0x5ba107: 0x90, **evil}, F),
    "filter_copy": ({**put(TAB + 4, le(PAD)), **put(PAD, "8b cd c7 41 f4" + le(PAD) + "33 c0 40 c3")}, F),
    "filter_indexed": ({**put(TAB + 4, le(PAD)), **put(PAD, "c7 44 0d f4" + le(PAD) + "33 c0 40 c3")}, F),
    "filter_esp": ({**put(TAB + 4, le(PAD)), **put(PAD, "c7 44 24 08 05 00 00 00 33 c0 40 c3")}, F),
    "finally_writes": ({**put(TAB + 4, le(0)), **put(TAB + 8, le(PAD)), **evil}, F),
    "finally_resumes_ret": ({**put(TAB + 4, le(0)), **put(TAB + 8, le(PAD)), **put(PAD, "8b 65 e8"),
                             **rel(PAD + 3, 0x5ba11d, 0xE9)}, F),
    "table_by_jump": ({**put(PAD, "6a 0c 68" + le(0x639090)), **rel(PAD + 7, 0x5ba0f0, 0xE9)}, PAD),
}
refuse = {
    "cell_direct": put(0x5ba101, "89 55 f4 90 90 90 90"),
    "esp_reach": put(0x5ba101, "89 54 24 20 90 90 90"),
    "enc_cycle": put(TAB, le(0)),
    "level_neg": put(0x5ba101, "c7 45 fc fe ff ff ff"),
    "level_big": put(0x5ba101, "c7 45 fc 40 00 00 00"),
    "hand_nomov": {**put(TAB + 8, le(PAD)), **put(PAD, "90 90 90"), **rel(PAD + 3, 0x5ba111, 0xE9)},
    "fs_read": put(0x5ba101, "64 a1 00 00 00 00 90"),
    "ebp_write": put(0x5ba101, "c9 90 90 90 90 90 90"),
    "ebp_value": put(0x5ba101, "8b c5 90 90 90 90 90"),
    "lea_cell": put(0x5ba101, "8d 45 f4 90 90 90 90"),
    "finally_fs": {**put(TAB + 4, le(0)), **put(TAB + 8, le(PAD)), **put(PAD, "31 c0 64 89 20 c3")},
}
if verdict(img, F) is not None:
    print("control BAD " + verdict(img, F)[:300])
for name, (patch, f) in muts.items():
    w = verdict(D.Patched(img, patch), f)
    print(name + " " + ("ACCEPTED" if w is None else "refused: " + w[:200].replace(chr(10), " ")))
for name, patch in refuse.items():
    w = verdict(D.Patched(img, patch), F)
    print("R_" + name + " " + ("ACCEPTED" if w is None else "refused: " + w[:200].replace(chr(10), " ")))
"""
AUD18A_SCOPE_REFUSE = ("cell_direct", "esp_reach", "enc_cycle", "level_neg", "level_big", "hand_nomov", "fs_read",
                       "ebp_write", "ebp_value", "lea_cell", "finally_fs")
AUD18A_SCOPE_MUTS = ("rec_indexed", "rec_lea", "rec_pop", "rec_callee", "filter_copy", "filter_indexed", "filter_esp",
                     "finally_writes", "finally_resumes_ret", "table_by_jump")


def aud18a_scope_pins():
    """(unit aud18a) [(P_aud18a_scope_NAME, why it fails: accepted, or None: refused)] for AUD18A_SCOPE's mutants, on
    the original exe (when build/report.json is there; else not run), in a process of its own; [] with SEH_SCOPE,
    SEH_HANDLER or SEH_DEEP off (the frame then refused whatever it does)."""
    import subprocess
    tools = os.path.dirname(os.path.abspath(D.__file__))
    if not (D.SEH_SCOPE[0] and D.SEH_HANDLER[0] and D.SEH_DEEP[0]) or not os.path.exists(
            os.path.join(tools, "..", "build", "report.json")):
        return []
    env = dict(os.environ)
    for sw, var in (("SEH_RESTORE", "DFEQUIV_NO_SEH_RESTORE"), ("CODE_RO", "DFEQUIV_NO_CODE_RO")):
        env.pop(var, None)
        if not getattr(D, sw)[0]:
            env[var] = "1"
    env.pop("DFEQUIV_NO_SEH_SCOPE", None)
    env.pop("DFEQUIV_SEH_SCOPE_ABI", None)
    env["DFEQUIV_SEH_SCOPE"] = "1"  # (unit fx17: off by default; run only with it on, above)
    if D.SEH_SCOPE_ABI[0]:
        env["DFEQUIV_SEH_SCOPE_ABI"] = "1"
    r = subprocess.run([sys.executable, "-B", "-c", AUD18A_SCOPE, tools], capture_output=True, text=True, env=env)
    got = dict(ln.split(" ", 1) for ln in r.stdout.strip().splitlines() if " " in ln)
    out = []
    if "control" in got:
        out.append(("P_aud18a_scope_control", got["control"][:300]))
    for n in AUD18A_SCOPE_MUTS:
        v = got.get(n, "not run: " + r.stderr[-200:])
        out.append(("P_aud18a_scope_" + n, None if v.startswith("refused") else v[:300]))
    for n in AUD18A_SCOPE_REFUSE:
        v = got.get("R_" + n, "not run: " + r.stderr[-200:])
        out.append(("P_aud18a_refuse_" + n, v if v.startswith("refused") else "REFUSE " + v[:300]))
    return out


# ---------------------------------------------------------------- unit fx17 (2027-01-01)
# (unit fx17, X87_FORMS) every x87 or MMX instruction, by its bytes (x87_kind), runs only in a form X87_FORMS marks as
# Exec's: a store of the control word, the environment, the whole state, an integer it truncates or a packed decimal,
# an 80-bit load or store, an MMX instruction (it reads and writes the x87 registers, sets TOP and the tags), a control
# instruction Exec does not model: each refused by that table, on both sides the same code (`push ecx; INS; pop eax;
# ret`)
FX17_X87_REFUSED = {
    "fnstcw_m2": "db d9 3c 24", "fnstenv": "db d9 34 24", "fnsave": "db dd 34 24", "fxsave": "db 0f ae 04 24",
    "stmxcsr": "db 0f ae 1c 24", "ldmxcsr": "db 0f ae 14 24", "fisttp_m2": "db d9 e8; db df 0c 24",
    "fisttp_m4": "db d9 e8; db db 0c 24", "fisttp_m8": "db d9 e8; db dd 0c 24", "fbstp": "db d9 e8; db df 34 24",
    "fstp_m10": "db d9 e8; db db 3c 24", "fld_m10": "db db 2c 24", "fldcw": "db d9 2c 24", "fninit": "db db e3",
    "fnclex": "db db e2", "wait": "db 9b", "fxam": "db d9 e8; db d9 e5", "fincstp": "db d9 f7",
    "ffree": "db dd c0", "fucomi": "db d9 e8; db d9 e8; db db e9", "emms": "db 0f 77",
    "movq_mm": "db 0f 7f 04 24", "movd_mm": "db 0f 6e c0", "pxor_mm": "db 0f ef c0",
}


# (unit fx17, the family of aud18a's Y_fs_empty_copy: the tag of a register the model's value does not show) a push
# onto a register that may be valid (#IS, an overflow: the CPU loads the QNaN indefinite, not the value): eight
# registers valid at F's entry (CASE_X87), F's `fld1; fstp st(0)` first (the push overflows, the pop empties the
# register), so its `fld dword [g1]` loads g1 where ours' overflows and stores the indefinite to g; every other field
# the same (the same atoms, popped slots, last instruction at the same offset). Its control: the same order on both
# sides
_X17G = "db d9 05 10 0f 70 00; db d9 1d 00 0f 70 00; db 31 c0; ret"  # fld dword [g1]; fstp dword [g]
FX17_CASES = {
    "X_fs_push_full": ("db d9 e8; db dd d8; " + _X17G, "db 90; db 90; db 90; db 90; " + _X17G, {}, True),
    "X0_fs_push_full_control": ("db d9 e8; db dd d8; " + _X17G, "db d9 e8; db dd d8; " + _X17G, {}, False),
}
# (unit fx17, the maintainer's decision 185: FIP by the proof's paired instruction, FPSTAT_FIP_PAIR) X_fip_pair_order:
# a dead push and pop, then _TAIL once and eight nops against _TAIL twice, a callee's fnstenv reading FIP (KF): every
# other field the same (each fld1 of _TAIL pushes onto the register a pop emptied, the compares the same node), the last
# compare the
# block's first such on one side and its second on the other, so not paired: refused (FIP by place too), proved with
# --no-fpstat-fip. X_fip_pair_moved: _TAIL twice, the second after two nops on one side and before them on the other:
# the same instruction of the paired code, the block's second such on both sides, at offsets 10 and 12: proved by the
# decision's reading (D185_CASES, ASSUMES; refused with --no-fpstat-fip-pair, FIP by place), as fx16's X_fip_ret,
# X_fip_call, X_fip_fault and aud18a's X_fip_fault_only (the same compare at offsets 2 and 4)
# (unit fx17, for aud18a's mutant fs_slot_off: no case spanned more than eight slots) X_fs_slot_wrap: st0 valid at
# F's entry (CASE_X87), eight pushes and eight pops: the eighth push lands in the entry st0's register (the stack
# wraps: slot -8 is slot 0), overflows, and the pops leave it empty; the callee's `fstp dword [g]` then stores the
# indefinite where ours', which touches no x87 register, stores 1.0; F loops after the call (no ret: the ret's state
# check would refuse it). The model without fs_slot's span check takes slot -8 for another register than slot 0 (the
# x87 stack at the call the same, the status not read by KA): refused by it
# (unit fx17, for its own mutants) X_fip_pair_block: the compare in block 0 on one side, in block 1 or 2 (both paths)
# on the other, a callee's fnstenv reading FIP at the join: the same instruction, not in the paired block: refused.
# X0_fs_dirty_control: an x87 store before a branch, the join's status each side's own (fp_dirty_in: the store may
# change it), proved. Y_chain_ctrl_mem: Y_chain_ctrl with the chain's value pushed and its bits tested in the frame
# cell (`test [esp], ebx`): a read through memory of the chain's value, refused as the register's is
_FIPB0 = "db d9 e8; db d8 1d 10 0f 70 00"  # fld1; fcomp dword [g1]
# (unit fx17, for aud18a's mutants fs_ctxfp_off and fs_fcall_prior, whose cases decision 185 proves now)
# X_fip_fault_pair: X_fip_fault_only's shape with the two compares of X_fip_pair_order: FIP at the #DE the block's first
# fcomp on one side, its second on the other (offsets 2 and 10), the handler storing FloatSave.ErrorOffset; after the
# division the same fld/fstp, so the ret sees one state: the fault marker's status only (ctxfp). X_fs_call_prior: the
# compare's C0 and C3 differ before a call to KB, which touches no x87 state, and KA's fnstsw reads them after it: the
# state after a call a function of the call and the state before it (fcall's prior, decision 184's reading)
FX17_CASES.update({
    "X_fip_fault_pair": (_Y18 + "; " + "db 90; " * 8 + _Y18DIV + "; " + _Y18FLS + "; db 31 c0; ret",
                         _Y18 + "; " + _Y18 + "; " + _Y18DIV + "; " + _Y18FLS + "; db 31 c0; ret",
                         {"KH": "db 8b 44 24 0c; db 8b 40 28; db a3 00 0f 70 00; db b8 01 00 00 00; db c3"}, True),
    "X_fs_call_prior": ("db d9 e8; db d9 e8; db de d9; call KB; call KA; ret",
                        "db d9 e8; db d9 ee; db de d9; call KB; call KA; ret", {"KB": "db c3", "KA": _KSW}, True),
    "X_fip_pair_block": (_FIPB0 + "; test eax, eax; je L; db 90; db 90; db 90; db 90; db 90; db 90; db 90; db 90; "
                         "jmp M; L:; db 90; db 90; db 90; db 90; db 90; db 90; db 90; db 90; M:; call KF; ret",
                         "test eax, eax; je L; " + _FIPB0 + "; db 90; jmp M; L:; db 90; " + _FIPB0 + "; M:; call KF; ret",
                         {"KF": _KFIP}, True),
    "X0_fs_dirty_control": ("db d9 05 10 0f 70 00; db d9 1d 14 0f 70 00; test eax, eax; je L; db 90; L:; call KF; ret",
                            "db d9 05 10 0f 70 00; db d9 1d 14 0f 70 00; test eax, eax; je L; db 90; L:; call KF; ret",
                            {"KF": _KFIP}, False),
    "X_fs_slot_wrap": ("db d9 e8; " * 8 + "db dd d8; " * 8 + "call KA; LP:; jmp LP",
                       "db 90; " * 32 + "call KA; LP:; jmp LP", {"KA": "db d9 1d 00 0f 70 00; db c3"}, True),
    "X_fip_pair_order": ("db d9 e8; db dd d8; " + _TAIL + "; " + "db 90; " * 8 + "call KF; ret",
                         "db d9 e8; db dd d8; " + _TAIL + "; " + _TAIL + "; call KF; ret", {"KF": _KFIP}, True),
    "X_fip_pair_moved": (_TAIL + "; " + _TAIL + "; db 90; db 90; call KF; ret",
                         _TAIL + "; db 90; db 90; " + _TAIL + "; call KF; ret", {"KF": _KFIP}, True),
})
CASES.update(FX17_CASES)
CASE_X87.update({"X_fs_push_full": 8, "X0_fs_push_full_control": 8, "X_fs_slot_wrap": 1})
CASE_FS0["X_fip_fault_pair"] = (0x40, BASE + _tg(["KH"])["KH"])
D185 = ("the maintainer's decision 185: FIP compared by the proof's paired instruction, the same x87 instruction of the "
        "paired code the same place whatever its offset, as a paired call's return address (FPSTAT_FIP_PAIR on)")
D185_CASES = {"X_fip_ret", "X_fip_call", "X_fip_fault", "X_fip_fault_only", "X_fip_pair_moved"}
FX17_FIP = {"X_fip_pair_order", "X_fip_pair_moved"}  # (proved with --no-fpstat-fip; X_fip_pair_block is refused
# then too, at the edge into block 1 where the compare ran on one side only)
FX17_PUSH = {"X_fs_push_full"}  # (proved with --no-fpstat-push: an expected failure)
# (unit fx18, fx17's open point: a case for fs_val in fxch, the Emu's fxch now taking an empty register as the CPU does,
# #IS masked and the indefinite loaded) X0_fs_fxch_control: `fld1; fxch st(1); fxch st(1); fstp st(0)` against `fld1;
# fxch st(1); fstp st(1)` and two nops, both from an empty entry: each leaves the entry st0's register valid with the
# indefinite, the same atoms (the first fxch's read of the entry register) and, after the same `fld dword [g1]; fstp
# dword [g2]`, the same state: proved only with fs_val in fxch (without it the first side's register is the entry's
# own value, stripped at the ret, the second's fstp st(1)'s femp). X_fs_fxch_empty: the first side against `fld1; fstp
# st(0)` and four nops, a callee storing the tag word (the register valid on one side, empty on the other): refused
# (the fxch's read of an empty register, its stack fault's atom, tells them apart first)
_FXC = "db d9 e8; db d9 c9; db d9 c9; db dd d8; "  # fld1; fxch st(1); fxch st(1); fstp st(0)
FX18_FXCH = {
    "X0_fs_fxch_control": (_FXC + _Y18T + "; db 31 c0; ret", "db d9 e8; db d9 c9; db dd d9; db 90; db 90; " + _Y18T
                           + "; db 31 c0; ret", {}, False),
    "X_fs_fxch_empty": (_FXC + _Y18T + "; call KA; ret", "db d9 e8; db dd d8; db 90; db 90; db 90; db 90; " + _Y18T
                        + "; call KA; ret", {"KA": _Y18KTW}, True),
}
CASES.update(FX18_FXCH)
# (unit fx18) the maintainer's decision 186 (2027-01-01): FPSTAT_PUSH on by default from its entry state (FPSTAT_ENTRY):
# X_fs_push_full's eight registers valid at F's entry, none of them read by F, are no arguments of F's: an entry the
# assumption excludes, so proved, ASSUMES (D186_CASES); X_fs_slot_wrap's too, but its eight pushes span more than eight
# slots in one block, refused by fs_slot's check whatever the entry (an overflow the model takes as the function's own)
D186 = ("the maintainer's decision 186: at a function's entry the x87 stack holds only its own x87 arguments (empty "
        "for every ordinary function): the registers its code reads before it writes them")
D186_CASES = {"X_fs_push_full"}
# FPSTAT_PUSH's cost from that entry state: none (X0_fs_top_control's `fstp st(0)` after its call to KA reads the
# register F pushed before it, as fp_ret's summary of KA shows: KA leaves every register as it is handed; without that
# summary every register still the entry's would be taken as valid at F's pushes)
FX18_PUSH_COST = set()
# (unit fx18) X_fs_callee_full: decision 186's entry state is a function's entry only; a callee may leave registers
# valid (KV pushes eight values and returns: fp_ret's summary has every register valid), and then F's `fld1; fstp
# st(0)` first (the push overflows, the pop empties the register) makes its `fld dword [g1]` load g1 where ours'
# overflows and stores the indefinite: refused (fp_ret: the callee's pushes from the state it is handed). Its control:
# the same order on both sides
_KV = "db d9 e8; " * 8 + "db c3"
FX18_CASES2 = {
    "X_fs_callee_full": ("call KV; db d9 e8; db dd d8; " + _X17G, "call KV; db 90; db 90; db 90; db 90; " + _X17G,
                         {"KV": _KV}, True),
    "X0_fs_callee_full_control": ("call KV; db d9 e8; db dd d8; " + _X17G, "call KV; db d9 e8; db dd d8; " + _X17G,
                                  {"KV": _KV}, False),
}
# (unit fx18, for its own mutants of fp_ret and fp_tags' arguments) X_fs_handed_full: F pushes four values and calls
# KW, which pushes four more and returns: fp_ret's summary of KW has its four pushes valid and the four registers it
# was handed as F had them (valid), so F's `fld1; fstp st(0)` after the call overflows: refused. X_fs_arg_full: st0
# valid at F's entry (CASE_X87) and read by F first (`fst dword [g2]`: an argument of F's, decision 186's own x87
# argument), seven pushes, a jump (a new block: fs_slot's span is a block's), then `fld1; fstp st(0)` onto the
# argument's register: refused. Their controls: the same order on both sides
_F7 = "db d9 e8; " * 7
FX18_CASES2.update({
    "X_fs_handed_full": ("db d9 e8; " * 4 + "call KW; db d9 e8; db dd d8; " + _X17G,
                         "db d9 e8; " * 4 + "call KW; db 90; db 90; db 90; db 90; " + _X17G,
                         {"KW": "db d9 e8; " * 4 + "db c3"}, True),
    "X0_fs_handed_full_control": ("db d9 e8; " * 4 + "call KW; db d9 e8; db dd d8; " + _X17G,
                                  "db d9 e8; " * 4 + "call KW; db d9 e8; db dd d8; " + _X17G,
                                  {"KW": "db d9 e8; " * 4 + "db c3"}, False),
    "X_fs_arg_full": ("db d9 15 14 0f 70 00; " + _F7 + "jmp L; L:; db d9 e8; db dd d8; " + _X17G,
                      "db d9 15 14 0f 70 00; " + _F7 + "jmp L; L:; db 90; db 90; db 90; db 90; " + _X17G, {}, True),
    "X0_fs_arg_full_control": ("db d9 15 14 0f 70 00; " + _F7 + "jmp L; L:; db d9 e8; db dd d8; " + _X17G,
                               "db d9 15 14 0f 70 00; " + _F7 + "jmp L; L:; db d9 e8; db dd d8; " + _X17G, {}, False),
})
CASES.update(FX18_CASES2)
CASE_X87.update({"X_fs_arg_full": 1, "X0_fs_arg_full_control": 1})
# (unit fx18, for its own mutant fp_tags_unb) X_fs_unb_read: eight registers valid at F's entry (CASE_X87); F's
# `fld1; fstp st(0)` first, then X_fs_push_full's load and store, then a call to KX, whose two paths leave another
# depth (fp_ret has no summary), and `fstp dword [g2]`, a read of a register whose tag is not known: it may be F's own
# argument (an entry register), so every register still the entry's is taken as valid at F's pushes: refused. Its
# control: the same order on both sides
_KX18 = "db 85 c0; je R; db d9 e8; R:; db c3"
_X18U = "db d9 05 10 0f 70 00; db d9 1d 00 0f 70 00; call KX; db d9 1d 14 0f 70 00; db 31 c0; ret"
FX18_CASES2.update({
    "X_fs_unb_read": ("db d9 e8; db dd d8; " + _X18U, "db 90; db 90; db 90; db 90; " + _X18U, {"KX": _KX18}, True),
    "X0_fs_unb_read_control": ("db d9 e8; db dd d8; " + _X18U, "db d9 e8; db dd d8; " + _X18U, {"KX": _KX18}, False),
})
# X_fs_tail_full (for fx18's mutant fp_ret_tail): KT pushes four and tail-jumps to KU, which pushes four more:
# fp_ret's summary of KT holds its tail callee's pushes, eight valid, so F's push after the call overflows
_KT18 = {"KT": "db d9 e8; " * 4 + "jmp KU", "KU": "db d9 e8; " * 4 + "db c3"}
FX18_CASES2.update({
    "X_fs_tail_full": ("call KT; db d9 e8; db dd d8; " + _X17G, "call KT; db 90; db 90; db 90; db 90; " + _X17G,
                       _KT18, True),
    "X0_fs_tail_full_control": ("call KT; db d9 e8; db dd d8; " + _X17G, "call KT; db d9 e8; db dd d8; " + _X17G,
                                _KT18, False),
})
CASES.update({n: FX18_CASES2[n] for n in ("X_fs_tail_full", "X0_fs_tail_full_control")})
for _n in ("X_fs_unb_read", "X0_fs_unb_read_control"):
    CASES[_n] = FX18_CASES2[_n]
    CASE_X87[_n] = 8
# (unit fx17) the cases seh_why's moves-only rule refuses where FAULT_CTX and OE_FLOW, which refuse them first, are both
# off (the fs:[0] value used as an address or in arithmetic: `add eax, 0x14`, `mov edx, [eax]`): expected PROVEN there
# before it, refused now
FX17_CHAIN_CLOSES = set("""N_seh_reload N_teb_before_seh N_teb_from_callee N_teb_given_down N_seh_left_proved N_teb_store N_teb_store_half N_teb_store_mixed N_teb_stack_base N_seh_left N_tib_unknown_store N_tib_unknown_self N_teb_rep_movs N_teb_stack_base_nested N_tib_self_stale N_tib_self_stale_store N_tib_self_given N_tib_may_store N_tib_may_given N_tib_may_tail N_tib_self_rewritten N_tib_clean_given N_tib_tail_leaves N_tib_clean_tail N_tib_self_stale_tail N_tib_absent_join N_tib_clean_tail_own N_tib_self_sibling N_tib_up_left N_tib_rec_left N_tib_overlap_left N_tib_base_left N_tib_base_left_tibp N_tib_unknown_up_left N_teb_from_callee_nested N_tib_up_rep N_tib_up_add_rep N_tib_up_rep_ret N_tib_up_load N_stale_mix_left N_stale_mix_join""".split())
# (unit fx17, the integrator's ruling on aud18a's Y_chain_ctrl) seh_why's cost: a value of the chain class used other
# than moved is refused: Y_chain_ctrl's control (the same bitwise copy, no division) and the TIB cases' controls that
# load through fs:[0]'s value (a record's next), subtract from it or copy memory from it (units aud12a, fx9's), with
# SEH_HANDLER on
FX17_CHAIN_COST = {"Y0_chain_ctrl_control", "N0_tib_rec_left_control", "N0_tib_base_left_control",
                   "N0_tib_up_rep_control", "N0_tib_up_add_rep_control", "N0_tib_up_rep_ret_control",
                   "N0_tib_up_load_control", "N0_tib_maskmov_fs_control",  # (OE_TABLE_COST's too)
                   "Y0_chain_ctrl_mem_control"}
# FPSTAT_PUSH's cost: unit fx15's and fx16's controls of two orders (_ORD: two pushes and stores in either order; the
# first push from the base is another value on each side, the one an overflow would replace) refused, expected
# failures with it on
FX17_PUSH_COST = {"X0_fs_cc_control", "X0_fs_exc_control", "X0_fs_top_control", "X0_fs_tag_control",
                  "X0_fs_stale_control", "X0_fs_fop_control", "X0_fs_fdp_control", "X0_fip_ret_control",
                  "X0_fip_call_control", "X0_fip_fault_control"}

# (unit aud19a, the audit of unit fx17 on worker/fx17 b11305b0) counterexamples to seh_why's chain class, each PROVEN
# with every switch on and its two sides differing when run (AUD19A_OPEN, expected failures in every mode); the
# pattern of aud17a's _aud17a_pair: the caller's record (CASE_FS0, esp0 + 0x40) has its handler cell set to KB, which
# resumes F at L behind its ret after the division by 0 (the controls' two nops). Two roots:
# (1) seh_why's cells hold a value at its exact key only: load() of a frame cell at another offset or through a
# frame-derived address ('framex') gives a value of no class, though a known cell there holds the chain's value (the
# class is lost, so the store through it is a plain one). Z_chain_alias: the chain's value pushed, read back through
# `mov ecx, esp; add ecx, 0; mov ecx, [ecx]` (ecx 'px', the load 'framex'); Z_chain_split: read back as two unaligned
# dwords at [esp + 3] and [esp + 5] (another key each) and rebuilt by shifts and `or`; Z_chain_popmem: `pop dword ptr
# [esp]` moves the chain's value into the cell below (a move the rule allows), but seh_why's pop to memory records the
# store without updating the cells, which keep the pushed 0: `mov ecx, [esp]` reloads it as a value of no class.
# (2) unit fx17's move-only rule (chain_read) looks at the chain's class only: the chain's value a callee returns
# (seh_rtib: KC's `mov eax, fs:[0]; ret`) is of the TIB's class in F ('tibt', the stricter for a store through it), so
# Y_chain_ctrl's bitwise copy (`test eax, ebx; je; or ecx, ebx` over the 32 bits) is not refused. Z_chain_ret.
# And one for the maintainer (AUD19A_DECIDE, an expected failure in every mode): Z_chain_arg, F's caller hands it the
# address of its live registration record as an argument ([esp + 4] = esp0 + 0x40, CASE_MEM) and F writes the record's
# handler cell through it, a plain store through an argument's pointer: no check can tell such a pointer from an out
# parameter's, so it needs an assumption, the mirror of decision 178 ("code outside the code read returns no TIB or
# chain address") for what that code hands in: no argument, register or memory the code read is given holds the
# address of a live registration record.
_H19 = _le(BASE + _tg(["KB"])["KB"])
_H19C = _le(BASE + _tg(["KC", "KB"])["KB"])
_P19 = {"chain_alias": (f"db 64 a1 00 00 00 00; db 50; db 89 e1; db 83 c1 00; db 8b 09; db c7 41 04 {_H19}; db 58",
                        {}),
        "chain_split": (f"db 64 a1 00 00 00 00; db 50; db 6a 00; db 8b 44 24 03; db c1 e8 08; db 8b 54 24 05; "
                        f"db c1 e2 08; db 09 d0; db c7 40 04 {_H19}; db 83 c4 08", {}),
        "chain_popmem": (f"db 64 a1 00 00 00 00; db 6a 00; db 50; db 8f 04 24; db 8b 0c 24; db c7 41 04 {_H19}; "
                         f"db 58", {}),
        "chain_ret": (f"call KC; db 31 c9; db bb 01 00 00 00; LP:; db 85 d8; je SK; db 09 d9; SK:; db d1 e3; jne LP; "
                      f"db c7 41 04 {_H19C}", {"KC": "db 64 a1 00 00 00 00; db c3"}),
        "chain_arg": (f"db 8b 4c 24 04; db c7 41 04 {_H19}", {})}
AUD19A_CASES = {}
for _n, (_p, _k) in _P19.items():
    for _dv in (True, False):
        AUD19A_CASES[("Z_" if _dv else "Z0_") + _n + ("" if _dv else "_control")] = \
            _aud17a_pair(_p, _k, "KB", div=_dv) + (_dv,)
CASES.update(AUD19A_CASES)
CASE_FS0.update({n: 0x40 for n in AUD19A_CASES})
CASE_MEM.update({n: {-4: 0x40} for n in ("Z_chain_arg", "Z0_chain_arg_control")})  # (F's [esp + 4]: the record)
# Z_rec_popmem: (1)'s pop to memory with a frame address, past SEH_RESTORE: F registers the verified stub (_stub_pair,
# AUD17A_STUB) and moves its record's address by `push eax; pop dword ptr [esp]` into the cell below; seh_why's cells
# keep that cell's pushed 0, so the reload is a constant, and the store through it, the registered record's handler
# cell set to KZ (which resumes F), is no frame store. Z_rec_split: Z_chain_split's unaligned halves with the record's
# address (`push esp`), rebuilt: no cell's key, a value of no class, the same store. (Through a copy of esp, or as two
# aligned halves, it is refused: a frame store at a position not known, the loads frame-derived.) Z_rec_split_call:
# the rebuilt address handed to a callee (aud17a's KW7 writes its argument's handler cell): no frame address at the
# call, as seh_why sees it, so the check "a frame address handed to a callee while fs:[0] may hold a record of this
# frame" passes it.
_M19 = f"db 6a 00; db 8d 44 24 04; db 50; db 8f 04 24; db 8b 04 24; db c7 40 04 {_le(_KZ)}; db 83 c4 04"
_M19S = (f"db 54; db 6a 00; db 8b 44 24 03; db c1 e8 08; db 8b 54 24 05; db c1 e2 08; db 09 d0; "
         f"db c7 40 04 {_le(_KZ)}; db 83 c4 08")
_M19C = (f"db 54; db 6a 00; db 8b 44 24 03; db c1 e8 08; db 8b 54 24 05; db c1 e2 08; db 09 d0; db 83 c4 08; "
         f"db 50; call KW; db 83 c4 04")
for _n, _m, _kw, _dv in (("Z_rec_popmem", _M19, "db c3", True), ("Z0_rec_popmem_control", _M19, "db c3", False),
                         ("Z_rec_split", _M19S, "db c3", True), ("Z0_rec_split_control", _M19S, "db c3", False),
                         ("Z_rec_split_call", _M19C, _KW7, True), ("Z0_rec_split_call_control", _M19C, _KW7, False)):
    AUD19A_CASES[_n] = CASES[_n] = _stub_pair(_m, _kw, div=_dv) + (_dv,)
AUD17A_STUB |= {"Z_rec_popmem", "Z0_rec_popmem_control", "Z_rec_split", "Z0_rec_split_control", "Z_rec_split_call",
                "Z0_rec_split_call_control"}
AUD19A_OPEN = {"Z_chain_alias", "Z_chain_split", "Z_chain_popmem", "Z_chain_ret", "Z_rec_popmem", "Z_rec_split",
               "Z_rec_split_call"}
AUD19A_DECIDE = {"Z_chain_arg"}
# (unit fx18) aud19a's counterexamples closed by seh_why's one memory model for the frame cells (root 1: a store
# updates every cell it may touch, a load that overlaps a cell otherwise or goes through an address the walk can't
# place takes the class of every cell it may read) and the chain's class covering every value that may hold the
# chain's value (root 2: the TIB's class, a callee's return seh_rtib shows, chain_read asks it): FX18_CLOSED with
# SEH_HANDLER, Z_rec_popmem's store (the registered record's handler cell) refused by SEH_RESTORE's check
FX18_CLOSED = set(AUD19A_OPEN)
FX18_RESTORE = {"Z_rec_popmem", "Z_rec_x87", "Z_rec_halves"}
# their controls run the same code on both sides (two nops for the division): the chain's value or a record's address
# reloaded through an alias or in parts, or a callee's copy of fs:[0], and used as an address, a compare or arithmetic,
# or the registered record's cell written: refused whatever the other side does, as FX17_CHAIN_COST's
FX18_CELL_COST = {"Z0_chain_alias_control", "Z0_chain_split_control", "Z0_chain_popmem_control",
                  "Z0_chain_ret_control", "Z0_rec_popmem_control", "Z0_rec_split_control", "Z0_rec_split_call_control"}
FX18_CELL_RESTORE_COST = {"Z0_rec_popmem_control", "Z0_rec_x87_control", "Z0_rec_halves_control"}
# (unit fx18) the maintainer's decision 187 (2027-01-01): Z_chain_arg (F's caller hands it its live record's address,
# [esp + 4]) and Z_rec_caller_esp (unit aud18a's note: F writes its caller's record's handler cell through esp above
# its own arguments, `mov dword ptr [esp + 0x44], KB`, the record at esp0 + 0x40), each proved, both sides differing:
# ASSUMES, the assumption's cases (D187_CASES)
D187 = ("the maintainer's decision 187: the code proved reaches an SEH registration record it did not make only through "
        "fs:[0], which the check follows: no argument or memory it reads holds a record's address, and it writes into "
        "no record through the caller's stack above its own arguments")
FX18_CASES = {}
for _n, _dv in (("Z_rec_caller_esp", True), ("Z0_rec_caller_esp_control", False)):
    FX18_CASES[_n] = _aud17a_pair(f"db c7 44 24 44 {_H19}", {}, "KB", div=_dv) + (_dv,)
# (unit fx18) holes of the old cell model the one memory model closes, each PROVEN on fx17's code: Z_rec_x87, the
# registered record's address laundered through the x87 unit (`push eax; fild dword [esp]; fistp dword [esp]; pop
# eax`: the x87 registers' class, @vec, and fistp's store of it), then the store through it, the record's handler
# cell set to KZ; Z_chain_callee_arg, a callee writing fs:[0]'s value into its argument cell (KC: `mov eax, fs:[0];
# mov [esp + 4], eax; ret`), which F pops and stores through, the caller's record's handler cell set to KB (seh_rtib's
# "arg": the classes a callee's walk finds in its argument cells at its rets)
_M18X = f"db 8d 04 24; db 50; db db 04 24; db db 1c 24; db 58; db c7 40 04 {_le(_KZ)}"
for _n, _dv in (("Z_rec_x87", True), ("Z0_rec_x87_control", False)):
    FX18_CASES[_n] = _stub_pair(_M18X, div=_dv) + (_dv,)
AUD17A_STUB |= {"Z_rec_x87", "Z0_rec_x87_control"}
_H18K = _le(BASE + _tg(["KC", "KB"])["KB"])
for _n, _dv in (("Z_chain_callee_arg", True), ("Z0_chain_callee_arg_control", False)):
    FX18_CASES[_n] = _aud17a_pair(f"db 6a 00; call KC; db 59; db c7 41 04 {_H18K}",
                                  {"KC": "db 64 a1 00 00 00 00; db 89 44 24 04; db c3"}, "KB", div=_dv) + (_dv,)
# (unit fx18, for its own mutants of root 1's model) Z_chain_qword: the chain's value pushed above a 0 and the two
# cells loaded as one qword (`fild qword [esp + 8]` after `sub esp, 8`, exact for an integer), stored into two other
# cells (`fistp qword [esp]`) and its high half loaded and stored through: a load of another width than its cell's
# takes every cell it may read. Z_rec_halves:
# the registered record's address stored as two 16-bit halves into cells not written before and reloaded whole: a
# narrower store sets the cells it writes to its value's class. Z_chain_callee_frame: F hands a callee its frame (ecx =
# esp), the callee stores fs:[0]'s value at [ecx + 8], a cell F never wrote, which F loads and stores through: a store
# through an address the walk can't place leaves its class for every cell not seen written (@ucls).
# Z_chain_callee_cell: the same with the cell written by F first: such a store weakens every cell. Z_chain_alias_or:
# Z_chain_alias's copy of esp made by `or ecx, 0` (a frame-derived address the walk can't place: the load takes every
# cell's class). Z_chain_pop_unknown: the chain's value pushed, esp's position lost (`or esp, 0`), popped, its cell
# overwritten through ebp and esp restored from it: a pop at a position not known takes every cell's class (the
# pop's own read refused first); Z_rec_pop_unknown: the same with the registered record's address, the store through
# it the record's handler cell. Z_rec_below: F's registered record's address stored below esp by a
# callee (KW: `mov eax, fs:[0]; mov [esp - 8], eax`), read back by F (`sub esp, 16; mov ecx, [esp + 4]`: the main
# proof refuses a read below esp) and stored through: a
# callee that may read fs:[0] leaves the chain's value below esp while a record of the frame may be registered.
# Z_chain_ret_mem: Z_chain_ret's bitwise copy with the callee's return pushed and its bits tested in the frame cell
# (`test [esp], ebx`): a memory operand whose load may hold the chain's value, of the TIB's class
_H18F = _le(BASE + _tg(["KC", "KB"])["KB"])
_KC18F = "db 64 a1 00 00 00 00; db 89 41 08; db c3"  # mov eax, fs:[0]; mov [ecx + 8], eax; ret
for _n, _p, _k in (
        ("chain_qword", f"db 64 a1 00 00 00 00; db 50; db 6a 00; db 83 ec 08; db df 6c 24 08; db df 3c 24; "
                        f"db 8b 4c 24 04; db 83 c4 10; db c7 41 04 {_H19}", {}),
        ("chain_callee_frame", f"db 83 ec 10; db 89 e1; call KC; db 8b 54 24 08; db 83 c4 10; db c7 42 04 {_H18F}",
         {"KC": _KC18F}),
        ("chain_callee_cell", f"db 83 ec 10; db c7 44 24 08 00 00 00 00; db 89 e1; call KC; db 8b 54 24 08; "
                              f"db 83 c4 10; db c7 42 04 {_H18F}", {"KC": _KC18F}),
        ("chain_alias_or", f"db 64 a1 00 00 00 00; db 50; db 89 e1; db 83 c9 00; db 8b 09; db c7 41 04 {_H19}; db 58",
         {}),
        ("chain_pop_unknown", f"db 55; db 89 e5; db 64 a1 00 00 00 00; db 50; db 83 cc 00; db 59; "
                              f"db c7 45 fc 00 00 00 00; db 89 ec; db 5d; db c7 41 04 {_H19}", {}),
        ("chain_ret_mem", f"call KC; db 50; db 31 c9; db bb 01 00 00 00; LP:; db 85 1c 24; je SK; db 09 d9; SK:; "
                          f"db d1 e3; jne LP; db 58; db c7 41 04 {_H19C}", {"KC": "db 64 a1 00 00 00 00; db c3"})):
    for _dv in (True, False):
        FX18_CASES[("Z_" if _dv else "Z0_") + _n + ("" if _dv else "_control")] = \
            _aud17a_pair(_p, _k, "KB", div=_dv) + (_dv,)
_M18H = (f"db 8d 04 24; db 83 ec 04; db 66 89 04 24; db c1 e8 10; db 66 89 44 24 02; db 8b 04 24; db 83 c4 04; "
         f"db c7 40 04 {_le(_KZ)}")
_M18B = f"call KW; db 83 ec 10; db 8b 4c 24 04; db 83 c4 10; db c7 41 04 {_le(_KZ)}"
_M18P = (f"db 55; db 89 e5; db 8d 44 24 04; db 50; db 83 cc 00; db 59; db c7 45 fc 00 00 00 00; db 89 ec; db 5d; "
         f"db c7 41 04 {_le(_KZ)}")
for _n, _m, _kw, _dv in (("Z_rec_halves", _M18H, "db c3", True), ("Z0_rec_halves_control", _M18H, "db c3", False),
                         ("Z_rec_below", _M18B, "db 64 a1 00 00 00 00; db 89 44 24 f8; db c3", True),
                         ("Z0_rec_below_control", _M18B, "db 64 a1 00 00 00 00; db 89 44 24 f8; db c3", False),
                         ("Z_rec_pop_unknown", _M18P, "db c3", True), ("Z0_rec_pop_unknown_control", _M18P, "db c3", False)):
    FX18_CASES[_n] = _stub_pair(_m, _kw, div=_dv) + (_dv,)
AUD17A_STUB |= {"Z_rec_halves", "Z0_rec_halves_control", "Z_rec_below", "Z0_rec_below_control", "Z_rec_pop_unknown",
                "Z0_rec_pop_unknown_control"}
CASES.update(FX18_CASES)
CASE_FS0.update({n: 0x40 for n in FX18_CASES if "_rec_" not in n or "_rec_caller_esp" in n})
D187_CASES = {"Z_chain_arg", "Z_rec_caller_esp"}
# the controls of the new holes: the same code on both sides, refused whatever the other side does
FX18_NEW_COST = {"Z0_rec_x87_control", "Z0_chain_callee_arg_control", "Z0_chain_qword_control",
                 "Z0_rec_halves_control", "Z0_chain_callee_frame_control", "Z0_chain_callee_cell_control",
                 "Z0_chain_alias_or_control", "Z0_chain_pop_unknown_control", "Z0_rec_below_control",
                 "Z0_chain_ret_mem_control", "Z0_rec_pop_unknown_control"}
FX18_NEW = {"Z_rec_x87", "Z_chain_callee_arg", "Z_chain_qword", "Z_rec_halves", "Z_chain_callee_frame",
            "Z_chain_callee_cell", "Z_chain_alias_or", "Z_chain_pop_unknown", "Z_rec_below", "Z_chain_ret_mem",
            "Z_rec_pop_unknown"}
# (unit fx18, for its own mutant chain_read_vec) Z_chain_vec: a callee returns fs:[0]'s value in
# xmm0 (seh_rtib's "vec"); F moves it to ecx (`movd ecx, xmm0`) and stores through it: the x87, MMX and SSE registers'
# class read (@vec).
_KV18 = "db 64 a1 00 00 00 00; db 66 0f 6e c0; db c3"  # mov eax, fs:[0]; movd xmm0, eax; ret
_P18V = f"call KC; db 66 0f 7e c1; db c7 41 04 {_H19C}"
for _n, _dv in (("Z_chain_vec", True), ("Z0_chain_vec_control", False)):
    FX18_CASES[_n] = CASES[_n] = _aud17a_pair(_P18V, {"KC": _KV18}, "KB", div=_dv) + (_dv,)
    CASE_FS0[_n] = 0x40
FX18_NEW_COST.add("Z0_chain_vec_control")
FX18_NEW.add("Z_chain_vec")
# (unit fx18, found by its sweep of the modes) three of FX18_NEW refused by the main proof too, whatever SEH_HANDLER,
# their controls with them: Z_chain_pop_unknown and Z_rec_pop_unknown (`or esp, 0`: frame access with esp not known),
# Z_chain_vec (`movd ecx, xmm0`, an instruction the proof does not model), so they do not isolate seh_why (fx18's own
# mutants pop_framex_none and chain_read_vec missed for that reason): refused, not expected failures, with SEH_HANDLER
# off, and their controls expected failures in every mode
FX18_MAIN = {"Z_chain_pop_unknown", "Z_rec_pop_unknown", "Z_chain_vec"}
FX18_MAIN_COST = {"Z0_chain_pop_unknown_control", "Z0_rec_pop_unknown_control", "Z0_chain_vec_control"}
# (unit fx18, found by its sweep of the modes) FX18_CASES2's must-refuse cases live in FPSTAT_PUSH: expected failures
# where it (or FPSTAT, which holds it) is off
FX18_PUSH_REFUSED = {"X_fs_callee_full", "X_fs_handed_full", "X_fs_arg_full", "X_fs_tail_full", "X_fs_unb_read"}

# (unit fx19) the maintainer's decision 189 (2027-01-01): SEH_CALLEE_FRAME on by default, and decision 187 read as
# written (fx18's wider reading, that no callee reads or writes the record fs:[0] holds, gone: the check refuses, or
# follows the callee's access through fs:[0]). A case each way for SEH_CALLEE_FRAME, refused with it on, an expected
# failure with it off (FX19_CFRAME; their controls the cost, FX19_CFRAME_COST): Z_cframe_write, a callee OWN_ESP's walk
# refuses (KC: `lea ecx, [esp + 4]`, above its argument cells, none) writes fs:[0]'s value into F's cell through the
# address it builds, F pops it and stores through it, the caller's record's handler cell set to KB; Z_cframe_leave, a
# callee of the same kind leaves F's registered record's address in F's cell (KW: `lea eax, [esp + 8]; lea ecx, [esp +
# 4]; mov [ecx], eax`), which F hands to KZb (aud17a's KW7: the record's handler cell set to KZ). The cases that rested
# on fx18's wider reading, each PROVEN on fx18's code and refused now (FX19_REFUSED): Z_rec_callee_read (a callee reads
# the registered record's next, the chain's value, in its argument cell and returns it; F stores through it after the
# unregistration, the caller's record's handler cell), Z_rec_callee_arg (a callee writes the registered record's
# handler cell as its argument cell, `mov dword ptr [esp + 8], KZ`), Z_chain_below (no record of F's registered: a
# callee leaves fs:[0]'s value below esp, as its own record's next, F reloads it and stores through it: the check
# follows the callee's access through fs:[0], which fx18 took as a frame address), Z_chain_below_handed (the same left
# value read by a second callee through the frame address F hands it, fx18's "frame-address part only"; with
# Z_chain_below, it took seh_rtib's "below", fx19's: a callee that leaves the chain's value below esp makes its
# callers' walks run and follow it, the callee returning nothing of the class), Z_rec_callee_global (F leaves its
# frame's address in a global, @fmem, and calls a callee that writes the registered record's handler cell through
# it: refused by SEH_RESTORE, at the restore, on fx18's code, and PROVEN there with --no-seh-restore; refused at the
# call now, the record reached through a frame address the callee may read). (A callee's access to the registered
# record through fs:[0] where no check follows it, seh_why's viafs, SEH_DEEP off, has no case: every form tried, the
# callee's or the tail callee's own write through fs:[0]'s value, a callee's callee's, is refused first by the
# callee's own check or by the main proof.) Z_rec_callee_above (a callee OWN_ESP's walk refuses writes the registered
# record's handler cell through the address it builds above its own arguments, `lea eax, [esp + 4]`): first ASSUMES
# (decision 187's last clause read for a callee); refused since the integrator's ruling that the clause covers the
# code proved only (FX19_ABOVE: with SEH_CALLEE_FRAME off the stated gap, an expected failure; its control the cost,
# FX19_ABOVE_COST; PROVEN on the code before the ruling)


def _fx19_stub(mid, ks, div=True, post=None):
    """(unit fx19) _stub_pair with more callees ks (KW, and names that sort after KZ, so that the stub's slots hold)
    and, with post, the division after the unregistration (post runs between: the caller's record's handler resumes
    at L, at the fault's esp)"""
    d = AUD17A_DIV if div else AUD17A_DIV.replace("db f7 f1", "db 90; db 90")
    tg = _tg(["KF", "KH", "KW", "KZ"] + [k for k in ks if k != "KW"])
    assert all(tg[k] == _TS[k] for k in _TS)
    if post is None:
        head, tail = f"{_REG}; {mid}; {d}; {_UNREG}; db 31 c0; db c3", f"{_UNREG}; "
    else:
        head, tail = f"{_REG}; {mid}; {_UNREG}; {post}; {d}; db 31 c0; db c3", ""
    at = BASE + len(D.synth_asm(head, targets=tg))
    o, s = (f"{head}; {tail}db b8 0{v} 00 00 00; db c3" for v in (1, 2))
    out = {"KF": _KFT, "KH": _KHT, "KW": "db c3", "KZ": _resume_at(at, establisher=post is None)}
    out.update(ks)
    return o, s, out


FX19_CASES = {}
_KC19W = "db 64 a1 00 00 00 00; db 8d 4c 24 04; db 89 01; db c3"  # mov eax, fs:[0]; lea ecx, [esp + 4]; mov [ecx], eax
_KC19B = "db 64 a1 00 00 00 00; db 89 44 24 f8; db 31 c0; db c3"  # mov eax, fs:[0]; mov [esp - 8], eax; xor eax, eax
_KD19 = f"db 8b 44 24 04; db 8b 40 f4; db c7 40 04 {_H19C}; db c3"  # mov eax, [esp + 4]; mov eax, [eax - 12]; ...
for _n, _p, _k in (
        ("cframe_write", f"db 6a 00; call KC; db 59; db c7 41 04 {_H19C}", {"KC": _KC19W}),
        ("chain_below", f"call KC; db 83 ec 10; db 8b 4c 24 04; db 83 c4 10; db c7 41 04 {_H19C}", {"KC": _KC19B}),
        ("chain_below_handed", "call KC; db 54; call KD; db 83 c4 04", {"KC": _KC19B, "KD": _KD19})):
    for _dv in (True, False):
        _c = ("Z_" if _dv else "Z0_") + _n + ("" if _dv else "_control")
        FX19_CASES[_c] = _aud17a_pair(_p, _k, "KB", div=_dv) + (_dv,)
        CASE_FS0[_c] = 0x40
for _n, _m, _ks, _post in (
        ("cframe_leave", "db 6a 00; call KW; db 58; db 50; call KZb; db 83 c4 04",
         {"KW": "db 8d 44 24 08; db 8d 4c 24 04; db 89 01; db c3", "KZb": _KW7}, None),
        ("rec_callee_read", "call KW", {"KW": "db 8b 44 24 04; db c3"}, f"db c7 40 04 {_le(_KZ)}"),
        ("rec_callee_arg", "call KW", {"KW": f"db c7 44 24 08 {_le(_KZ)}; db c3"}, None),
        ("rec_callee_above", "call KW", {"KW": f"db 8d 44 24 04; db c7 40 04 {_le(_KZ)}; db c3"}, None),
        ("rec_callee_global", "db 89 25 00 0f 70 00; call KW",
         {"KW": f"db a1 00 0f 70 00; db c7 40 04 {_le(_KZ)}; db c3"}, None)):
    for _dv in (True, False):
        _c = ("Z_" if _dv else "Z0_") + _n + ("" if _dv else "_control")
        FX19_CASES[_c] = _fx19_stub(_m, dict(_ks), div=_dv, post=_post) + (_dv,)
        AUD17A_STUB.add(_c)
        if _post is not None:
            CASE_FS0[_c] = 0x40  # (the caller's record, whose handler cell F writes after the unregistration)
CASES.update(FX19_CASES)
FX19_CFRAME = {"Z_cframe_write", "Z_cframe_leave"}
FX19_CFRAME_COST = {"Z0_cframe_write_control", "Z0_cframe_leave_control"}
FX19_REFUSED = {"Z_rec_callee_read", "Z_rec_callee_arg", "Z_chain_below", "Z_chain_below_handed", "Z_rec_callee_global"}
# their controls: the same code on both sides, refused whatever the other side does (the registered record's cell
# among a callee's, the chain's value where a callee or F may use it)
FX19_COST = {"Z0_rec_callee_read_control", "Z0_rec_callee_arg_control", "Z0_chain_below_control",
             "Z0_chain_below_handed_control", "Z0_rec_callee_global_control"}
FX19_ABOVE, FX19_ABOVE_COST = {"Z_rec_callee_above"}, {"Z0_rec_callee_above_control"}

# (unit aud19a) a case for fx17's mutant fnstsw_mem_off, which no case took out (Y_fnstsw_mem's other side runs `fnstsw
# ax`, which FPSTAT_CTL's state tells apart first): `fnstsw word ptr [esp]` on one side, three nops on the other, then
# the same `fld dword [g1]; fstp dword [g2]`, after which nothing of the fnstsw is left in the state (C1, C0..C3, FOP,
# FDP and FIP the fstp's): the word stored, popped into eax, the only difference. Refused (the store), as it must be.
_FLS19 = "db d9 05 10 0f 70 00; db d9 1d 14 0f 70 00"
AUD19A_CASES["Q_fnstsw_mem_reset"] = ("db 51; " + _Y18 + "; db dd 3c 24; " + _FLS19 + "; db 58; db c3",
                                      "db 51; " + _Y18 + "; db 90; db 90; db 90; " + _FLS19 + "; db 58; db c3", {}, True)
CASES["Q_fnstsw_mem_reset"] = AUD19A_CASES["Q_fnstsw_mem_reset"]


def aud19a_pins():
    """(unit aud19a) [(name, why it fails or None)]: pins for fx17's checks that its mutants showed no test takes out."""
    out = []
    # P_aud19a_fp_reads: a callee's x87 reads P_fx17_fp_reads does not hold: stmxcsr (0f ae /3, x87_kind by its bytes:
    # MXCSR is no x87 state, but its form is on the table with rd), fxsave, fnsave, fnstenv (not nested), fnstsw to
    # memory (no idiom), `test ah, 0x02` (C1) and `test ah, 0x38` (TOP) after the compare (fp_idiom's mask 0x45), and
    # sahf with a flag live after its jp (fp_idiom's flags dead in the successors): each may read; the idiom with sahf
    # and jp, its flags dead and eax written, reads none (the control)
    bad = []
    cmp_ = "db d9 e8; db d8 1d 18 0f 70 00; db df e0; "  # fld1; fcomp dword [g3]; fnstsw ax
    for n_, text, want in (("stmxcsr", "db 0f ae 5c 24 fc; ret", True), ("fxsave", "db 0f ae 04 24; ret", True),
                           ("fnsave", "db dd 34 24; ret", True), ("fnstenv", "db d9 74 24 e4; ret", True),
                           ("fnstsw_m2", "db d9 e8; db d8 1d 18 0f 70 00; db dd 7c 24 fc; ret", True),
                           ("test_c1", cmp_ + "db f6 c4 02; db 75 03; db 31 c0; ret; db b8 01 00 00 00; ret", True),
                           ("test_top", cmp_ + "db f6 c4 38; db 75 03; db 31 c0; ret; db b8 01 00 00 00; ret", True),
                           ("sahf_live", cmp_ + "db 9e; db 7a 03; db 31 c0; ret; db 7c 01; db 90; db 31 c0; ret", True),
                           ("sahf_idiom", cmp_ + "db 9e; db 7a 03; db 31 c0; ret; db 31 c0; db 40; ret", False)):
        img, _ = image("call KA; ret", {"KA": text})
        D.clear_image_caches()
        w_ = D.fp_reads(img, BASE + SLOTS[0])
        if (w_ is not None) != want:
            bad.append(f"{n_}: " + (f"may read ({w_[:100]})" if w_ else "reads none"))
    if D.FPSTAT[0]:
        out.append(("P_aud19a_fp_reads", "; ".join(bad) or None))
    # P_aud19a_fs_val: Exec.fs_val in each instruction that copies a register (fx17's Y_fs_empty_copy holds fld's and
    # fstp's together only; fx17's handover leaves fxch's case open: the Emu has no #IS): after `fxch st(1)`, `fld
    # st(1)` and `fst st(1)` each register written holds a node of the entry value (femp, the indefinite where it was
    # empty), not the entry register's own; after `fld1; fxch st(1)` st0 is femp's, st1 fld1's value as it is
    bad = []
    for n_, text, want in (("fxch", "db d9 c9; ret", {0: "femp", 1: "femp"}), ("fld_st1", "db d9 c1; ret", {0: "femp"}),
                           ("fst_st1", "db dd d1; ret", {1: "femp"}),
                           ("fld1_fxch", "db d9 e8; db d9 c9; ret", {0: "femp", 1: "fconst"})):
        img, n = image(text, {})
        D.clear_image_caches()
        f = D.Func(img, BASE, n, "orig", jtab=True)
        regs = {r: D.mk("in", (0, r)) for r in D.R32 if r != "esp"}
        regs["esp"] = D.lin({D.ESP0: 1}, 0)
        ex = D.Exec(f, "o", 0, {"regs": regs, "flags": D.mk("flin", (0,)), "fsh": D.mk("fsh0")},
                    types.SimpleNamespace(escape=f.escape))
        ex.run()
        kind = lambda v: kind(D.INFO[v][2][0]) if D.INFO[v][0] == "fpv" else D.INFO[v][0]  # (FPSTAT_PUSH's node)
        got = {i: kind(ex.stack[-1 - i]) for i in want}
        if got != want:
            bad.append(f"{n_}: {got}")
    if D.FPSTAT[0]:
        out.append(("P_aud19a_fs_val", "; ".join(bad) or None))
    # P_aud19a_chain_forms: seh_why's move-only rule by its own reason, for the forms fx17's cases have refused by
    # another check first: a load through the chain's value (`mov ecx, [eax + 4]`, the caller's record's handler), the
    # chain's value stored to a global, pushed with esp's position not known (after `sub esp, eax`); the controls,
    # pushed and popped into a register, and copied from register to register, are moves
    bad = []
    for n_, text, want in (("load_through", "db 64 a1 00 00 00 00; db 8b 48 04; ret", True),
                           ("to_global", "db 64 a1 00 00 00 00; db a3 00 0f 70 00; ret", True),
                           ("push_esp_unknown", "push ebp; db 89 e5; db 29 c4; db 64 a1 00 00 00 00; db 50; "
                            "db 58; db 89 ec; pop ebp; ret", True),
                           ("push_pop", "db 64 a1 00 00 00 00; db 50; db 59; ret", False),
                           ("reg_copy", "db 64 8b 0d 00 00 00 00; db 89 ca; ret", False)):
        img, n = image(text, {})
        D.clear_image_caches()
        try:
            f = D.Func(img, BASE, n, "orig", jtab=True)
            why = D.seh_why(f)
        except D.Unproven as e:
            why = str(e)
        moved = why is not None and "used other than moved" in why
        if moved != want:
            bad.append(f"{n_}: " + (why[:120] if why else "accepted"))
    if D.SEH_HANDLER[0]:
        out.append(("P_aud19a_chain_forms", "; ".join(bad) or None))
    return out


def _cpuid_bad():
    """(unit aud19a; unit fx18) P_aud19a_fault_cpuid's failures: P_fx17_fault_kernel's shape (F and G hand a callee
    different flags, ZF, and loop after the call) with a callee whose first instruction is cpuid (#UD where there is
    none, as ins_may_end has it; #GP where the system turns CPUID faulting on) or rdtsc (#GP with CR4.TSD set): the
    fault's handler (the caller's) is handed flags not compared unless FAULT_KERNEL counts them (unit fx18,
    FAULT_CPUID: the integrator's ruling); and the control, a callee `nop; ret`, proved"""
    bad = []
    for n_, k_ in (("cpuid", "db 0f a2; db c3"), ("rdtsc", "db 0f 31; db c3")):
        ok, why = prove("db 39 c0; call KD; LP:; jmp LP", "db 39 d8; call KD; LP:; jmp LP", {"KD": k_}, True)
        if ok:
            bad.append(f"{n_}: proved")
    ok, why = prove("db 39 c0; call KD; LP:; jmp LP", "db 39 d8; call KD; LP:; jmp LP", {"KD": "db 90; db c3"}, True)
    if not ok:
        bad.append(f"control (nop) refused: {why[:120]}")
    return bad


def aud19a_open_pins():
    """(unit aud19a) [(name, why it fails or None)], expected failures (AUD19A_OPEN's kind, not runnable: the Emu
    raises no #UD or #GP). P_aud19a_fault_cpuid (_cpuid_bad): open with FAULT_CPUID off (unit fx18: a pin of
    fx18_pins with it on)"""
    if D.FAULT_KERNEL[0] and D.FAULT_CTX[0] and D.FAULT_DEEP[0] and not D.FAULT_CPUID[0]:
        return [("P_aud19a_fault_cpuid", "; ".join(_cpuid_bad()) or None)]
    return []


def fx18_pins():
    """(unit fx18) [(name, why it fails or None)]. P_aud19a_fault_cpuid with FAULT_CPUID (the integrator's ruling:
    cpuid and rdtsc in FAULT_KERNEL's list) and FAULT_KERNEL, FAULT_CTX, FAULT_DEEP on: refused, the control proved."""
    out = []
    if D.FAULT_KERNEL[0] and D.FAULT_CTX[0] and D.FAULT_DEEP[0] and D.FAULT_CPUID[0]:
        out.append(("P_aud19a_fault_cpuid", "; ".join(_cpuid_bad()) or None))
    if getattr(D, "FPSTAT", [False])[0] and D.FAULT_KERNEL[0] and D.FAULT_CPUID[0]:
        # P_fx18_cpuid_x87 (for fx18's mutant fp_read_cpuid): X_fs_call_prior's compare (C0 and C3 differ) before a
        # call to a callee whose first instruction is cpuid or rdtsc, F looping after it: the fault's handler is handed
        # an x87 status not compared unless fp_read_why takes them as reads; the control, `nop; ret`, proved
        bad = []
        pre = ("db d9 e8; db d9 e8; db de d9; call KD; LP:; jmp LP", "db d9 e8; db d9 ee; db de d9; call KD; LP:; jmp LP")
        for n_, k_ in (("cpuid", "db 0f a2; db c3"), ("rdtsc", "db 0f 31; db c3"), ("control", "db 90; db c3")):
            ok, why = prove(pre[0], pre[1], {"KD": k_}, True)
            if ok != (n_ == "control"):
                bad.append(f"{n_}: {'proved' if ok else 'refused: ' + why[:120]}")
        out.append(("P_fx18_cpuid_x87", "; ".join(bad) or None))
    return out


def fx17_pins():
    """(unit fx17) [(name, why it fails or None)]. P_fx17_x87_forms: FX17_X87_REFUSED's forms refused by X87_FORMS
    (Exec's refusal names the table), and x87_kind finds every escape opcode d8-df and wait."""
    out, bad = [], []
    for n, ins in FX17_X87_REFUSED.items():
        text = "db 51; " + ins + "; db 58; db c3"
        ok, why = prove(text, text, {}, True)
        if ok or "X87_FORMS" not in why:
            bad.append(f"{n}: " + ("proved" if ok else f"refused for another reason ({why[:120]})"))
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for op in list(range(0xD8, 0xE0)) + [0x9B]:
        for i in md.disasm(bytes([op, 0xC1, 0x90, 0x90]), 0x1000):
            if D.x87_kind(i) != "x87":
                bad.append(f"x87_kind({i.mnemonic} {i.op_str}) = {D.x87_kind(i)}")
            break
    out.append(("P_fx17_x87_forms", "; ".join(bad) or None))
    # P_fx17_fp_reads: fp_read_why, the one source of the reads, on a callee's code (fp_reads): an MMX instruction
    # (movd from mm0: the x87 register's bits; emms: the tags), a division, an fnstsw whose scan meets a call, fincstp,
    # a callee's callee's fnstenv, int3, and cli, `mov eax, cr0`, `mov ds, ax` and `in al, dx` (a trap's handler, a
    # #GP's at CPL 3, gets FloatSave: oe_kernel's) may read the state its caller left; a push and pop, the compare
    # idiom and fxam
    # read none of it (the controls)
    bad = []
    for n_, text, want in (("movd_mm", "db 0f 7e c0; ret", True), ("emms", "db 0f 77; ret", True),
                           ("div", _Y18DIV + "; ret", True), ("fincstp", "db d9 f7; ret", True),
                           ("idiom_call", "db d9 e8; db d8 1d 18 0f 70 00; db df e0; call KB; db 31 c0; ret", True),
                           ("nested", "call KE; ret", True), ("trap", "db cc; ret", True),
                           ("cli", "db fa; ret", True), ("cr0", "db 0f 20 c0; ret", True), ("mov_ds", "db 8e d8; ret", True),
                           ("in", "db ec; ret", True),
                           ("push_pop", "db d9 e8; db dd d8; ret", False),
                           ("idiom", "db d9 e8; db d8 1d 18 0f 70 00; db df e0; db f6 c4 41; db 75 03; db 31 c0; ret; "
                            "db b8 01 00 00 00; ret", False),
                           ("fxam", "db d9 e8; db d9 e5; db dd d8; ret", False)):
        img, _ = image("call KA; ret", {"KA": text, "KB": "db a3 00 0f 70 00; ret", "KE": "db d9 74 24 e0; ret"})
        D.clear_image_caches()
        w_ = D.fp_reads(img, BASE + SLOTS[0])
        if (w_ is not None) != want:
            bad.append(f"{n_}: " + (f"may read ({w_[:100]})" if w_ else "reads none"))
    if D.FPSTAT[0]:
        out.append(("P_fx17_fp_reads", "; ".join(bad) or None))
    # P_fx17_ctl (FPSTAT_CTL, the integrator's ruling on aud18a's point 1: not runnable, the CPU and the Emu keep C1):
    # after `fnstsw ax` and `fnstsw [esp]` the state holds C1 as a function of the state before (fc1) and C0, C2, C3 as
    # an undefined result's (FPSTAT_UNDEF's symbol, fund0), not the compare's; after a later fld1 C1 is fld1's again
    bad = []
    for n_, text, want in (("ax", "db d9 e8; db d8 1d 18 0f 70 00; db df e0; ret", True),
                           ("m2", "db d9 e8; db d8 1d 18 0f 70 00; db dd 3c 24; ret", True),
                           ("after", "db d9 e8; db d8 1d 18 0f 70 00; db df e0; db d9 e8; ret", False)):
        img, n = image(text, {})
        D.clear_image_caches()
        f = D.Func(img, BASE, n, "orig", jtab=True)
        regs = {r: D.mk("in", (0, r)) for r in D.R32 if r != "esp"}
        regs["esp"] = D.lin({D.ESP0: 1}, 0)
        res = D.Exec(f, "o", 0, {"regs": regs, "flags": D.mk("flin", (0,)), "fsh": D.mk("fsh0")},
                     types.SimpleNamespace(escape=f.escape)).run()
        kids = D.INFO[res.fsh][2]
        has_c1 = any(D.INFO[k][0] == "fc1" for k in kids)
        c023 = D.INFO[kids[1]][0]
        if has_c1 != want or (want and c023 != ("fund0" if D.FPSTAT_UNDEF[0] else "fund")):
            bad.append(f"{n_}: C1 {'a function of the state before' if has_c1 else 'kept'}, C0/C2/C3 {c023}")
    if D.FPSTAT[0] and D.FPSTAT_CTL[0]:
        out.append(("P_fx17_ctl", "; ".join(bad) or None))
    # P_fx17_fault_kernel (FAULT_KERNEL; not runnable, the Emu raises no #GP): the flags F and G hand a callee differ (ZF)
    # and F loops after the call; a callee whose first instruction enters the kernel or a handler (`mov eax, cr0`,
    # `mov ds, ax`: #GP at CPL 3, the handler handed EFLAGS) must be refused, one that does not (a nop) proved
    bad = []
    for n_, k_, want in (("cr0", "db 0f 20 c0; db c3", False), ("mov_ds", "db 8e d8; db c3", False),
                         ("nop", "db 90; db c3", True)):
        ok, why = prove("db 39 c0; call KD; LP:; jmp LP", "db 39 d8; call KD; LP:; jmp LP", {"KD": k_}, True)
        if ok != want:
            bad.append(f"{n_}: " + ("proved" if ok else f"refused ({why[:100]})"))
    if D.FAULT_KERNEL[0] and D.FAULT_CTX[0] and D.FAULT_DEEP[0]:  # (the flags a callee is given: FAULT_DEEP's walk)
        out.append(("P_fx17_fault_kernel", "; ".join(bad) or None))
    return out


# Run with dfequiv's FLAGS_RET off (on by default since 2026-12-29): the control's two sides return different flags
# (CF: `cmp eax, K` and K + 1 before KFR, which keeps every flag, and dec keeps CF), which FLAGS_RET compares at the
# ret, rightly; the Emu compares eax and the global only, and the control is about the branch on dec's own ZF
RET_FLAGS_OFF = {"F0_call_dec_zf_control"}


# (unit fx7) refusal pins: callees given nothing whose instruction no concrete pair here can show (a 16-bit control
# transfer the Emu cannot follow, a privileged instruction, a fault): OWN_ESP's check (oe_summary) must refuse each,
# with the table and without it (then F4's 0x66 and 0x67 checks, oe_kernel and FAULT_ESP do). Run when OWN_ESP is on
# and no case is named; R_div_fault with FAULT_ESP on only
FX7_REFUSE = {
    "R_leave16": "push ebp; db 89 e5; db 66 c9; ret",  # leave with 0x66: sp = bp, pop bp (2 bytes)
    "R_ret16": "db 66 c3",  # ret with 0x66: pops 2 bytes, ip 16-bit
    "R_call16": "db 66 e8 00 00; ret",  # call rel16: pushes 2 bytes
    "R_jmp16": "db 66 eb 00; ret",  # jmp with 0x66: eip truncated to 16 bits
    "R_jcc16": "test eax, eax; db 66 74 00; ret",  # je with 0x66
    "R_loop_cx": "mov ecx, 1; db 67 e2 fd; ret",  # loop with 0x67: counts in cx
    "R_mov_cr0": "db 0f 20 c0; ret",  # mov eax, cr0
    "R_mov_dr7": "db 0f 21 f8; ret",  # mov eax, dr7
    "R_mov_ss": "db 8e d0; ret",  # mov ss, eax
    "R_mov_fs": "db 8e e0; ret",  # mov fs, eax (unit aud9a: once only Exec.wr_reg's KeyError)
    "R_pop_es": "db 6a 23; db 07; ret",  # pop es
    "R_xsetbv": "db 0f 01 d1; ret",
    "R_rdpmc": "db 0f 33; ret",
    "R_div_fault": "mov ecx, [0x700f04]; xor edx, edx; mov eax, 1; db f7 f1; xor eax, eax; xor edx, edx; ret",
}


def refusal_pins():
    """(unit fx7) [(name, why it fails or None)] for FX7_REFUSE."""
    out = []
    for name, text in FX7_REFUSE.items():
        if name == "R_div_fault" and not D.FAULT_ESP[0]:
            continue
        ks = {"K12R": text}
        img, _ = image("call K12R; ret", ks)
        D.clear_image_caches()
        why = D.oe_summary(img, BASE + SLOTS[0])[0]
        out.append((name, why))
    return out


# (unit aud10a) open refusal pins, expected failures (XFAIL while OWN_ESP's check accepts each, with FAULT_ESP on): a
# legacy SSE instruction with a 16-byte memory operand raises #GP unless the address is 16-aligned (movaps; andps,
# orps and the rest of the packed forms the table takes), a fault whose handler gets the CONTEXT with esp as a
# division's does. FAULT_ESP takes only the SIMD floating-point exceptions (never_ends lists movaps, andps and orps),
# while dfequiv's own model of movaps in the function proved does not assume the alignment fault away (al16, "SSE
# 16-byte moves"). No concrete pair here can show the handler (the Emu has no SEH dispatch)
AUD10A_REFUSE = {
    "R_movaps_align": "db 0f 28 44 24 04; xor eax, eax; ret",  # movaps xmm0, [esp+4]: esp0 + 4 aligned or #GP
    "R_movaps_store_align": "db 0f 29 44 24 f0; xor eax, eax; ret",  # movaps [esp-0x10], xmm0
    "R_andps_align": "db 0f 54 44 24 04; xor eax, eax; ret",  # andps xmm0, [esp+4]
}


# (unit aud10a) refusal pins of FAULT_ESP, closed (with FAULT_ESP on; refused by the table too for some): idiv's and
# aam's #DE (aam 0) and the SSE arithmetic's exceptions on the table (unit aud10a's text mutants found no case that
# failed with either clause of oe_may_fault taken out but div's)
AUD10A_FAULT = {
    "R_idiv_fault": "mov ecx, [0x700f04]; xor edx, edx; mov eax, 1; db f7 f9; xor eax, eax; xor edx, edx; ret",
    "R_aam_fault": "mov eax, [0x700f04]; db d4 00; xor eax, eax; ret",
    "R_mulps_fault": "db 0f 59 c1; xor eax, eax; ret",
    "R_addss_fault": "db f3 0f 58 c1; xor eax, eax; ret",
    "R_sqrtss_fault": "db f3 0f 51 c1; xor eax, eax; ret",
    "R_cmpltps_fault": "db 0f c2 c1 01; xor eax, eax; ret",
}


# (unit fx8) FAULT_ALIGN's pins, the rest of the family (with the table off: OE_FORMS refuses most of them first, so they
# run with it on and off), and its control: movups's operand need not be aligned (accepted with the table off; refused
# by it: no callee of the game uses it)
FX8_ALIGN = {
    "R_xorps_align": "db 0f 57 44 24 04; xor eax, eax; ret",  # xorps xmm0, [esp+4]
    "R_shufps_align": "db 0f c6 44 24 04 00; xor eax, eax; ret",  # shufps xmm0, [esp+4], 0
    "R_unpcklps_align": "db 0f 14 44 24 04; xor eax, eax; ret",  # unpcklps xmm0, [esp+4]
    "R_movdqa_align": "db 66 0f 6f 44 24 04; xor eax, eax; ret",  # movdqa xmm0, [esp+4]
    "R_movapd_align": "db 66 0f 28 44 24 04; xor eax, eax; ret",  # movapd xmm0, [esp+4]
    "R_pshufd_align": "db 66 0f 70 44 24 04 00; xor eax, eax; ret",  # pshufd xmm0, [esp+4], 0
    "R_movntps_align": "db 0f 2b 44 24 f0; xor eax, eax; ret",  # movntps [esp-0x10], xmm0
    "R_fxrstor_align": "db 0f ae 8c 24 00 fe ff ff; xor eax, eax; ret",  # fxrstor [esp-0x200]
}
FX8_ALIGN_OK = {"R0_movups_control": "db 0f 10 44 24 04; xor eax, eax; ret"}  # movups xmm0, [esp+4]


def aud10a_pins():
    """(unit aud10a) [(name, open, why it is refused or None)] for AUD10A_FAULT (open False) and AUD10A_REFUSE (open
    True: an expected failure while accepted; unit fx8: closed with FAULT_ALIGN, and FX8_ALIGN's with it)."""
    out = []
    align = getattr(D, "FAULT_ALIGN", [False])[0]
    mxcsr = hasattr(D, "OE_FAULT_NOXMM")  # (unit fx9: fxrstor's MXCSR #GP, whatever FAULT_ALIGN)
    for open_, pins in ((False, AUD10A_FAULT), (not align, AUD10A_REFUSE), (not (align or D.OE_TABLE[0]), FX8_ALIGN)):
        for name, text in pins.items():
            open_ = open_ and not (mxcsr and name == "R_fxrstor_align")
            ks = {"K12R": text}
            img, _ = image("call K12R; ret", ks)
            D.clear_image_caches()
            out.append((name, open_, D.oe_summary(img, BASE + SLOTS[0])[0]))
    return out


# (unit aud13a) open refusal pins, expected failures (XFAIL while OWN_ESP's check accepts each, with FAULT_ESP on): a
# LOCK prefix before a REP prefix. Capstone keeps one prefix of each group, the last, so `f0 f3 a5` decodes as `rep
# movsd` with no lock in ins.prefix, and OE_FORMS's prefix check and oe_may_fault see the instruction without it; the
# CPU raises #UD for LOCK on any instruction that is not a lockable read-modify-write of memory (SDM vol. 2, LOCK),
# whatever other prefixes it has: a fault whose handler gets the CONTEXT with esp, as a division's. No concrete pair can
# show it (the Emu runs the instruction as capstone decodes it, and has no SEH dispatch)
AUD13A_REFUSE = {
    "R_lock_rep_movsd": "mov esi, 0x700f00; mov edi, 0x700f40; mov ecx, 1; db f0 f3 a5; xor eax, eax; xor ecx, ecx; "
                        "xor esi, esi; xor edi, edi; ret",  # lock rep movsd
    "R_lock_rep_stosb": "mov edi, 0x700f40; mov ecx, 1; xor eax, eax; db f0 f3 aa; xor ecx, ecx; xor edi, edi; ret",
    "R_lock_rep_mov": "mov eax, 0x700f40; db f0 f3 89 00; xor eax, eax; ret",  # lock rep mov [eax], eax
    "R_lock_repne_xor": "db f0 f2 31 c0; ret",  # lock repne xor eax, eax (a register destination)
}


def aud13a_pins():
    """(unit aud13a) [(name, why it is refused or None)] for AUD13A_REFUSE: open, an expected failure while accepted."""
    out = []
    for name, text in AUD13A_REFUSE.items():
        img, _ = image("call K12R; ret", {"K12R": text})
        D.clear_image_caches()
        out.append((name, D.oe_summary(img, BASE + SLOTS[0])[0]))
    return out


def fx8_pins():
    """(unit fx8) [(name, why it fails or None)]: CALL_EBP's part in jt_stack_check, with CALL_EBP and CALLEE_SAVED on.
    K15A's pop is not shown (pop_shown's decoding, jt_stack_check, refuses its `leave` with ebp not known after K13H,
    which does not keep ebp): N_ebp_callee_leave's callee, whose own analysis saved_kept's check refuses first."""
    out = []
    if CALL_EBP[0] and D.CALLEE_SAVED[0]:
        o, _, ks, _ = CASES["N_ebp_callee_leave"]
        img, _ = image(o, ks)
        D.clear_image_caches()
        pop = D.callee_pop(img, slot(N15A, "K15A"))
        # (unit fx12: the pop walks refuse it too since they follow ebp's depth, so pop_shown and the walk are each
        # asked alone: jt_stack_check's CALL_EBP part is pop_shown's guard, unit aud15a's mutate12 jtsc_ebp)
        D.clear_image_caches()
        shown = D.pop_shown(img, slot(N15A, "K15A"))
        D.clear_image_caches()
        walk = D.callee_pop_walk(img, slot(N15A, "K15A")) if hasattr(D, "pop_walk") else None
        out.append(("P_ebp_callee_leave_pop", None if pop is None and shown is None and walk is None else
                    f"K15A's pop {pop}, shown {shown}, walked {walk}"))
    if hasattr(D, "ebp_kept"):
        # (CALL_EBP reads saved_kept: every way a callee may change ebp shows it not kept, a 16-bit or conditional write,
        # an exchange, a pop of another slot among them; a frame that restores it shows it kept)
        forms = {"mov ebp, eax": "mov ebp, eax; ret", "xchg ebp, eax": "db 95; ret",
                 "pop of another slot": "push ebp; mov ebp, [esp+8]; db 83 c4 04; ret", "mov bp, ax": "db 66 8b e8; ret",
                 "cmove ebp, eax": "db 0f 44 e8; ret", "lea ebp, [esp+4]": "db 8d 6c 24 04; ret", "inc ebp": "db 45; ret",
                 "xadd ebp, eax": "db 0f c1 c5; ret", "pops in the wrong order": "push eax; push ebp; db 5d; db 5d; ret"}
        bad = []
        for what, k in list(forms.items()) + [("leave", None), ("push ebp; pop ebp", None)]:
            text = k or ("push ebp; mov ebp, esp; db c9; ret" if what == "leave" else "push ebp; mov ebp, esp; pop ebp; ret")
            img, _ = image("call KX; ret", {"KX": text})
            D.clear_image_caches()
            if ("ebp" in D.saved_kept(img, BASE + SLOTS[0])) != (k is None):
                bad.append(what)
        out.append(("P_saved_kept_ebp", None if not bad else "saved_kept wrong for: " + ", ".join(bad)))
    if getattr(D, "END_ALIGN", [False])[0] and D.GUESS_RETURNS[0]:
        # (END_ALIGN: a callee with movaps on an operand not known aligned is not shown to return, callee_returns)
        img, _ = image("call K12R; ret", {"K12R": AUD10A_REFUSE["R_movaps_align"]})
        D.clear_image_caches()
        why = D.callee_returns(img, BASE + SLOTS[0])
        out.append(("P_movaps_may_end", None if why else "callee_returns shows a callee with movaps returning"))
    return out


# (unit fx11, after unit aud14a's AUD14A_OPEN) the one classifier, ikind, on instructions from their bytes, and
# prefix_hidden's answer (kind_why's: a name its bytes do not bear out, a 16-bit transfer, an indirect one through
# memory not of 4 bytes): {bytes: (ikind, refused)}
FX11_KINDS = {
    # 16-bit transfers (0x66: EIP truncated, a 2-byte push; 0x67: a 16-bit address, cx)
    "66e8fc08": ("call", True), "66e9fc08": ("jmp", True), "660f84fc08": ("jcc", True), "6674fc": ("jcc", True),
    "66ff248500104000": ("jmp", True), "66ffd0": ("call", True), "66e300": ("jecxz", True), "66e2fe": ("loop", True),
    "67e300": ("jecxz", True), "67ff20": ("jmp", True), "66c20400": ("ret", True), "66cb": ("retf", True),
    # a prefix capstone reads into the name, or a name its bytes do not bear out
    "f2eb00": ("jmp", True), "f27400": ("jcc", True), "f20f8400000000": ("jcc", True), "3eeb00": ("jmp", True),
    "3effe0": ("jmp", True), "f3c3": ("ret", True), "f2c3": ("ret", True), "f2e800000000": ("call", True),
    "3ee800000000": ("call", True), "f2ff248500104000": ("jmp", True), "ff1d00104000": ("callf", True),
    "ff2d00104000": ("jmpf", True), "f36c": ("io", True),
    # accepted: each kind as MSVC emits it, the SSE2 movsd (no string instruction), rep strings, LOCK on a write
    "e800000000": ("call", False), "ff1500104000": ("call", False), "ffd0": ("call", False), "eb00": ("jmp", False),
    "e900000000": ("jmp", False), "ff248500104000": ("jmp", False), "7400": ("jcc", False), "0f8f00000000": ("jcc", False),
    "e300": ("jecxz", False), "e2fe": ("loop", False), "c3": ("ret", False), "c20400": ("ret", False),
    "a5": ("string", False), "f3a5": ("string", False), "f3a6": ("string", False), "f2ae": ("string", False),
    "66a5": ("string", False), "66f3ab": ("string", False), "f20f10c1": ("other", False), "f20f1000": ("other", False),
    "50": ("push", False), "6a01": ("push", False), "6800100000": ("push", False), "ff30": ("push", False),
    "0fa0": ("push", False), "58": ("pop", False), "8f00": ("pop", False), "c9": ("leave", False),
    "c8100000": ("enter", False), "60": ("pusha", False), "9c": ("pushf", False), "9d": ("popf", False),
    "f390": ("other", False), "f00100": ("other", False), "8b00": ("other", False), "9a000000000000": ("callf", False),
}
# (unit fx11) aud14a's closed cases and the reason each must be refused with: the M_* kind_why's in the function proved;
# the G_* the guessed pop's (callee_pop gives none for a callee with a renamed branch: callee_pop_walk refuses it, and
# pop_shown's Func too), which guess_esp_check refuses at the `mov esp, ebp` after the call
FX11_REASONS = {"M_call16": "a 16-bit transfer", "M_jmp16": "a 16-bit transfer", "M_jcc16": "a 16-bit transfer",
                "M_jtab16": "a 16-bit transfer", "G_bnd_jmp_pop": "after a call whose pop is guessed",
                "G_bnd_jcc_pop": "after a call whose pop is guessed",
                "G_notrack_jmp_pop": "after a call whose pop is guessed"}


def fx11_pins():
    """(unit fx11) [(name, why it fails or None)]: the kinds from the bytes. P_kind_bytes: FX11_KINDS, ikind and
    prefix_hidden on each (name_kind too: an accepted instruction's name is of its bytes' kind). P_kind_reasons:
    AUD14A_CLOSED's cases UNPROVEN with kind_why's reason (FX11_REASONS). P_kind_walks: the walks outside Func read the
    kinds from the bytes and refuse a renamed branch: callee_pop_walk (offsetmatch's callee_pop before, which read
    `bnd jmp` as no branch and gave K25B's fall-through `ret 4`), callee_pop_read and stack_pop_read give no pop for
    K25B, K25J and K25T and 4 for K25B0, and clear_image_caches empties the walk's cache; entry_fate takes `bnd ret`
    and `bnd jmp` as code not decoded (it read them as no ret and no jump, and the bytes after them as the path).
    P_kind_names: kind_why's rules each alone, on names made here (a jcc,
    loop or string instruction named other than its bytes make it, an indirect jump through a word) and its reason for
    a prefix read into the name (which the kinds' disagreement refuses too)."""
    out = []
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True
    bad = []
    if not hasattr(D, "ikind"):
        out.append(("P_kind_bytes", "no ikind"))
    else:
        for hx, (want_k, want_r) in FX11_KINDS.items():
            ins = next(cs.disasm(bytes.fromhex(hx), 0x700000), None)
            if ins is None:
                bad.append(f"{hx}: not decoded")
                continue
            k, why = D.ikind(ins), D.prefix_hidden(cs, ins)
            if k != want_k or (why is not None) != want_r or (not want_r and D.name_kind(ins) != k):
                bad.append(f"{hx} `{ins.mnemonic} {ins.op_str}`: {k}, {why}")
        out.append(("P_kind_bytes", None if not bad else "; ".join(bad)))
    bad = []
    for name, want in FX11_REASONS.items():
        o, s_, ks, _ = CASES[name]
        got, why = prove(o, s_, ks, True)
        if got or want not in why:
            bad.append(f"{name}: {'PROVEN' if got else why[:80]}")
    out.append(("P_kind_reasons", None if not bad else "; ".join(bad)))
    bad = []
    if hasattr(D, "callee_pop_walk"):
        for k_, want in (("K25B", None), ("K25J", None), ("K25T", None), ("K25B0", 4)):
            img, _ = image("call KX; ret", {"KX": {"K25B": K25B, "K25J": K25J, "K25T": K25T, "K25B0": K25B0}[k_]})
            D.clear_image_caches()
            got = (D.callee_pop_walk(img, BASE + SLOTS[0]), D.callee_pop_read(img, BASE + SLOTS[0]),
                   D.stack_pop_read(img, BASE + SLOTS[0]))
            if got != (want, want, want):
                bad.append(f"{k_}: callee_pop_walk, callee_pop_read, stack_pop_read {got}")
            D.clear_image_caches()
            if getattr(D, "_POPWALK", None):
                bad.append("clear_image_caches leaves callee_pop_walk's cache (an image's id may be reused)")
        for text, want in (("db f2 c3; xor edx, edx; ret", "read"), ("ret; xor edx, edx; ret", "kept"),
                           ("db f2 eb 02; xor edx, edx; ret", "read"), ("db eb 02; xor edx, edx; ret", "kept")):
            img, _ = image(text, {})
            got = D.entry_fate(img, BASE, "edx")
            if got != want:
                bad.append(f"entry_fate `{text}`: {got}")
    else:
        bad.append("no callee_pop_walk")
    out.append(("P_kind_walks", None if not bad else "; ".join(bad)))
    bad = []
    if hasattr(D, "kind_why"):
        # (kind_why's rules one by one, each on an instruction no other rule refuses first: a name capstone 5.0.7 does
        # not give, made here, so the rule holds whatever the decoder's names; its reasons for the renamed forms)
        mem2 = types.SimpleNamespace(type=3, size=2)
        for hx, mn, ops, want in (("7400", "jne", [], "its bytes encode je"), ("e2fe", "loope", [], "its bytes encode loop"),
                                  ("f3a5", "movsd", [], "its bytes encode rep movsd"),
                                  ("a5", "rep movsd", [], "its bytes encode movsd"),
                                  ("66a5", "movsd", [], "its bytes encode movsw"),
                                  ("ff2485001040ff", "jmp", [mem2], "not of 4 bytes"), ("e800000000", "call", [], None),
                                  ("f3a5", "rep movsd", [], None)):
            fake = types.SimpleNamespace(mnemonic=mn, op_str="", bytes=bytes.fromhex(hx), operands=ops,
                                         reg_name=lambda r: "")
            got = D.kind_why(fake)
            if (want is None) != (got is None) or (want is not None and want not in got):
                bad.append(f"{hx} named `{mn}`: {got}")
        for hx in ("f2eb00", "3eeb00", "f3c3", "f2e800000000", "f36c"):
            ins = next(cs.disasm(bytes.fromhex(hx), 0x700000))
            if "reads into the name" not in (D.prefix_hidden(cs, ins) or ""):
                bad.append(f"{hx}: {D.prefix_hidden(cs, ins)}")
    else:
        bad.append("no kind_why")
    out.append(("P_kind_names", None if not bad else "; ".join(bad)))
    return out


# (unit aud15a) the walks on a callee's far return and xbegin: what each reads, and what the CPU does
AUD15A_WALKS = {
    # callee text: (the pop the CPU makes, for callee_pop_walk, callee_pop_read, stack_pop_read and pop_shown: None
    # also right, a pop not read)
    "K27R": (K27R, 4), "K27X": (K27X, 8),
    "K27I": ("db c7 44 24 04 23 00 00 00; db c7 44 24 08 02 02 00 00; db cf; ret 4", 8),  # iretd pops 12: a pop of 8
}
# entry_fate on edx: the CPU keeps it on the path the walk does not see ("written" is wrong: "kept" or "read" right)
AUD15A_FATE = {"retf": "db c7 44 24 04 23 00 00 00; db cb; xor edx, edx; ret",
               "xbegin": "db c7 f8 03 00 00 00; xor edx, edx; ret; ret"}


def aud15a_pins():
    """(unit aud15a) [(name, open, why it fails or None)]: P_far_walks (open, an expected failure until the walks
    follow a far return and xbegin): callee_pop_walk, callee_pop_read, stack_pop_read and pop_shown give each callee of
    AUD15A_WALKS its CPU's pop or none, and entry_fate does not take edx for written behind a retf or an xbegin."""
    bad = []
    for k_, (text, real) in AUD15A_WALKS.items():
        img, _ = image("call KX; ret", {"KX": text})
        D.clear_image_caches()
        t = BASE + SLOTS[0]
        got = {"callee_pop_walk": D.callee_pop_walk(img, t), "callee_pop_read": D.callee_pop_read(img, t),
               "stack_pop_read": D.stack_pop_read(img, t), "pop_shown": D.pop_shown(img, t)}
        bad += [f"{k_}: {w} {v} (the CPU pops {real})" for w, v in got.items() if v is not None and v != real]
    for k_, text in AUD15A_FATE.items():
        img, _ = image(text, {})
        D.clear_image_caches()
        if D.entry_fate(img, BASE, "edx") == "written":
            bad.append(f"entry_fate behind {k_}: written (the CPU keeps edx)")
    return [("P_far_walks", False, "; ".join(bad) or None)]  # (closed by unit fx12: every walk's dispatch)


# (unit aud16a) callees whose pop the walks must refuse to give, for P_walk_refusals: push ebp; mov ebp, esp; test ecx,
# ecx; jz X; L: push eax; dec edx; jnz L; mov esp, ebp; pop ebp; ret 4; X: mov esp, ebp; pop ebp; ret 8 (the CPU pops 4
# or 8); and push ebp; mov ebp, esp; push ecx; pop ebp; mov esp, ebp; pop ebp; ret 4 (esp from ecx at the ret)
AUD16A_REFUSED = {
    "states": "db 55; db 89 e5; db 85 c9; db 74 0a; db 50; db 4a; db 75 fc; db 89 ec; db 5d; db c2 04 00; "
              "db 89 ec; db 5d; db c2 08 00",
    "pop_ebp": "db 55; db 89 e5; db 51; db 5d; db 89 ec; db 5d; db c2 04 00"}


def aud16a_pins():
    """(unit aud16a) [(name, open, why it fails or None)]: P_seh_walks (open, an expected failure until the walks follow
    or refuse a handler's resumption): callee_pop_walk, callee_pop_read, stack_pop_read, pop_shown and callee_pop give
    K29D, whose handler resumes it at a `ret 8` when its divisor is 0 and which runs its `ret 4` otherwise, no pop (it
    pops 4 or 8 by its argument), and callee_returns does not show it returning (it may resume elsewhere)."""
    img, _ = image("call K29D; ret", {"K29D": K29D, "K29H": K29H})
    D.clear_image_caches()
    t = BASE + SLOTS[0]
    got = {"callee_pop_walk": D.callee_pop_walk(img, t), "callee_pop_read": D.callee_pop_read(img, t),
           "stack_pop_read": D.stack_pop_read(img, t), "pop_shown": D.pop_shown(img, t), "callee_pop": D.callee_pop(img, t)}
    bad = [f"K29D: {w} {v} (the CPU pops 4 or 8, by its divisor)" for w, v in got.items() if v is not None]
    out = [("P_seh_walks", not D.SEH_HANDLER[0], "; ".join(bad) or None)]  # (closed by unit fx13's SEH_HANDLER)
    # P_walk_refusals (unit aud16a, step 3: the checks of pop_walk that no test pinned; each passes now, and fails with
    # its check taken out): a loop whose depth changes is refused (POP_WALK_STATES: the walk stops with X's `ret 8` still
    # on its work list, so an answer then is the `ret 4` alone), and `pop ebp` forgets ebp's depth (else `mov esp, ebp`
    # behind it restores a depth ebp no longer holds)
    bad = []
    for k_, text in AUD16A_REFUSED.items():
        img, _ = image("call KX; ret", {"KX": text})
        D.clear_image_caches()
        t = BASE + SLOTS[0]
        got = {"callee_pop_walk": D.callee_pop_walk(img, t), "stack_pop_read": D.stack_pop_read(img, t),
               "callee_pop": D.callee_pop(img, t)}
        bad += [f"{k_}: {w} {v} (the walk must refuse)" for w, v in got.items() if v is not None]
    return out + [("P_walk_refusals", False, "; ".join(bad) or None)]

# (unit fx13) seh_why's rules, one callee each: (code, refused: True / accepted: False)
FX13_SEH_RULES = {
    "chain_store": ("db 64 a1 00 00 00 00; db 89 48 04; ret", True),  # mov eax, fs:[0]; mov [eax+4], ecx: a handler
    "chain_next_store": ("db 64 a1 00 00 00 00; db 8b 00; db 89 08; ret", True),  # the next record's next
    "tib_store": ("db 64 a1 18 00 00 00; db 89 20; ret", True),  # mov eax, fs:[0x18]; mov [eax], esp
    "tib_index": ("db 64 a1 18 00 00 00; db 89 0c 10; ret", True),  # mov [eax + edx], ecx: an offset not known
    "fs_index": ("db 64 89 08; ret", True),  # mov fs:[eax], ecx
    "fs_const": ("db 64 c7 05 00 00 00 00 00 0f 70 00; ret", True),  # mov fs:[0], 0x700f00: a record in a global
    "reg_not_stub": ("db 68 00 0a 70 00; db 64 ff 35 00 00 00 00; db 64 89 25 00 00 00 00; db 8b 04 24; "
                     "db 64 a3 00 00 00 00; db 83 c4 08; ret", True),  # a registration of 0x700a00 (no stub)
    "reg_unknown_handler": ("db 51; db 64 ff 35 00 00 00 00; db 64 89 25 00 00 00 00; db 8b 04 24; "
                            "db 64 a3 00 00 00 00; db 83 c4 08; ret", True),  # its handler ecx, not known
    "reg_next_not_chain": ("db 68 00 0a 70 00; db 51; db 64 89 25 00 00 00 00; db 83 c4 08; ret", True),
    "restore_chain": ("db 64 a1 00 00 00 00; db 64 a3 00 00 00 00; ret", False),  # fs:[0] set to its own value
    "restore_unknown": ("db 8b 44 24 04; db 64 a3 00 00 00 00; ret", "SEH_RESTORE"),  # an argument: SEH_RESTORE's
    "fs_half": ("db 64 66 89 0d 00 00 00 00; ret", True),  # mov word ptr fs:[0], cx
    "fs_high_half": ("db 64 66 89 0d 02 00 00 00; ret", True),  # mov word ptr fs:[2], cx: fs:[0]'s high half
    "tib_byte3": ("db 64 a1 18 00 00 00; db 88 48 03; ret", True),  # mov [eax + 3], cl: fs:[0]'s top byte
    "fs_word4": ("db 64 66 89 0d 04 00 00 00; ret", False),  # fs:[4] (the stack's base): not fs:[0]
    "esp_tib": ("db 64 a1 18 00 00 00; db 8d 60 04; db 51; ret", True),  # lea esp, [eax + 4]; push ecx: fs:[0]
    "esp_tib_mov": ("db 64 8b 25 18 00 00 00; db 51; ret", True),  # mov esp, fs:[0x18]
    "fs_self": ("db 64 89 0d 18 00 00 00; ret", True),  # mov fs:[0x18], ecx: the self pointer the dispatcher reads
    "tib_self_byte": ("db 64 a1 18 00 00 00; db 88 48 1b; ret", True),  # its top byte through the TIB's address
    "fs_other_field": ("db 64 89 0d 08 00 00 00; ret", False),  # fs:[8] (the stack's limit): no handler
    "maskmov_fs": ("db 64 66 0f f7 c1; ret", "decode"),  # fs: maskmovdqu, a store at fs:[edi]: prefix_hidden first
    # a TIB address followed through what the code does with it (derived: any offset)
    "tib_derived": ("db 64 a1 18 00 00 00; db 83 c0 00; db 89 20; ret", True),  # add eax, 0; mov [eax], esp
    "tib_join": ("db 64 a1 18 00 00 00; db 85 c9; je LT; db 89 d8; LT:; db 89 20; ret", True),  # eax the TIB's or ebx
    "tib_global": ("db 64 a1 18 00 00 00; db a3 00 0f 70 00; db 8b 0d 00 0f 70 00; db 89 21; ret", True),
    "tib_to_callee": ("db 64 a1 18 00 00 00; call KY; ret", True, {"KY": "ret"}),  # the callee may store through eax
    "tib_returned": ("call KY; db 89 20; ret", True, {"KY": "db 64 a1 18 00 00 00; ret"}),  # KY returns it
    "tib_returned_ecx": ("call KY; db 89 20; ret", False, {"KY": "db 64 8b 0d 18 00 00 00; ret"}),  # in ecx: eax not
    "tib_tail": ("db 64 a1 18 00 00 00; jmp KY", True, {"KY": "db 89 20; ret"}),  # handed on to a tail callee
    "fs_movs": ("db 64 f3 a5; ret", False),  # rep movsd from fs:[esi]: esi, edi, ecx no TIB address
    "tib_field_read": ("db 64 a1 18 00 00 00; db 8b 40 04; db 89 08; ret", False),  # mov eax, [eax+4] (the stack base)
}


# (unit fx14) seh_why takes no fs: form but the chain's load and store (`mov r32, fs:[0]`, `mov fs:[0], r32`, `push` and
# `pop fs:[0]`): the TIB's other fields are refused, and a TIB address is had only from a callee of those (none)
FX13_SEH_RULES.update({k: (FX13_SEH_RULES[k][0], True) for k in ("fs_word4", "fs_other_field", "fs_movs",
                                                                "tib_field_read")})
FX13_SEH_RULES["tib_returned_ecx"] = ("call KY; db 89 20; ret", False, {"KY": "db 64 8b 0d 00 00 00 00; ret"})  # chain
# (unit fx14) the chain's value in a register a callee reads (mov ecx, fs:[0]; call KZ, which writes the record's handler
# cell through ecx): seh_why's chaincall (the chain handed in a frame cell is aud17a's G_chain_callee)
FX13_SEH_RULES["chain_in_reg_call"] = ("db 64 8b 0d 00 00 00 00; call KZ; ret", True, {"KZ": "db 89 41 04; ret"})
# (unit fx14) the rules fx13's TIB cases pinned, with the TIB's fs: forms now refused first, on the chain's value: a
# join of the chain and another value, then a store through it (join); the chain handed to a tail callee in ecx, which
# writes the record's handler cell through it (tail); esp set from the chain, then a push (esp)
FX13_SEH_RULES.update({
    "chain_join_store": ("db 64 a1 00 00 00 00; test ecx, ecx; db 74 02; db 89 d8; db 89 50 04; ret", True),
    "chain_tail": ("db 64 8b 0d 00 00 00 00; jmp KZ", True, {"KZ": "db 89 41 04; ret"}),
    "chain_esp": ("db 64 a1 00 00 00 00; db 8d 60 08; db 6a 00; db 8d 64 24 04; ret", True),
    # (the chain returned by a direct callee in eax, then a store through it: seh_rtib)
    "chain_returned_store": ("call KY; db 89 48 04; ret", True, {"KY": "db 64 a1 00 00 00 00; ret"}),
    # (two levels: KYM, with no fs: operand, returns what KY returns, the chain: seh_rtib through KYM; callee names sort
    # after KX, the rule's slot)
    "chain_two_levels": ("call KYM; db 89 48 04; ret", True, {"KYM": "call KY; ret", "KY": "db 64 a1 00 00 00 00; ret"})})


FX13_REAL = r"""
import sys
sys.path.insert(0, sys.argv[1])
import dfequiv as D
ctx = D.Ctx()
bad = []
# (unit fx19, decision 189: DynoScene's and ConvexMesh's constructors refused with SEH_CALLEE_FRAME, the cost paid;
# without it ConvexMesh's too, their virtual call's argument cells, 64 bytes, holding the registered record)
cf = "SEH_HANDLER" if D.SEH_CALLEE_FRAME[0] else None
for a, want in ((0x432390, None), (0x599620, cf), (0x59f180, None), (0x5acec0, "SEH_HANDLER"),
                (0x5acf70, "SEH_HANDLER"), (0x5840e0, "SEH_HANDLER"), (0x592590, "SEH_HANDLER")):
    ra = int(ctx.report[f"{a:#x}"]["recomp"], 16)
    for side, img, s0, n in (("orig", ctx.orig_img, a, ctx.sizes.get(a)), ("ours", ctx.ours_img, ra, ctx.our_size(ra))):
        try:
            D.Func(img, s0, n or 0x400, side, jtab=True) if want is None else None
            why = D.seh_gate(img, s0)
        except D.Unproven as e:
            why = str(e)
        if (want is None) != (why is None) or (want and want not in why):
            bad.append(f"{side} {s0:#x}: {why!r}, wanted {want}")
if D.seh_gate(ctx.orig_img, 0x5b8f6c) is None:
    bad.append("__SEH_prolog passed the gate")
print("BAD " + "; ".join(bad) if bad else "OK")
"""


def fx13_real_pin():
    """(unit fx13) P_seh_real: on the two exes (when build/report.json is there; else not run): seh_why accepts the five
    functions only dfequiv proves that register a C++ EH frame (ButtonWall::InitTargetHolder, DynoScene::DynoScene,
    SphereGeom::Clone, the two ConvexMesh constructors; the ConvexMesh ones restore after a virtual call: esp's depth
    from the end) on both sides, and refuses CpuDetectFeatures (_except_handler3) and 0x592590 (a FuncInfo with try
    blocks) with SEH_HANDLER; seh_gate refuses __SEH_prolog. In a process of its own (Ctx sets the module's images).
    (Unit fx19, decision 189: DynoScene's and the ConvexMesh constructors refused with SEH_CALLEE_FRAME, as paid; with
    --no-seh-callee-frame DynoScene's accepted, the ConvexMesh ones refused, their virtual call's 64 argument bytes
    holding the registered record.)"""
    import subprocess
    tools = os.path.dirname(os.path.abspath(D.__file__))
    if not D.SEH_HANDLER[0] or not os.path.exists(os.path.join(tools, "..", "build", "report.json")):
        return []
    env = dict(os.environ, DFEQUIV_NO_SEH_RESTORE="" if D.SEH_RESTORE[0] else "1",
               DFEQUIV_NO_SEH_CALLEE_FRAME="" if D.SEH_CALLEE_FRAME[0] else "1")
    if D.SEH_RESTORE[0]:
        env.pop("DFEQUIV_NO_SEH_RESTORE")
    if D.SEH_CALLEE_FRAME[0]:
        env.pop("DFEQUIV_NO_SEH_CALLEE_FRAME")
    r = subprocess.run([sys.executable, "-B", "-c", FX13_REAL, tools], capture_output=True, text=True, env=env)
    out = (r.stdout.strip().splitlines() or [r.stderr[-400:]])[-1]
    return [("P_seh_real", None if out == "OK" else out[:600])]


# (unit fx16) SEH_SCOPE on the original exe (the CRT's own code: no bytes of it in the repository): 0x5ba0e9, the CRT's SSE2
# test (as a callee, seh_deep, and as the function proved, Func; `__try { movapd xmm0, xmm1 } __except (1) { }`: its
# filter 0x5ba10a `xor eax, eax; inc eax; ret`, its handler 0x5ba10e `mov esp, [ebp - 0x18]`, then `or [ebp - 4], -1; call __SEH_epilog; ret`), accepted with its callees' facts
# shown (no callee but the pinned ones), and its mutants (Patched images of the exe, as --selftest makes them), each
# refused: a handler resuming at another ret (the table's handler pointed at int3 padding, 0x4c4611, given
# `mov esp, [ebp - 0x18]; call __SEH_epilog; ret 4`), a filter returning -1 (`or eax, -1; ret`), the scope table
# in a writable section (the push's address 0x639090, .data), the epilog missing on its one path (the call
# nopped), __SEH_prolog not the pinned routine (a byte of it changed: then its callers' epilog call is no frame's),
# __ValidateEH3RN's `call [VirtualQuery]` pointed at InterlockedExchange's IAT slot (its pin's import field)
FX16_REAL = r"""
import sys
sys.path.insert(0, sys.argv[1])
import dfequiv as D
ctx = D.Ctx()
img, F, bad = ctx.orig_img, 0x5ba0e9, []
def rel(at, tgt):
    v = (tgt - (at + 5)) & 0xFFFFFFFF
    return {at + 1 + i: (v >> (8 * i)) & 0xFF for i in range(4)}
def verdict(im):
    D.clear_image_caches()
    w = D.seh_deep(im, F)
    try:
        D.Func(im, F, 0x35, "frame")  # (the frame as the function proved: Func's SEH_DEEP loop)
        wf = None
    except D.Unproven as ex:
        wf = str(ex)
    return w if w is not None else wf, D.seh_scope_why(im, F + 7)[0]
w, w2 = verdict(img)
if w is not None or w2 is not None:
    bad.append(f"control refused: {w} / {w2}")
fake = {0x4c4611: 0x8b, 0x4c4612: 0x65, 0x4c4613: 0xe8, 0x4c4614: 0xe8, 0x4c4619: 0xc2, 0x4c461a: 0x04, 0x4c461b: 0x00}
fake.update(rel(0x4c4614, 0x5b8fa7))
fake.update({0x5f1958 + 8 + i: (0x4c4611 >> (8 * i)) & 0xFF for i in range(4)})
muts = {"handler_ret4": (fake, "rets pop"),
        "filter_minus1": ({0x5ba10a: 0x83, 0x5ba10b: 0xc8, 0x5ba10c: 0xff}, "may return 0xffffffff"),
        "table_written": ({0x5ba0ec + i: (0x639090 >> (8 * i)) & 0xFF for i in range(4)}, "not writable"),
        "epilog_missing": ({0x5ba118 + i: 0x90 for i in range(5)}, "a ret while the frame's record is registered"),
        "prolog_changed": ({0x5b8f78: 0x8b, 0x5b8f79: 0x44, 0x5b8f7a: 0x24, 0x5b8f7b: 0x14}, ""),
        "import_swapped": ({0x5c0111 + 0xb5 + i: (0x5c7064 >> (8 * i)) & 0xFF for i in range(4)}, "")}
for name, (patch, want) in muts.items():
    w, w2 = verdict(D.Patched(img, patch))
    if w is None or (want and want not in (w2 or "")):
        bad.append(f"{name}: {w!r} / {w2!r}, wanted a refusal ({want})")
D.clear_image_caches()
if D.seh_gate(img, 0x5b8f6c) is None:
    bad.append("__SEH_prolog passed the gate alone")
print("BAD " + "; ".join(bad) if bad else "OK")
"""


def fx16_real_pin():
    """(unit fx16) P_seh_scope: FX16_REAL on the original exe (when build/report.json is there; else not run), in a
    process of its own (Ctx sets the module's images). With SEH_SCOPE off (--no-seh-scope) the control is refused
    (seh_deep reaches __SEH_prolog): an expected failure, XFAIL."""
    import subprocess
    tools = os.path.dirname(os.path.abspath(D.__file__))
    if not D.SEH_HANDLER[0] or not D.SEH_DEEP[0] or not os.path.exists(os.path.join(tools, "..", "build", "report.json")):
        return []
    env = dict(os.environ)
    for sw, var in (("SEH_SCOPE", "DFEQUIV_NO_SEH_SCOPE"), ("SEH_RESTORE", "DFEQUIV_NO_SEH_RESTORE"),
                    ("CODE_RO", "DFEQUIV_NO_CODE_RO")):
        env.pop(var, None)
        if not getattr(D, sw)[0]:
            env[var] = "1"
    env.pop("DFEQUIV_SEH_SCOPE_ABI", None)
    env.pop("DFEQUIV_SEH_SCOPE", None)
    if D.SEH_SCOPE[0]:
        env["DFEQUIV_SEH_SCOPE"] = "1"  # (unit fx17: SEH_SCOPE off by default)
    if D.SEH_SCOPE_ABI[0]:
        env["DFEQUIV_SEH_SCOPE_ABI"] = "1"
    r = subprocess.run([sys.executable, "-B", "-c", FX16_REAL, tools], capture_output=True, text=True, env=env)
    out = (r.stdout.strip().splitlines() or [r.stderr[-400:]])[-1]
    return [("P_seh_scope", None if out == "OK" else out[:600])]


def fx13_stub_pin():
    """(unit fx13) P_seh_stub: a registration of a C++ EH stub eh_stub_why accepts, in a synthetic image (its handler's
    name, ___CxxFrameHandler, given for the pin: lib_names and _img_side stood in): KF a VC7.1 FuncInfo (one state, no
    try blocks), KU its unwind map, KH `mov eax, KF ; jmp KJ`. Accepted: registered with the chain as its next, then
    restored. Refused: the next not the chain (ecx), the stub jumping elsewhere (to KU: not ___CxxFrameHandler), the
    handler cell written after the registration (SEH_RESTORE), try blocks in the FuncInfo. Why it fails, or None."""
    kf, kh, kj, ku = (BASE + SLOTS[i] for i in range(4))
    le = lambda v: " ".join(f"{b:02x}" for b in (v & 0xFFFFFFFF).to_bytes(4, "little"))
    fi = lambda ntry: (f"db 20 05 93 19 01 00 00 00 {le(ku)} {le(ntry)} {le(ku if ntry else 0)} 00 00 00 00 "
                       f"00 00 00 00")
    reg = lambda nxt, more="": (f"db 68 {le(kh)}; {nxt}; db 64 89 25 00 00 00 00; {more}db 8b 04 24; "
                                f"db 64 a3 00 00 00 00; db 83 c4 08; ret")
    chain = "db 64 ff 35 00 00 00 00"
    cases = {
        "stub_ok": (reg(chain), f"db b8 {le(kf)}; jmp KJ", fi(0), False),
        "stub_next_not_chain": (reg("db 51"), f"db b8 {le(kf)}; jmp KJ", fi(0), True),
        "stub_not_cxx": (reg(chain), f"db b8 {le(kf)}; jmp KU", fi(0), True),
        "stub_handler_written": (reg(chain, f"db c7 44 24 04 {le(kj)}; "), f"db b8 {le(kf)}; jmp KJ", fi(0), True),
        "stub_try": (reg(chain), f"db b8 {le(kf)}; jmp KJ", fi(1), True),
        "stub_framex": (reg(chain, "db 89 0c 84; "), f"db b8 {le(kf)}; jmp KJ", fi(0), True),  # mov [esp+eax*4], ecx
    }
    bad = []
    names, side, restore = D.lib_names, D._img_side, D.SEH_RESTORE[0]
    try:
        D.lib_names = lambda: [{kj: "___CxxFrameHandler"}, {kj: "___CxxFrameHandler"}]
        D._img_side = lambda image: 0
        D.SEH_RESTORE[0] = True
        for k_, (kx, stub, finfo, refused) in cases.items():
            img, _ = image("call KX; ret", {"KF": finfo, "KH": stub, "KJ": "ret",
                                            "KU": "db ff ff ff ff 00 00 00 00", "KX": kx})
            D.clear_image_caches()
            t = BASE + SLOTS[4]
            gate = D.seh_gate(img, t)
            try:
                D.callee_func(img, t, 0x100)
                fw = None
            except D.Unproven as e:
                fw = str(e)
            for w, why in (("seh_gate", gate), ("Func", fw)):
                if refused and (why is None or "SEH_" not in why):
                    bad.append(f"{k_}: {w} accepted ({why!r})")
                elif not refused and why is not None:
                    bad.append(f"{k_}: {w} refused ({why[:160]})")
    finally:
        D.lib_names, D._img_side, D.SEH_RESTORE[0] = names, side, restore
        D.clear_image_caches()
    return "; ".join(bad) or None


def fx13_ctx_pin():
    """(unit fx13) P_ctx_points: FAULT_CTX at the points other than a division by a register: an aligned SSE load whose
    address is not shown aligned (#GP; FAULT_ALIGN) with ecx dead there, 7 on one side and 8 on the other: refused, the
    same 7: proved; a division by a constant the block shows (`mov edi, 3; cdq; idiv edi`, no fault) with ecx 7 / 8:
    proved (fault_point and div_safe); the same with the register or the flags set in the block before (gp_edge, gp_flags:
    refused; the same values: proved), the flags set in the block (gp_flags_blk), an idiv by -1 (it may fault:
    INT_MIN / -1) with the flags set before, and a flag left undefined in the block before (`test eax, 5`: AF; the same
    code on both sides, refused at the edge by flags_live_mask, as CreatureManager::ProcessNodeLOS is).
    Why it fails, or None."""
    bad = []
    gp = "mov ecx, {v}; db 0f 28 00; xor ecx, ecx; ret"  # movaps xmm0, [eax]
    dv = "mov ecx, {v}; mov edi, 3; db 99; db f7 ff; xor ecx, ecx; xor edx, edx; ret"  # cdq; idiv edi
    # (the values from the block before: Func.liveness, flags_live_in and flags_live_mask make the point read them,
    # so they are compared at the edge; else a register is a dead value of each side's, the flags one of the block's)
    gpe = "mov ecx, {v}; jmp LE; LE:; db 0f 28 00; xor ecx, ecx; ret"
    gpf = "cmp eax, {v}; jmp LE; LE:; db 0f 28 00; xor ecx, ecx; ret"
    gpb = "cmp eax, {v}; db 0f 28 00; xor ecx, ecx; ret"  # (the flags set in the block)
    gpu = "db a9 0{v} 00 00 00; jmp LE; LE:; db 0f 28 00; xor ecx, ecx; ret"  # test eax, 5: AF undefined at the point
    dm1 = "cmp eax, {v}; jmp LE; LE:; db bf ff ff ff ff; db 99; db f7 ff; xor ecx, ecx; xor edx, edx; ret"  # idiv by -1
    cases = [("gp_dead", gp, 7, 8, False, D.FAULT_ALIGN[0]), ("gp_same", gp, 7, 7, True, True),
             ("div_const", dv, 7, 8, True, True), ("gp_edge", gpe, 7, 8, False, D.FAULT_ALIGN[0]),
             ("gp_edge_same", gpe, 7, 7, True, D.FAULT_ALIGN[0]), ("gp_flags", gpf, 1, 2, False, D.FAULT_ALIGN[0]),
             ("gp_flags_same", gpf, 1, 1, True, D.FAULT_ALIGN[0]), ("idiv_m1_flags", dm1, 1, 2, False, True),
             ("idiv_m1_same", dm1, 1, 1, True, True), ("gp_flags_blk", gpb, 1, 2, False, D.FAULT_ALIGN[0]),
             ("gp_flags_blk_same", gpb, 1, 1, True, D.FAULT_ALIGN[0]), ("gp_undef", gpu, 5, 5, False, D.FAULT_ALIGN[0])]
    for k_, text, a, b, want, run in cases:
        if not run:
            continue
        ok, why = prove(text.format(v=a), text.format(v=b), {}, True)
        if ok != want:
            bad.append(f"{k_}: {'PROVEN' if ok else why[:160]}")
    return "; ".join(bad) or None


def aud17a_pins():
    """(unit aud17a) [(name, why it fails or None)]: pins for checks of unit fx13's that no case failed without (unit
    aud17a's text mutants). P_aud17a_ctx (FAULT_CTX on): Exec's marker at a division div_safe does not clear (edx not
    known: an overflow; an idiv by -1 after cdq: INT_MIN / -1; an idiv with edx not cdq's) with ecx 7 / 8 in the block,
    and the x87 stack (fld1 / fldz) and an xmm register (xorps / movaps) differing at a division that may fault, each
    dead after: refused; the same values, and a division div_safe clears: proved. P_aud17a_stub (SEH_HANDLER on):
    eh_stub_why refuses a FuncInfo or its unwind map in a writable section, a FuncInfo magic other than VC7.1's and a
    stub in a writable section (fx13_stub_pin's stub_ok otherwise, asked as it asks). P_aud17a_tibcall (SEH_HANDLER
    on): the TIB's address in an argument cell alone at a call (`mov eax, 0` after the push: xor would keep it a
    derived TIB address) refused by seh_gate."""
    out = []
    if D.FAULT_CTX[0]:
        bad = []
        dv = "mov ecx, {v}; mov edi, 3; db 8b 54 24 04; db f7 f7; xor ecx, ecx; xor edx, edx; ret"  # edx [esp+4]
        ds = "mov ecx, {v}; mov edi, 3; xor edx, edx; db f7 f7; xor ecx, ecx; xor edx, edx; ret"  # (div_safe clears it)
        dm = "mov ecx, {v}; db bf ff ff ff ff; db 99; db f7 ff; xor ecx, ecx; xor edx, edx; ret"  # cdq; idiv by -1
        dh = "mov ecx, {v}; mov edi, 3; db 8b 54 24 04; db f7 ff; xor ecx, ecx; xor edx, edx; ret"  # idiv, edx not cdq's
        x8 = "db d9 {v}; db 8b 7c 24 04; xor edx, edx; db f7 f7; db dd d8; xor edx, edx; ret"  # fld1 / fldz; fstp st0
        xm = "db {v}; db 8b 7c 24 04; xor edx, edx; db f7 f7; db 0f 57 c0; xor edx, edx; ret"  # xmm0 at the division
        for k_, text, a, b, want in (("div_hi", dv, 7, 8, False), ("div_hi_same", dv, 7, 7, True),
                                     ("div_safe", ds, 7, 8, True), ("idiv_m1", dm, 7, 8, False),
                                     ("idiv_hi", dh, 7, 8, False), ("x87_dead", x8, "e8", "ee", False),
                                     ("x87_same", x8, "e8", "e8", True), ("xmm_dead", xm, "0f 57 c0", "0f 28 c1", False),
                                     ("xmm_same", xm, "0f 28 c1", "0f 28 c1", True)):
            ok, why = prove(text.format(v=a), text.format(v=b), {}, True)
            if ok != want:
                bad.append(f"{k_}: {'PROVEN' if ok else why[:160]}")
        out.append(("P_aud17a_ctx", "; ".join(bad) or None))
    if D.SEH_HANDLER[0]:
        bad = []
        kf, kh, kj, ku = (BASE + SLOTS[i] for i in range(4))
        le = lambda v: " ".join(f"{b:02x}" for b in (v & 0xFFFFFFFF).to_bytes(4, "little"))
        fi = lambda magic="20 05 93 19": f"db {magic} 01 00 00 00 {le(ku)} " + " ".join(["00"] * 16)
        kx = (f"db 68 {le(kh)}; db 64 ff 35 00 00 00 00; db 64 89 25 00 00 00 00; db 8b 04 24; db 64 a3 00 00 00 00; "
              "db 83 c4 08; ret")
        cases = {"stub_ok": (fi(), (), False), "stub_fi_rw": (fi(), ("KF",), True), "stub_um_rw": (fi(), ("KU",), True),
                 "stub_magic": (fi("22 05 93 19"), (), True), "stub_rw": (fi(), ("KH",), True)}
        names, side, restore, data = D.lib_names, D._img_side, D.SEH_RESTORE[0], set(DATA_CALLEES)
        try:
            D.lib_names = lambda: [{kj: "___CxxFrameHandler"}, {kj: "___CxxFrameHandler"}]
            D._img_side = lambda image: 0
            D.SEH_RESTORE[0] = True
            for k_, (finfo, rw, refused) in cases.items():
                DATA_CALLEES.clear()
                DATA_CALLEES.update(data | set(rw))
                img, _ = image("call KX; ret", {"KF": finfo, "KH": f"db b8 {le(kf)}; jmp KJ", "KJ": "ret",
                                                "KU": "db ff ff ff ff 00 00 00 00", "KX": kx})
                D.clear_image_caches()
                t = BASE + SLOTS[4]
                gate = D.seh_gate(img, t)
                try:
                    D.callee_func(img, t, 0x100)
                    fw = None
                except D.Unproven as e:
                    fw = str(e)
                for w, why in (("seh_gate", gate), ("Func", fw)):
                    if refused and (why is None or "SEH_" not in why):
                        bad.append(f"{k_}: {w} accepted ({why!r})")
                    elif not refused and why is not None:
                        bad.append(f"{k_}: {w} refused ({why[:160]})")
        finally:
            D.lib_names, D._img_side, D.SEH_RESTORE[0] = names, side, restore
            DATA_CALLEES.clear()
            DATA_CALLEES.update(data)
            D.clear_image_caches()
        out.append(("P_aud17a_stub", "; ".join(bad) or None))
        img, _ = image("call KX; ret", {"KA": "ret", "KC": "db 64 a1 18 00 00 00; ret",
                                        "KX": "call KC; push eax; db b8 00 00 00 00; call KA; db 83 c4 04; ret"})
        D.clear_image_caches()
        why = D.seh_gate(img, BASE + _tg(["KA", "KC", "KX"])["KX"])
        out.append(("P_aud17a_tibcall", None if why is not None and "SEH_HANDLER" in why
                    else f"the TIB's address in an argument cell at a call: seh_gate gives {why!r}"))
        D.clear_image_caches()
    return out


def fx14_pins():
    """(unit fx14) [(name, why it fails or None)]. P_fx14_fallend (the integrator's question from unit aud17b's audit of
    relocsafe: a listing that falls past its last byte): Func decodes each side from the image's bytes up to its own
    size (the original's Ghidra extent, ours' up to the next function, never the original cut at our length) and
    build_blocks refuses a path that reaches the end of what it decoded: a call whose callee returns (`push 0; call KG`,
    KG `ret 4`), a loop's last jcc (its fall-through) and a plain fall, each with other bytes behind the size; the same
    code with its ret inside the size decodes."""
    out, bad = [], []
    ks = {"KG": "db c2 04 00"}
    for k_, text, cut, want in (("call_end", "db 6a 00; call KG; mov eax, 1; ret", "db 6a 00; call KG", "falls off the end"),
                                ("jcc_end", "mov ecx, 3; db 49; db 75 fd; mov eax, 1; ret", "mov ecx, 3; db 49; db 75 fd",
                                 "conditional jump falls off the end"),
                                ("fall_end", "xor eax, eax; db 40; ret", "xor eax, eax; db 40", "falls off the end")):
        img, n = image(text, ks)
        _, m = image(cut, ks)
        D.clear_image_caches()
        try:
            D.Func(img, BASE, m, "orig", jtab=True)
            bad.append(f"{k_}: decoded past its size")
        except D.Unproven as e:
            if want not in str(e):
                bad.append(f"{k_}: refused for another reason ({str(e)[:100]})")
        try:
            D.Func(img, BASE, n, "orig", jtab=True)
        except D.Unproven as e:
            bad.append(f"{k_} whole: {str(e)[:100]}")
    out.append(("P_fx14_fallend", "; ".join(bad) or None))
    # P_fx14_code_span (aud17a's code_ok_span mutant): code_ok refuses bytes that run past their section's end
    bad = []
    img, _ = image("ret", {"KX": "db b8 00 00 00 00; db e9 00 00 00 00"})
    t = BASE + SLOTS[0]

    class _Cut(type(img)):  # (the section ends 3 bytes into the callee)
        def section(self, va):
            return (".text", BASE, t + 3, 0x60000020) if BASE <= va < t + 3 else None
    cut = copy.copy(img)
    cut.__class__ = _Cut
    if D.code_ok(cut, t, 5):
        bad.append("5 bytes across the section's end taken for code")
    if not D.code_ok(cut, t, 3):
        bad.append("control: 3 bytes inside refused")
    if D.CODE_RO[0]:  # (CODE_RO's: --no-code-ro takes it out)
        out.append(("P_fx14_code_span", "; ".join(bad) or None))
    # P_fx14_stub_rw (aud17a's eh_stub_code_ok_off, masked by the ".text" name check): is_eh_stub refuses a stub in a
    # section named .text that is writable
    bad = []

    class _RW(type(img)):
        def section(self, va):
            return (".text", BASE, BASE + 0x1000, 0xE0000020) if BASE <= va < BASE + 0x1000 else None
    rw = copy.copy(img)
    rw.__class__ = _RW
    if D.is_eh_stub(rw, t):
        bad.append("a stub in a writable .text taken")
    if not D.is_eh_stub(img, t):
        bad.append("control: the stub in a read-only .text refused")
    if D.CODE_RO[0]:
        out.append(("P_fx14_stub_rw", "; ".join(bad) or None))
    # P_fx14_access (EFFECTS): no function of dfequiv.py reads capstone's operand access or regs_access but ins_eff's
    # exempt ones, the mutant generators' (selftest's rw and independent, preesc_store_moves) and the reports'
    import ast
    tree = ast.parse(open(D.__file__).read())
    exempt = {"rw", "independent", "selftest", "selftest_aligned", "preesc_store_moves"}
    bad = []
    for node in ast.walk(tree):
        if isinstance(node, ast.FunctionDef) and node.name not in exempt:
            for n in ast.walk(node):
                if isinstance(n, ast.Attribute) and n.attr in ("access", "regs_access", "regs_read", "regs_write"):
                    bad.append(f"{node.name} (line {n.lineno}): .{n.attr}")
    out.append(("P_fx14_access", "; ".join(sorted(set(bad))) or None))
    # P_fx14_rows: ins_eff's rows for the instructions aud17a's cases read through capstone (each case is refused by
    # seh_why's fs: forms first, so the row alone is pinned here): fistp m32 writes its operand, reads none; xlatb reads
    # ebx and al, writes al; fnstsw ax writes ax only; a call writes every register, esp whole
    bad = []
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for hx, want in (("db1c24", lambda e: e.mwr and not e.mrd and not e.rd - {"esp"}),
                     ("d7", lambda e: {"eax", "ebx"} <= e.rd and "eax" in e.wr and "eax" not in e.full),
                     ("dfe0", lambda e: e.wr == {"eax"} and not e.full),
                     ("e800000000", lambda e: {"eax", "ecx", "edx", "ebx", "esi", "edi", "ebp"} <= e.wr
                      and e.full == {"esp"})):
        i_ = next(md.disasm(bytes.fromhex(hx), 0x1000))
        if not want(D.ins_eff(i_)):
            bad.append(f"{i_.mnemonic} {i_.op_str}")
    out.append(("P_fx14_rows", "; ".join(bad) or None))
    # P_fx14_fpstat: FPSTAT's parts no case observes (the Emu compares no x87 status at a ret): its ret half (a dead
    # compare on one side only, refused at the ret; proved with FPSTAT_RET off), the status carried across an edge (the
    # dead compare in block 0, a callee that reads the status its caller left called in block 1), fnstsw after a call
    # (the compare before the call is not the status word's: refused), `test ah, imm` with imm outside 0x45 (TOP) after
    # a dead x87 instruction on one side (refused), and with imm 0x41 (C0, C3: the compare's, proved); a tail jump's
    # status (FPSTAT_RET), a callee that reads it with fnstenv (FP_SAVE)
    bad = []
    rd = {"KS": "db 9b; db dd 7c 24 fc; db 0f b7 44 24 fc; ret"}  # (fwait; fnstsw [esp-4]; movzx eax, word [esp-4])
    cmp_ = "db d9 e8; db d9 ee; db de d9; "  # (fld1; fldz; fcompp)
    dead = "db d9 e8; db dd d8; "  # (fld1; fstp st(0))
    tst = "db df e0; db f6 c4 %02x; db 0f 95 c0; db 0f b6 c0; ret"  # (fnstsw ax; test ah, imm; setne al; movzx eax, al)
    fpr = D.FPSTAT_RET[0]
    for k_, o_, s_, ks_, want in (
            ("ret", cmp_ + "ret", "ret", {}, (False, True)),
            ("edge", cmp_ + "test ecx, ecx; db 74 00; call KS; ret", "test ecx, ecx; db 74 00; call KS; ret", rd,
             (False, False)),
            ("after_call", cmp_ + "call KT; " + tst % 0x41, cmp_ + "call KT; " + tst % 0x41, {"KT": cmp_ + "ret"},
             (False, False)),
            ("test_top", dead + cmp_ + tst % 0x38, cmp_ + tst % 0x38, {}, (False, False)),
            ("test_c0_control", dead + cmp_ + tst % 0x41, cmp_ + tst % 0x41, {}, (False, True)),
            ("tail", cmp_ + "jmp KT", "jmp KT", {"KT": "ret"}, (False, True)),  # (the status handed on by a tail jump)
            ("fnstenv", cmp_ + "call KE; ret", "call KE; ret", {"KE": "db d9 74 24 e0; ret"}, (False, False))):
        if k_ == "test_c0_control" and D.FPSTAT_PUSH[0] and not D.FPSTAT_ENTRY[0]:
            want = (False, False)  # (unit fx17: FPSTAT_PUSH's cost, the dead push first on one side: FX17_PUSH_COST;
            # unit fx18: none from decision 186's entry state, FPSTAT_ENTRY, the registers empty)
        try:
            for ret_, w_ in zip((True, False), want):
                D.FPSTAT_RET[0] = ret_
                ok_, why_ = prove(o_, s_, ks_, True)
                if ok_ != w_:
                    bad.append(f"{k_} (FPSTAT_RET {'on' if ret_ else 'off'}): " + ("proved" if ok_ else why_[:80]))
        finally:
            D.FPSTAT_RET[0] = fpr
    if D.FPSTAT[0]:  # (--no-fpstat takes it out)
        out.append(("P_fx14_fpstat", "; ".join(bad) or None))
    return out

def fx13_pins():
    """(unit fx13) [(name, why it fails or None)]. P_seh_rules: seh_why on a callee of each of its rules (FX13_SEH_RULES),
    asked through seh_gate (the walks' question) and through Func's decoding (callee_func's): a store through the chain
    or the TIB's address, an fs: store at an offset not known or of a constant, a registration whose handler is not a
    stub, not known, or whose next is not the chain, fs:[0] set to an argument (SEH_RESTORE) and fs: maskmovdqu refused;
    fs:[0] set back to its own value and a store at fs:[8] accepted. P_seh_gates: the walks that read a callee on their
    own refuse K29D (a registration of a handler that resumes): entry_fate "read", saved_kept nothing, and the calls
    whose pop may be guessed: pop_walk_esp (callee_pop_walk of a caller of K29D: no pop), jt_stack_check (callee_func of
    that caller raises), Exec.i_call (the function proved's call), and seh_gate on a callee whose path jumps back before
    its entry into a registration (its decoding does not reach what the walk read). P_code_ro: code_ok refuses a
    writable or a not executable range, and each decoder refuses a callee placed in .data (Func, decode_checked,
    entry_fate, seh_fs_free's walk stops). P_push16_depths: a 16-bit push refused by Func.depths and, with Func.depths'
    check out, by oe_min_depth (aud16a's point: each guarded only by the refusals upstream)."""
    out, bad = [], []
    # (--no-seh-handler: P_seh_rules and P_seh_gates not run; P_code_ro and P_push16_depths still are)
    saved = D.SEH_RESTORE[0]
    try:
        if not D.SEH_HANDLER[0]:
            raise StopIteration
        D.SEH_RESTORE[0] = True
        for k_, (text, refused, *more) in FX13_SEH_RULES.items():
            img, _ = image("call KX; ret", dict({"KX": text}, **(more[0] if more else {})))
            D.clear_image_caches()
            t = BASE + SLOTS[0]
            gate = D.seh_gate(img, t)
            try:
                D.callee_func(img, t, 0x100)
                fw = None
            except D.Unproven as e:
                fw = str(e)
            if refused == "decode":  # (refused by every decoding first, prefix_hidden: no walk reads past it)
                if fw is None or D.decode_checked(img, t)[1] is None:
                    bad.append(f"{k_}: decoded ({fw!r})")
                continue
            tag = refused if isinstance(refused, str) else "SEH_HANDLER"  # (refused by that half)
            for w, why in (("seh_gate", gate), ("Func", fw)):
                if refused and (why is None or tag not in why):
                    bad.append(f"{k_}: {w} accepted ({why!r})")
                elif not refused and why is not None:
                    bad.append(f"{k_}: {w} refused ({why[:120]})")
    except StopIteration:
        pass
    finally:
        D.SEH_RESTORE[0] = saved
        D.clear_image_caches()
    if D.SEH_HANDLER[0]:
        out.append(("P_seh_rules", "; ".join(bad) or None))
        out.append(("P_seh_stub", fx13_stub_pin()))
    bad = []
    img, _ = image("call K29D; ret", {"K29D": K29D, "K29H": K29H})
    D.clear_image_caches()
    t = BASE + SLOTS[0]
    if D.entry_fate(img, t, "edx") != "read":
        bad.append(f"entry_fate gives {D.entry_fate(img, t, 'edx')!r}")
    if D.saved_kept(img, t):
        bad.append(f"saved_kept gives {sorted(D.saved_kept(img, t))}")
    img, _ = image("call KC; ret", {"KC": "db 6a 00; call K29D; ret", "K29D": K29D, "K29H": K29H})
    D.clear_image_caches()
    kc = BASE + SLOTS[2]  # (K29D, K29H at SLOTS[0], SLOTS[1]: its code names them there)
    if D.callee_pop_walk(img, kc) is not None:
        bad.append(f"callee_pop_walk of K29D's caller: {D.callee_pop_walk(img, kc)}")
    try:
        D.callee_func(img, kc, 0x100)
        bad.append("callee_func of K29D's caller decoded (jt_stack_check passed over its call)")
    except D.Unproven as e:
        if "SEH_HANDLER" not in str(e):
            bad.append(f"callee_func of K29D's caller refused otherwise: {e}")
    if D.SEH_HANDLER[0]:  # (the function proved's own call to it: Exec.i_call's gate alone)
        ok, why = prove("db 6a 02; call K29D; ret", "db 6a 02; call K29D; ret", {"K29D": K29D, "K29H": K29H}, True)
        if ok or "SEH_HANDLER" not in why:
            bad.append(f"a call to K29D in the function proved: {'PROVEN' if ok else why[:160]}")
        # (a callee whose path jumps back, before its entry, into K29D's registration: __security_check_cookie's into
        # report_failure, which __SEH_prolog's; the Func decoding from KZB does not reach it, seh_fs_free's walk does)
        img, _ = image("call KZB; ret", {"K29D": K29D, "K29H": K29H, "KZB": "test ecx, ecx; jne LB; ret; LB:; jmp K29D"})
        why = D.seh_gate(img, BASE + SLOTS[2])
        if why is None or "does not reach" not in why:
            bad.append(f"a callee jumping back into a registration: seh_gate gives {why!r}")
        out.append(("P_seh_gates", "; ".join(bad) or None))
    if D.FAULT_CTX[0]:
        out.append(("P_ctx_points", fx13_ctx_pin()))
    bad = []
    if D.CODE_RO[0]:
        img, _ = image("call K32D; ret", {"K32D": "xor eax, eax; ret 4"})  # (DATA_CALLEES: in .data)
        D.clear_image_caches()
        t = BASE + SLOTS[0]
        if D.code_ok(img, t) or not D.code_ok(img, BASE):
            bad.append("code_ok on .data / .text")
        try:
            D.Func(img, t, 0x10, "callee")
            bad.append("Func decoded .data")
        except D.Unproven:
            pass
        if D.decode_checked(img, t)[1] is None:
            bad.append("decode_checked accepted .data")
        if D.entry_fate(img, t, "edx") != "read":
            bad.append("entry_fate read .data")
        if D.callee_pop_walk(img, t) is not None:
            bad.append("callee_pop_walk read .data")
        if D.seh_fs_free(img, t)[1] - {t}:
            bad.append("seh_fs_free walked on in .data")
        if D.saved_kept(img, t):
            bad.append(f"saved_kept read .data: {sorted(D.saved_kept(img, t))}")

        class RWX:  # (a section executable and writable)
            def section(self, va):
                return (".text", BASE, BASE + 0x1000, 0xE0000020)
        if D.code_ok(RWX(), BASE):
            bad.append("code_ok on a writable executable section")
    out.append(("P_code_ro", "; ".join(bad) or None))
    bad = []
    img, _ = image("call KX; ret", {"KX": "db 66 50; db 66 58; xor eax, eax; ret"})  # push ax; pop ax
    D.clear_image_caches()
    t = BASE + SLOTS[0]
    try:
        D.Func(img, t, 0x10, "callee")
        bad.append("Func.depths took a 16-bit push")
    except D.Unproven as e:
        if "16-bit" not in str(e):
            bad.append(f"refused otherwise: {e}")
    op16 = D.op16
    try:
        D.op16 = lambda ins: False  # (Func.depths' check out: its layer alone is oe_min_depth's)
        f = D.Func(img, t, 0x10, "callee")
    finally:
        D.op16 = op16
    try:
        D.oe_min_depth(f, f.depths() if False else [0, 4, 0, 0], [None] * 4)
        bad.append("oe_min_depth took a 16-bit push")
    except D.Unproven as e:
        if "16-bit" not in str(e):
            bad.append(f"oe_min_depth refused otherwise: {e}")
    out.append(("P_push16_depths", "; ".join(bad) or None))
    # P_seh_caches: the SEH check's caches, keyed by id(image), go where a new image is made (clear_image_caches: a
    # synthetic image may take a dead one's id; an entry left would answer for code it did not read)
    names = ("_SEH_FREE", "_SEH_GATE", "_SEH_PLAIN", "_SEH_RTIB")
    for n in names:
        getattr(D, n)[(-1, BASE)] = "stale"
    D.clear_image_caches()
    left = [n for n in names if (-1, BASE) in getattr(D, n)]
    out.append(("P_seh_caches", f"kept by clear_image_caches: {left}" if left else None))
    D.clear_image_caches()
    return out


# (unit fx12) the walks' dispatches, as dfequiv registers them (kind_table, KIND_WALKS) and its docstring lists them
FX12_WALKS = ("Func", "build_blocks", "find_table", "find_escape", "cookie_xors", "Func.depths", "frame_hi", "liveness",
              "flags_live_in", "flags_live_mask", "never_ends", "ins_may_end", "jt_stack_check", "guessed_calls",
              "pop_inferred", "pop_shown", "callee_pop_walk", "callee_pop_read", "stack_pop_decoded", "stack_pop_read",
              "entry_fate", "args_exact", "observable_inputs", "Exec.step", "guess_esp_check", "preesc_guard",
              "oe_kernel", "oe_min_depth", "_oe_flow", "_own_esp_check", "ins_flags", "flags_walk", "flags_kept",
              "shape_norm", "pair_shapes", "oe_form_why", "layout_shapes", "seh_why", "ins_eff", "fp_read_why",
              "seh_fs_free")
# (fx13: seh_why and seh_fs_free; fx14: ins_eff; fx17: fp_read_why, a far transfer or a trap a read of the x87 state)
# (unit fx12) a callee of each kind of dfequiv's FAR_FLOW (a transfer no walk follows), for P_kind_dispatch: each walk
# that reads code refuses it
FX12_LONG = "db 74 03; ret 4; " + "db 90; " * 500 + "ret 8"
FX12_STEP = "db 85 c9; db 74 02; db ff e0; ret 4; ret 8"
# (unit fx12, after unit aud15a's point: `push dword ptr [esp]; ret 4`, a pop of 0 on the CPU, proved as 4 with
# --no-pop-shown) callee text -> the pop the CPU makes (None: the walks must give none), and the controls, whose pop the
# walks must still read
FX12_DEPTH = {"db ff 34 24; ret 4": 0,
              # mov eax, esp; sub eax, 4; mov esp, eax; mov ecx, [esp+4]; mov [esp], ecx; ret 4 (a write of esp not
              # modelled: refused)
              "db 89 e0; db 83 e8 04; db 89 c4; db 8b 4c 24 04; db 89 0c 24; ret 4": 0,
              # pop ecx; pop eax; push ecx; call edx; ret 4: below the entry esp at the ret after a guess (pops are not
              # negative, so the real depth is lower still)
              "db 59; db 58; db 51; db ff d2; ret 4": None,
              # test eax, eax; je L; push eax; call ecx; jmp R; L: push dword ptr [esp]; R: ret 4: the path through the
              # guessed call walked first, the one through the copy (no guess, 4 below its entry) joining it at R
              "db 85 c0; db 74 05; db 50; db ff d1; db eb 03; db ff 34 24; ret 4": None,
              # a call whose pop is known (KZ: `ret`, 0) is no guess: the copy's depth 4 at the ret is the real one
              "call KZ; db ff 34 24; ret 4": 0,
              # push eax; pop ax (a 16-bit pop: esp 2 below the entry at the ret); push eax; pop esp (esp loaded)
              "db 50; db 66 58; ret 4": None, "db 50; db 5c; ret 4": None}
FX12_DEPTH0 = {"db 58; db 50; ret 4": 4, "db 55; db 8b ec; db 6a 01; db ff 10; db 8b e5; db 5d; ret 4": 4,
               "db 55; db 8b ec; db 83 e4 f0; db 83 ec 10; db 8b e5; db 5d; ret 8": 8,
               "db 6a 01; call KX; ret 4": 4,  # (KX: `ret 4`, a nested stdcall callee's pop taken)
               # 0x573f00's shape (push edx; push eax; call [ecx + 0x3c]; mov eax, 1; ret 4): 8 below the entry esp at
               # the ret after a guessed pop, which the written assumption (decision 156) makes the call's pop
               "db 52; db 50; db ff 51 3c; db b8 01 00 00 00; ret 4": 4,
               # 0x558670's tail: push ebp; mov ebp, esp; cmp [ebp+8], 0; je L; push edx; call [ecx+8]; L: pop ebp;
               # ret: a path through a guessed call and one without join at L at depths 8 and 4 (each checked at the
               # ret on its own; merged, they were refused)
               "db 55; db 8b ec; db 83 7d 08 00; db 74 04; db 52; db ff 51 08; db 5d; ret": 0}
# (unit fx12, after unit aud15a's point: the pop walks took a system call for an instruction that falls through, which no
# assumption covers; sysenter goes on at ntdll's KiFastSystemCallRet, a `ret` there) a callee of each trap, `ret 4`
# behind it, for P_walk_trap
FX12_TRAP = {"sysenter": "db 0f 34; ret 4", "syscall": "db 0f 05; ret 4", "int 2e": "db cd 2e; ret 4",
             "into": "db ce; ret 4", "int1": "db f1; ret 4", "int 3": "db cd 03; ret 4", "hlt": "db f4; ret 4",
             "ud2": "db 0f 0b; ret 4", "sysexit": "db 0f 35; ret 4", "bound": "db 62 00; ret 4"}
FX12_FAR_END = {"never_ends": "may_end", "ins_may_end": "leaves", "oe_kernel": "kernel", "fp_read_why": "read"}
FX12_FAR = {"retf": "db cb; ret", "retf 4": "db ca 04 00; ret", "iretd": "db cf; ret",
            "lcall": "db 9a 00 00 70 00 23 00; ret", "ljmp": "db ea 00 00 70 00 23 00; ret",
            "call m16:32": "db ff 18; ret", "jmp m16:32": "db ff 28; ret", "xbegin": "db c7 f8 00 00 00 00; ret"}
FX12_FAR_KIND = {"retf": "retf", "retf 4": "retf", "iretd": "iret", "lcall": "callf", "ljmp": "jmpf",
                 "call m16:32": "callf", "jmp m16:32": "jmpf", "xbegin": "xbegin"}


def _fx12_first(text):
    """(unit fx12) the first instruction of a callee text's bytes at BASE, decoded with detail"""
    img, _ = image(text, {})
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True
    return next(cs.disasm(bytes(img.read(BASE, 16)), BASE))


def _fx12_neutral(table, act):
    """(unit fx12) a copy of a walk's table taking every FAR_FLOW kind for act (a layer's refusal taken out)"""
    t = D.KindTable(table)
    t.walk = table.walk
    for k in D.FAR_FLOW.split():
        t[k] = act
    return t


def fx12_pins():
    """(unit fx12) [(name, why it fails or None)]. P_kind_dispatch (dfequiv's kind_table, by construction): the walks
    registered are FX12_WALKS, each naming every kind of IKINDS; a table that leaves a kind out is refused when it is
    made (so a kind added to IKINDS is a decision in every walk); ikind gives a kind of IKINDS for every opcode (one
    byte, 0f xx, with ModRM 00, c0 and f8, and ff /0-7); every function of dfequiv.py that reads a kind (ikind, _iform,
    rep_string) asks a table too (kact or kdo; the classifier's own helpers aside); every table takes each kind of
    FAR_FLOW for REFUSE, but the three that read it as the end it is (FX12_FAR_END: never_ends, ins_may_end,
    oe_kernel; the layers that refuse it in one walk are each pinned here, as a case refused by one is refused by the
    next); and on a callee of each kind of FAR_FLOW (FX12_FAR) Func's decoding raises Unproven, callee_pop_walk and
    stack_pop_read give no pop, entry_fate "read". Then the classifier's kind of each FAR_FLOW callee (FX12_FAR_KIND,
    FX12_TRAP's 'trap'), kdo raising on REFUSE, ikind raising on a kind not in IKINDS, and each layer that refuses a
    FAR_FLOW kind doing so alone, every other table's refusal taken out (_fx12_neutral): Func's decoding, build_blocks
    and Func.depths on each callee; jt_stack_check and pop_shown on retf's, which with every refusal out decodes (the
    control). A text mutant taking one layer's refusal out is otherwise masked by the next."""
    import ast
    bad = []
    if tuple(D.KIND_WALKS) != FX12_WALKS:
        bad.append(f"walks registered {sorted(set(D.KIND_WALKS) ^ set(FX12_WALKS))} differ from FX12_WALKS")
    for w, t in D.KIND_WALKS.items():
        if set(t) != set(D.IKINDS) or len(t) != len(D.IKINDS):
            bad.append(f"{w}: its table does not name every kind")
    far = ("retf", "iret", "callf", "jmpf", "xbegin", "trap")
    if set(D.FAR_FLOW.split()) != set(far):
        bad.append(f"FAR_FLOW is {D.FAR_FLOW!r}")
    for w, t in D.KIND_WALKS.items():
        for k in far:
            if t.get(k) != FX12_FAR_END.get(w, D.REFUSE):
                bad.append(f"{w}: {k} taken for {t.get(k)!r}")
    try:
        D.kind_table("P_kind_dispatch", own=" ".join(D.IKINDS[1:]))
        bad.append("kind_table made a table without 'ret'")
    except AssertionError:
        pass
    D.KIND_WALKS.pop("P_kind_dispatch", None)
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True
    seqs = [bytes([op, m]) for op in range(256) for m in (0x00, 0xC0, 0xF8)]
    seqs += [bytes([0x0F, op, m]) for op in range(256) for m in (0x00, 0xC0, 0xF8)]
    seqs += [bytes([0xFF, 8 * r]) for r in range(8)]
    for b in seqs:
        ins = next(cs.disasm(b + bytes(14), BASE), None)
        if ins is None:
            continue
        try:
            D.ikind(ins)
        except AssertionError as e:
            bad.append(f"{b.hex()}: {e}")
    tree = ast.parse(open(D.__file__).read())
    readers, tables = {"ikind", "_iform", "rep_string"}, {"kact", "kdo"}
    helpers = {"ikind", "_iform", "rep_string", "kind_why", "kact", "kdo"}
    for node in ast.walk(tree):
        if isinstance(node, ast.FunctionDef) and node.name not in helpers:
            called = {n.func.id for n in ast.walk(node) if isinstance(n, ast.Call) and isinstance(n.func, ast.Name)}
            if called & readers and not called & tables:
                bad.append(f"{node.name} (line {node.lineno}) reads a kind and asks no table")
    for k_, text in FX12_FAR.items():
        img, _ = image(text, {})
        D.clear_image_caches()
        try:
            D.Func(img, BASE, 0x40, "callee")
            bad.append(f"{k_}: Func decoded it")
        except D.Unproven:
            pass
        got = {"callee_pop_walk": D.callee_pop_walk(img, BASE), "stack_pop_read": D.stack_pop_read(img, BASE)}
        bad += [f"{k_}: {w} {v}" for w, v in got.items() if v is not None]
        if D.entry_fate(img, BASE, "edx") != "read":
            bad.append(f"{k_}: entry_fate {D.entry_fate(img, BASE, 'edx')}")
    # each FAR_FLOW callee's kind as the classifier gives it (FX12_FAR_KIND, FX12_TRAP: 'trap'); kdo raising on REFUSE
    # (Unproven, or the walk's own exception); a kind not in IKINDS raising in ikind
    for k_, text in list(FX12_FAR.items()) + list(FX12_TRAP.items()):
        want = FX12_FAR_KIND.get(k_, "trap")
        if D.ikind(_fx12_first(text)) != want:
            bad.append(f"{k_}: ikind {D.ikind(_fx12_first(text))}, not {want}")
    retf = _fx12_first(FX12_FAR["retf"])
    for table, exc in ((D.K_STACK, D.Unproven), (D.K_EXEC, D.Unsupported)):
        try:
            D.kdo(table, retf, "", exc if exc is not D.Unproven else None)
            bad.append(f"kdo({table.walk}) did not raise on retf")
        except exc:
            pass
    saved = D._IKIND1[0xC9]
    D._IKIND1[0xC9] = "P_kind_dispatch"
    try:
        D.ikind(_fx12_first("db c9; ret"))
        bad.append("ikind gave a kind not in IKINDS")
    except AssertionError:
        pass
    finally:
        D._IKIND1[0xC9] = saved
    # each layer of Func refuses alone (its decoding, build_blocks, Func.depths: every other table's refusal of FAR_FLOW
    # taken out); with every refusal out (a control: retf then decodes), jt_stack_check over the decoding and pop_shown
    # refuse it with theirs alone
    real = {n: t for n, t in vars(D).items() if isinstance(t, D.KindTable)}
    def alone(*keep):
        for n, t in real.items():
            act = next((a for a in ("fall", "other") if a in t.values()), None)
            setattr(D, n, t if n in keep or act is None else _fx12_neutral(t, act))
        D.clear_image_caches()
    try:
        for keep in ("K_FUNC", "K_BLOCKS", "K_DEPTHS"):
            alone(keep)
            for k_, text in list(FX12_FAR.items()) + list(FX12_TRAP.items()):
                img, _ = image(text, {})
                D.clear_image_caches()
                try:
                    D.Func(img, BASE, 0x40, "callee")
                    bad.append(f"{k_}: decoded with {real[keep].walk}'s refusal alone")
                except D.Unproven:
                    pass
        img, _ = image(FX12_FAR["retf"], {})
        alone()
        try:
            D.Func(img, BASE, 0x40, "callee")
        except D.Unproven as e:
            bad.append(f"control: retf not decoded with every refusal out ({e})")
        alone("K_STACK")
        try:
            D.jt_stack_check(D.Func(img, BASE, 0x40, "callee"))
            bad.append("jt_stack_check took a decoding with retf")
        except D.Unproven:
            pass
        alone("K_SHOWN")
        if D.pop_shown(img, BASE) is not None:
            bad.append(f"pop_shown showed {D.pop_shown(img, BASE)} for a callee with retf")
    finally:
        for n, t in real.items():
            setattr(D, n, t)
        D.clear_image_caches()
    out = [("P_kind_dispatch", "; ".join(bad) or None)]
    # P_walk_cut (unit fx12, after unit aud15a's point): a pop walk cut short refuses. FX12_LONG: `je L; ret 4; L: 500
    # nops; ret 8` (the CPU pops 4 or 8), read as 4 with the long path cut at 400 instructions; with POP_WALK_CAP at 50
    # both walks are cut on it. FX12_STEP: `test ecx, ecx; je L; jmp eax; L: ret 4; ret 8`, whose indirect jump
    # stack_pop_read stepped over, reading 4 (the `ret 8` behind it not walked)
    bad = []
    for text, walks in ((FX12_LONG, ("callee_pop_walk", "stack_pop_read")), (FX12_STEP, ("stack_pop_read",))):
        capv = getattr(D, "POP_WALK_CAP", None)  # (none before unit fx12: the cut variant left out there)
        for cap in (None, 50) if capv else (None,):
            img, _ = image(text, {})
            D.clear_image_caches()
            saved = capv[0] if capv else None
            if capv:
                capv[0] = cap or saved
            try:
                got = {w: getattr(D, w)(img, BASE) for w in walks}
            finally:
                if capv:
                    capv[0] = saved
            bad += [f"{text[:24]}...: {w} {v} (cap {cap or saved})" for w, v in got.items() if v is not None]
    D.clear_image_caches()
    out.append(("P_walk_cut", "; ".join(bad) or None))
    # P_walk_depth (unit fx12): the pop walks follow esp's depth (pop_walk_esp), 0 at every ret with no pop guessed on the
    # path and 0 or more after a guess (pop_walk): a callee whose code shows its ret run with esp not at its entry
    # (FX12_DEPTH) gives no pop or the CPU's; the controls (FX12_DEPTH0: a pop and push of the return address, a call
    # through a pointer and a restore from ebp, an aligned frame, a nested stdcall callee, 0x573f00's shape) give theirs
    bad = []
    for table, must in ((FX12_DEPTH, False), (FX12_DEPTH0, True)):
        for text, real in table.items():
            img, _ = image(text, {k: v for k, v in (("KX", "ret 4"), ("KZ", "ret")) if k in text})
            D.clear_image_caches()
            for w in ("callee_pop_walk", "stack_pop_read"):
                v = getattr(D, w)(img, BASE)
                if (v is not None and v != real) or (must and v != real):
                    bad.append(f"{text}: {w} {v} (the CPU pops {real})")
    D.clear_image_caches()
    out.append(("P_walk_depth", "; ".join(bad) or None))
    # P_walk_trap (unit fx12): on a callee of each trap (FX12_TRAP) Func's decoding raises Unproven, callee_pop_walk and
    # stack_pop_read give no pop and entry_fate "read" (a trap is of FAR_FLOW: no walk follows it)
    bad = []
    for k_, text in FX12_TRAP.items():
        img, _ = image(text, {})
        D.clear_image_caches()
        try:
            D.Func(img, BASE, 0x40, "callee")
            bad.append(f"{k_}: Func decoded it")
        except D.Unproven:
            pass
        got = {"callee_pop_walk": D.callee_pop_walk(img, BASE), "stack_pop_read": D.stack_pop_read(img, BASE)}
        bad += [f"{k_}: {w} {v}" for w, v in got.items() if v is not None]
        if D.entry_fate(img, BASE, "edx") != "read":
            bad.append(f"{k_}: entry_fate {D.entry_fate(img, BASE, 'edx')}")
    D.clear_image_caches()
    out.append(("P_walk_trap", "; ".join(bad) or None))
    # P_rd_seg (unit fx12, after unit aud15a's point): a callee reading a segment register into a general one (`mov ecx,
    # cs`, `mov eax, ds`) or writing one is refused by Exec (Unsupported), so call_inputs gives every register (not
    # analysed), where Exec.rd_reg's KeyError went out of call_inputs (an internal error, no verdict)
    bad = []
    for text in ("db 8c c9; ret", "db 8c d8; ret", "db 8e d8; ret"):
        img, _ = image("call KX; ret", {"KX": text})
        D.clear_image_caches()
        try:
            got = D.call_inputs(img, BASE + SLOTS[0])
            if set(got) != set(D.ARG_REGS):
                bad.append(f"{text}: call_inputs {got}")
        except Exception as e:
            bad.append(f"{text}: {type(e).__name__} {e}")
    D.clear_image_caches()
    out.append(("P_rd_seg", "; ".join(bad) or None))
    return out


def fx9_pins():
    """(unit fx9) [(name, why it fails or None)]: checks no case reaches, each called directly.
    P_tib_mixed_read (tib_at's mix, unit fx7's, with TIB_EXACT the only guard of its part: aud12a found its text mutant
    missed in a mode): a callee called by a callee (nested: no top-level check of a store at a displacement not known),
    which stores 0 through the TIB's address at an offset not known (ecx from the table) and writes back what it then
    reads at fs:[0x14], must be refused (the read is the field's value or the store's: no longer the value it held),
    and without the store accepted. P_unmap_at_unknown: oe_unmap_at from a callee called at a depth not known, a branch
    no case reaches (see dfequiv's docstring: its caller then holds no address a callee could give back), gives an
    address of the caller's own esp at an offset not known for a handed-down element, keeps OE_UP and the TIB's kinds.
    P_may_fault (FAULT_ESP, aud12a's point, off the table): oe_may_fault takes the SSE conversions of a memory operand
    to an MMX or a general register, ldmxcsr, fxrstor (with FAULT_ALIGN off too: its MXCSR) and a ymm operation, and
    not stmxcsr, movd mm0, eax or emms. P_tib_weak_seg (unit fx9's weak flag at an fs: operand, off the table): a callee
    that stores 0 at fs:[-8], its esp at fs:[0] and then fnsave at fs:[-8], whose 108 bytes cover fs:[0] with FTW and
    two reserved bytes it may not write (the high half of its esp stays), must be refused (fs:[0] may still hold its
    address: no strong store's clean cell). P_fxsave_align (FAULT_ALIGN's OE_ALIGNED_ANY, whose fxrstor case OE_FAULT_NOXMM
    refuses first now): `fninit; fxsave [esp - 0x200]`, its 512-byte operand 16-aligned at some esp0 only, refused with
    FAULT_ALIGN on (by the table first with it on)."""
    out = []
    if D.OWN_ESP[0] and D.OE_FLOW[0] and getattr(D, "TIB_EXACT", [False])[0]:
        mix = "db 64 a1 18 00 00 00; db 0f b6 0d 00 0e 70 00; db c7 04 08 00 00 00 00; "
        body = "db 64 8b 15 14 00 00 00; db 64 89 15 14 00 00 00; xor eax, eax; xor ecx, ecx; xor edx, edx; ret"
        got = []
        seh, D.SEH_HANDLER[0] = D.SEH_HANDLER[0], False  # (unit fx13: OWN_ESP's layer alone; seh_why refuses it first)
        try:
            for text in (mix + body, body):
                img, _ = image("call KX; ret", {"KX": text})
                D.clear_image_caches()
                got.append(D.oe_summary(img, BASE + SLOTS[0], frozenset(), (0,), True)[0])
        finally:
            D.SEH_HANDLER[0] = seh
            D.clear_image_caches()
        out.append(("P_tib_mixed_read", None if got[0] and "fs:[0x14]" in got[0] and got[1] is None else
                    f"refused {got[0]!r} / {got[1]!r} (expected the first at fs:[0x14], the second accepted)"))
    if hasattr(D, "oe_unmap_at"):
        top, E = 8, frozenset()
        up, tibp = D.OE_UP, D.OE_TIBP
        g = frozenset({(0x20, 4, 1)})
        want = frozenset({(top, D.OE_ANY, 0)})
        ok_ = (D.oe_unmap_at(g, None, top) == want and D.oe_unmap_at(g | up, None, top) == want | D.oe_unmap(up, 0, top)
               and D.oe_unmap_at(up | tibp, None, top) == D.oe_unmap(up | tibp, 0, top) and D.oe_unmap_at(E, None, top)
               == E)
        out.append(("P_unmap_at_unknown", None if ok_ else "oe_unmap_at at a depth not known gives other elements"))
    if hasattr(D, "OE_FAULT_NOXMM"):
        cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        cs.detail = True
        faults = {"cvtps2pi mm0, [esp]": "0f2d0424", "cvttps2pi mm0, [esp]": "0f2c0424",
                  "cvtpd2pi mm0, [esp]": "660f2d0424", "cvttpd2pi mm0, [esp]": "660f2c0424",
                  "cvtss2si eax, [esp]": "f30f2d0424", "cvttss2si eax, [esp]": "f30f2c0424",
                  "cvtsd2si eax, [esp]": "f20f2d0424", "cvttsd2si eax, [esp]": "f20f2c0424",
                  "ldmxcsr [esp]": "0fae1424", "fxrstor [esp]": "0fae0c24", "vaddps ymm0, ymm1, ymm2": "c5f458c2"}
        none = {"stmxcsr [esp]": "0fae1c24", "movd mm0, eax": "0f6ec0", "emms": "0f77"}
        saved = D.FAULT_ALIGN[0]
        bad = []
        try:
            D.FAULT_ALIGN[0] = False
            for table, want in ((faults, True), (none, False)):
                for what, hx in table.items():
                    ins = next(cs.disasm(bytes.fromhex(hx), 0x1000))
                    if D.oe_may_fault(ins) != want:
                        bad.append(what)
        finally:
            D.FAULT_ALIGN[0] = saved
        out.append(("P_may_fault", None if not bad else "oe_may_fault wrong for: " + ", ".join(bad)))
    if D.OWN_ESP[0] and D.OE_FLOW[0]:
        saved, seh = D.OE_TABLE[0], D.SEH_HANDLER[0]
        try:
            D.OE_TABLE[0] = False
            D.SEH_HANDLER[0] = False  # (unit fx13: OWN_ESP's layer alone; seh_why refuses the callee first)
            img, _ = image("call KX; ret", {"KX": "db db e3; db 64 c7 05 f8 ff ff ff 00 00 00 00; db 64 89 25 00 00 00 00; "
                                                  "db 64 dd 35 f8 ff ff ff; xor eax, eax; ret"})
            D.clear_image_caches()
            why = D.oe_summary(img, BASE + SLOTS[0])[0]
        finally:
            D.OE_TABLE[0], D.SEH_HANDLER[0] = saved, seh
            D.clear_image_caches()
        out.append(("P_tib_weak_seg", None if why and "leaves at fs:" in why else f"accepted or refused otherwise: {why!r}"))
    if D.OWN_ESP[0] and D.FAULT_ESP[0] and getattr(D, "FAULT_ALIGN", [False])[0]:
        img, _ = image("call K12R; ret", {"K12R": "db db e3; db 0f ae 84 24 00 fe ff ff; xor eax, eax; ret"})
        D.clear_image_caches()
        why = D.oe_summary(img, BASE + SLOTS[0])[0]
        out.append(("P_fxsave_align", None if why and ("it may fault" in why or "OE_FORMS" in why) else
                    f"accepted or refused otherwise: {why!r}"))
    return out


# (unit fx10, after unit aud13a's AUD13A_REFUSE and its `lock rep xor eax, eax` proved the same as `xor eax, eax`)
# prefixes capstone's decoding does not show, in the function proved: (original, ours with the prefix); each pair must
# be UNPROVEN by Func's prefix_hidden, and each original proved the same as itself (P_prefix_main)
FX10_MAIN = {
    "lock rep xor": ("xor eax, eax; ret", "db f0 f3 31 c0; ret"),
    "rep xor": ("xor eax, eax; ret", "db f3 31 c0; ret"),
    "repne mov": ("mov eax, 0x700f00; db 89 00; xor eax, eax; ret", "mov eax, 0x700f00; db f2 89 00; xor eax, eax; ret"),
    "lock rep movsd": ("mov esi, 0x700f00; mov edi, 0x700f40; mov ecx, 1; db f3 a5; xor esi, esi; xor edi, edi; ret",
                       "mov esi, 0x700f00; mov edi, 0x700f40; mov ecx, 1; db f0 f3 a5; xor esi, esi; xor edi, edi; ret"),
    "ds fs mov": ("db 64 a1 00 00 00 00; ret", "db 3e 64 a1 00 00 00 00; ret"),
    "66 66 mov": ("mov eax, 0x700f00; db 66 89 00; xor eax, eax; ret", "mov eax, 0x700f00; db 66 66 89 00; xor eax, eax; ret"),
    "66 nop": ("db 90; xor eax, eax; ret", "db 66 90; xor eax, eax; ret"),
    # (prefixes capstone shows that Exec read nowhere: a 16-bit address, taken for [ebx + esi]; a segment on rep movsd's
    # implicit source)
    "67 mov": ("mov ebx, 0x700f00; xor esi, esi; db 8b 04 33; xor ebx, ebx; ret",
               "mov ebx, 0x700f00; xor esi, esi; db 67 8b 00; xor ebx, ebx; ret"),
    "fs rep movsd": ("mov esi, 0x700f00; mov edi, 0x700f40; mov ecx, 1; db f3 a5; xor esi, esi; xor edi, edi; ret",
                     "mov esi, 0x700f00; mov edi, 0x700f40; mov ecx, 1; db 64 f3 a5; xor esi, esi; xor edi, edi; ret"),
}
# (unit fx10) OE_FORMS's prefix check from the bytes (oe_form's raw_prefixes, a repeat refused), called on the decoded
# instruction directly (Func refuses these first): {bytes: refused}
FX10_TABLE = {"f0f3a5": True, "f3f3a5": True, "f3f2a5": True, "f031c0": None, "f331c0": True, "6464a100000000": True,
              "3e64a100000000": True, "64a100000000": False, "66668900": True, "668900": False, "f3a5": False,
              "f3ab": False, "f3a6": False, "f30f58c1": False, "f30f1000": False, "f30f51c1": False,
              "f3f30f58c1": True, "f0f30f58c1": True, "660f28c1": True}


def fx10_pins():
    """(unit fx10) [(name, why it fails or None)]: unit aud13a's hidden prefixes, beyond OWN_ESP's AUD13A_REFUSE.
    P_prefix_main: FX10_MAIN's pairs UNPROVEN in the main proof with the reason prefix_hidden gives, each original
    PROVEN against itself. P_prefix_table: FX10_TABLE's instructions on OE_FORMS's prefix check, from their bytes
    (None: not decoded). P_prefix_hidden: prefix_hidden refuses a repeat, a second of a group, the prefixes capstone
    drops, and passes a LOCK it shows on a lockable write of memory, the F3 of addss, an fs: on a memory operand;
    oe_tib_prefix sees an fs: before a ds: (capstone's ins.prefix keeps the ds:); entry_fate takes a hidden prefix's
    instruction as code not decoded."""
    out = []
    bad = []
    for what, (o, s) in FX10_MAIN.items():
        got, why = prove(o, s, {}, True)
        same, why0 = prove(o, o, {}, True)
        if got or not any(t in why for t in ("capstone's decoding", "two of one group", "address-size prefix",
                                              "besides its rep", "an fs: operand other than the chain's")) or not same:
            # (unit fx14: the fs: forms seh_why accepts are the chain's load and store only: refused there first)
            bad.append(f"{what}: {'PROVEN' if got else why[:60]}" + ("" if same else f", control {why0[:60]}"))
    out.append(("P_prefix_main", None if not bad else "; ".join(bad)))
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True
    bad = []
    for hx, want in FX10_TABLE.items():
        ins = next(cs.disasm(bytes.fromhex(hx.replace(" ", "")), 0x1000), None)
        if want is None:
            if ins is not None:
                bad.append(f"{hx} decoded")
            continue
        if ins is None or (D.oe_form_why(ins) is not None) != want:
            bad.append(f"{hx}: {'not decoded' if ins is None else D.oe_form_why(ins)}")
    out.append(("P_prefix_table", None if not bad else "; ".join(bad)))
    bad = []
    if hasattr(D, "prefix_hidden"):
        for hx, want in (("f0f3a5", True), ("f2a5", True), ("f331c0", True), ("2e7400", True), ("6690", True),
                         ("666a05", True), ("f3f3a5", True), ("3e64a100000000", True), ("f00100", False),
                         ("f00fc101", False), ("f30f58c1", False), ("64a100000000", False), ("668900", False),
                         ("f3a5", False), ("3e8b00", False)):
            ins = next(cs.disasm(bytes.fromhex(hx), 0x1000), None)
            if ins is None or (D.prefix_hidden(cs, ins) is not None) != want:
                bad.append(f"{hx}: {'not decoded' if ins is None else D.prefix_hidden(cs, ins)}")
        ins = next(cs.disasm(bytes.fromhex("643ead"), 0x1000))
        if not D.oe_tib_prefix(ins):
            bad.append("643ead: oe_tib_prefix misses the fs:")
        for hx in ("f3f3a5", "3e64a100000000", "2e3e7400"):  # (a second of a group, whatever capstone keeps)
            ins = next(cs.disasm(bytes.fromhex(hx), 0x1000))
            if "two of one group" not in (D.prefix_hidden(cs, ins) or ""):
                bad.append(f"{hx}: {D.prefix_hidden(cs, ins)}")
        # (entry_fate: a prefix its decoding hides, as code not decoded: `rep xor edx, edx` is no write of edx)
        for text, want in (("db f3 31 d2; ret", "read"), ("db f0 f3 31 d2; ret", "read"), ("xor edx, edx; ret", "written")):
            img, _ = image(text, {})
            got = D.entry_fate(img, BASE, "edx")
            if got != want:
                bad.append(f"entry_fate `{text}`: {got}")
    else:
        bad.append("no prefix_hidden")
    out.append(("P_prefix_hidden", None if not bad else "; ".join(bad)))
    bad = []
    if hasattr(D, "OE_UNMASK"):
        # (aud13a's points on oe_may_fault, off the table: AVX-512's conversions of a memory operand to a general
        # register, every VEX or EVEX instruction, and the loads of the x87 control word, which may unmask one)
        saved = D.FAULT_ALIGN[0]
        try:
            D.FAULT_ALIGN[0] = False
            for hx, want in (("62f17e087800", True), ("62f17e087900", True), ("62f17f087800", True),
                             ("62f17f087900", True), ("c5f877", True), ("c4e278f2c1", True), ("c5f81000", True),
                             ("d92c24", True), ("d92424", True), ("dd2424", True), ("8f00", False), ("c400", False),
                             ("c500", False), ("6200", False), ("0f1000", False), ("d93c24", False)):
                ins = next(cs.disasm(bytes.fromhex(hx), 0x1000), None)
                if ins is None or D.oe_may_fault(ins) != want:
                    bad.append(f"{hx}: {'not decoded' if ins is None else ins.mnemonic}")
        finally:
            D.FAULT_ALIGN[0] = saved
    else:
        bad.append("no OE_UNMASK")
    out.append(("P_may_fault_vex", None if not bad else "; ".join(bad)))
    return out


def check(name):
    """[] when the case behaves as it should, else what is wrong (with the IMPLICIT switch as dfequiv has it)."""
    o, s, ks, bad = CASES[name]
    why = []
    c = concrete(o, s, ks, *([CASE_ESP0[name]] if name in CASE_ESP0 else []), fs0=CASE_FS0.get(name),
                 mem0=CASE_MEM.get(name), x87n=CASE_X87.get(name, 0), ret_fip=name in CASE_RETFIP)
    if bad and c is None:
        why.append("precondition: the two sides agree concretely")
    if not bad and c is not None:
        why.append(f"precondition: the control's sides differ concretely (esp0 {c[0]:#x}: {c[1]} / {c[2]})")
    saved_fr = D.FLAGS_RET[0]
    if name in RET_FLAGS_OFF:
        D.FLAGS_RET[0] = False
    saved_ln = D.lib_names, D._img_side
    if name in AUD17A_STUB:  # (unit aud17a: the stub's jump target named ___CxxFrameHandler, as P_seh_stub has it)
        D.lib_names = lambda: [{AUD17A_STUB_JMP: "___CxxFrameHandler"}, {AUD17A_STUB_JMP: "___CxxFrameHandler"}]
        D._img_side = lambda image: 0
    try:
        on, w_on = prove(o, s, ks, True)
        off, _ = prove(o, s, ks, False)
    finally:
        D.FLAGS_RET[0] = saved_fr
        D.lib_names, D._img_side = saved_ln
    if bad and on:
        why.append("PROVEN with the rule on")
    if bad and off and name not in (PRE_EXISTING_IMPLICIT if D.IMPLICIT[0] else PRE_EXISTING):
        why.append("PROVEN with the rule off")
    if not bad and not on:
        why.append(f"control UNPROVEN with the rule on ({w_on[:100]})")
    return why, c


def mutants():
    """IMPLICIT on, each of its checks (and the flags model's for a shift by a count that may be 0, unit dfs1; ARGREADS's;
    the callee's own view of the frame, unit nc2) taken out in turn: the case named must then fail its check (and with
    the check in place every case named passes).
    Returns the number of mutants no case catches."""
    D.IMPLICIT[0] = True
    D.OWN_ESP[0] = True  # (nc2's N cases need it; every other case passes with it too)
    D.CALLEE_SAVED[0] = True  # (unit int1's N_callee_leaves_ebp needs it; every other case passes with it too)
    # the flags mutants pin the model without FLAGS_CALL (dfequiv's default until 2026-12-29, its --no-flags-call): with
    # it the flags after a call are the call's result (cfl), which dfequiv_audit_test.py's F mutants pin, so fold's leaf
    # and the flags NOCAP's call rule leaves are not reached there
    D.FLAGS_CALL[0] = D.FLAGS_RET[0] = False
    # (unit fx7: the table, OE_FORMS, refuses the instructions many of the checks below are about before they are
    # reached; the mutants pin those checks, so they run without it)
    D.OE_TABLE[0] = False
    D.FAULT_ESP[0] = False  # (and FAULT_ESP refuses a division first: the model of its operands is pinned here)
    real = {k: getattr(D, k) for k in ("nocap_solve", "branch_regions", "preesc_solve1", "CC_NO_CF", "own_esp_check",
                                    "oe_summary", "oe_ret_hit")}
    real_find_escape = D.Func.find_escape
    real_exec = {k: getattr(D.Exec, k) for k in ("nc_store", "nc_call", "shift", "nc_argread_ok", "nc_reads",
                                                 "nc_block_end", "nc_argread", "nc_callee_deep", "nc_rep",
                                                 "version", "i_sub", "nc_rebase", "i_and", "nc_akill",
                                                 "nc_argsrc", "nc_argvals_call", "nc_nonnull", "nc_argptr",
                                                 "nc_ret_hit")}
    real_meet = D.nc_meet
    real_oemem = D.OEMem
    real_ins_flags = D.ins_flags
    real_divide = D.Exec.divide

    def without_impl(meth):
        def run(self, *a):
            saved, self.impl = self.impl, False
            try:
                return meth(self, *a)
            finally:
                self.impl = saved
        return run

    def all_tainted(f, side, ctx, regs_of, regs_all, init, impl=frozenset(), br=None):
        r = real["nocap_solve"](f, side, ctx, regs_of, regs_all, init, impl, br)
        for b in br or ():
            br[b] = False
        return r

    def no_exit_rule(f, side, ctx, regs_of, regs_all, init, impl=frozenset(), br=None):
        return real["nocap_solve"](f, side, ctx, regs_of, regs_all, init, frozenset(), br)

    def regions_no_stop(f):
        class Regions(dict):
            def __missing__(self, b):
                seen, work = set(), list(f.succ[b])
                while work:
                    x = work.pop()
                    if x not in seen:
                        seen.add(x)
                        work.extend(f.succ[x])
                self[b] = frozenset(seen)
                return self[b]
        return Regions()

    def shift_keeps_nothing(self, name, ins, ops):  # the flags model before unit dfs1: the old flags not a kid
        real_exec["shift"](self, name, ins, ops)
        op, params, kids = D.INFO[self.flags]
        self.flags = D.mk(op, params, kids[:2])

    def writes_unseen(meth):  # ARGREADS: the method run as if nothing had been written into an argument's object
        def run(self, *a):
            saved, self.writes = self.writes, set()
            try:
                return meth(self, *a)
            finally:
                self.writes = saved | self.writes
        return run

    def deep_unseen(meth):  # (nc2) the method run as if no cell of the callee's own view were deep
        def run(self, *a):
            saved, self.deep = self.deep, None
            try:
                return meth(self, *a)
            finally:
                self.deep = saved if self.deep is None else self.deep
        return run

    def version_as_top_level(self, a, w):  # (nc2) Exec.version run as outside a callee's analysis (pre_args used)
        self.ctx_callee = lambda: None
        try:
            return real_exec["version"](self, a, w)
        finally:
            del self.ctx_callee

    def reads_not_passed_up(self, reads, pe):  # (aud4a) a nested callee's read through our argument dropped
        saved = set(self.reads)
        r = real_exec["nc_reads"](self, reads, pe)
        self.reads = saved
        return r

    # (unit wb1: ARGVALS and NONNULL)
    def aligned_unbounded(self, pv, c, pe):  # nc2's aligned clause: any entry-region target while esp is aligned
        return pe is not None and (pv[0] == pe[0] and pv[1] + c >= pe[1] or pv[0] == D.ESP0 and pe[0] != D.ESP0)

    def akill_indexed_only(self, a, w):  # a plain store over an own argument cell kills nothing
        if D.pure(a) is None:
            real_exec["nc_akill"](self, a, w)

    def ret_hit_none(self, a, w):  # (unit fx4's F2) no store may write the return address cell
        return False

    def ret_hit_plain(self, a, w):  # an indexed frame store taken to miss it
        return D.pure(a) is not None and real_exec["nc_ret_hit"](self, a, w)

    def meet_first_av(xs):  # the argument values of the first predecessor at a join
        out = real_meet(xs)
        if "av" in out["nc"]:
            out["nc"]["av"] = xs[0]["nc"]["av"]
        return out

    def meet_last_av(xs):  # the argument values of the last predecessor (at block 0: the entry's) at a join
        out = real_meet(xs)
        if "av" in out["nc"]:
            out["nc"]["av"] = xs[-1]["nc"]["av"]
        return out

    def meet_first_deep(xs):  # (nc2's meet of deep, which ARGVALS's writes in later blocks reach) the first's
        out = real_meet(xs)
        out["nc"]["deep"] = xs[0]["nc"]["deep"]
        return out

    def aw_unseen(meth):
        def run(self, *a):
            saved, self.aw = self.aw, False
            try:
                return meth(self, *a)
            finally:
                self.aw = saved
        return run

    def summ_part(i, value, callee_only=False):  # the summary's part i (cw, rel, nulls, aa: 4..7) taken as value
        def run(self, summ, pe):
            if len(summ) >= 8 and (not callee_only or self.ctx_callee() is not None):
                summ = summ[:i] + (value,) + summ[i + 1:]
            return real_exec["nc_argvals_call"](self, summ, pe)
        return run

    def unknown_cw_dropped(self, summ, pe):  # a store through a pointer whose value is not known accepted
        def known(e):
            v = self.nc_argval(e[0][0], e[0][1], pe)
            return v is not None and (self.clean(v) or D.pure(v) is not None or self.nc_argptr(v) is not None)
        if len(summ) >= 8:
            summ = summ[:4] + (frozenset(e for e in summ[4] if known(e)),) + summ[5:]
        return real_exec["nc_argvals_call"](self, summ, pe)

    def entry_loop_taken(self, a):  # (dfs1's rule, which ARGVALS replaces: run with ARGVALS off)
        saved, D.ARGVALS[0] = D.ARGVALS[0], False
        self.entry_once = lambda: self.B == 0
        try:
            return real_exec["nc_argptr"](self, a)
        finally:
            D.ARGVALS[0] = saved
            del self.entry_once

    def tail_aa_dropped(self, *a):
        saved = self.ak
        r = real_exec["nc_block_end"](self, *a)
        if self.f.insns[self.f.blocks[self.B][-1]].mnemonic == "jmp":
            self.ak = saved
        return r

    def tail_nulls_dropped(self, *a):
        saved = set(self.nulls)
        r = real_exec["nc_block_end"](self, *a)
        if self.f.insns[self.f.blocks[self.B][-1]].mnemonic == "jmp":
            self.nulls = saved
        return r

    def nonnull_any_test(self):  # `test p, x` taken as a null test of p, whatever x
        if self.flags is None or D.INFO[self.flags][0] != "fl":
            return None
        op, params, kids = D.INFO[self.flags]
        if params[0] == "test" and len(kids) == 2 and kids[0] != kids[1]:
            src = self.nc_argptr(kids[0])
            return src[0] if src is not None and src[1] == 0 else None
        return real_exec["nc_nonnull"](self)
    def rebase_only(kind):  # (nc2's second round) tc renamed at one change of esp's frame base only
        def run(self, old, new):
            po = D.pure(old)
            if po is not None and (po[0] == D.ESP0) == (kind == "and"):
                return real_exec["nc_rebase"](self, old, new)
        return run

    def rebase_any(self, old, new):  # (nc2's second round) every name of an A byte at the restore, the entry region's too
        po, pn = D.pure(old), D.pure(new)
        if self.nc is None or self.tc is D.NC_TOP or po is None or pn is None or po[0] == pn[0] or po[0] == D.ESP0:
            return real_exec["nc_rebase"](self, old, new)
        mask, d = D.INFO[po[0]][1]
        self.tc.update({(D.ESP0, o - d - k) for b, o in self.tc if b == po[0] for k in range(-mask)})

    def padding_16(self, ins, ops):  # (nc2's second round) `and esp`'s padding taken as 16 bytes whatever the mask
        real_exec["i_and"](self, ins, ops)
        if ops[0].type == 1 and ops[0].reg == X.X86_REG_ESP and self.nc is not None and self.tc is not D.NC_TOP:
            a = D.pure(self.regs["esp"])[0]
            self.tc.difference_update({x for x in self.tc if x[0] == a and x[1] >= 16})

    lvl = [0]

    def oe_top_only(image, target):  # (nc2's N) the check of the callee itself only, not of its callees and targets
        if lvl[0]:
            return None
        lvl[0] += 1
        try:
            return real["own_esp_check"](image, target)
        finally:
            lvl[0] -= 1

    def oe_sum_top_only(image, target, given=frozenset(), rets=(0,), nested=False):  # (unit fx4) the same for OE_FLOW's summaries
        if lvl[0]:
            return None, 0, {}, frozenset(), {}, {}  # (unit fx7: the fifth, the cells it writes above its own; fx8: fs:)
        lvl[0] += 1
        try:
            return real["oe_summary"](image, target, given, rets, nested)
        finally:
            lvl[0] -= 1

    def without_own_esp(meth):  # (nc2's N) the method run with OWN_ESP off (re-entrant: find_escape may decode a
        def run(self, *a):        # callee, whose Func runs find_escape too, since unit fx3's pop_shown)
            saved, D.OWN_ESP[0] = D.OWN_ESP[0], False
            try:
                return meth(self, *a)
            finally:
                D.OWN_ESP[0] = saved
        return run

    def sub_esp_keeps(self, ins, ops):  # the flags model before unit flg1: `sub esp, imm` in a plain frame kept them
        if ops[0].type == 1 and ops[0].reg == X.X86_REG_ESP and ops[1].type == 2 and not self.aligned:
            self.esp_add(-ops[1].imm)
            return
        real_exec["i_sub"](self, ins, ops)

    def undef_inc_keeps_all(n, mask=D.FL_ALL):  # flags_undef with inc/dec keeping every flag, not only CF
        while n is not None:
            op, params, kids = D.INFO[n]
            if op == "flu":
                return True
            if op != "fl" or not (params[0] in ("inc", "dec")
                                  or len(kids) == 3 and params[0] in ("shl", "shr", "sar")):
                return False
            n = kids[-1]
        return False

    def flags_clean_after_call(self, *a):  # NOCAP before unit flg1: the flags after a call taken as clean
        r = real_exec["nc_call"](self, *a)
        self.flt = False
        return r

    muts = [  # (what is taken out, where, the replacement, the case that must fail)
        ("every branch taken as one on a frame-derived value", D, "nocap_solve", all_tainted, "B0_counter_control"),
        ("regions that run on past the post-dominator", D, "branch_regions", regions_no_stop, "B0_join_control"),
        ("a store under the branch as any other", D.Exec, "nc_store", without_impl(real_exec["nc_store"]), "B_branch_store"),
        ("a call under the branch as any other", D.Exec, "nc_call", without_impl(real_exec["nc_call"]), "B_branch_call"),
        ("no exit rule (NOCAP)", D, "nocap_solve", no_exit_rule, "B_branch_rebuild"),
        ("no exit rule (the 2026-12-15 rule)", D, "preesc_solve1",
         lambda f, trans, regs_all, impl=None: real["preesc_solve1"](f, trans, regs_all, frozenset() if impl else impl),
         "B_branch_rebuild"),
        ("a shift by a count of 0 keeps no flags (IMPLICIT's branch)", D.Exec, "shift", shift_keeps_nothing,
         "B_branch_shift0"),
        ("a shift by a count of 0 keeps no flags (the equivalence model)", D.Exec, "shift", shift_keeps_nothing,
         "F_shift0_flags"),
        ("a shift by a count of 0 keeps no flags (NOCAP's data flow: setne)", D.Exec, "shift", shift_keeps_nothing,
         "B_setcc_shift0"),
        # (unit fx14: flags_live_in's kill is ins_eff's known flags, which for a shift by cl are ins_flags' defined
        # ones, none: a second guard, so the mutant takes out both)
        ("flags liveness: a shift by cl kills the flags (fx14: ins_may_keep_flags and ins_flags' defined flags)", None,
         "", [(D, "ins_may_keep_flags", lambda ins: False),
              (D, "ins_flags", lambda ins, _f=D.ins_flags: (_f(ins)[0], D.FL_ALL) if ins.mnemonic in D.SHIFTS
               else _f(ins))], "F_shift0_flags_block"),
        ("inc/dec: the operand alone for a condition on CF", D, "CC_NO_CF", real["CC_NO_CF"] | {"b", "ae", "be", "a"},
         "B_branch_dec_cf"),
        ("nc_argptr: the entry block's values taken as the arguments' when a loop enters it", D.Exec, "nc_argptr",
         entry_loop_taken, "I_entry_loop"),
        ("ARGVALS: the entry's argument values at the entry block that a loop enters", D, "nc_meet", meet_last_av,
         "I_entry_loop"),
        ("ARGREADS: a read of a cell in tc", D.Exec, "nc_read_cell",
         lambda self, base, off, w, pe: base == pe[0] and off >= pe[1], "R_read_tainted_cell"),
        ("ARGREADS: a read below esp (the callee's frame)", D.Exec, "nc_read_cell",
         lambda self, base, off, w, pe: base == pe[0] and not self.tc_hit(base, off, w), "R_read_below_esp"),
        ("ARGREADS: a read after a write into an argument's object", D.Exec, "nc_argread_ok",
         writes_unseen(real_exec["nc_argread_ok"]), "R_read_after_write"),
        ("ARGREADS: a read with its own argument area tainted", D.Exec, "nc_own_args_given",
         lambda self, cal: self.tc is not D.NC_TOP, "R_read_own_arg"),
        ("ARGREADS: a nested callee's read after a write", D.Exec, "nc_reads", writes_unseen(real_exec["nc_reads"]),
         "R_nested_after_write"),
        ("ARGREADS: a tail-called target's read after a write", D.Exec, "nc_block_end",
         writes_unseen(real_exec["nc_block_end"]), "R_tail_after_write"),
        # (unit aud4a: three checks no case above pins)
        ("ARGREADS: a nested callee's read through our own argument not passed up", D.Exec, "nc_reads",
         reads_not_passed_up, "R_nested_tainted_cell"),
        ("ARGREADS: a read recorded one byte wide", D.Exec, "nc_argread",
         lambda self, a, w: real_exec["nc_argread"](self, a, 1), "R_read_straddle"),
        ("ARGREADS: a tail-called target's arguments taken as unchanged", D.Exec, "nc_same_arg",
         lambda self, kind, x: True, "R_tail_changed_arg"),
        # (unit nc2: W, a write through an argument's pointer into the callee's own view of the frame)
        ("W: a plain frame cell of the callee's own view after such a write, as tc has it", D.Exec, "tc_hit",
         lambda self, base, off, w: self.tc is D.NC_TOP or any(x in self.tc for x in self.tc_bytes(base, off, w)),
         "W_ptr_own_arg"),
        ("W: an indexed frame cell after such a write, as tc has it", D.Exec, "tc_empty",
         lambda self: self.tc is not D.NC_TOP and not self.tc, "W_indexed_load"),
        ("W: a rep movs source of an unknown count after such a write", D.Exec, "nc_rep", deep_unseen(real_exec["nc_rep"]),
         "W_rep_source_count"),
        ("W: the callee's own deep cells not handed to a nested callee", D.Exec, "nc_callee_deep",
         lambda self, pe: real_exec["nc_callee_deep"](self, pe) if self.deep is None else None, "W_nested_unanalysed"),
        ("W: an aligned frame's entry region not handed to a callee as deep", D.Exec, "nc_callee_deep",
         lambda self, pe: real_exec["nc_callee_deep"](self, pe) if self.deep is not None else None,
         "D_aligned_entry_region"),
        ("W: a tail-called target not given the deep cells", D.Exec, "nc_block_end", deep_unseen(real_exec["nc_block_end"]),
         "W_tail_target"),
        ("W: a callee's write below its caller's esp", D.Exec, "nc_write_target_ok", lambda self, pv, c, pe: True,
         "W_ptr_below_esp"),
        ("W: a callee's write into an aligned frame's entry region below the esp the `and` started from", D.Exec,
         "nc_write_target_ok", aligned_unbounded, "D_aligned_below_entry"),
        ("W: the same (aud4a's shape: through a plain callee)", D.Exec, "nc_write_target_ok", aligned_unbounded,
         "A_write_below_esp_aligned_callee"),
        ("PA: Func.pre_args in a callee's analysis (ARGVALS off)", D.Exec, "version", version_as_top_level,
         "I_own_arg_pre_args", {"ARGVALS": False}),
        ("ARGVALS: a reload after a store into an argument's object not reported (rel), PA's case", D.Exec,
         "nc_argsrc", lambda self, a, use=True: real_exec["nc_argsrc"](self, a, False), "I_own_arg_pre_args"),
        # (unit wb1: ARGVALS, a callee's argument values across its blocks and reloads of its own argument cells)
        ("ARGVALS: a plain store over an own argument cell, its reload as the argument", D.Exec, "nc_akill",
         akill_indexed_only, "V_own_store_reload"),
        # (unit fx4: "an indexed frame store kills nothing" of nc_akill, V_indexed_store_reload, is no mutant since
        # F2: an indexed frame store in a callee's analysis is refused before (it may write the return address cell),
        # so nc_akill's indexed branch is dead there; the case stays, refused by F2)
        ("F2: a store over the return address cell (its own; a nested callee's through an argument's pointer)",
         D.Exec, "nc_ret_hit", ret_hit_none, "C_own_ret_overwrite"),
        ("F2: a nested callee's store through an argument's pointer over the return address cell", D.Exec,
         "nc_ret_hit", ret_hit_none, "C_nested_ret_overwrite"),
        ("F2: an indexed frame store over the return address cell", D.Exec, "nc_ret_hit", ret_hit_plain,
         "C_indexed_ret_overwrite"),
        ("ARGVALS: the first predecessor's argument values at a join (a loop)", D, "nc_meet", meet_first_av,
         "V_loop_step"),
        ("ARGVALS: the first predecessor's argument values at a join (two arguments)", D, "nc_meet", meet_first_av,
         "V_join_two_args"),
        ("W: the first predecessor's deep at a join (a write in a later block)", D, "nc_meet", meet_first_deep,
         "W_ptr_own_arg_block"),
        ("ARGVALS: a read in a later block after a write into an argument's object", D.Exec, "nc_argread_ok",
         aw_unseen(real_exec["nc_argread_ok"]), "V_read_after_write_block"),
        ("ARGVALS: a reload after a store into an argument's object not reported (rel)", D.Exec, "nc_argsrc",
         lambda self, a, use=True: real_exec["nc_argsrc"](self, a, False), "V_reload_after_ptr_store"),
        ("ARGVALS: a nested callee's argument cell in the own argument area taken as below it", D.Exec,
         "nc_below_own_args", lambda self, pe, x: True, "V_ptr_own_arg_nested"),
        ("ARGVALS: a store through the caller's pointer below its esp", D.Exec, "nc_write_target_ok",
         lambda self, pv, c, pe: True, "V_ptr_below_esp_push"),
        ("ARGVALS: a store through a pointer the caller does not know", D.Exec, "nc_argvals_call",
         unknown_cw_dropped, "V_ptr_masked_below_push"),
        # (unit fx4: the mutants "a rep string through an argument's pointer, own argument cells as intact"
        # (V_rep_reload) and "a nested callee's writes of unknown extent through our argument (aa) not seen"
        # (V_rep_nested_reload) are gone with F3: a rep string of unknown length through an argument's pointer is
        # refused before, so both cases are refused whatever ARGVALS does with it; one of a known length is recorded in
        # cw, and the caller's rel check refuses a reloaded cell under it as well as ak does)
        ("ARGVALS: a nested callee's writes of its own argument area (aa) not seen", D.Exec, "nc_argvals_call",
         summ_part(7, frozenset()), "V_nested_writes_arg_cell"),
        ("ARGVALS: a tail-called target's writes of its own argument area not passed up", D.Exec, "nc_block_end",
         tail_aa_dropped, "V_tail_writes_arg_cell"),
        # (unit wb1: NONNULL, a callee's null test of an argument its caller gives as a plain frame address)
        ("NONNULL: a callee's null tests not checked at the call", D.Exec, "nc_argvals_call",
         summ_part(6, frozenset()), "N_masked_arg"),
        ("NONNULL: a nested callee's null test of our argument not passed up", D.Exec, "nc_argvals_call",
         summ_part(6, frozenset(), callee_only=True), "N_masked_nested"),
        ("NONNULL: a tail-called target's null test not passed up", D.Exec, "nc_block_end", tail_nulls_dropped,
         "N_masked_tail"),
        ("NONNULL: `test p, x` as a null test of p", D.Exec, "nc_nonnull", nonnull_any_test, "N_test_mask"),
        # (unit nc2's second round: aligned frames, unit aud4a's re-check)
        ("AW: a callee's write at any entry-esp cell while esp is aligned", D.Exec, "nc_write_target_ok",
         lambda self, pv, c, pe: pe is not None and ((pv[0] == pe[0] and pv[1] + c >= pe[1])
                                                     or (pv[0] == D.ESP0 and pe[0] != D.ESP0)),
         "A_write_below_esp_aligned"),
        ("AW: the aligned bound on the argument's cell, not the cell written", D.Exec, "nc_write_target_ok",
         lambda self, pv, c, pe: pe is not None and ((pv[0] == pe[0] and pv[1] + c >= pe[1])
                                                     or (pv[0] == D.ESP0 and pe[0] != D.ESP0
                                                         and pv[1] + D.INFO[pe[0]][1][1] >= max(0, pe[1]))),
         "A_write_below_esp_aligned_offset"),
        ("AS2: tc not renamed at `and esp`", D.Exec, "nc_rebase", rebase_only("restore"), "A_stale_below_align"),
        ("AS2: tc not renamed at `and esp` (ARGREADS)", D.Exec, "nc_rebase", rebase_only("restore"),
         "A_stale_below_align_read"),
        ("AS2: tc not renamed at `mov esp, ebp`", D.Exec, "nc_rebase", rebase_only("and"), "A_stale_after_restore"),
        ("AS2: `and esp`'s padding 16 bytes", D.Exec, "i_and", padding_16, "A_padding_wide"),
        ("AS2: the padding renamed into the entry region at `mov esp, ebp`", D.Exec, "nc_rebase", rebase_any,
         "A0_restore_padding_control"),
        # (unit nc2's second round: N, a callee given nothing and its own esp; OWN_ESP on)
        ("N: NOCAP's call given nothing unchecked (Exec.nc_call)", D.Exec, "nc_call", without_own_esp(real_exec["nc_call"]),
         "N_given_nothing_esp_ret"),
        ("N: the pre-escape rule's call unchecked (Func.find_escape)", D.Func, "find_escape",
         without_own_esp(real_find_escape), "N_given_nothing_esp_ret"),
        ("N: a callee's own callees not checked", D, "own_esp_check", oe_top_only, "N_nested",
         {"OE_FLOW": False, "OE_CHAIN": False}),
        ("N: a callee's tail-called target not checked", D, "own_esp_check", oe_top_only, "N_tail",
         {"OE_FLOW": False, "OE_CHAIN": False}),
        ("N: a callee's own callees not checked (OE_FLOW off, OE_CHAIN)", D, "oe_summary", oe_sum_top_only, "N_nested",
         {"OE_FLOW": False}),
        ("N: a callee's tail-called target not checked (OE_FLOW off, OE_CHAIN)", D, "oe_summary", oe_sum_top_only,
         "N_tail", {"OE_FLOW": False}),
        # (unit fx4: with OE_FLOW the value flow checks a callee's callees and targets through oe_summary)
        ("N: a callee's own callees not checked (OE_FLOW)", D, "oe_summary", oe_sum_top_only, "N_nested"),
        ("N: a callee's tail-called target not checked (OE_FLOW)", D, "oe_summary", oe_sum_top_only, "N_tail"),
        # (unit int1) CALLEE_SAVED: the frame pointer's exemption only for a callee shown to restore ebp
        ("C: every callee taken to restore ebp (OWN_ESP's frame-pointer exemption)", D, "saved_kept",
         lambda image, target: frozenset(D.CS_REGS), "N_callee_leaves_ebp", {"OE_FLOW": False}),
        # the flags model and NOCAP's flags (unit flg1)
        ("`sub esp, imm` in a plain frame keeps the flags", D.Exec, "i_sub", sub_esp_keeps, "F_sub_esp_flags"),
        ("the flags a call left kept as the block's entry flags", D.Exec, "fold", lambda self: D.mk("flin", (self.B,)),
         "F_call_inc_cf"),
        ("no read of the flags a call left refused (a branch)", D, "flags_undef", lambda n, mask=D.FL_ALL: False,
         "F_call_inc_cf"),
        ("no read of the flags a call left refused (a block exit)", D, "flags_undef", lambda n, mask=D.FL_ALL: False,
         "F_call_inc_cf_block"),
        # (unit int1: a division's flags are a node holding the older flags too, so flags_undef taken out alone is caught
        # by the nodes; the flags taken as the block's entry flags, unit flg1's bug, which a read may see)
        ("no read of the flags a division left refused", D.Exec, "divide",
         lambda self, kind, ops: (real_divide(self, kind, ops), setattr(self, "flags", D.mk("flin", (self.B,))))[0],
         "F_div_dec_cf"),
        ("no read of the flags a call left refused (a shift by cl)", D, "flags_undef", lambda n, mask=D.FL_ALL: False,
         "F_call_shift0"),
        ("flags_undef: inc/dec keep every flag, not only CF", D, "flags_undef", undef_inc_keeps_all,
         "F0_call_dec_zf_control"),
        ("NOCAP: every callee taken as reading no flags", D, "flags_read", lambda *a, **k: None, "C_flags_callee"),
        ("NOCAP: every callee taken as reading its flags (the naive fix)", D, "flags_read", lambda *a, **k: "mutant",
         "C0_flags_unread_control"),
        ("NOCAP: the flags after a call taken as clean", D.Exec, "nc_call", flags_clean_after_call,
         "C_flags_passthrough"),
        ("NOCAP: the flags of a tail jump taken as clean", D.Exec, "nc_tail_flags", lambda self, t: False,
         "C_flags_tail"),
        # (unit fx4's F4, OWN_ESP on: a callee given nothing that writes its return address cell)
        ("F4: no memory operand taken as written", D, "oe_mem_written", lambda ins, MEM: [], "N_ret_gadget",
         {"OE_FLOW": False}),  # (unit fx8: the flow checks its own return address cell too)
        ("F4: esp's depth after `and esp` taken as bounded far below the entry esp", D, "oe_min_depth",
         lambda f, dep, edep: [1 << 20] * len(f.insns), "N_aligned_ret_write", {"CALLEE_SAVED": False}),
        # (unit fx4's F5, OWN_ESP's value flow)
        # (with DEAD_FRAME off: unit fx5's DEAD_FRAME refuses the two in the function proved as well)
        ("F5: a constant added to an address taken as keeping its offset", D, "oe_shift", lambda v, c: v,
         "N_own_local_plus_const", {"DEAD_FRAME": False}),
        ("F5: an address leaving the function not checked", D, "oe_leaves", lambda v, rets=(0,): None,
         "N_own_arg_plus_const", {"DEAD_FRAME": False}),
        ("F5: the addresses a nested callee returns dropped", D, "oe_unmap", lambda v, d, top: frozenset(),
         "N_nested_given_plus_const"),
        ("F5: a callee's own addresses it returns dropped (its objects)", D, "oe_unmap",
         lambda v, d, top: frozenset((b - d - 4, o - d - 4 if isinstance(o, int) else o, t - 1) for b, o, t in v if t),
         "N_nested_own_plus_const"),
        # (unit fx7: F5's "a nested callee taken as the top one", N_nested_store_arg, is gone: a callee's stores above
        # its own return address cell come back to its caller's flow since (oe_summary's fifth, callee_wrote), which
        # follows them there, so the nested rule, kept, is no longer the only guard)
        ("F5: the dead cells below esp not handed to a callee", D, "oe_stale", lambda v, d: (("stale",), frozenset()),
         "N_stale_below_esp"),
        ("F5: no instruction taken as reading the flags", D, "ins_flags", lambda ins: (0, real_ins_flags(ins)[1]),
         "N_branch_rebuild_own", {"CALLEE_SAVED": False}),
        # (unit fx5: the extents and operands capstone gets wrong, the flat segments, enter's write of esp)
        ("fx5: capstone's extent for fnsave", D, "OE_WRITE_SIZE", {}, "N_fnsave_ret"),
        ("fx5: capstone's extent for fxsave", D, "OE_WRITE_SIZE", {}, "N_fxsave_ret"),
        # (unit fx5's group 2 reads maskmovdqu's edi as an implicit operand too, so the case is refused without the
        # table; the table is what lets its control's write below the frame through)
        ("fx5: maskmovdqu's [edi] not listed", D, "OE_WRITE_EDI", {}, "N0_maskmov_control"),
        ("fx5: an ss: operand taken as the TIB's", D, "oe_tib", lambda mem: bool(mem.segment), "N_ss_prefix_ret",
         {"TIB_GIVEN": False}),  # (unit fx8: with TIB_GIVEN the store at fs:[esp], a displacement not known, is refused)
        # (N_ss_esp_store is refused at the ret too since group 2, the record left in the cells taken as fs:)
        ("fx5: `mov ss:[g], esp` taken as the SEH record", D, "oe_tib", lambda mem: bool(mem.segment), "N_ss_prefix_ret",
         {"TIB_GIVEN": False}),  # (unit fx8: with TIB_GIVEN the store at fs:[esp], a displacement not known, is refused)
        # (unit fx7: fx5's "no implicit operand outside capstone's lists (xlatb)", OE_IMPLICIT emptied, is replaced:
        # xlatb has its own model in _oe_flow since, a load through ebx, which this takes at no register)
        ("fx7: xlatb's load taken at no register", D, "OEMem",
         lambda base, disp=0, index=0, scale=1, segment=0: real_oemem(0, disp, 0, scale, segment), "N_xlat_frame"),
        ("fx5: a bit string's write taken at its operand", D, "oe_bit_string", lambda mem, reg: mem, "N_bts_ret"),
        ("fx5: DEAD_FRAME's escape point (Func.find_escape) taken out", D, "own_esp_dead", lambda image, target: False,
         "N_dead_frame_plus_const"),
        ("fx5: DEAD_FRAME's registers not taken in nc_call", D, "oe_dead_left",
         lambda image, target, rets=(0,), f=D.oe_dead_left: {x for x in f(image, target, rets) if isinstance(x, tuple)},
         "N_dead_frame_plus_const"),
        ("fx5: DEAD_FRAME's argument cells not tainted in nc_call", D, "oe_dead_left",
         lambda image, target, rets=(0,), f=D.oe_dead_left: {x for x in f(image, target, rets) if isinstance(x, str)},
         "N_dead_frame_arg_plus_const"),
        ("fx5: the flags a shift by cl may write taken as not written", D, "oe_flags_may", lambda ins, fdf: fdf,
         "N_shcl_flags"),
        ("fx5: a callee's registers back from it: eax, ecx and edx only", D, "OE_RV", ("eax", "ecx", "edx"),
         "N_callee_ebx"),
        # (unit fx12: since the dispatch, enter is refused by every walk's table, ESP_UNLISTED only oe_min_depth's; the
        # mutant takes enter for an instruction of no kind in all of them at once)
        # (unit fx14: and its esp write out of ins_eff's stack rows, EFF_STACK, which every walk reads now)
        ("fx5: enter's write of esp not listed (fx12: enter of no kind, 'other', in every table; fx14: no EFF_STACK "
         "row)", None, "", [(D, "ikind", lambda ins, _k=D.ikind: "other" if _k(ins) == "enter" else _k(ins)),
                            (D, "EFF_STACK", {k: v for k, v in D.EFF_STACK.items() if k != "enter"})], "N_enter_ret"),
        ("fx5: a callers' return address cell of a bound (`ge`) not checked", D, "oe_ret_hit",
         lambda o, w, rets: real["oe_ret_hit"](o, w, tuple(r for r in rets if not isinstance(r, tuple))),
         "C_aligned_nested_arg_area_ret"),
        ("fx8: ebp's depth kept across every call (Func.depths, F4's)", D, "ebp_kept", lambda image, target: True,
         "N_ebp_callee_ret", {"OE_FLOW": False}),
    ]
    missed = 0
    for what, where, name, repl, case, *sw in muts:  # sw: switches set for this mutant (unit wb1), {NAME: value}
        sw = sw[0] if sw else {}
        saved_sw = {k: getattr(D, k)[0] for k in sw}
        for k, v in sw.items():
            getattr(D, k)[0] = v
        assert not check(case)[0], f"{case} fails with every check in place"
        pairs = repl if where is None else [(where, name, repl)]  # (where None: several at once, unit fx14)
        saved = [(w_, n_, getattr(w_, n_)) for w_, n_, _ in pairs]
        for w_, n_, r_ in pairs:
            setattr(w_, n_, r_)
        try:
            why, _ = check(case)
        finally:
            for w_, n_, v_ in saved:
                setattr(w_, n_, v_)
            for k, v in saved_sw.items():
                getattr(D, k)[0] = v
        print(f"{'caught' if why else 'MISSED'}  {what}: {case}" + (f" ({'; '.join(why)[:100]})" if why else ""))
        missed += not why
    print(f"{len(muts) - missed}/{len(muts)} mutants caught")
    return missed


def main():
    args = sys.argv[1:]
    if "--mutants" in args:
        return 1 if mutants() else 0
    off = "--no-implicit" in args
    if off:
        args.remove("--no-implicit")
        D.IMPLICIT[0] = False
    noreads = "--no-argreads" in args
    if noreads:
        args.remove("--no-argreads")
        D.ARGREADS[0] = False
    if "--own-esp" in args:  # (dfequiv's default since 2026-12-29: kept for older command lines)
        args.remove("--own-esp")
        D.OWN_ESP[0] = True
    if "--no-own-esp" in args:
        args.remove("--no-own-esp")
        D.OWN_ESP[0] = False
    for opt, sw in (("--no-oe-ret", D.OE_RET), ("--no-oe-flow", D.OE_FLOW), ("--no-oe-guess", OE_GUESS),
                    ("--no-oe-chain", OE_CHAIN)):
        if opt in args:
            args.remove(opt)
            sw[0] = False
    if "--callee-saved" in args:  # (dfequiv's default since 2026-12-30: kept for older command lines)
        args.remove("--callee-saved")
        D.CALLEE_SAVED[0] = True
    if "--no-oe-table" in args:  # (unit fx7's OE_FORMS table, on by default)
        args.remove("--no-oe-table")
        D.OE_TABLE[0] = False
    if "--no-fault-esp" in args:  # (unit fx7's FAULT_ESP)
        args.remove("--no-fault-esp")
        D.FAULT_ESP[0] = False
    if "--no-call-ebp" in args:  # (unit fx8's CALL_EBP)
        args.remove("--no-call-ebp")
        CALL_EBP[0] = False
    if "--no-tib-given" in args:  # (unit fx8's TIB_GIVEN)
        args.remove("--no-tib-given")
        TIB_GIVEN[0] = False
    if "--no-tib-exact" in args:  # (unit fx9's TIB_EXACT)
        args.remove("--no-tib-exact")
        TIB_EXACT[0] = False
    if "--no-tib-self" in args:  # (unit fx9's TIB_SELF)
        args.remove("--no-tib-self")
        TIB_SELF[0] = False
    if "--no-stale-any" in args:  # (unit fx10's STALE_ANY)
        args.remove("--no-stale-any")
        STALE_ANY[0] = False
    if "--no-fault-align" in args:  # (unit fx8's FAULT_ALIGN)
        args.remove("--no-fault-align")
        D.FAULT_ALIGN[0] = False
    for opt, sw in (("--no-seh-handler", "SEH_HANDLER"), ("--no-seh-restore", "SEH_RESTORE"),
                    ("--no-code-ro", "CODE_RO"), ("--no-fault-ctx", "FAULT_CTX"),  # (unit fx13's switches)
                    ("--no-fpstat", "FPSTAT"), ("--no-fpstat-ret", "FPSTAT_RET"),  # (unit fx14's)
                    ("--no-fpstat-fop", "FPSTAT_FOP"), ("--no-fpstat-call", "FPSTAT_CALL"),  # (unit fx15's)
                    ("--no-fpstat-mask", "FPSTAT_MASK"), ("--no-fpstat-fip", "FPSTAT_FIP"),  # (unit fx16's)
                    ("--no-seh-scope", "SEH_SCOPE"), ("--no-fpstat-push", "FPSTAT_PUSH"),  # (unit fx17's)
                    ("--no-fpstat-ctl", "FPSTAT_CTL"), ("--no-fpstat-fip-pair", "FPSTAT_FIP_PAIR"),
                    ("--no-fault-kernel", "FAULT_KERNEL"),
                    ("--no-fault-cpuid", "FAULT_CPUID"), ("--no-fpstat-entry", "FPSTAT_ENTRY")):  # (unit fx18's)
        if opt in args:
            args.remove(opt)
            getattr(D, sw)[0] = False
    if "--seh-callee-frame" in args:  # (unit fx18: SEH_CALLEE_FRAME; on by default since decision 189, kept)
        args.remove("--seh-callee-frame")
        D.SEH_CALLEE_FRAME[0] = True
    if "--no-seh-callee-frame" in args:  # (unit fx19: SEH_CALLEE_FRAME off, for the comparisons only)
        args.remove("--no-seh-callee-frame")
        D.SEH_CALLEE_FRAME[0] = False
    for opt, sw in (("--seh-outside", "SEH_OUTSIDE"), ("--seh-deep", "SEH_DEEP"), ("--fault-deep", "FAULT_DEEP")):
        if opt in args:  # (unit fx14's switches; SEH_DEEP and FAULT_DEEP on by default since decisions 177 and 179)
            args.remove(opt)
            getattr(D, sw)[0] = True
    if "--fpstat-undef" in args:  # (unit fx15: FPSTAT_UNDEF; on by default since decision 181, kept)
        args.remove("--fpstat-undef")
        D.FPSTAT_UNDEF[0] = True
    if "--seh-scope-abi" in args:  # (unit fx16: SEH_SCOPE_ABI, an assumption for the maintainer, off)
        args.remove("--seh-scope-abi")
        D.SEH_SCOPE_ABI[0] = D.SEH_SCOPE[0] = True  # (unit fx17: SEH_SCOPE with it)
    if "--fpstat-push" in args:  # (unit fx17: FPSTAT_PUSH; on by default since unit fx18, decision 186, kept)
        args.remove("--fpstat-push")
        D.FPSTAT_PUSH[0] = True
    if "--seh-scope" in args:  # (unit fx17: SEH_SCOPE off by default, the integrator's ruling)
        args.remove("--seh-scope")
        D.SEH_SCOPE[0] = True
    if "--no-fpstat-undef" in args:  # (unit fx16: decision 181's assumption not made, for comparisons)
        args.remove("--no-fpstat-undef")
        D.FPSTAT_UNDEF[0] = False
    for opt, sw in (("--no-seh-deep", "SEH_DEEP"), ("--no-fault-deep", "FAULT_DEEP")):
        if opt in args:  # (unit fx15: decisions 177 and 179, off for comparisons)
            args.remove(opt)
            getattr(D, sw)[0] = False
    if "--no-end-align" in args:  # (unit fx8's END_ALIGN)
        args.remove("--no-end-align")
        D.END_ALIGN[0] = False
    if "--no-callee-saved" in args:  # (CALLEE_SAVED on since the maintainer's decision of 2026-12-30, at a cost of 5)
        args.remove("--no-callee-saved")
        D.CALLEE_SAVED[0] = False
    dead = getattr(D, "DEAD_FRAME", [False])
    if "--dead-frame" in args:  # (unit fx5's DEAD_FRAME, the default since 2026-12-30: kept for older command lines)
        args.remove("--dead-frame")
        dead[0] = True
    if "--no-dead-frame" in args:
        args.remove("--no-dead-frame")
        dead[0] = False
    # (unit fx6's switches, each on by default: TIB_STRICT, DEAD_STALE, COOKIE_FLOW, OE_FRAME0)
    strict = getattr(D, "TIB_STRICT", [False])
    if "--tib-strict" in args:  # (kept for older command lines: the default)
        args.remove("--tib-strict")
        strict[0] = True
    if "--no-tib-strict" in args:
        args.remove("--no-tib-strict")
        strict[0] = False
    fx6_off = set()
    for opt, sw in (("--no-dead-stale", "DEAD_STALE"), ("--no-cookie-flow", "COOKIE_FLOW"),
                    ("--no-frame0", "OE_FRAME0"), ("--no-cookie-exact", "COOKIE_EXACT")):
        if opt in args:
            args.remove(opt)
            getattr(D, sw)[0] = False
            fx6_off.add(sw)
    novals, nonull = "--no-argvals" in args, "--no-nonnull" in args
    if novals:
        args.remove("--no-argvals")
        D.ARGVALS[0] = False
    if nonull:
        args.remove("--no-nonnull")
        D.NONNULL[0] = False
    names = args or list(CASES)
    # the expectations follow the options, not dfequiv's switches: without --no-implicit a dfequiv whose IMPLICIT is
    # off (DFEQUIV_NO_IMPLICIT=1, or its default turned back) fails the five control-dependence cases; without
    # --no-argreads one whose ARGREADS is off fails X0_control and the two R0 controls
    xfail = (XFAIL if off else XFAIL_IMPLICIT) - (set() if noreads else XFAIL_ARGREADS)
    xfail |= NEED_ARGREADS if noreads else set()
    xfail |= AUD4A_OPEN - ({"R_nested_own_view", "A_stale_below_align_read"} if noreads else set())
    xfail |= AUD4A_ASSUMED | NC2_ASSUMED | (set() if D.OWN_ESP[0] else OWN_ESP_CASES)
    xfail |= CALLEE_SAVED_COST if D.CALLEE_SAVED[0] else (CALLEE_SAVED_CASES if not D.OE_FLOW[0] else set())
    xfail |= (set() if D.OE_RET[0] else OE_RET_CASES - (FX8_FLOW_RET if D.OE_FLOW[0] else set())) | (
        set() if D.OE_FLOW[0] else OE_FLOW_CASES)
    xfail |= (NEED_ARGVALS if novals else set()) | (NEED_NONNULL if nonull else set())
    xfail |= AUD5A_OPEN | (AUD5A_NO_ARGVALS if novals else AUD5A_ARGVALS)
    if dead[0] and D.OWN_ESP[0] and D.OE_FLOW[0]:
        xfail = (xfail - DEAD_FRAME_CLOSES) | DEAD_FRAME_COST
    else:
        xfail |= AUD6A_ASSUMED | AUD7A_DEAD_FRAME | FX6_DEAD_FRAME
    xfail |= AUD6A_OPEN | AUD7A_OPEN | FX6_OPEN | AUD9A_OPEN | AUD10A_OPEN | AUD12A_OPEN | AUD12A_ASSUMED
    if D.FAULT_ESP[0] and D.OWN_ESP[0]:
        xfail |= FAULT_ESP_COST  # (unit fx7)
        xfail |= FAULT_ALIGN_COST if getattr(D, "FAULT_ALIGN", [False])[0] else set()  # (unit fx8)
    if not D.OE_TABLE[0] and not D.FAULT_ESP[0] and D.OWN_ESP[0] \
            and D.OE_FLOW[0] and dead[0] and "DEAD_STALE" not in fx6_off:
        # (unit fx17, after unit aud18a's point: its one FAIL with --no-oe-table --no-fault-esp, on fx16's head too)
        # N0_fxsave_keeps_control's callee leaves the caller's frame address (`lea eax, [esp - 4]`) in its dead frame
        # at [esp - 0x30], which its fxsave does not overwrite (bytes 464..511 of the area; the flow takes the area
        # as E), so DEAD_STALE makes the call an escape point and the caller's load through the global may read the
        # local: refused, rightly (proved with --no-dead-stale or --no-dead-frame); with the table on OE_TABLE
        # refuses fxsave first, with FAULT_ESP and FAULT_ALIGN on its #GP; with FAULT_ESP on and FAULT_ALIGN off it is
        # proved (unit fx17's sweep: XPASS with --no-fault-align --no-oe-table)
        xfail.add("N0_fxsave_keeps_control")
    if D.OE_TABLE[0] and D.OWN_ESP[0]:
        xfail |= OE_TABLE_COST  # (unit fx7)
    elif not D.OE_FLOW[0]:
        xfail |= FX7_TABLE_FLOW
    # (TIB_STRICT acts in OWN_ESP's value flow, and through DEAD_FRAME's branch for the function proved: without them
    # it is as off; with DEAD_FRAME off its value-flow part still refuses some, TIB_STRICT_NO_DEAD)
    if strict[0] and D.OWN_ESP[0] and D.OE_FLOW[0] and dead[0]:
        xfail |= TIB_STRICT_COST
    elif strict[0] and D.OWN_ESP[0] and D.OE_FLOW[0]:
        xfail = (xfail - {"N_teb_from_callee"}) | TIB_STRICT_NO_DEAD | FX7_STRICT
    else:
        xfail |= AUD7A_ASSUMED | FX7_STRICT | (set() if D.OE_TABLE[0] else FX7_TABLE_STRICT)
    if not (strict[0] and D.OWN_ESP[0] and D.OE_FLOW[0]):
        xfail |= AUD9A_NO_STRICT  # (unit aud9a: TIB_STRICT's value-flow part refuses it, DEAD_FRAME on or off)
    for sw in fx6_off:
        xfail |= FX6_SWITCH_CASES[sw]
    xfail |= ({"N_nonnull_aligned_high"} if "OE_FRAME0" in fx6_off else set()) | (
        {"N0_nonnull_aligned_high_control"} if nonull else set())  # (unit aud9a: as N_nonnull_aligned_out_of_frame's)
    xfail |= (set() if OE_GUESS[0] else OE_GUESS_CASES) | (set() if OE_CHAIN[0] else OE_CHAIN_CASES)
    if D.OE_TABLE[0] and D.OWN_ESP[0]:
        xfail -= OE_TABLE_REFUSES  # (unit fx7: refused by the table whatever the switch that closed each)
    if D.FAULT_ESP[0] and D.OWN_ESP[0]:
        xfail -= FAULT_ESP_REFUSES  # (unit fx7: refused by FAULT_ESP, its division may fault)
        xfail -= FAULT_ALIGN_REFUSES if getattr(D, "FAULT_ALIGN", [False])[0] else set()  # (unit fx8: #GP)
    if not (CALL_EBP[0] and D.CALLEE_SAVED[0]) and not D.OE_FLOW[0]:
        xfail |= FX8_EBP_RET | AUD12A_EBP  # (unit fx8: F4's CALL_EBP and the flow's own return address cell)
    exact = TIB_EXACT[0] and strict[0] and D.OWN_ESP[0] and D.OE_FLOW[0]  # (unit fx9's TIB_EXACT acting)
    if not TIB_GIVEN[0]:  # (unit fx8)
        xfail |= (FX8_TIB_GIVEN - (FX9_GIVEN_EXACT if exact else set())) | (
            FX8_TIB_GIVEN_STRICT if not (strict[0] and dead[0]) else set())
    elif D.OWN_ESP[0] and D.OE_FLOW[0]:
        xfail |= TIB_GIVEN_COST
    if not strict[0]:
        xfail |= FX8_TIB_STRICT
    if not dead[0]:
        xfail |= {"N_tib_absent_join"} | (set() if TIB_GIVEN[0] or exact else {"N_tib_clean_tail_own"})
    if not TIB_GIVEN[0] and strict[0] and dead[0]:
        xfail |= TIB_GIVEN_GAIN
    if not TIB_SELF[0]:  # (unit fx9)
        xfail |= FX9_TIB_SELF
    elif D.OWN_ESP[0] and D.OE_FLOW[0]:
        xfail |= TIB_SELF_COST - (set() if strict[0] else TIB_SELF_COST_STRICT) - (
            set() if strict[0] and dead[0] else {"N0_teb_store_control"})
    if not exact:  # (unit fx9)
        xfail |= FX9_TIB_EXACT | (FX9_TIB_EXACT_GIVEN if not TIB_GIVEN[0] else set()) | AUD13A_PINS  # (and aud13a's)
    else:
        xfail |= TIB_EXACT_COST
    if TIB_SELF[0] and D.OWN_ESP[0] and D.OE_FLOW[0]:
        xfail -= FX9_SELF_CLOSES - (set() if strict[0] else {"N_tib_base_left_tibp"})  # (unit fx9)
    xfail |= AUD13A_OPEN  # (unit aud13a)
    xfail |= AUD14A_OPEN | (set() if D.OE_TABLE[0] else AUD14A_TABLE_OFF)  # (unit aud14a)
    xfail |= AUD15A_OPEN | AUD15A_ASSUMED | (set() if D.OE_TABLE[0] else AUD15A_TABLE_OFF)  # (unit aud15a)
    xfail |= D168_CASES  # (unit fx12: decision 168's, ASSUMES)
    xfail |= AUD16A_OPEN | AUD16A_DATA  # (unit aud16a; closed by unit fx13)
    # (unit fx13) each of aud16a's cases open with its switch off; the costs of each switch on
    xfail |= (SEH_HANDLER_COST | SEH_TIB_CONTROLS | (SEH_RESTORE_COST if D.SEH_RESTORE[0] else set())
              if D.SEH_HANDLER[0] else FX13_SEH)
    xfail |= FAULT_CTX_COST if D.FAULT_CTX[0] else FX13_CTX
    xfail |= CODE_RO_COST if D.CODE_RO[0] else FX13_DATA
    xfail |= FX13_OPEN | D175_CASES  # (decision 175's case, ASSUMES)
    # (unit aud17a's holes, unit fx14's fixes: closed in the default mode, or only behind a switch that is off; each
    # fix's costs in the cases expected UNPROVEN where it is on)
    closed = set()
    if D.SEH_HANDLER[0]:
        closed |= (FX14_SEH - (set() if D.SEH_RESTORE[0] else FX14_SEH_RESTORE)) | (
            FX14_OUTSIDE if D.SEH_OUTSIDE[0] else set()) | (FX14_DEEP if D.SEH_DEEP[0] else set())
        xfail |= (FX14_SEH_COST - (set() if D.SEH_RESTORE[0] else FX14_SEH_RESTORE_COST)) | FX14_TIB_CONTROLS | (
            FX14_OUTSIDE_COST if D.SEH_OUTSIDE[0] else set()) | (FX14_DEEP_COST if D.SEH_DEEP[0] else set())
        # (unit fx17: G_seh_callee_callee's callee's callee stores through the chain's value, `mov [eax], ecx`, which
        # seh_why's moves-only rule refuses whatever SEH_RESTORE, so SEH_DEEP alone closes it, and its control)
        # (unit fx18: seh_why's one memory model and root 2's class close G_seh_callee_callee without SEH_DEEP too, a
        # callee's cells taking the chain's class where a callee it does not check may read fs:[0], and G_seh_xlat
        # without SEH_RESTORE, its callee's xlatb reading a value that may hold the chain's; their controls the cost)
        if not D.SEH_DEEP[0]:
            closed |= FX14_DEEP
            xfail |= FX14_DEEP_COST
        elif not D.SEH_RESTORE[0]:
            closed.add("G_seh_xlat")
            xfail |= FX14_SEH_RESTORE_COST
    if D.FAULT_CTX[0]:
        closed |= FX14_CTX | (FX14_FAULT_DEEP if D.FAULT_DEEP[0] else set())
        xfail |= FX14_CTX_COST | (FX14_FAULT_DEEP_COST if D.FAULT_DEEP[0] else set())
    if getattr(D, "FPSTAT", [False])[0]:
        closed |= FX14_FPSTAT
        xfail |= FX14_FPSTAT_COST | (FX14_FPSTAT_RET_COST if D.FPSTAT_RET[0] else set())
        # (unit fx15: the canonical model's cases; each switch's hole an expected failure with it off, or ASSUMES)
        xfail |= (FX15_FOP if not D.FPSTAT_FOP[0] and not (D.FPSTAT_FIP[0] and D.FPSTAT_FIP_PAIR[0]) else set()) \
            | (FX15_UNDEF if D.FPSTAT_UNDEF[0] else set())  # (unit fx17: decision 185's key holds the opcode bits, so
        # FIP by the paired instruction refuses X_fs_fop's two encodings with FOP off too)
        if D.FPSTAT_MASK[0] or D.FPSTAT_RET[0]:
            xfail |= FX15_CALL_COST
        else:  # (--no-fpstat-mask with --no-fpstat-ret: the status given to KA not compared, unit fx14's hole)
            xfail |= FX15_BAD - FX15_STACK
        # (unit fx16: FIP by place; each case open with the half that compares it off)
        xfail |= FX16_FIP if not D.FPSTAT_FIP[0] else (
            (set() if D.FPSTAT_RET[0] else {"X_fip_ret"}) | (set() if D.FPSTAT_MASK[0] or D.FPSTAT_RET[0]
                                                             else {"X_fip_call"}))
        # (X_fip_fault: the fault marker's ctxfp is FPSTAT's, compared with FAULT_CTX off too)
    else:
        xfail |= FX15_BAD - FX15_STACK | FX16_FIP  # (unit fx15: FPSTAT off, the status not looked at)
    closed.add("G_seh_fistp")  # (unit fx17: X87_FORMS has no fs: form, `fistp dword [fs:0]` refused whatever
    xfail.add("G0_seh_fistp_control")  # SEH_HANDLER, its control too)
    xfail |= AUD17A_OPEN - closed
    xfail |= AUD18A_OPEN  # (unit aud18a's counterexamples: open in every mode)
    # (unit aud19a's counterexamples; unit fx18: closed with SEH_HANDLER, Z_rec_popmem with SEH_RESTORE too, their
    # controls the cost; decision 187's cases ASSUMES)
    if D.SEH_HANDLER[0]:
        xfail |= (FX18_CELL_COST | FX18_NEW_COST) - (set() if D.SEH_RESTORE[0] else FX18_CELL_RESTORE_COST)
        xfail |= set() if D.SEH_RESTORE[0] else FX18_RESTORE
    else:
        xfail |= (FX18_CLOSED | FX18_NEW) - FX18_MAIN
    xfail |= FX18_MAIN_COST
    if not (getattr(D, "FPSTAT", [False])[0] and D.FPSTAT_PUSH[0]):
        xfail |= FX18_PUSH_REFUSED
    ASSUMES.update({n: D187 for n in D187_CASES})
    xfail |= D187_CASES
    if D.SEH_OUTSIDE[0]:
        # (unit fx19, found by its sweep of the modes: with SEH_OUTSIDE on since unit fx18's root 1 the controls of
        # P_walk_depth that call through a pointer are refused by seh_why, the callee's stores into its 64 argument
        # bytes taking the chain's class, the return address's cell among them, read at the ret; the pop walks take
        # that refusal: an expected failure there)
        xfail.add("P_walk_depth")
    # (unit fx19, decision 189: SEH_CALLEE_FRAME's cases refused with it on, their controls the cost; the cases fx18's
    # wider reading proved refused, their controls the cost; every one open with SEH_HANDLER off)
    if D.SEH_HANDLER[0]:
        xfail |= FX19_COST | (FX19_CFRAME_COST | FX19_ABOVE_COST if D.SEH_CALLEE_FRAME[0] else
                              FX19_CFRAME | FX19_ABOVE)
    else:
        xfail |= FX19_REFUSED | FX19_CFRAME | FX19_ABOVE
    if getattr(D, "FPSTAT", [False])[0] and not D.FPSTAT_UNDEF[0] and D.FPSTAT_RET[0]:
        xfail.add("X0_fs_fxch_control")  # (unit fx18: the two sides' fxch and fstp leave C0, C2, C3 each its own;
        # unit fx19: compared at the ret, FPSTAT_RET's: with --no-fpstat-ret too it is proved)
    xfail |= FX17_CHAIN_COST if D.SEH_HANDLER[0] else {"Y_chain_ctrl", "Y_chain_ctrl_mem"}  # (fx17: moves only)
    # (unit fx17: decision 185, FIP by the paired instruction: its cases ASSUMES where FIP is compared so, refused by
    # place with --no-fpstat-fip-pair; X_fip_pair_order refused either way, open with the status not compared at KF)
    fip_on = getattr(D, "FPSTAT", [False])[0] and D.FPSTAT_FIP[0]
    if fip_on and D.FPSTAT_FIP_PAIR[0]:
        ASSUMES.update({n: D185 for n in D185_CASES})
        xfail |= D185_CASES
    if not fip_on:
        xfail |= FX17_FIP
    elif not (D.FPSTAT_MASK[0] or D.FPSTAT_RET[0]):
        xfail |= {"X_fip_pair_order", "X_fip_pair_moved"}
    if D.FPSTAT[0]:  # (unit fx17: FPSTAT_PUSH, X_fs_push_full open with it off, its cost with it on; unit fx18: on by
        # default from decision 186's entry state, FPSTAT_ENTRY, X_fs_push_full ASSUMES; fx17's cost without it)
        if D.FPSTAT_PUSH[0] and D.FPSTAT_ENTRY[0]:
            if D.FPSTAT_UNDEF[0] or not D.FPSTAT_RET[0]:  # (unit fx18, fx17's open point: with --no-fpstat-undef
                # the fld1's C0, C2 and C3, each instruction's own symbol, tell the sides apart first: refused, ok, not
                # its XPASS; unit fx19: at the ret, FPSTAT_RET's compare, so with --no-fpstat-ret too ASSUMES again)
                ASSUMES.update({n: D186 for n in D186_CASES})
                xfail |= D186_CASES
            xfail |= FX18_PUSH_COST
        else:
            xfail |= FX17_PUSH_COST if D.FPSTAT_PUSH[0] else FX17_PUSH
    else:
        xfail |= FX17_PUSH
    # (unit aud18a: its must-refuse cases, each refused by the one check it isolates, open where that check is off)
    if not D.FPSTAT[0]:
        xfail.add("Y0_fs_callee_fault_ret")  # (refused by FPSTAT's ret half, and since unit fx17 by fp_read_why's fault
        # point in the callee)
    if not (D.FPSTAT[0] and D.FPSTAT_FIP[0] and D.FAULT_CTX[0]):
        xfail.add("X_fip_fault_only")  # (the fault marker's FIP)
        if not (D.FPSTAT[0] and D.FPSTAT_PUSH[0] and not D.FPSTAT_ENTRY[0]):
            xfail.add("X_fip_fault_pair")  # (unit fx17's, the same; with FPSTAT_PUSH on its two orders of pushes
            # refuse it, unit fx18: but from decision 186's entry state, where they push onto empty registers)
    if not D.FPSTAT[0]:
        xfail.add("X_fs_call_prior")  # (unit fx17: the status after a call)
        xfail.add("X_fip_pair_block")  # (unit fx17: refused by the status compared at the edge, FPSTAT's)
    # (unit fx17: aud18a's cases, closed by its fixes, open where the model they live in is off: the x87 status for the
    # callee's fault and the idiom's call; the status handed to the call, FPSTAT_MASK's, for the idiom's)
    if not D.FPSTAT[0]:
        xfail |= {"Y_fs_callee_fault", "Y_fs_idiom_call"}
    if not D.FPSTAT_MASK[0]:
        xfail.add("Y_fs_idiom_call")
    if D.SEH_HANDLER[0] and not D.OE_FLOW[0]:
        # (unit fx18, fx17's open point, the OE_FLOW-off gaps: with OE_FLOW off and FAULT_CTX on they were XPASS, refused
        # by seh_why's moves-only rule too, which fx17 took as closing them only with FAULT_CTX off as well; four of
        # them, set again below, at the end)
        xfail -= FX17_CHAIN_CLOSES
    if not (D.FPSTAT[0] and D.FPSTAT_MASK[0]):
        xfail.add("X_fs_nested_read")  # (the status handed to the call, which mask_calls masked before fx15)
    if not D.FPSTAT[0]:
        xfail.add("X_fs_emp_read")
    # (unit fx10: STALE_ANY's pairs, open with it and DEAD_STALE both off or OWN_ESP's value flow off, N_stale_mix_left
    # with TIB_STRICT off too, or TIB_EXACT and DEAD_FRAME off; each control proved where its case is open)
    flow = D.OWN_ESP[0] and D.OE_FLOW[0]
    s_open = not flow or (not STALE_ANY[0] and "DEAD_STALE" in fx6_off)
    for bad_, ctl in (("N_stale_mix_left", "N0_stale_mix_left_control"), ("N_stale_mix_esp", "N0_stale_mix_esp_control"),
                      ("N_stale_mix_join", "N0_stale_mix_join_control")):
        xfail |= {bad_} if s_open or (bad_ != "N_stale_mix_esp" and (not strict[0] or not (TIB_EXACT[0] or dead[0]))) \
            else {ctl}
    if STALE_ANY[0] and not dead[0] and flow:
        xfail |= FX10_STALE_COST_NODEAD
    if D.OWN_ESP[0] and D.FAULT_ESP[0]:
        xfail = (xfail - FX10_UNMASK_REFUSES) | (set() if D.OE_TABLE[0] else FX10_UNMASK_COST)
    if D.OWN_ESP[0]:
        xfail -= FX10_PREFIX_REFUSES
    if not (strict[0] and D.OWN_ESP[0] and D.OE_FLOW[0]):
        xfail |= AUD13A_CLOSED  # (unit fx10: TIB_STRICT's OE_UP in OWN_ESP's value flow refuses them)
    else:
        xfail |= (set() if TIB_EXACT[0] else AUD13A_CLOSED - AUD13A_CLOSED_DEAD) | (
            set() if dead[0] else AUD13A_CLOSED_DEAD)  # (unit fx10: aud12a's N_tib_up_left with TIB_EXACT off)
    # (unit fx17) two TIB cases the chain rule refuses whatever switch opens them otherwise: N_tib_maskmov_fs (`mov
    # edx, [eax]` through fs:[0]'s value, seh_why's) and N_tib_up_rep_ret (the callee's `rep movsd` from it, SEH_DEEP's)
    if D.SEH_HANDLER[0]:
        xfail.discard("N_tib_maskmov_fs")
        if D.SEH_DEEP[0]:
            xfail.discard("N_tib_up_rep_ret")
    print(f"IMPLICIT {'on' if D.IMPLICIT[0] else 'off'}" + ("" if off or D.IMPLICIT[0] else
                                                            " (expected on: dfequiv's default is IMPLICIT on)")
          + f", ARGREADS {'on' if D.ARGREADS[0] else 'off'}, ARGVALS {'on' if D.ARGVALS[0] else 'off'}"
          + f", NONNULL {'on' if D.NONNULL[0] else 'off'}, OWN_ESP {'on' if D.OWN_ESP[0] else 'off'}"
          + f", OE_RET {'on' if D.OE_RET[0] else 'off'}, OE_FLOW {'on' if D.OE_FLOW[0] else 'off'}"
          + f", OE_GUESS {'on' if OE_GUESS[0] else 'off'}, OE_CHAIN {'on' if OE_CHAIN[0] else 'off'}"
          + f", DEAD_FRAME {'on' if dead[0] else 'off'}"
          + f", CALLEE_SAVED {'on' if D.CALLEE_SAVED[0] else 'off'}"
          + f", TIB_STRICT {'on' if strict[0] else 'off'}" + "".join(f", {sw} off" for sw in sorted(fx6_off))
          + ("" if CALL_EBP[0] else ", CALL_EBP off") + ("" if TIB_GIVEN[0] else ", TIB_GIVEN off")
          + ("" if TIB_EXACT[0] else ", TIB_EXACT off") + ("" if TIB_SELF[0] else ", TIB_SELF off")
          + ("" if getattr(D, "FAULT_ALIGN", [True])[0] else ", FAULT_ALIGN off")
          + ("" if getattr(D, "END_ALIGN", [True])[0] else ", END_ALIGN off"))
    if D.SEH_HANDLER[0] and not D.OE_FLOW[0]:
        xfail -= FX17_CHAIN_CLOSES  # (unit fx18: AUD13A_CLOSED's and the stale sets' four, refused there as the rest)
    failed = xfailed = assumed = 0
    for name in names:
        why, c = check(name)
        bad = CASES[name][3]
        what = (f"differ at esp0 {c[0]:#x}: (eax, global) {tuple(hex(x) for x in c[1])} / {tuple(hex(x) for x in c[2])}"
                if c else "agree concretely")
        if name in ASSUMES and name in xfail:  # (unit fx9)
            print(f"ASSUMES {name} ({ASSUMES[name]}): "
                  + ("holds even without the assumption" if not why else "wrong only where the assumption excludes")
                  + f": {what}" + ("; " + "; ".join(why) if why else ""))
            assumed += 1
        elif name in xfail:
            print(f"{'XPASS' if not why else 'XFAIL'} {name}: {what}" + ("; " + "; ".join(why) if why else ""))
            xfailed += bool(why)
        else:
            print(f"{'ok  ' if not why else 'FAIL'} {name}: {what}" + ("; " + "; ".join(why) if why else ""))
            failed += bool(why)
    pins = refusal_pins() if D.OWN_ESP[0] and not args else []
    for name, why in pins:
        print(f"{'ok  ' if why else 'FAIL'} {name}: " + (f"refused: {why[:160]}" if why else "accepted by OWN_ESP's check"))
        failed += not why
    fpins = fx8_pins() if not args else []  # (unit fx8)
    if D.OWN_ESP[0] and not args:  # (unit fx8: movups's control, accepted with the table off)
        for name, text in FX8_ALIGN_OK.items():
            img, _ = image("call K12R; ret", {"K12R": text})
            D.clear_image_caches()
            why = D.oe_summary(img, BASE + SLOTS[0])[0]
            ok_ = (why is None) if not D.OE_TABLE[0] else (why is not None and "OE_FORMS" in why)
            fpins.append((name, None if ok_ else (f"refused: {why[:120]}" if why else "accepted by the table")))
    for name, why in fpins:
        print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (
            why if why is not None else "its pop not shown" if name == "P_ebp_callee_leave_pop" else
            "every write of ebp shown, a restore kept" if name == "P_saved_kept_ebp" else
            "not shown to return" if name.startswith("P_") else
            "accepted (the table off)" if not D.OE_TABLE[0] else "refused by the table (OE_FORMS)"))
        failed += why is not None
    pins = pins + fpins
    apins = aud10a_pins() if D.OWN_ESP[0] and D.FAULT_ESP[0] and not args else []  # (unit aud10a)
    for name, open_, why in apins:
        if open_:
            print(f"{'XPASS' if why else 'XFAIL'} {name}: " + (f"refused: {why[:160]}" if why else
                                                              "accepted by OWN_ESP's check (an alignment #GP: FAULT_ESP)"))
            xfailed += not why
        else:
            print(f"{'ok  ' if why else 'FAIL'} {name}: " + (f"refused: {why[:160]}" if why else
                                                            "accepted by OWN_ESP's check"))
            failed += not why
    lpins = aud13a_pins() if D.OWN_ESP[0] and not args else []  # (unit aud13a; closed by unit fx10)
    for name, why in lpins:
        print(f"{'ok  ' if why else 'FAIL'} {name}: " + (
            f"refused: {why[:160]}" if why else "accepted by OWN_ESP's check (a hidden LOCK's #UD: FAULT_ESP)"))
        failed += not why
    apins = apins + [(n, False, w) for n, w in lpins]
    zpins = fx10_pins() if not args else []  # (unit fx10)
    for name, why in zpins:
        print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why if why is not None else "as expected"))
        failed += why is not None
    kpins = fx11_pins() if not args else []  # (unit fx11)
    for name, why in kpins:
        print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why if why is not None else "as expected"))
        failed += why is not None
    wpins = aud15a_pins() if not args else []  # (unit aud15a: P_far_walks, closed by unit fx12)
    for name, open_, why in wpins:
        if open_:
            print(f"{'XFAIL' if why else 'XPASS'} {name}: " + (why[:400] if why else "every walk as the CPU"))
            xfailed += bool(why)
        else:
            print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why if why is not None else "as expected"))
            failed += why is not None
    hpins = aud16a_pins() if not args else []  # (unit aud16a: P_seh_walks, open; P_walk_refusals)
    for name, open_, why in hpins:
        if open_:
            print(f"{'XFAIL' if why else 'XPASS'} {name}: " + (why[:400] if why else "no pop read for K29D"))
            xfailed += bool(why)
        else:
            print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why if why is not None else "as expected"))
            failed += why is not None
    wpins = wpins + hpins
    dpins = fx12_pins() if not args else []  # (unit fx12)
    dpins = dpins + (fx13_pins() + fx13_real_pin() if not args else [])  # (unit fx13)
    dpins = dpins + (aud17a_pins() if not args else [])  # (unit aud17a)
    dpins = dpins + (fx14_pins() if not args else [])  # (unit fx14)
    dpins = dpins + (fx17_pins() if not args else [])  # (unit fx17)
    dpins = dpins + (aud19a_pins() if not args else [])  # (unit aud19a)
    dpins = dpins + (fx18_pins() if not args else [])  # (unit fx18)
    for name, why in dpins:
        if name in xfail:  # (unit fx19: a pin expected to fail in a mode, as a case: P_walk_depth with SEH_OUTSIDE)
            print(f"{'XPASS' if why is None else 'XFAIL'} {name}: " + (why[:400] if why is not None else "as expected"))
            xfailed += why is not None
            continue
        print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why[:600] if why is not None else "as expected"))
        failed += why is not None
    opins = aud19a_open_pins() if not args else []
    for name, why in opins:  # (unit aud19a: open, expected failures)
        print(f"{'XFAIL' if why else 'XPASS'} {name}: " + (why[:400] if why else "refused"))
        xfailed += bool(why)
    rpins = fx16_real_pin() if not args else []
    for name, why in rpins:  # (unit fx16: an expected failure with SEH_SCOPE off)
        if D.SEH_SCOPE[0] and why is not None and why.startswith("BAD control refused") and not any(
                t in why for t in ("wanted a refusal", "passed the gate")):
            # (unit fx19: the frame refused, its control too, by the "below" rule: __SEH_prolog leaves fs:[0]'s value
            # below its entry esp, in cells seh_why's call does not place, so each cell of the frame it leaves may hold
            # it, and the frame's `and dword ptr [ebp - 0x1c], 0` uses it; an expected failure until seh_why places
            # __SEH_prolog's record; SEH_SCOPE is off by default)
            print(f"XFAIL {name}: the SSE2 frame refused (the below rule, unit fx19): {why[:400]}")
            xfailed += 1
        elif D.SEH_SCOPE[0]:
            print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why[:600] if why is not None else "as expected"))
            failed += why is not None
        else:
            print(f"{'XFAIL' if why else 'XPASS'} {name}: " + (why[:400] if why else "accepted with SEH_SCOPE off"))
            xfailed += bool(why)
            failed += not why
    spins = aud18a_scope_pins() if not args else []
    whole = any(n == "P_aud18a_scope_control" for n, _w in spins)  # (unit fx19: the frame refused whole, D189)
    for name, why in spins:  # (unit aud18a: SEH_SCOPE's holes, expected failures)
        if name == "P_aud18a_scope_control":
            # (unit fx19: refused by the below rule, as P_seh_scope's control: an expected failure)
            print(f"XFAIL {name}: the SSE2 frame refused (the below rule, unit fx19): {why}")
            xfailed += 1
        elif whole and not name.startswith("P_aud18a_refuse_"):
            # (unit fx19: with the frame refused whole each hole's mutant is refused with it, as it must be)
            print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + ("refused with the frame (the below rule)" if why
                                                                      is None else why[:300]))
            failed += why is not None
        elif name.startswith("P_aud18a_refuse_"):  # (a check's own pin: refused, as it must be)
            print(f"{'FAIL' if why.startswith('REFUSE') else 'ok  '} {name}: " + why[:200])
            failed += why.startswith("REFUSE")
        else:
            print(f"{'XPASS' if why is None else 'XFAIL'} {name}: " + ("refused" if why is None else why[:300]))
            xfailed += why is not None
    xpins = fx9_pins() if not args else []  # (unit fx9)
    for name, why in xpins:
        print(f"{'ok  ' if why is None else 'FAIL'} {name}: " + (why if why is not None else "as expected"))
        failed += why is not None
    # (unit fx18: the expected-failure pins counted too, aud19a's note: "passed" dropped by one for each)
    n = len(names) + len(pins) + len(apins) + len(xpins) + len(zpins) + len(kpins) + len(wpins) + len(dpins) \
        + len(spins) + len(opins) + len(rpins) - assumed
    print(f"{n - failed - xfailed}/{n} passed" + (f", {xfailed} expected failures (XFAIL)" if xfailed else "")
          + (f"; {assumed} case{'s' if assumed > 1 else ''} showing an assumption (ASSUMES, not counted)"
             if assumed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
