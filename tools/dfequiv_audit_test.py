#!/usr/bin/env python3
"""Counterexamples to tools/dfequiv.py's stack and flags model, from the independent audit of unit dfs1's and
unit jt2's changes (unit aud4b, 2026-12-29), its re-check of unit fx2's fixes, the cases of unit fx2's and unit
fx3's fixes (G, S, U, DE, D, F below), unit aud5b's audit of unit fx3's changes and unit aud6b's of unit int1's
and unit cs1's (at the end).

  tools/dfequiv_audit_test.py [--no-flags-call] [--no-guess-returns] [--no-call-ecx] [--no-callee-saved] [NAME ...]
                                           (in the dev shell: it needs capstone, no build/); the options set
                                           dfequiv's switches as named (--no-flags-call turns FLAGS_RET off with
                                           it; all four are on by default, CALLEE_SAVED since 2026-12-30): the
                                           cases a switch closes are expected failures while it is off (XFAIL_BY)
  tools/dfequiv_audit_test.py --mutants    each check the cases pin taken out in turn (the shift count's mask, unit
                                           fx2's and unit fx3's fixes): the case named must then fail (unit fx12:
                                           the P mutants take the pop walks' depth out too, both, blind_walk, and
                                           callee_returns' trap check the walks' trap kind, trap_other, as since
                                           fx12 the walks refuse those cases themselves)

Each case is a synthetic pair of functions, the original and ours, assembled once (GNU as, intel syntax) and
kept here as bytes beside their text. A small concrete x86-32 interpreter (Emu) runs both sides from the same
machine state: a counterexample must really differ there (in eax, edx, ebx, esi, edi or the cell 0x700f00), a
control must agree; then dfequiv must give the sound verdict (a counterexample UNPROVEN, a control PROVEN).
The cases PROVEN on the code they were found on are expected failures (XFAIL), listed in XFAIL below; the run
exits 0 while every other case passes, and an XFAIL case that passes is printed as XPASS (take it off XFAIL).

Images: the function at 0x700000, its callees at 0x700900, a data cell at 0x700f10 (one case), the "global"
cell at 0x700f00. Arguments 0x1234, 0x5678 above the return address; registers 0x1000, 0x2000, ... in eax,
ecx, edx, ebx, esp (replaced), ebp, esi, edi.

A pop guessed 0 hidden by a restore of esp (G_*): in the function being proved (Exec.i_call in a frame that is
not aligned), a call through a pointer, or a direct call whose `ret N` callee_pop cannot read, pops 0 (cdecl), and
the docstring's argument is that "the check at `ret` (esp equals the entry esp on both sides) catches a wrong
guess". It does not when esp is set from a register within the block: `mov esp, ebp` (or `lea esp, [ebp]`,
`xchg esp, ebp`) evaluates esp as ebp's value, the entry esp - 4, so esp at ret is the entry esp whatever the
callee popped, while every esp-relative access between the call and the restore is off by the real pop. The
callee is `ret 4` (a stdcall function through a pointer: `call ecx`, `call dword ptr [eax + 8]`), so after the
call [esp] is the local [ebp - 8]; the two sides exchange a store to [esp] and a load from [ebp - 8], which the
model takes as two cells 4 bytes apart:
  G_mov_esp_ebp        `push ebp; mov ebp, esp; sub esp, 8; L = 0; push arg0; call ecx; [esp] = arg1; eax = L;
                       mov esp, ebp; pop ebp; ret` against the load before the store: eax is arg1 / 0.
  G_lea_esp_ebp        the same with `lea esp, [ebp]`;
  G_xchg_esp_ebp       with `xchg esp, ebp` (ebp is then restored by the pop);
  G_direct_unknown_pop a direct call to a callee that returns through `pop edx; add esp, 4; jmp edx` (no `ret N`
                       for om.callee_pop to read);
  G_method_pointer     `call dword ptr [eax + 8]`, the method of a vtable (the cell 0x700f10 holds the callee).
  G0_two_blocks_caught the restore in a block of its own: ebp is an entry symbol there in a plain frame, so esp at
                       ret is not the entry esp and the pair is UNPROVEN (caught).
  The callees' analyses refuse a restore after a guess since unit dfs1 (jt_stack_check, "hidden"); in an aligned
  frame nothing is guessed (upop). The function being proved had neither check. Closed by unit fx2
  (Exec.guess_esp_check): after a guessed pop in the block, esp is written only as itself plus a constant, or from
  an ebp copied from esp after the guess. Its neighbours, the other writes of esp from a value (unit fx2):
  G_mov_esp_reg        esp saved in ebx before the call, `mov esp, ebx` after it (PROVEN on the merged base);
  G_add_esp_reg        `mov ecx, ebp; sub ecx, esp; add esp, ecx`: ecx is a constant in the model, the real pop less
                       than that (PROVEN on the merged base);
  G0_mov_esp_mem_caught  ebx stored to [ebp - 4] after the call and esp loaded from it: UNPROVEN on the merged base
                       too (the model does not forward a load from a store, so esp is not the entry esp at the ret);
  G0_guess_right_control  the callee is `ret` and the epilogue `add esp, 12` (aud4b's control restored esp with
                       `mov esp, ebp`, which the rule now refuses whatever the callee pops);
  G0_ebp_after_guess_control  `mov ebp, esp` after the call, `mov esp, ebp` later: ebp carries the guess, PROVEN.
  Unit aud4b's re-check of the fix (round 11): its own state is caught,
  G0_two_guesses_caught  two guessed calls, ebp copied from esp between them, `mov esp, ebp` after the second: the
                       copy holds the first guess only (the second resets gebp; UNPROVEN, caught);
  G0_ebp_rewritten_caught  ebp copied from esp after the guess, then overwritten by `mov ebp, ebx` (esp before the
                       call), then `mov esp, ebp` (any write of ebp clears gebp; UNPROVEN, caught);
  but a pop that is not guessed can be wrong as well: om.callee_pop reads the `ret N` of every ret, and a callee
  that sets esp itself and returns by a plain `ret` pops "0". __chkstk (0x5b5980; ours 0x5b8ce0) is one: `mov eax,
  N; call __chkstk` lowers esp by N, like `sub esp, N`. So guess_esp_check does not run, and the epilogue's `mov
  esp, ebp` hides the error from the check at the ret exactly as a wrong guess did (the five such callees in each
  exe: __chkstk, __SEH_prolog, which sets ebp too, __SEH_epilog, and two CRT functions; stack_pop, the aligned
  frames' reading, refuses all five):
  G_chkstk_known_pop   `push ebp; mov ebp, esp; mov eax, 0x20; call C` (C, at 0x700900: esp lowered by eax, then
                       `ret`), then a store to [esp + 0x28] and a load of [ebp + 8] exchanged: in the model esp is ebp
                       and the store's cell is ebp + 0x28; really it is ebp + 8, the load's: eax 5 / 0x1234, PROVEN
                       (on main too; an expected failure until unit fx3). Measured with a pop guessed for the five (callee_pop None where
                       stack_pop is None): no counted function lost; that fix refuses this case's `mov esp, ebp`,
                       so it is UNPROVEN however the cells are arranged (modelling the callee, esp lowered by eax,
                       would keep such functions).
  Closed by unit fx3 (dfequiv's "A pop read from a callee"): a callee's `ret N` is its pop only when its own code
  shows it (pop_shown: its decoding passes jt_stack_check, esp the entry esp at every ret and tail jump, the same
  `ret N` everywhere, its tail-jump targets shown the same way); otherwise the pop is guessed (plain frames) or
  unknown (aligned ones). Its neighbours, each PROVEN before (stack_pop accepts the first callee, so aud4b's
  simulated fix, a guess where stack_pop refuses, missed them):
  G_pop_more_than_ret  the callee `pop ecx; add esp, 8; push ecx; ret` pops its 8 bytes of arguments and returns by a
                       plain `ret`: after `push 1; push 2; call C` a store to [esp + 0x10] and a load of [ebp - 0x10]
                       exchanged, really one cell: eax 5 / 0;
  G_tail_to_chkstk     G_chkstk_known_pop's caller with C a tail jump to the __chkstk-like callee (om.callee_pop follows
                       the jump and reads its `ret`; pop_shown asks the target);
  G_aligned_pop_more   an aligned frame (stack_pop's reading): a local's address in esi before the call, a store to
                       [esp + 0x10] after it and a load through esi exchanged: eax 5 / 7;
  K_nested_chkstk_frame  (CALLEE_CASES) a callee whose nested call is __chkstk-like, its frame restored from ebp: its
                       depths after the call were taken from the wrong pop (aud4b's "depths 132 where the real depth
                       is 164"); now that pop is guessed, and the restore from ebp hides the guess: unanalysed;
  POP_CASES            pop_shown on its own (a `ret 8`, a tail jump to `ret 4`, a nested callee shown; the __chkstk-like
                       callee, the one popping more, a tail jump to it, rets that differ, the nested frame);
  G0_pop_shown_control the callee `mov eax, [esp + 4]; ret 8`, shown, and cells that really differ: PROVEN.
  Unit cs1's POP_INFERRED (pop_shown through one call whose pop is guessed: the depth at the rets after it, the
  then jt_stack_check with that pop, whose reach refuses a cycle after the call): P_inferred_indirect (0x573f00's `push edx; push eax; call
  [ecx + 0x3c]; ...; ret 4`: shown 4, not shown before), P_inferred_two_calls, P_inferred_hidden (`leave` after
  the call), P_inferred_loop and P_inferred_join (rets after it at two depths): not shown.
  Found, not fixed (an existing stated assumption, for the maintainer): a callee may also write a callee-saved
  register, which the model takes as surviving the call (dfequiv's docstring: "callee-saved registers survive a
  call"); __SEH_prolog sets ebp. G_callee_sets_ebp: the callee `pop ecx; mov ebp, esp; push ecx; ret` (its pop 0,
  shown) leaves ebp at the caller's esp, and a store to [ebp + 8] and a load of [esp + 8] exchanged are really one
  cell: eax 5 / 0, PROVEN (XFAIL). Closed by unit int1's CALLEE_SAVED, on since the maintainer's decision of
  2026-12-30 (an expected failure with --no-callee-saved only).

A guess that "reaches a ret" only along a path never taken (S_reach_untaken_path): jt_stack_check's ret0 and
reach (unit jt2; every callee since unit dfs1) take a guessed pop as checked when a path from the call reaches a
ret at the entry esp, "the real depth at a ret being 0 under the existing assumption that a callee returns behind
its call". That holds on the paths the callee takes. The callee at 0x700900 pushes esi and 1, calls a `ret 4`
function through ecx (the pop guessed 0) and returns only when it got 0x12345678 back, along a path written for
the guess (`add esp, 0x88; pop esi; ret`); it gets 0, and the path it takes loops, passing [esp + 0x84] to G
(0x700a00, which stores its argument in the global): really the saved esi, in the model the 1 pushed below it.
So the caller's esi is not observed, and two callers that differ in esi before the call are PROVEN, while G
stores 0x1111 / 0x2222 (the Emu stops after 200 steps: the callee does not return). PROVEN with
--no-callee-stack too (as on main). Compiled code is consistent with the real pops on every path, taken or not
(its stack depth is a function of the program point), so this is an assumption to state, beside frame_scan's
"the original's esp is path-independent at every join", rather than a fix. Closed by unit fx2 without one
(jt_stack_check, guess_may_loop): the blocks reachable from a guessed call must hold no cycle, so every execution
from the call ends at a ret or a tail jump, where the depth is checked (measured: no function lost). Its neighbour
in the function being proved (the same rule there costs 7 counted functions; the maintainer took the loss, unit
fx3: Prover.run, guessed_calls and guess_may_loop on both sides):
  S_proved_untaken_path  `push ebp; mov ebp, esp; sub esp, 8; L = 0; push arg0; call ecx` (a `ret 4` function),
                       then `[esp] = arg1` and `eax = L` exchanged, eax passed to G (0x700a00, which stores it and
                       returns 0), and a ret only when G returned 0x12345678, a loop otherwise: G stores arg1 / 0,
                       PROVEN on worker/fx2 (an expected failure there).
  A neighbour of the callees' rule (unit aud4b, round 11's re-check), closed by unit fx3's GUESS_RETURNS (off by
  default, so still an expected failure; it passes with DFEQUIV_GUESS_RETURNS=1; S_reach_noreturn is the same pair):
  S_nested_callee_loops  the callee of S_reach_untaken_path without its loop or its test: after the guessed call it
                       passes [esp + 0x84] to G and returns (`add esp, 0x88; pop esi; ret`), so no cycle follows the
                       guess; but G (0x700a00) stores its argument and never returns, so that ret checks nothing on
                       the execution: G stores 0x1111 / 0x2222, PROVEN (XFAIL). The callees' rule reads "a call
                       returns behind itself" as "every call returns"; the narrow reading (one that returns, returns
                       behind itself) holds of compiled code, which calls functions that never return (exit, abort,
                       _CxxThrowException).
A guess whose execution ends before the ret (S_* of unit fx3; dfequiv's "A call that may not return"): "a call
returns behind itself" read narrowly, a call that returns returns there, and it may also not return. The check at
the ret then misses an execution that, after a wrong guess, stores through a misplaced cell and calls a function
that never returns. Each case: `call ecx` popping 4 (guessed 0), `[esp] = arg1` and a load of the local L exchanged
(really the same cell), L stored to the global, then:
  S_proved_noreturn    a call to 0x700a00, which loops: PROVEN without the check, the global 0x5678 / 0;
  S_proved_noreturn_tail  a tail jump there; S_proved_noreturn_nested  0x700a00 calls one that loops;
  S_proved_noreturn_pointer  the call through a pointer; S_proved_div_fault  a division by the cell 0x700f10 (0):
                       both sides fault after the store;
  S_reach_noreturn     a callee's analysis (S_reach_untaken_path's callee with a call that never returns for the
                       loop): the caller's esi is not observed without the check;
  S0_noreturn_shown_returns_control, S0_reach_returns_control  the callee after the guess shown to return (and the
                       guess right): PROVEN.
  RET_CASES check callee_returns on its own. The check is off in dfequiv by default (it costs two counted
  functions, the maintainer decides): these cases run with it on ('returns' in their options).

The callees' stack checks (K_*, jt_stack_check through callee_func; they pass on worker/dfs1): four of its
checks that no case of --selftest-calleestack fails without (unit aud4b's source mutants of jt_stack_check, each
taken out alone: --selftest-calleestack still reported 0 unexpected); each case below fails without exactly its
check:
  K_lea_esp_ebp_epilogue  `lea esp, [ebp - 8]` before `pop edi; pop esi; pop ebp; ret` (MSVC's epilogue with saved
                       registers) is decoded: the restore's depth is ebp's minus the displacement;
  K_join_bases_differ  two paths joining at the same depth below different bases (one through `and esp, -16`):
                       unanalysed (the join compares the base too);
  K_ret_at_aligned_base  a ret at depth 0 below the aligned base, not the entry esp: unanalysed;
  K_pop_esp            `pop esp`: unanalysed (an unmodelled write of esp, not a pop of 4 bytes).

Flags after a call or a div (F_*): Exec sets the flags to None after a call and after div/idiv (their flags are
the callee's, or undefined), and need_flags refuses a read of them. But inc/dec (which keep CF) and a shift whose
count may be 0 (which keeps every flag, unit dfs1) take the older flags as a kid of their own node, and when there
are none in the block they take flin(B), the flags at the BLOCK'S ENTRY (Exec.incdec, Exec.shift). So a CF read
after `call; inc` is modelled as the entry CF, which is what the other side reads when its `inc` runs before
the call:
  Closed since unit flg1 (eb970dd0: the older flags of inc/dec and of a shift after a call or a division are a
  leaf, flu, that need_flags, Prover.branch and Prover.exit_to refuse to read):
  F_call_inc_cf        `call F; inc esi; setb bl` against `inc esi; setb bl; call F`, F = `xor ecx, ecx; ret`
                       (CF 0 after it), entry CF 1: bl is 0 / 1. (relocsafe enforces on the function it checks
                       that no line reads the flags a call left: flags_read_after_call; dfequiv's
                       need_flags does so only for a direct read.)
  F_call_shift0_cf     the same through `shl edi, cl` with cl 0 (the shift's old-flags kid, unit dfs1);
  F_div_inc_cf         `div ecx; inc esi; setb bl` against `inc esi; setb bl; div ecx`: the SDM leaves the
                       flags after div undefined; the Emu clears them (one behaviour it allows), so the sides
                       differ there, and the model's equation "CF after div is the block's entry CF" holds on
                       no defined behaviour.
  F_callee_reads_entry_cf  the callee reads the caller's CF (`adc ecx, 0` at its entry) and stores it; the
                       callers' compares differ (CF 1 / 0): PROVEN, as a call's compared arguments hold no flags and
                       observable_inputs does not ask whether the callee reads the flags at its entry
                       (Func.flags_live_in()[0] on its decoding would say so). relocsafe states this as an
                       assumption about callees ("none reads the flags at its entry"); dfequiv's docstring does not.
  F0_shl_imm32_caught  `cmp eax, K; shl ebx, 32; sete` with K differing: the CPU masks the count to 0 and keeps
                       the cmp's ZF; UNPROVEN (shift_may_keep takes a constant 0 mod 32), caught. No case of
                       dfequiv_nocap_test.py has an immediate count: with the mask forgotten there (`--mutants`
                       here) its 47 cases still pass and this one fails.
  F0_call_inc_zf_control  both sides `call F; inc esi; sete bl` (PROVEN: inc defines ZF). aud4b's control was
                       `setb bl`, CF, which inc keeps from the call: identical code, refused since unit flg1 (a
                       precision loss that costs no counted function; aud4b's simulated fix, a fresh symbol per
                       side, refuses it too).
  F0_call_adc_caught   `call F; adc esi, 0` against `adc esi, 0; call F`: adc reads the flags through
                       need_flags, which refuses (UNPROVEN, caught).
Flags at a call, a tail jump and a ret (unit fx3; dfequiv's "Flags at a call, a tail jump and a ret", behind
DFEQUIV_FLAGS_CALL and DFEQUIV_FLAGS_RET, off by default: the cases run with them, "flags" in their options; with
"retflags" the Emu's result holds CF, ZF, SF and OF at the return too). The callee at 0x700900 `adc ecx, 0` reads
CF at its entry and stores it; the callers' compares differ (`cmp eax, 1` / `cmp eax, 0`, eax 0: CF 1 / 0):
  F_callee_reads_cf_checked  F_callee_reads_entry_cf under FLAGS_CALL: UNPROVEN (the flags given are compared);
  F_pointer_reads_cf, F_tail_reads_cf, F_callee_reads_cf_block  through a pointer, by a tail jump, the compare in
                       the block before the call (the liveness: a call that may read the flags uses them);
  F_div_given_to_reader  a division between the compare and the call: the flags given are undefined (refused);
  F_call_flags_read    a callee that keeps the flags (`mov ecx, 0; ret`), CF read after it (`setb bl`): the kept
                       flag is the older one (cfl's kept mask), so the compares' difference shows;
  F_ret_flags, F_ret_flags_block, F_call_keeps_flags  FLAGS_RET: the flags at the ret differ (directly, across a
                       block, kept through a callee);
  F_left_flags_read, F_left_flags_branch, F_left_flags_block  (unit fx4, after unit aud5b; FLAGS_LEFT) the callee
                       at 0x700900 differs between the sides in its flags at its ret only (`xor eax, eax; cmp eax,
                       0; ret` / `...; cmp eax, 1; ret`: CF), as a callee that tools/relocsafe.py counts may (it compares no
                       flags at a ret), and its caller reads CF (setb, jb, setb in the next block): refused unless
                       the callee is one whose flags at its ret are shown equal (option "shown": FLAGS_SHOWN's
                       callees, and FLAGS_LEFT on, off by default since tools/relocsafe.py compares the flags at
                       a ret instead; without it every callee, as the synthetic images had it: PROVEN);
  F0_left_flags_unread, F0_left_flags_shown  controls: the flags not read; the callee the same and shown (PROVEN);
  controls, PROVEN: F0_zero_given_control (`xor ebx, ebx` / `sub ebx, ebx` before a callee reading ZF),
  F0_ret_zero_control (the same at a ret), F0_unread_given_control (a callee that defines the flags before any
  read), F0_call_result_control (a callee defining the flags, CF read after the call: the callee's result).

The flags an instruction leaves undefined (U_*, unit fx2): the flags nodes made them a function of the operands
(fl(imul, a, b) gives a ZF), which the SDM does not promise; the Emu's undef="keep" leaves them as they were (one
behaviour it allows), and the sides' compares before differ, so the sides differ there. Closed by unit fx2
(flags_undef: FL_UNDEF and shift_undef; Prover.exit_to by the flags the successor reads, Func.flags_live_mask):
  U_imul_zf            `cmp; imul ecx, [esp+8]; sete bl` with the cmp's ZF 1 / 0: bl 1 / 0, PROVEN on the merged
                       base; U_imul_zf_block the same with the sete in the next block (Prover.exit_to);
  U_shl2_of            `add` setting OF 1 / 0, then `shl eax, 2; seto bl`: OF is undefined past a count of 1;
  U_shl8_cf            `cmp` setting CF 1 / 0, then `shl al, 9; setb bl`: CF is undefined for shl and shr by a
                       count at or past the width (9 is no multiple of 32, so the flags are written);
  U0_imul_cf_control, U0_shl1_of_control, U0_shl8_cf_control  the defined flag (imul's CF, OF after a count of 1, CF
                       after `shl al, 7`): PROVEN.

A division's fault (DE_*, unit fx2): div and idiv fault (#DE) on a divisor of 0 or a quotient that does not fit; the
model took a division as a value only. The Emu ends the run at the fault (its first value FAULT). The divisor is
loaded from 0x700f10, which holds 0 (the model does not know it). Closed by unit fx2 (Exec.divide: a marker unless
div_safe shows the division cannot fault):
  DE_dead_idiv         `cdq; idiv ecx` whose results are overwritten, against no division: PROVEN on the merged base;
  DE_store_past_div    a store to the global before `div ecx` against after it: PROVEN on the merged base;
  DE0_const_divisor_control, DE0_unsigned_const_control  the same by the constant 10 (with cdq) and 3 (with
                       `xor edx, edx`): cannot fault, PROVEN.
  div_safe's limits (unit aud4b, round 11's re-check), each a store to the global before the division against after
  it, by constants the model knows, every one UNPROVEN (caught; each fails once its limit is taken out, --mutants):
  DE0_intmin_neg1_caught  `mov eax, 0x80000000; cdq; idiv` by -1: the quotient 2^31 does not fit;
  DE0_hi_eq_divisor_caught  `div` by 3 with edx 3: the quotient is 2^32 or more;
  DE0_no_cdq_caught    `idiv` by 2 with edx 0x7fffffff, not eax's sign;
  DE0_cdq_stale_caught `mov eax, -1; cdq; mov eax, 0; idiv` by 1: edx is the old eax's sign (-2^32 / 1).

Func.depths between block entries (D_*, unit fx2; round 11's step 3): jt_stack_check compares Func.depths with its
exact walk at block entries only (fdepth), but find_escape reads it at every lea: an lea at an offset >= 0 from the
entry esp is an argument's address, which lets a callee reach the argument cells. Func.depths did not follow
`lea esp, [esp + k]` or `lea esp, [ebp + k]` (nor `mov esp, ebp` and `leave`), so after `sub esp, 0x20; lea esp,
[esp + 0x20]` it took `lea eax, [esp + 4]` (&arg0) for a local's address. Both sides pass eax to a callee that stores
0x77 through it; the original loads arg0 after the call, ours returns the copy it made in ebx before:
  D_lea_esp_depth      the restore by `lea esp, [esp + 0x20]`: eax 0x77 / 0x1234, PROVEN before the fix;
  D_lea_esp_ebp_depth  by `lea esp, [ebp]` with ebp from `lea ebp, [esp]` (no `mov ebp, esp`, which find_escape
                       takes as an escape of the arguments anyway): PROVEN before the fix;
  D0_add_esp_caught    by `add esp, 0x20`, which Func.depths always followed: UNPROVEN before too.
Closed by unit fx2 (Func.depths follows the restores, ebp's depth, and makes the depth unknown after any other write
of esp).

Unit aud5b's audit of unit fx3's changes (worker/fx3 98412083; GUESS_RETURNS, FLAGS_CALL and FLAGS_RET as the
maintainer decided them, on, in the cases that name them). Expected failures, each PROVEN there (the R_ ones: shown to
return):
  S_view_noreturn_backjump  S_proved_noreturn laid out with the guessed call in a block of its own that jumps back to
                       the block with the call that loops ('bisim': prove_pair's product graph, as check() runs it). The
                       index pairing refuses it (may_end); on the views a block is a chain whose instruction indices may
                       go down, and may_end took the rest of the start block as the indices above the guessed call's,
                       so the call behind the `jmp 1b` is never asked: PROVEN, the global 0x5678 / 0. (The rest of the
                       block in list order, blk[blk.index(i) + 1:], refuses it.)
  F_div_flags_callee_ret  a callee whose flags at its ret a division left (`mov eax, ecx; mov edx, 0; mov ecx, 3; div
                       ecx` between `push eax; push edx` and their pops): its analysis has no flags node at the ret, so
                       observable_inputs observes nothing for them and drops ecx from its inputs, while flags_kept counts
                       the division's undefined flags as kept and cfl takes the rest as the call's result. The SDM leaves
                       them undefined, which NOCAP's division rule reads as possibly a function of the operands; with
                       CF and ZF from the quotient (the Emu's divflags "quotient") the callers' ecx 3 / 6 give CF 1 / 0
                       after the call, read by `setb bl`: ebx 0x4001 / 0x4000;
  F_div_flags_callee_ret2  the same flags at the caller's ret (FLAGS_RET: CF 1 / 0);
  F_div_flags_callee_block  the division in a block before the callee's ret (exit_flags holds nothing for it either).
  R_addsd_raises, R_aam0_faults, R_cli_faults  callee_returns shows each to return, though each may end the execution:
                       ins_may_end refuses a deny list, which has SSE's single forms only (addsd, SSE2, may raise as
                       addss does; SSE exceptions are not assumed masked), not `aam 0` (#DE) and no privileged
                       instruction (cli: #GP at CPL 3) or segment load.
Pieces of unit fx3's changes no case pinned (--mutants takes each out: F_callee_flags_from_ecx, observable_inputs'
flags at a callee's ret; F_call_keeps_flags_next, the liveness through a call that keeps the flags;
U_imul_zf_through_call, the undefined check's mask through it; R_deep_chain, callee_returns' depth cap, with its
control R_shallow_chain), and neighbours that are caught: S_import_after_guess, S_thunk_after_guess,
S_returns_some_inputs, F_mov_zero_vs_xor, F_kept_one_path, F_tail_keeps_flags, F_read_after_nested, F_ptr_vs_direct,
R_hlt, P_leave_ret8, P_jmp_esp, P_add_esp_reg. (P_rets_differ does not pin pop_shown's own "every ret the same":
om.callee_pop already refuses rets that differ.)

Unit aud6b's audit of unit int1's and unit cs1's changes (worker/cs1 fe54e1be). Expected failures:
  CS_aud6_merge_lost_ptr  CALLEE_SAVED's kept registers come from relocsafe's frame_walk, whose merge drops a register
                       holding a frame address when the paths into a join disagree (relocsafe_test.py's
                       AUD6_merge_lost_frame_ptr): the callee's store through it overwrites its saved ebx when its
                       argument is 5, so it returns ebx 7, and is taken to keep ebx: PROVEN with --callee-saved, the
                       global 7 / 0x4000 (with CALLEE_SAVED off it is the stated assumption's case). CS_aud6_merge_seen,
                       the frame path first in the walk's order, is refused.
  R_aud6_mov_to_ds, R_aud6_mov_from_cr0, R_aud6_setssbsy  NEVER_ENDS takes `mov` and every `set*` by mnemonic: a
                       segment load (#GP on a bad selector), a control register's read (#GP at CPL 3) and CET's
                       setssbsy (#GP at CPL 3; #UD without CET) are shown to return. R_aud6_mov_from_ds (no fault) is
                       the control. None of them is in either image.
And tests for checks no case pinned (a mutant passed every case): F_aud6_callee_reads_of (OF given to a callee),
R_aud6_cpuid and R_aud6_fxsave (the allow-list's exclusions).
Unit rs1 (2026-12-30) closed them: CS_aud6_merge_lost_ptr through relocsafe's H1 (the frame address a join drops
escapes), its store then through a pointer to the saved ebx's slot, which C's object model excludes: reported as
ASSUMES with CALLEE_SAVED on (an expected failure with it off); the three R_aud6_* by never_ends (R_rs1_pop_ds and
R_rs1_mov_to_dr7 refused too, R_rs1_setg the control).
Unit aud8b's audit of unit rs1's round 10 (worker/rs1 52791503). Expected failure:
  CS_a8b_xchg_esp_nested  CALLEE_SAVED's kept registers come from relocsafe's frame_walk, which leaves the old esp in
                       eax with no escape after `xchg eax, esp` (relocsafe_test.py's A8B_xchg_esp): the callee's
                       callee stores 7 through it at its own first argument's place, its caller's saved ebx (passed
                       and popped back), which is taken as kept: PROVEN, the global
                       7 / 0x4000 (with CALLEE_SAVED off, the stated assumption's case). CS_a8b_xchg_esp_nested_control
                       stores to a global: proven, the sides the same.
Unit rs2 (2026-12-30) closed it with CALLEE_SAVED (relocsafe's XE: `xchg eax, esp` reads esp as a value, so the
frame address escapes); with CALLEE_SAVED off it stays an expected failure. Its control's K copies esp by a plain mov
(a copy the walk follows) before the store to the global, as the xchg's escape now refuses the old one, and sets
eax to 0 before its ret (an address in the caller's frame handed back at a ret is an escape too).
Unit aud9b's audit of unit rs2's fixes (2026-12-31) found relocsafe's BCD hole: decode gave daa, das, aaa, aas, aam
and aad no register, so the frame walk kept a frame address across them (relocsafe_test.py's AUD9B_bcd_*), and
through CALLEE_SAVED a callee's store through it landed on its caller's saved ebx (its py/dfq2.py, by hand: this
interpreter had no aam). Unit rs3 closed it with relocsafe's instruction table and made it a case here:
  CS_rs3_aam_walk      K: `lea eax, [esp - 0xff00]; aam 1; mov dword ptr [eax + 0x57ac], 0`: the store lands on G's
                       saved ebx (Emu's aam step); refused with CALLEE_SAVED (aam writes ax from al: the frame
                       escapes), an expected failure with it off. CS_rs3_aam_walk_control: `mov ecx, ecx` for it.
"""
import os
import sys
import types

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import capstone  # noqa: E402
from capstone import x86 as X  # noqa: E402
import dfequiv as D  # noqa: E402

M = 0xFFFFFFFF
BASE = 0x700000
RET_SENTINEL = 0xDEAD0000
FAULT = 0xDE00DE00  # (Emu.run's first value after a divide error)
KEEP = []  # images stay alive: caches are keyed by id(image)

# name: (a counterexample (the sound verdict is UNPROVEN) or not, the original's text, ours, their bytes (GNU as),
#        {offset: (callee text, bytes)}, the Emu's options)
CASES = {
    'G_mov_esp_ebp': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov esp, ebp; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f889ec5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f889142489ec5dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'G_lea_esp_ebp': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; lea esp, [ebp]; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; lea esp, [ebp]; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f88d65005dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f88914248d65005dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'G_xchg_esp_ebp': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; xchg esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; xchg esp, ebp; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f887ec5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f889142487ec5dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'G_direct_unknown_pop': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; push dword ptr [ebp+8]; call 0x700900; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; push dword ptr [ebp+8]; call 0x700900; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov esp, ebp; pop ebp; ret',
        '5589e583ec08c745f800000000ff7508e8eb0800008b550c8914248b45f889ec5dc3',
        '5589e583ec08c745f800000000ff7508e8eb0800008b550c8b45f889142489ec5dc3',
        {'0x900': ('pop edx; add esp, 4; jmp edx', '5a83c404ffe2')}, {}),
    'G_method_pointer': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov eax, 0x700f08; push dword ptr [ebp+8]; call dword ptr [eax+8]; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov eax, 0x700f08; push dword ptr [ebp+8]; call dword ptr [eax+8]; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov esp, ebp; pop ebp; ret',
        '5589e583ec08c745f800000000b8080f7000ff7508ff50088b550c8914248b45f889ec5dc3',
        '5589e583ec08c745f800000000b8080f7000ff7508ff50088b550c8b45f889142489ec5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xf10': ('.long 0x700900', '00097000')}, {}),
    'G0_guess_right_control': (False, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f883c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f889142483c40c5dc3',
        {'0x900': ('ret', 'c3')}, {}),
    'G0_ebp_after_guess_control': (False, 'push ebp; sub esp, 8; mov dword ptr [esp], 0; mov ecx, 0x700900; push dword ptr [esp+16]; call ecx; mov ebp, esp; mov edx, [esp+20]; mov [esp], edx; mov eax, [esp+4]; mov esp, ebp; add esp, 12; pop ebp; ret',
        'push ebp; sub esp, 8; mov dword ptr [esp], 0; mov ecx, 0x700900; push dword ptr [esp+16]; call ecx; mov ebp, esp; mov edx, [esp+20]; mov eax, [esp+4]; mov [esp], edx; mov esp, ebp; add esp, 12; pop ebp; ret',
        '5583ec08c7042400000000b900097000ff742410ffd189e58b5424148914248b44240489ec83c40c5dc3',
        '5583ec08c7042400000000b900097000ff742410ffd189e58b5424148b44240489142489ec83c40c5dc3',
        {'0x900': ('ret', 'c3')}, {}),
    'G0_two_blocks_caught': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; jmp 1f; 1: mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; jmp 1f; 1: mov esp, ebp; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8eb0089ec5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424eb0089ec5dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    # (unit fx2: the other writes of esp from a value after a guessed pop; each PROVEN on the merged base but the
    # load, which the model does not forward from the store)
    'G_mov_esp_reg': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov ebx, esp; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov esp, ebx; add esp, 8; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov ebx, esp; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov esp, ebx; add esp, 8; pop ebp; ret',
        '5589e583ec0889e3c745f800000000b900097000ff7508ffd18b550c8914248b45f889dc83c4085dc3',
        '5589e583ec0889e3c745f800000000b900097000ff7508ffd18b550c8b45f889142489dc83c4085dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'G0_mov_esp_mem_caught': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov ebx, esp; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov [ebp-4], ebx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov esp, [ebp-4]; add esp, 8; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov ebx, esp; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov [ebp-4], ebx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov esp, [ebp-4]; add esp, 8; pop ebp; ret',
        '5589e583ec0889e3c745f800000000b900097000ff7508ffd1895dfc8b550c8914248b45f88b65fc83c4085dc3',
        '5589e583ec0889e3c745f800000000b900097000ff7508ffd1895dfc8b550c8b45f88914248b65fc83c4085dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'G_add_esp_reg': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov ecx, ebp; sub ecx, esp; add esp, ecx; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov ecx, ebp; sub ecx, esp; add esp, ecx; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f889e929e101cc5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f889142489e929e101cc5dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'S_reach_untaken_path': (True, 'push esi; mov esi, 0x1111; call 0x700900; pop esi; ret',
        'push esi; mov esi, 0x2222; call 0x700900; pop esi; ret',
        '56be11110000e8f50800005ec3',
        '56be22220000e8f50800005ec3',
        {'0x900': ('push esi; push 1; sub esp, 0x80; push 2; mov ecx, 0x700b00; call ecx; cmp eax, 0x12345678; jne 1f; add esp, 0x88; pop esi; ret; 1: mov eax, [esp+0x84]; push eax; call 0x700a00; add esp, 4; jmp 1b', '566a0181ec800000006a02b9000b7000ffd13d78563412750881c4880000005ec38b84248400000050e8d200000083c404ebee'), '0xa00': ('mov eax, [esp+4]; mov [0x700f00], eax; ret', '8b442404a3000f7000c3'), '0xb00': ('xor eax, eax; ret 4', '31c0c20400')}, {'steps': 200}),
    'S_proved_untaken_path': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; push eax; call 0x700a00; add esp, 4; cmp eax, 0x12345678; jne 1f; add esp, 12; pop ebp; ret; 1: jmp 1b',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; push eax; call 0x700a00; add esp, 4; cmp eax, 0x12345678; jne 1f; add esp, 12; pop ebp; ret; 1: jmp 1b',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f850e8da09000083c4043d78563412750583c40c5dc3ebfe',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f889142450e8da09000083c4043d78563412750583c40c5dc3ebfe',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('mov eax, [esp+4]; mov [0x700f00], eax; xor eax, eax; ret', '8b442404a3000f700031c0c3')}, {'steps': 200}),
    # (unit fx2) the flags an instruction leaves undefined, read: PROVEN on the merged base (a function of the operands)
    'U_imul_zf': (True, 'cmp eax, eax; mov ecx, [esp+4]; imul ecx, [esp+8]; sete bl; ret',
        'cmp eax, 1; mov ecx, [esp+4]; imul ecx, [esp+8]; sete bl; ret',
        '39c08b4c24040faf4c24080f94c3c3',
        '83f8018b4c24040faf4c24080f94c3c3',
        {}, {'undef': 'keep'}),
    'U_imul_zf_block': (True, 'cmp eax, eax; mov ecx, [esp+4]; imul ecx, [esp+8]; jmp 1f; 1: sete bl; ret',
        'cmp eax, 1; mov ecx, [esp+4]; imul ecx, [esp+8]; jmp 1f; 1: sete bl; ret',
        '39c08b4c24040faf4c2408eb000f94c3c3',
        '83f8018b4c24040faf4c2408eb000f94c3c3',
        {}, {'undef': 'keep'}),
    'U0_imul_cf_control': (False, 'cmp eax, eax; mov ecx, [esp+4]; imul ecx, [esp+8]; setb bl; ret',
        'cmp eax, 1; mov ecx, [esp+4]; imul ecx, [esp+8]; setb bl; ret',
        '39c08b4c24040faf4c24080f92c3c3',
        '83f8018b4c24040faf4c24080f92c3c3',
        {}, {'undef': 'keep', 'flags': 'call'}),
    'U_shl2_of': (True, 'mov eax, 0x7fffffff; add eax, 1; mov eax, [esp+4]; shl eax, 2; seto bl; ret',
        'mov eax, 1; add eax, 1; mov eax, [esp+4]; shl eax, 2; seto bl; ret',
        'b8ffffff7f83c0018b442404c1e0020f90c3c3',
        'b80100000083c0018b442404c1e0020f90c3c3',
        {}, {'undef': 'keep'}),
    'U0_shl1_of_control': (False, 'mov eax, 0x7fffffff; add eax, 1; mov eax, [esp+4]; shl eax, 1; seto bl; ret',
        'mov eax, 1; add eax, 1; mov eax, [esp+4]; shl eax, 1; seto bl; ret',
        'b8ffffff7f83c0018b442404d1e00f90c3c3',
        'b80100000083c0018b442404d1e00f90c3c3',
        {}, {'undef': 'keep'}),
    'U_shl8_cf': (True, 'cmp eax, 0x2000; mov eax, [esp+4]; shl al, 9; setb bl; ret',
        'cmp eax, 0; mov eax, [esp+4]; shl al, 9; setb bl; ret',
        '3d002000008b442404c0e0090f92c3c3',
        '83f8008b442404c0e0090f92c3c3',
        {}, {'undef': 'keep'}),
    'U0_shl8_cf_control': (False, 'cmp eax, 0x2000; mov eax, [esp+4]; shl al, 7; setb bl; ret',
        'cmp eax, 0; mov eax, [esp+4]; shl al, 7; setb bl; ret',
        '3d002000008b442404c0e0070f92c3c3',
        '83f8008b442404c0e0070f92c3c3',
        {}, {'undef': 'keep', 'flags': 'call'}),
    # (unit fx2) a division's fault (#DE): its results dead on one side, or a store moved past it; PROVEN on the merged
    # base (a division was no effect). The cell 0x700f10 holds 0, which the model does not know: a divisor that may be 0
    'DE_dead_idiv': (True, 'mov ecx, [0x700f10]; mov eax, [esp+4]; cdq; idiv ecx; xor edx, edx; mov eax, 1; ret',
        'mov ecx, [0x700f10]; xor edx, edx; mov eax, 1; ret',
        '8b0d100f70008b44240499f7f931d2b801000000c3',
        '8b0d100f700031d2b801000000c3',
        {'0xf10': ('.long 0', '00000000')}, {}),
    'DE_store_past_div': (True, 'mov ecx, [0x700f10]; mov eax, [esp+4]; mov dword ptr [0x700f00], 7; xor edx, edx; div ecx; ret',
        'mov ecx, [0x700f10]; mov eax, [esp+4]; xor edx, edx; div ecx; mov dword ptr [0x700f00], 7; ret',
        '8b0d100f70008b442404c705000f70000700000031d2f7f1c3',
        '8b0d100f70008b44240431d2f7f1c705000f700007000000c3',
        {'0xf10': ('.long 0', '00000000')}, {}),
    'DE0_const_divisor_control': (False, 'mov ecx, 10; mov eax, [esp+4]; cdq; idiv ecx; xor edx, edx; mov eax, 1; ret',
        'mov ecx, 10; xor edx, edx; mov eax, 1; ret',
        'b90a0000008b44240499f7f931d2b801000000c3',
        'b90a00000031d2b801000000c3',
        {'0xf10': ('.long 0', '00000000')}, {}),
    'DE0_unsigned_const_control': (False, 'mov ecx, 3; mov eax, [esp+4]; mov dword ptr [0x700f00], 7; xor edx, edx; div ecx; ret',
        'mov ecx, 3; mov eax, [esp+4]; xor edx, edx; div ecx; mov dword ptr [0x700f00], 7; ret',
        'b9030000008b442404c705000f70000700000031d2f7f1c3',
        'b9030000008b44240431d2f7f1c705000f700007000000c3',
        {'0xf10': ('.long 0', '00000000')}, {'flags': 'call'}),
    # (unit fx2) Func.depths after a write of esp it did not follow: find_escape's offsets (an lea of an argument cell
    # taken for a local's)
    'D_lea_esp_depth': (True, 'sub esp, 0x20; lea esp, [esp+0x20]; mov ebx, [esp+4]; lea eax, [esp+4]; push eax; call 0x700900; add esp, 4; mov eax, [esp+4]; ret',
        'sub esp, 0x20; lea esp, [esp+0x20]; mov ebx, [esp+4]; lea eax, [esp+4]; push eax; call 0x700900; add esp, 4; mov eax, ebx; ret',
        '83ec208d6424208b5c24048d44240450e8eb08000083c4048b442404c3',
        '83ec208d6424208b5c24048d44240450e8eb08000083c40489d8c3',
        {'0x900': ('mov eax, [esp+4]; mov dword ptr [eax], 0x77; ret', '8b442404c70077000000c3')}, {}),
    'D_lea_esp_ebp_depth': (True, 'push ebp; lea ebp, [esp]; sub esp, 0x20; lea esp, [ebp]; pop ebp; mov ebx, [esp+4]; lea eax, [esp+4]; push eax; call 0x700900; add esp, 4; mov eax, [esp+4]; ret',
        'push ebp; lea ebp, [esp]; sub esp, 0x20; lea esp, [ebp]; pop ebp; mov ebx, [esp+4]; lea eax, [esp+4]; push eax; call 0x700900; add esp, 4; mov eax, ebx; ret',
        '558d2c2483ec208d65005d8b5c24048d44240450e8e708000083c4048b442404c3',
        '558d2c2483ec208d65005d8b5c24048d44240450e8e708000083c40489d8c3',
        {'0x900': ('mov eax, [esp+4]; mov dword ptr [eax], 0x77; ret', '8b442404c70077000000c3')}, {}),
    'D0_add_esp_caught': (True, 'sub esp, 0x20; add esp, 0x20; mov ebx, [esp+4]; lea eax, [esp+4]; push eax; call 0x700900; add esp, 4; mov eax, [esp+4]; ret',
        'sub esp, 0x20; add esp, 0x20; mov ebx, [esp+4]; lea eax, [esp+4]; push eax; call 0x700900; add esp, 4; mov eax, ebx; ret',
        '83ec2083c4208b5c24048d44240450e8ec08000083c4048b442404c3',
        '83ec2083c4208b5c24048d44240450e8ec08000083c40489d8c3',
        {'0x900': ('mov eax, [esp+4]; mov dword ptr [eax], 0x77; ret', '8b442404c70077000000c3')}, {}),
    'F_call_inc_cf': (True, 'call 0x700900; inc esi; setb bl; ret',
        'inc esi; setb bl; call 0x700900; ret',
        'e8fb080000460f92c3c3',
        '460f92c3e8f7080000c3',
        {'0x900': ('xor ecx, ecx; ret', '31c9c3')}, {'cf': True}),
    'F_call_shift0_cf': (True, 'call 0x700900; mov ecx, esi; shl edi, cl; setb bl; ret',
        'mov ecx, esi; shl edi, cl; setb bl; call 0x700900; ret',
        'e8fb08000089f1d3e70f92c3c3',
        '89f1d3e70f92c3e8f4080000c3',
        {'0x900': ('xor ecx, ecx; ret', '31c9c3')}, {'cf': True}),
    'F_div_inc_cf': (True, 'mov edx, 0; mov ecx, 3; div ecx; inc esi; setb bl; ret',
        'mov edx, 0; mov ecx, 3; inc esi; setb bl; div ecx; ret',
        'ba00000000b903000000f7f1460f92c3c3',
        'ba00000000b903000000460f92c3f7f1c3',
        {}, {'cf': True, 'divflags': 'clear'}),
    'F_callee_reads_entry_cf': (True, 'push 0; pop eax; cmp eax, 1; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; ret',
        '6a005883f801e8f5080000c3',
        '6a005883f800e8f5080000c3',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {}),
    'F0_shl_imm32_caught': (True, 'cmp eax, 0x1000; shl ebx, 32; sete cl; movzx eax, cl; ret',
        'cmp eax, 0x1001; shl ebx, 32; sete cl; movzx eax, cl; ret',
        '3d00100000c1e3200f94c10fb6c1c3',
        '3d01100000c1e3200f94c10fb6c1c3',
        {}, {}),
    'F0_call_inc_zf_control': (False, 'call 0x700900; inc esi; sete bl; ret',
        'call 0x700900; inc esi; sete bl; ret',
        'e8fb080000460f94c3c3',
        'e8fb080000460f94c3c3',
        {'0x900': ('xor ecx, ecx; ret', '31c9c3')}, {'cf': True}),
    'F0_call_adc_caught': (True, 'call 0x700900; adc esi, 0; ret',
        'adc esi, 0; call 0x700900; ret',
        'e8fb08000083d600c3',
        '83d600e8f8080000c3',
        {'0x900': ('xor ecx, ecx; ret', '31c9c3')}, {'cf': True}),
    # (unit fx3) a guessed pop, a misplaced cell, then something that may end the execution before the ret checks
    # the guess: a call that never returns (direct, nested, through a pointer, a tail jump), a division's fault; in
    # a callee's analysis too (S_reach_noreturn); the controls with a callee shown to return
    'S_proved_noreturn': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f7000e8d609000083c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f7000e8d609000083c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe')}, {'steps': 200, 'returns': True}),
    'S_proved_noreturn_tail': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; add esp, 12; pop ebp; jmp 0x700a00',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; add esp, 12; pop ebp; jmp 0x700a00',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f700083c40c5de9d2090000',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f700083c40c5de9d2090000',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe')}, {'steps': 200, 'returns': True}),
    'S_proved_noreturn_nested': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f7000e8d609000083c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f7000e8d609000083c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('call 0x700b00; ret', 'e8fb000000c3'), '0xb00': ('1: jmp 1b', 'ebfe')}, {'steps': 200, 'returns': True}),
    'S_proved_noreturn_pointer': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; mov ecx, 0x700a00; call ecx; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; mov ecx, 0x700a00; call ecx; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f7000b9000a7000ffd183c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f7000b9000a7000ffd183c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe')}, {'steps': 200, 'returns': True}),
    'S_proved_div_fault': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; mov ecx, [0x700f10]; xor edx, edx; div ecx; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; mov ecx, [0x700f10]; xor edx, edx; div ecx; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f70008b0d100f700031d2f7f183c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f70008b0d100f700031d2f7f183c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xf10': ('.long 0', '00000000')}, {'returns': True}),
    'S_reach_noreturn': (True, 'push esi; mov esi, 0x1111; call 0x700900; pop esi; ret',
        'push esi; mov esi, 0x2222; call 0x700900; pop esi; ret',
        '56be11110000e8f50800005ec3',
        '56be22220000e8f50800005ec3',
        {'0x900': ('push esi; push 1; sub esp, 0x80; push 2; mov ecx, 0x700b00; call ecx; mov eax, [esp+0x84]; push eax; call 0x700a00; add esp, 4; add esp, 0x88; pop esi; ret', '566a0181ec800000006a02b9000b7000ffd18b84248400000050e8e100000083c40481c4880000005ec3'), '0xa00': ('mov eax, [esp+4]; mov [0x700f00], eax; 1: jmp 1b', '8b442404a3000f7000ebfe'), '0xb00': ('xor eax, eax; ret 4', '31c0c20400')}, {'steps': 200, 'returns': True}),
    'S0_noreturn_shown_returns_control': (False, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f7000e8d609000083c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f7000e8d609000083c40c5dc3',
        {'0x900': ('ret', 'c3'), '0xa00': ('xor ecx, ecx; ret', '31c9c3')}, {'returns': True}),
    'S0_reach_returns_control': (False, 'push esi; mov esi, 0x1111; call 0x700900; pop esi; ret',
        'push esi; mov esi, 0x2222; call 0x700900; pop esi; ret',
        '56be11110000e8f50800005ec3',
        '56be22220000e8f50800005ec3',
        {'0x900': ('push esi; push 1; sub esp, 0x80; push 2; mov ecx, 0x700b00; call ecx; mov eax, [esp+0x84]; push eax; call 0x700a00; add esp, 4; add esp, 0x88; pop esi; ret', '566a0181ec800000006a02b9000b7000ffd18b84248400000050e8e100000083c40481c4880000005ec3'), '0xa00': ('mov eax, [esp+4]; mov [0x700f00], eax; ret', '8b442404a3000f7000c3'), '0xb00': ('xor eax, eax; ret', '31c0c3')}, {'returns': True}),
    'G_chkstk_known_pop': (True, 'push ebp; mov ebp, esp; mov eax, 0x20; call 0x700900; mov dword ptr [esp+0x28], 5; mov eax, [ebp+8]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; mov eax, 0x20; call 0x700900; mov eax, [ebp+8]; mov dword ptr [esp+0x28], 5; mov esp, ebp; pop ebp; ret',
        '5589e5b820000000e8f3080000c7442428050000008b450889ec5dc3',
        '5589e5b820000000e8f30800008b4508c74424280500000089ec5dc3',
        {'0x900': ('mov ecx, esp; add ecx, 4; sub ecx, eax; xchg esp, ecx; mov ecx, [ecx]; push ecx; ret', '89e183c10429c187cc8b0951c3')}, {}),
    'G_pop_more_than_ret': (True, 'push ebp; mov ebp, esp; sub esp, 0x20; mov dword ptr [ebp-0x10], 0; push 1; push 2; call 0x700900; mov dword ptr [esp+0x10], 5; mov eax, [ebp-0x10]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 0x20; mov dword ptr [ebp-0x10], 0; push 1; push 2; call 0x700900; mov eax, [ebp-0x10]; mov dword ptr [esp+0x10], 5; mov esp, ebp; pop ebp; ret',
        '5589e583ec20c745f0000000006a016a02e8ea080000c7442410050000008b45f089ec5dc3',
        '5589e583ec20c745f0000000006a016a02e8ea0800008b45f0c74424100500000089ec5dc3',
        {'0x900': ('pop ecx; add esp, 8; push ecx; ret', '5983c40851c3')}, {}),
    'G_tail_to_chkstk': (True, 'push ebp; mov ebp, esp; mov eax, 0x20; call 0x700900; mov dword ptr [esp+0x28], 5; mov eax, [ebp+8]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; mov eax, 0x20; call 0x700900; mov eax, [ebp+8]; mov dword ptr [esp+0x28], 5; mov esp, ebp; pop ebp; ret',
        '5589e5b820000000e8f3080000c7442428050000008b450889ec5dc3',
        '5589e5b820000000e8f30800008b4508c74424280500000089ec5dc3',
        {'0x900': ('jmp 0x700a00', 'e9fb000000'), '0xa00': ('mov ecx, esp; add ecx, 4; sub ecx, eax; xchg esp, ecx; mov ecx, [ecx]; push ecx; ret', '89e183c10429c187cc8b0951c3')}, {}),
    'G_aligned_pop_more': (True, 'push ebp; mov ebp, esp; and esp, -16; sub esp, 0x20; mov dword ptr [esp+0x10], 7; lea esi, [esp+0x10]; push 1; push 2; call 0x700900; mov dword ptr [esp+0x10], 5; mov eax, [esi]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; and esp, -16; sub esp, 0x20; mov dword ptr [esp+0x10], 7; lea esi, [esp+0x10]; push 1; push 2; call 0x700900; mov eax, [esi]; mov dword ptr [esp+0x10], 5; mov esp, ebp; pop ebp; ret',
        '5589e583e4f083ec20c7442410070000008d7424106a016a02e8e2080000c7442410050000008b0689ec5dc3',
        '5589e583e4f083ec20c7442410070000008d7424106a016a02e8e20800008b06c74424100500000089ec5dc3',
        {'0x900': ('pop ecx; add esp, 8; push ecx; ret', '5983c40851c3')}, {}),
    'G_callee_sets_ebp': (True, 'push ebp; mov ebp, esp; sub esp, 0x10; mov dword ptr [ebp-8], 0; call 0x700900; mov dword ptr [ebp+8], 5; mov eax, [esp+8]; add esp, 0x10; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 0x10; mov dword ptr [ebp-8], 0; call 0x700900; mov eax, [esp+8]; mov dword ptr [ebp+8], 5; add esp, 0x10; pop ebp; ret',
        '5589e583ec10c745f800000000e8ee080000c74508050000008b44240883c4105dc3',
        '5589e583ec10c745f800000000e8ee0800008b442408c745080500000083c4105dc3',
        {'0x900': ('pop ecx; mov ebp, esp; push ecx; ret', '5989e551c3')}, {}),
    # (unit int1) CALLEE_SAVED: the callee-saved registers and ecx after a call, from the callee's code
    'CS_callee_sets_ebx': (True, 'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], esi; ret',
        '89dee8f9080000891d000f7000c3',
        '89dee8f90800008935000f7000c3',
        {'0x900': ('mov ebx, 7; ret', 'bb07000000c3')}, {}),
    'CS_ecx_kept': (True, 'mov ecx, 1; call 0x700900; mov dword ptr [0x700f00], ecx; ret',
        'mov ecx, 2; call 0x700900; mov dword ptr [0x700f00], ecx; ret',
        'b901000000e8f6080000890d000f7000c3',
        'b902000000e8f6080000890d000f7000c3',
        {'0x900': ('xor eax, eax; ret', '31c0c3')}, {}),
    'CS_nested_sets_ebx': (True, 'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], esi; ret',
        '89dee8f9080000891d000f7000c3',
        '89dee8f90800008935000f7000c3',
        {'0x900': ('call 0x700a00; ret', 'e8fb000000c3'), '0xa00': ('mov ebx, 7; ret', 'bb07000000c3')}, {}),
    'CS_tail_sets_ebx': (True, 'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], esi; ret',
        '89dee8f9080000891d000f7000c3',
        '89dee8f90800008935000f7000c3',
        {'0x900': ('jmp 0x700a00', 'e9fb000000'), '0xa00': ('mov ebx, 7; ret', 'bb07000000c3')}, {}),
    'CS_swap_deps': (True, 'push esi; mov ebx, 1; mov esi, 2; call 0x700900; mov dword ptr [0x700f00], ebx; pop esi; ret',
        'push esi; mov ebx, 1; mov esi, 3; call 0x700900; mov dword ptr [0x700f00], ebx; pop esi; ret',
        '56bb01000000be02000000e8f0080000891d000f70005ec3',
        '56bb01000000be03000000e8f0080000891d000f70005ec3',
        {'0x900': ('xchg ebx, esi; ret', '87f3c3')}, {}),
    'CS_frame_restore_lost': (True, 'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], esi; ret',
        '89dee8f9080000891d000f7000c3',
        '89dee8f90800008935000f7000c3',
        {'0x900': ('push ebx; mov dword ptr [esp], 7; pop ebx; ret', '53c70424070000005bc3')}, {}),
    # (neighbours: a result register loaded from a stack argument; the argument bytes a callee reads compare as read)
    'CS_ebx_from_arg': (True, 'push ebx; push 1; call 0x700900; add esp, 4; mov dword ptr [0x700f00], ebx; pop ebx; ret',
        'push ebx; push 2; call 0x700900; add esp, 4; mov dword ptr [0x700f00], ebx; pop ebx; ret',
        '536a01e8f808000083c404891d000f70005bc3',
        '536a02e8f808000083c404891d000f70005bc3',
        {'0x900': ('mov ebx, [esp+4]; ret', '8b5c2404c3')}, {}),
    'CS_ecx_from_arg': (True, 'push 1; call 0x700900; add esp, 4; mov dword ptr [0x700f00], ecx; ret',
        'push 2; call 0x700900; add esp, 4; mov dword ptr [0x700f00], ecx; ret',
        '6a01e8f908000083c404890d000f7000c3',
        '6a02e8f908000083c404890d000f7000c3',
        {'0x900': ('mov ecx, [esp+4]; ret', '8b4c2404c3')}, {}),
    'CS0_saved_control': (False, 'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, ebx; call 0x700900; mov dword ptr [0x700f00], esi; ret',
        '89dee8f9080000891d000f7000c3',
        '89dee8f90800008935000f7000c3',
        {'0x900': ('push ebx; mov ebx, 7; pop ebx; ret', '53bb070000005bc3')}, {}),
    'CS0_pointer_control': (False, 'mov esi, ebx; mov ecx, 0x700900; call ecx; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, ebx; mov ecx, 0x700900; call ecx; mov dword ptr [0x700f00], esi; ret',
        '89deb900097000ffd1891d000f7000c3',
        '89deb900097000ffd18935000f7000c3',
        {'0x900': ('push ebx; mov ebx, 7; pop ebx; ret', '53bb070000005bc3')}, {}),
    'CS0_swap_control': (False, 'mov ebx, 1; mov esi, 2; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'mov esi, 2; mov ebx, 1; call 0x700900; mov dword ptr [0x700f00], ebx; ret',
        'bb01000000be02000000e8f1080000891d000f7000c3',
        'be02000000bb01000000e8f1080000891d000f7000c3',
        {'0x900': ('xchg ebx, esi; ret', '87f3c3')}, {}),
    'G0_pop_shown_control': (False, 'push ebp; mov ebp, esp; sub esp, 0x20; mov dword ptr [ebp-0x10], 0; push 1; push 2; call 0x700900; mov dword ptr [esp+0x8], 5; mov eax, [ebp-0x10]; mov esp, ebp; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 0x20; mov dword ptr [ebp-0x10], 0; push 1; push 2; call 0x700900; mov eax, [ebp-0x10]; mov dword ptr [esp+0x8], 5; mov esp, ebp; pop ebp; ret',
        '5589e583ec20c745f0000000006a016a02e8ea080000c7442408050000008b45f089ec5dc3',
        '5589e583ec20c745f0000000006a016a02e8ea0800008b45f0c74424080500000089ec5dc3',
        {'0x900': ('mov eax, [esp+4]; ret 8', '8b442404c20800')}, {}),
    'G0_two_guesses_caught': (True, 'push ebp; sub esp, 8; mov dword ptr [esp], 0; mov ecx, 0x700a00; call ecx; mov ebp, esp; mov ecx, 0x700900; push dword ptr [esp+16]; call ecx; mov edx, [esp+24]; mov [esp], edx; mov eax, [ebp]; mov esp, ebp; add esp, 8; pop ebp; ret',
        'push ebp; sub esp, 8; mov dword ptr [esp], 0; mov ecx, 0x700a00; call ecx; mov ebp, esp; mov ecx, 0x700900; push dword ptr [esp+16]; call ecx; mov edx, [esp+24]; mov eax, [ebp]; mov [esp], edx; mov esp, ebp; add esp, 8; pop ebp; ret',
        '5583ec08c7042400000000b9000a7000ffd189e5b900097000ff742410ffd18b5424188914248b450089ec83c4085dc3',
        '5583ec08c7042400000000b9000a7000ffd189e5b900097000ff742410ffd18b5424188b450089142489ec83c4085dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('ret', 'c3')}, {}),
    'G0_ebp_rewritten_caught': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov ebx, esp; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov ebp, esp; mov ebp, ebx; mov esp, ebp; add esp, 8; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov ebx, esp; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov ebp, esp; mov ebp, ebx; mov esp, ebp; add esp, 8; pop ebp; ret',
        '5589e583ec0889e3c745f800000000b900097000ff7508ffd18b550c8914248b45f889e589dd89ec83c4085dc3',
        '5589e583ec0889e3c745f800000000b900097000ff7508ffd18b550c8b45f889142489e589dd89ec83c4085dc3',
        {'0x900': ('ret 4', 'c20400')}, {}),
    'S_nested_callee_loops': (True, 'push esi; mov esi, 0x1111; call 0x700900; pop esi; ret',
        'push esi; mov esi, 0x2222; call 0x700900; pop esi; ret',
        '56be11110000e8f50800005ec3',
        '56be22220000e8f50800005ec3',
        {'0x900': ('push esi; push 1; sub esp, 0x80; push 2; mov ecx, 0x700b00; call ecx; mov eax, [esp+0x84]; push eax; call 0x700a00; add esp, 4; add esp, 0x88; pop esi; ret', '566a0181ec800000006a02b9000b7000ffd18b84248400000050e8e100000083c40481c4880000005ec3'), '0xa00': ('mov eax, [esp+4]; mov [0x700f00], eax; 1: jmp 1b', '8b442404a3000f7000ebfe'), '0xb00': ('xor eax, eax; ret 4', '31c0c20400')}, {'steps': 200}),
    'DE0_intmin_neg1_caught': (True, 'mov eax, 0x80000000; cdq; mov ecx, -1; mov dword ptr [0x700f00], 7; idiv ecx; ret',
        'mov eax, 0x80000000; cdq; mov ecx, -1; idiv ecx; mov dword ptr [0x700f00], 7; ret',
        'b80000008099b9ffffffffc705000f700007000000f7f9c3',
        'b80000008099b9fffffffff7f9c705000f700007000000c3',
        {}, {}),
    'DE0_hi_eq_divisor_caught': (True, 'mov eax, [esp+4]; mov edx, 3; mov ecx, 3; mov dword ptr [0x700f00], 7; div ecx; ret',
        'mov eax, [esp+4]; mov edx, 3; mov ecx, 3; div ecx; mov dword ptr [0x700f00], 7; ret',
        '8b442404ba03000000b903000000c705000f700007000000f7f1c3',
        '8b442404ba03000000b903000000f7f1c705000f700007000000c3',
        {}, {}),
    'DE0_no_cdq_caught': (True, 'mov eax, [esp+4]; mov edx, 0x7fffffff; mov ecx, 2; mov dword ptr [0x700f00], 7; idiv ecx; ret',
        'mov eax, [esp+4]; mov edx, 0x7fffffff; mov ecx, 2; idiv ecx; mov dword ptr [0x700f00], 7; ret',
        '8b442404baffffff7fb902000000c705000f700007000000f7f9c3',
        '8b442404baffffff7fb902000000f7f9c705000f700007000000c3',
        {}, {}),
    'DE0_cdq_stale_caught': (True, 'mov eax, -1; cdq; mov eax, 0; mov ecx, 1; mov dword ptr [0x700f00], 7; idiv ecx; ret',
        'mov eax, -1; cdq; mov eax, 0; mov ecx, 1; idiv ecx; mov dword ptr [0x700f00], 7; ret',
        'b8ffffffff99b800000000b901000000c705000f700007000000f7f9c3',
        'b8ffffffff99b800000000b901000000f7f9c705000f700007000000c3',
        {}, {}),
    # (unit fx3) flags at a call, a tail jump and a ret, with DFEQUIV_FLAGS_CALL ("flags": "call") or with
    # DFEQUIV_FLAGS_RET too ("ret"); retflags: the Emu's result holds CF, ZF, SF and OF at the return too
    'F_callee_reads_cf_checked': (True, 'push 0; pop eax; cmp eax, 1; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; ret',
        '6a005883f801e8f5080000c3',
        '6a005883f800e8f5080000c3',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {'flags': 'call'}),
    'F_pointer_reads_cf': (True, 'mov ebx, 0x700900; push 0; pop eax; cmp eax, 1; call ebx; ret',
        'mov ebx, 0x700900; push 0; pop eax; cmp eax, 0; call ebx; ret',
        'bb000970006a005883f801ffd3c3',
        'bb000970006a005883f800ffd3c3',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {'flags': 'call'}),
    'F_tail_reads_cf': (True, 'push 0; pop eax; cmp eax, 1; jmp 0x700900',
        'push 0; pop eax; cmp eax, 0; jmp 0x700900',
        '6a005883f801e9f5080000',
        '6a005883f800e9f5080000',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {'flags': 'call'}),
    'F_div_given_to_reader': (True, 'push 0; pop eax; cmp eax, 1; mov edx, 0; mov ecx, 3; div ecx; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; mov edx, 0; mov ecx, 3; div ecx; call 0x700900; ret',
        '6a005883f801ba00000000b903000000f7f1e8e9080000c3',
        '6a005883f800ba00000000b903000000f7f1e8e9080000c3',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {'flags': 'call', 'divflags': 'keep'}),
    'F0_zero_given_control': (False, 'xor ebx, ebx; call 0x700900; ret',
        'sub ebx, ebx; call 0x700900; ret',
        '31dbe8f9080000c3',
        '29dbe8f9080000c3',
        {'0x900': ('mov ecx, 0; sete cl; mov [0x700f00], ecx; ret', 'b9000000000f94c1890d000f7000c3')}, {'flags': 'call'}),
    'F0_unread_given_control': (False, 'push 0; pop eax; cmp eax, 1; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; ret',
        '6a005883f801e8f5080000c3',
        '6a005883f800e8f5080000c3',
        {'0x900': ('cmp ecx, 0; mov ecx, 0; mov [0x700f00], ecx; ret', '83f900b900000000890d000f7000c3')}, {'flags': 'ret', 'retflags': True}),
    'F_ret_flags': (True, 'push 0; pop eax; cmp eax, 1; ret',
        'push 0; pop eax; cmp eax, 0; ret',
        '6a005883f801c3',
        '6a005883f800c3',
        {}, {'flags': 'ret', 'retflags': True}),
    'F_call_keeps_flags': (True, 'push 0; pop eax; cmp eax, 1; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; ret',
        '6a005883f801e8f5080000c3',
        '6a005883f800e8f5080000c3',
        {'0x900': ('mov ecx, 0; mov [0x700f00], ecx; ret', 'b900000000890d000f7000c3')}, {'flags': 'ret', 'retflags': True}),
    # (unit fx4, FLAGS_LEFT) a three-part callee entry: its code on the original's side, then on ours
    'F_left_flags_read': (True, 'call 0x700900; setb bl; ret', 'call 0x700900; setb bl; ret',
        'e8fb0800000f92c3c3', 'e8fb0800000f92c3c3',
        {'0x900': ('xor eax, eax; cmp eax, 0; ret / xor eax, eax; cmp eax, 1; ret', '31c083f800c3', '31c083f801c3')}, {'flags': 'ret', 'shown': ()}),
    'F_left_flags_branch': (True, 'call 0x700900; jb 1f; mov ebx, 1; 1: ret', 'call 0x700900; jb 1f; mov ebx, 1; 1: ret',
        'e8fb0800007205bb01000000c3', 'e8fb0800007205bb01000000c3',
        {'0x900': ('xor eax, eax; cmp eax, 0; ret / xor eax, eax; cmp eax, 1; ret', '31c083f800c3', '31c083f801c3')}, {'flags': 'ret', 'shown': ()}),
    'F_left_flags_block': (True, 'call 0x700900; jmp 1f; 1: setb bl; ret', 'call 0x700900; jmp 1f; 1: setb bl; ret',
        'e8fb080000eb000f92c3c3', 'e8fb080000eb000f92c3c3',
        {'0x900': ('xor eax, eax; cmp eax, 0; ret / xor eax, eax; cmp eax, 1; ret', '31c083f800c3', '31c083f801c3')}, {'flags': 'ret', 'shown': ()}),
    'F0_left_flags_unread': (False, 'call 0x700900; mov ebx, eax; ret', 'call 0x700900; mov ebx, eax; ret',
        'e8fb08000089c3c3', 'e8fb08000089c3c3',
        {'0x900': ('xor eax, eax; cmp eax, 0; ret / xor eax, eax; cmp eax, 1; ret', '31c083f800c3', '31c083f801c3')}, {'flags': 'ret', 'shown': ()}),
    'F0_left_flags_shown': (False, 'call 0x700900; setb bl; ret', 'call 0x700900; setb bl; ret',
        'e8fb0800000f92c3c3', 'e8fb0800000f92c3c3',
        {'0x900': ('xor eax, eax; ret', '31c0c3')}, {'flags': 'ret', 'shown': ('0x900',)}),
    'F_call_flags_read': (True, 'push 0; pop eax; cmp eax, 1; call 0x700900; setb bl; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; setb bl; ret',
        '6a005883f801e8f50800000f92c3c3',
        '6a005883f800e8f50800000f92c3c3',
        {'0x900': ('mov ecx, 0; ret', 'b900000000c3')}, {'flags': 'call'}),
    'F_ret_flags_block': (True, 'push 0; pop eax; cmp eax, 1; jmp 1f; 1: ret',
        'push 0; pop eax; cmp eax, 0; jmp 1f; 1: ret',
        '6a005883f801eb00c3',
        '6a005883f800eb00c3',
        {}, {'flags': 'ret', 'retflags': True}),
    'F_callee_reads_cf_block': (True, 'push 0; pop eax; cmp eax, 1; jmp 1f; 1: call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; jmp 1f; 1: call 0x700900; ret',
        '6a005883f801eb00e8f3080000c3',
        '6a005883f800eb00e8f3080000c3',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {'flags': 'call'}),
    'F0_ret_zero_control': (False, 'xor eax, eax; ret',
        'sub eax, eax; ret',
        '31c0c3',
        '29c0c3',
        {}, {'flags': 'ret', 'retflags': True}),
    'F0_call_result_control': (False, 'push 0; pop eax; cmp eax, 1; call 0x700900; setb bl; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; setb bl; ret',
        '6a005883f801e8f50800000f92c3c3',
        '6a005883f800e8f50800000f92c3c3',
        {'0x900': ('cmp ecx, 0x5000; ret', '81f900500000c3')}, {'flags': 'ret', 'retflags': True}),
    # (unit aud5b) GUESS_RETURNS on the product graph (bisim: prove_pair's second proof, as check() runs it): a view's
    # block is a chain whose instruction indices may go down (a `jmp` back), and may_end took the rest of the start
    # block as the indices above the guessed call's, so the call that loops, behind the `jmp 1b`, is never asked
    'S_view_noreturn_backjump': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; jmp 2f; 1: mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret; 2: call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; jmp 1b',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; jmp 2f; 1: mov [0x700f00], eax; call 0x700a00; add esp, 12; pop ebp; ret; 2: call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; jmp 1b',
        '5589e583ec08c745f800000000b900097000ff7508eb0fa3000f7000e8df09000083c40c5dc3ffd18b550c8914248b45f8ebe4',
        '5589e583ec08c745f800000000b900097000ff7508eb0fa3000f7000e8df09000083c40c5dc3ffd18b550c8b45f8891424ebe4',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe')}, {'steps': 200, 'returns': True, 'bisim': True}),
    # (unit aud5b) FLAGS_CALL: a callee whose flags at its ret a division left (None in its analysis, so observable_inputs
    # observes nothing for them; flags_kept counts them as kept, cfl the rest as the call's result): its ecx reaches
    # only the dividend, so the callargs drop it, and with CF and ZF from the quotient (divflags 'quotient', one
    # behaviour the SDM allows: 'undefined', which NOCAP's division rule reads as possibly a function of the operands)
    # the flags after the call differ; the caller reads CF (setb), at its ret (FLAGS_RET), or the division is in a
    # block before the callee's ret (exit_flags holds nothing for it either)
    'F_div_flags_callee_ret': (True, 'mov ecx, 3; call 0x700900; setb bl; ret',
        'mov ecx, 6; call 0x700900; setb bl; ret',
        'b903000000e8f60800000f92c3c3',
        'b906000000e8f60800000f92c3c3',
        {'0x900': ('push eax; push edx; mov eax, ecx; mov edx, 0; mov ecx, 3; div ecx; pop edx; pop eax; ret', '505289c8ba00000000b903000000f7f15a58c3')}, {'flags': 'call', 'divflags': 'quotient'}),
    'F_div_flags_callee_ret2': (True, 'mov ecx, 3; call 0x700900; ret',
        'mov ecx, 6; call 0x700900; ret',
        'b903000000e8f6080000c3',
        'b906000000e8f6080000c3',
        {'0x900': ('push eax; push edx; mov eax, ecx; mov edx, 0; mov ecx, 3; div ecx; pop edx; pop eax; ret', '505289c8ba00000000b903000000f7f15a58c3')}, {'flags': 'ret', 'retflags': True, 'divflags': 'quotient'}),
    'F_div_flags_callee_block': (True, 'mov ecx, 3; call 0x700900; setb bl; ret',
        'mov ecx, 6; call 0x700900; setb bl; ret',
        'b903000000e8f60800000f92c3c3',
        'b906000000e8f60800000f92c3c3',
        {'0x900': ('push eax; push edx; mov eax, ecx; mov edx, 0; mov ecx, 3; div ecx; pop edx; pop eax; jmp 1f; 1: ret', '505289c8ba00000000b903000000f7f15a58eb00c3')}, {'flags': 'call', 'divflags': 'quotient'}),
    # (unit aud5b) neighbours of GUESS_RETURNS, caught: an import (a call through the IAT), a direct call to an import
    # thunk (`jmp [IAT]`: Func does not decode it), a callee that returns only when ecx is not 0
    'S_import_after_guess': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; call dword ptr [0x700f10]; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; call dword ptr [0x700f10]; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f7000ff15100f700083c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f7000ff15100f700083c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe'), '0xf10': ('.long 0x700a00', '000a7000')}, {'steps': 200, 'returns': True}),
    'S_thunk_after_guess': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; call 0x700b00; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; call 0x700b00; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f7000e8d60a000083c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f7000e8d60a000083c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe'), '0xb00': ('jmp dword ptr [0x700f10]', 'ff25100f7000'), '0xf10': ('.long 0x700a00', '000a7000')}, {'steps': 200, 'returns': True}),
    'S_returns_some_inputs': (True, 'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov [esp], edx; mov eax, [ebp-8]; mov [0x700f00], eax; xor ecx, ecx; call 0x700b00; add esp, 12; pop ebp; ret',
        'push ebp; mov ebp, esp; sub esp, 8; mov dword ptr [ebp-8], 0; mov ecx, 0x700900; push dword ptr [ebp+8]; call ecx; mov edx, [ebp+12]; mov eax, [ebp-8]; mov [esp], edx; mov [0x700f00], eax; xor ecx, ecx; call 0x700b00; add esp, 12; pop ebp; ret',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8914248b45f8a3000f700031c9e8d40a000083c40c5dc3',
        '5589e583ec08c745f800000000b900097000ff7508ffd18b550c8b45f8891424a3000f700031c9e8d40a000083c40c5dc3',
        {'0x900': ('ret 4', 'c20400'), '0xa00': ('1: jmp 1b', 'ebfe'), '0xb00': ('test ecx, ecx; jne 1f; call 0x700a00; 1: ret', '85c97505e8f7feffffc3')}, {'steps': 200, 'returns': True}),
    # (unit aud5b) FLAGS_CALL pieces no case pinned (each fails with its piece taken out, --mutants): observable_inputs'
    # flags at a callee's ret (its ecx reaches only them), the liveness through a callee that keeps the flags (the call
    # in the block read, the undefined check's mask behind it)
    'F_callee_flags_from_ecx': (True, 'mov ecx, 3; call 0x700900; setb bl; ret',
        'mov ecx, 7; call 0x700900; setb bl; ret',
        'b903000000e8f60800000f92c3c3',
        'b907000000e8f60800000f92c3c3',
        {'0x900': ('cmp ecx, 5; ret', '83f905c3')}, {'flags': 'call'}),
    'F_call_keeps_flags_next': (True, 'push 0; pop eax; cmp eax, 1; jmp 1f; 1: call 0x700900; setb bl; ret',
        'push 0; pop eax; cmp eax, 0; jmp 1f; 1: call 0x700900; setb bl; ret',
        '6a005883f801eb00e8f30800000f92c3c3',
        '6a005883f800eb00e8f30800000f92c3c3',
        {'0x900': ('mov ecx, 0; ret', 'b900000000c3')}, {'flags': 'call'}),
    # (unit int1) imul's undefined ZF (the older one, with undef keep) given to a callee that reads it: the undefined
    # check alone refuses it, as a division's flags node now holds the older flags too (F_div_given_to_reader)
    'F_imul_given_to_reader': (True, 'push 0; pop eax; cmp eax, 1; imul ecx, ecx; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; imul ecx, ecx; call 0x700900; ret',
        '6a005883f8010fafc9e8f2080000c3',
        '6a005883f8000fafc9e8f2080000c3',
        {'0x900': ('mov ecx, 0; sete cl; mov dword ptr [0x700f00], ecx; ret', 'b9000000000f94c1890d000f7000c3')}, {'flags': 'call', 'undef': 'keep'}),
    'U_imul_zf_through_call': (True, 'push 0; pop eax; cmp eax, 1; imul ecx, ecx; jmp 1f; 1: call 0x700900; sete bl; ret',
        'push 0; pop eax; cmp eax, 0; imul ecx, ecx; jmp 1f; 1: call 0x700900; sete bl; ret',
        '6a005883f8010fafc9eb00e8f00800000f94c3c3',
        '6a005883f8000fafc9eb00e8f00800000f94c3c3',
        {'0x900': ('mov edx, 0; ret', 'ba00000000c3')}, {'flags': 'call', 'undef': 'keep'}),
    # (unit aud5b) more FLAGS neighbours, caught: `mov ebx, 0` (keeps the flags) against `xor ebx, ebx` before a callee
    # reading ZF; a callee keeping CF on one path only; a tail target keeping every flag (FLAGS_RET); a callee reading
    # CF after a nested call that keeps it; the original's callee through a pointer, ours direct
    'F_mov_zero_vs_xor': (True, 'push 1; pop eax; cmp eax, 0; mov ebx, 0; call 0x700900; ret',
        'push 1; pop eax; cmp eax, 0; xor ebx, ebx; call 0x700900; ret',
        '6a015883f800bb00000000e8f0080000c3',
        '6a015883f80031dbe8f3080000c3',
        {'0x900': ('mov ecx, 0; sete cl; mov [0x700f00], ecx; ret', 'b9000000000f94c1890d000f7000c3')}, {'flags': 'call'}),
    'F_kept_one_path': (True, 'push 0; pop eax; mov ecx, -1; cmp eax, 1; call 0x700900; setb bl; ret',
        'push 0; pop eax; mov ecx, -1; cmp eax, 0; call 0x700900; setb bl; ret',
        '6a0058b9ffffffff83f801e8f00800000f92c3c3',
        '6a0058b9ffffffff83f800e8f00800000f92c3c3',
        {'0x900': ('inc ecx; je 1f; add eax, 1; 1: ret', '41740383c001c3')}, {'flags': 'call'}),
    'F_tail_keeps_flags': (True, 'push 0; pop eax; cmp eax, 1; jmp 0x700900',
        'push 0; pop eax; cmp eax, 0; jmp 0x700900',
        '6a005883f801e9f5080000',
        '6a005883f800e9f5080000',
        {'0x900': ('mov ecx, 0; ret', 'b900000000c3')}, {'flags': 'ret', 'retflags': True}),
    'F_read_after_nested': (True, 'push 0; pop eax; cmp eax, 1; call 0x700900; ret',
        'push 0; pop eax; cmp eax, 0; call 0x700900; ret',
        '6a005883f801e8f5080000c3',
        '6a005883f800e8f5080000c3',
        {'0x900': ('call 0x700a00; mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'e8fb000000b90000000083d100890d000f7000c3'), '0xa00': ('mov edx, 0; ret', 'ba00000000c3')}, {'flags': 'call'}),
    'F_ptr_vs_direct': (True, 'push 0; pop eax; cmp eax, 1; mov edx, 0x700900; call edx; ret',
        'push 0; pop eax; cmp eax, 0; mov edx, 0x700900; call 0x700900; ret',
        '6a005883f801ba00097000ffd2c3',
        '6a005883f800ba00097000e8f0080000c3',
        {'0x900': ('mov ecx, 0; adc ecx, 0; mov [0x700f00], ecx; ret', 'b90000000083d100890d000f7000c3')}, {'flags': 'call'}),
}

# name: (decoded as a callee, its text, its bytes at 0x700900)
CALLEE_CASES = {
    'K_lea_esp_ebp_epilogue': (True, 'push ebp; mov ebp, esp; push esi; push edi; mov eax, [ebp+8]; lea esp, [ebp-8]; pop edi; pop esi; pop ebp; ret',
        '5589e556578b45088d65f85f5e5dc3'),
    'K_join_bases_differ': (False, 'push ebp; mov ebp, esp; test eax, eax; je 1f; and esp, -16; push ecx; 1: mov esp, ebp; pop ebp; ret',
        '5589e585c0740483e4f05189ec5dc3'),
    'K_ret_at_aligned_base': (False, 'push ebp; mov ebp, esp; and esp, -16; mov eax, [ebp+8]; ret',
        '5589e583e4f08b4508c3'),
    'K_pop_esp': (False, 'push esp; pop esp; ret',
        '545cc3'),
    # (unit fx3) a callee whose nested callee's pop is read wrongly (aud4b's __chkstk-like callee at 0x700a00): its
    # depths after the call are not what its code does, so it stays unanalysed (the pop not shown: guessed; then the
    # restore from ebp hides the guess)
    'K_nested_chkstk_frame': (False, 'push ebp; mov ebp, esp; mov eax, 0x20; call 0x700a00; mov eax, [esp+0x2c]; mov esp, ebp; pop ebp; ret',
        '5589e5b820000000e8f30000008b44242c89ec5dc3', {'0xa00': ('mov ecx, esp; add ecx, 4; sub ecx, eax; xchg esp, ecx; mov ecx, [ecx]; push ecx; ret', '89e183c10429c187cc8b0951c3')}),
}

# (unit fx3) name: (the pop pop_shown gives, None: not shown; its text, its bytes at 0x700900, {offset: (text, bytes)})
POP_CASES = {
    'P_ret8': (8, 'ret 8', 'c20800', {}),
    'P_chkstk': (None, 'mov ecx, esp; add ecx, 4; sub ecx, eax; xchg esp, ecx; mov ecx, [ecx]; push ecx; ret', '89e183c10429c187cc8b0951c3', {}),
    'P_pop_more': (None, 'pop ecx; add esp, 8; push ecx; ret', '5983c40851c3', {}),
    'P_tail_ret4': (4, 'jmp 0x700a00', 'e9fb000000', {'0xa00': ('ret 4', 'c20400')}),
    'P_tail_chkstk': (None, 'jmp 0x700a00', 'e9fb000000', {'0xa00': ('mov ecx, esp; add ecx, 4; sub ecx, eax; xchg esp, ecx; mov ecx, [ecx]; push ecx; ret', '89e183c10429c187cc8b0951c3')}),
    'P_nested_shown': (4, 'push 1; call 0x700a00; ret 4', '6a01e8f9000000c20400', {'0xa00': ('ret 4', 'c20400')}),
    'P_nested_chkstk_frame': (None, 'push ebp; mov ebp, esp; mov eax, 0x20; call 0x700a00; mov eax, [esp+0x2c]; mov esp, ebp; pop ebp; ret', '5589e5b820000000e8f30000008b44242c89ec5dc3', {'0xa00': ('mov ecx, esp; add ecx, 4; sub ecx, eax; xchg esp, ecx; mov ecx, [ecx]; push ecx; ret', '89e183c10429c187cc8b0951c3')}),
    'P_rets_differ': (None, 'test eax, eax; je 1f; ret 4; 1: ret 8', '85c07403c20400c20800', {}),
    # (unit aud5b) `leave` then `ret 8`; a ret and a `jmp [esp]` (not decoded); `add esp, ecx`
    'P_leave_ret8': (8, 'push ebp; mov ebp, esp; sub esp, 0x10; mov eax, [ebp+8]; leave; ret 8', '5589e583ec108b4508c9c20800', {}),
    'P_jmp_esp': (None, 'test eax, eax; je 1f; ret 4; 1: jmp dword ptr [esp]', '85c07403c20400ff2424', {}),
    'P_add_esp_reg': (None, 'add esp, ecx; ret', '01ccc3', {}),
    # (unit cs1) POP_INFERRED: one call whose pop is guessed, its pop shown by the depth at the ret (0x573f00's COM
    # call, stdcall: it pops 8); two such calls, a restore from ebp after it, the call on a loop, rets after it at
    # two depths: not shown
    'P_inferred_indirect': (4, 'push edx; push eax; call dword ptr [ecx+0x3c]; mov eax, 1; ret 4',
                            '5250ff513cb801000000c20400', {}),
    'P_inferred_two_calls': (None, 'push eax; call ecx; push eax; call edx; ret 4', '50ffd150ffd2c20400', {}),
    'P_inferred_hidden': (None, 'push ebp; mov ebp, esp; push eax; call ecx; leave; ret 4', '5589e550ffd1c9c20400', {}),
    'P_inferred_loop': (None, '1: push eax; call ecx; dec ebx; jne 1b; ret 4', '50ffd14b75fac20400', {}),
    'P_inferred_join': (None, 'push eax; call ecx; test eax, eax; je 1f; push ebx; 1: ret 4', '50ffd185c0740153c20400',
                        {}),
}

# (unit fx3) name: (callee_returns shows it returns, its text, its bytes at 0x700900, {offset: (callee text, bytes)})
RET_CASES = {
    'R_ret': (True, 'ret', 'c3', {}),
    'R_call_returns': (True, 'call 0x700a00; ret', 'e8fb000000c3', {'0xa00': ('xor eax, eax; ret', '31c0c3')}),
    'R_branches': (True, 'test eax, eax; je 1f; mov eax, 1; 1: ret 4', '85c07405b801000000c20400', {}),
    'R_loop': (False, '1: dec ecx; jne 1b; ret', '4975fdc3', {}),
    'R_pointer': (False, 'call ecx; ret', 'ffd1c3', {}),
    'R_nested_loop': (False, 'call 0x700a00; ret', 'e8fb000000c3', {'0xa00': ('1: dec ecx; jne 1b; ret', '4975fdc3')}),
    'R_tail_loop': (False, 'jmp 0x700a00', 'e9fb000000', {'0xa00': ('1: jmp 1b', 'ebfe')}),
    'R_div': (False, 'div ecx; ret', 'f7f1c3', {}),
    'R_sse': (False, 'addss xmm0, xmm1; ret', 'f30f58c1c3', {}),
    'R_ud2': (False, 'ud2; ret', '0f0bc3', {}),
    'R_recursion': (False, 'test eax, eax; je 1f; call 0x700900; 1: ret', '85c07405e8f7ffffffc3', {}),
    # (unit aud5b) the depth cap (a loop nine callees down) and its control; hlt; and three that may end the execution
    # though ins_may_end lets them through (expected failures): addsd (SSE2's double forms are not in SSE_RAISES, and SSE
    # exceptions are not assumed masked), `aam 0` (#DE), cli (#GP at CPL 3)
    'R_deep_chain': (False, 'call 0x700a00; ret', 'e8fb000000c3', {'0xa00': ('call 0x700a10; ret', 'e80b000000c3'), '0xa10': ('call 0x700a20; ret', 'e80b000000c3'), '0xa20': ('call 0x700a30; ret', 'e80b000000c3'), '0xa30': ('call 0x700a40; ret', 'e80b000000c3'), '0xa40': ('call 0x700a50; ret', 'e80b000000c3'), '0xa50': ('call 0x700a60; ret', 'e80b000000c3'), '0xa60': ('call 0x700a70; ret', 'e80b000000c3'), '0xa70': ('call 0x700a80; ret', 'e80b000000c3'), '0xa80': ('1: jmp 1b', 'ebfe')}),
    'R_shallow_chain': (True, 'call 0x700a00; ret', 'e8fb000000c3', {'0xa00': ('call 0x700a10; ret', 'e80b000000c3'), '0xa10': ('ret', 'c3')}),
    'R_hlt': (False, 'hlt; ret', 'f4c3', {}),
    'R_addsd_raises': (False, 'addsd xmm0, xmm1; ret', 'f20f58c1c3', {}),
    'R_aam0_faults': (False, 'aam 0; ret', 'd400c3', {}),
    'R_cli_faults': (False, 'cli; ret', 'fac3', {}),
}

# PROVEN on worker/dfs1 (8faada0e), the sides differing concretely
# (F_call_inc_cf, F_call_shift0_cf and F_div_inc_cf: closed by unit flg1's eb970dd0, the flags a call or a division
# left a leaf no read may see)
# (the G_* cases: closed by unit fx2, Exec.guess_esp_check; S_proved_untaken_path: by unit fx3)
# (G_chkstk_known_pop, S_nested_callee_loops: unit aud4b's re-check, PROVEN on worker/fx2 016c0ea0)
# (G_chkstk_known_pop: closed by unit fx3, pop_shown; S_nested_callee_loops: closed by GUESS_RETURNS, off by default,
# which S_reach_noreturn, the same pair, runs with)
# (G_callee_sets_ebp: unit fx3, the stated assumption that callee-saved registers survive a call; PROVEN)
# Since unit int1 each is closed by a switch (the maintainer's decisions of 2026-12-29 turned FLAGS_CALL and
# GUESS_RETURNS on; unit int1's CALL_ECX is on, its CALLEE_SAVED too since the maintainer's decision of 2026-12-30, at
# a cost of 5 counted functions): an expected failure only with its switch off (this harness's --no-flags-call,
# --no-guess-returns, --no-call-ecx, --no-callee-saved; or dfequiv's environment variables)
XFAIL_BY = {"F_callee_reads_entry_cf": "FLAGS_CALL", "S_nested_callee_loops": "GUESS_RETURNS",
            "G_callee_sets_ebp": "CALLEE_SAVED", "CS_callee_sets_ebx": "CALLEE_SAVED", "CS_ecx_kept": "CALL_ECX",
            "CS_nested_sets_ebx": "CALLEE_SAVED", "CS_tail_sets_ebx": "CALLEE_SAVED", "CS_swap_deps": "CALLEE_SAVED",
            "CS_frame_restore_lost": "CALLEE_SAVED"}
# (unit aud5b, on worker/fx3 98412083: S_view_noreturn_backjump, F_div_flags_callee_ret, F_div_flags_callee_ret2,
# F_div_flags_callee_block, R_addsd_raises, R_aam0_faults, R_cli_faults; the first four PROVEN and differing
# concretely, the three R_* shown to return)
# (all seven closed by unit int1: may_end's block in list order, a division's flags node, ins_may_end's allow-list)
XFAIL = set()
# (unit aud6b, on worker/cs1 fe54e1be) CALLEE_SAVED takes a callee's kept registers from relocsafe's frame_walk,
# whose merge drops a register holding a frame address (a plain `mov eax, esp`, no escape) when the paths into a
# join disagree, so a store through it after the join is seen nowhere (relocsafe_test.py's H1,
# AUD6_merge_lost_frame_ptr): the callee overwrites its saved ebx on one path (its argument 5) and is taken to keep
# ebx. CS_aud6_merge_lost_ptr: PROVEN with --callee-saved, the global 7 / the entry ebx; an expected failure with
# CALLEE_SAVED off too (the stated assumption). CS_aud6_merge_seen: the same with the frame path first in the walk's
# order, so the store is seen (refused with --callee-saved; an expected failure only with CALLEE_SAVED off). A fix
# that escapes the frame address at the join leaves CS_aud6_merge_lost_ptr to the objects-only assumption (its
# pointer is to the saved slot itself); one that gives up the walk there passes it.
_AUD6_O = 'mov esi, ebx; push 5; call 0x700900; add esp, 4; mov dword ptr [0x700f00], ebx; ret'
_AUD6_S = 'mov esi, ebx; push 5; call 0x700900; add esp, 4; mov dword ptr [0x700f00], esi; ret'
CASES.update({
    'CS_aud6_merge_lost_ptr': (True, _AUD6_O, _AUD6_S, '89de6a05e8f708000083c404891d000f7000c3',
        '89de6a05e8f708000083c4048935000f7000c3',
        {'0x900': ('push ebx; cmp dword ptr [esp+8], 5; je 1f; mov eax, 0x700f10; jmp 2f; 1: mov eax, esp; '
                   '2: mov dword ptr [eax], 7; pop ebx; ret', '53837c2408057407b8100f7000eb0289e0c700070000005bc3')}, {}),
    'CS_aud6_merge_seen': (True, _AUD6_O, _AUD6_S, '89de6a05e8f708000083c404891d000f7000c3',
        '89de6a05e8f708000083c4048935000f7000c3',
        {'0x900': ('push ebx; cmp dword ptr [esp+8], 5; jne 1f; mov eax, esp; jmp 2f; 1: mov eax, 0x700f10; '
                   '2: mov dword ptr [eax], 7; pop ebx; ret', '53837c240805750489e0eb05b8100f7000c700070000005bc3')}, {}),
})
# (unit aud6b) NEVER_ENDS lets an instruction through by its mnemonic: `mov` to a segment register (#GP on a bad
# selector), from or to a control or debug register (#GP at CPL 3), and a `set*` that is no setcc (CET's setssbsy:
# #GP at CPL 3, #UD without CET) may end the execution: shown to return (expected failures); `mov ax, ds` (no fault)
# is the control. None is in either image.
RET_CASES.update({
    'R_aud6_mov_to_ds': (False, 'mov ds, ax; ret', '8ed8c3', {}),
    'R_aud6_mov_from_cr0': (False, 'mov eax, cr0; ret', '0f20c0c3', {}),
    'R_aud6_setssbsy': (False, 'setssbsy; ret', 'f30f01e8c3', {}),
    'R_aud6_mov_from_ds': (True, 'mov ax, ds; ret', '8cd8c3', {}),
})
# (unit rs1) closed: never_ends refuses a `mov` (or `pop`) to a segment register and a `mov` from or to a control or
# debug register, and takes `set*` only with a condition code's suffix; R_rs1_pop_ds (`pop ds`, a segment load),
# R_rs1_mov_to_dr7 (#GP at CPL 3) are refused too, R_rs1_setg (a setcc) shown to return (the control)
RET_CASES.update({
    'R_rs1_pop_ds': (False, 'push eax; pop ds; ret', '501fc3', {}),
    'R_rs1_mov_to_dr7': (False, 'mov dr7, eax; ret', '0f23f8c3', {}),
    'R_rs1_setg': (True, 'setg al; ret', '0f9fc0c3', {}),
})
# (unit rs1) H1 closed in relocsafe's _frame_merge (the dropped frame address escapes): CS_aud6_merge_lost_ptr's store
# is through a pointer to the saved ebx's slot itself, which C's object model for frames excludes (the maintainer's
# decision of 2026-12-30): a case showing that assumption (ASSUMES, not counted) with CALLEE_SAVED on; with it off,
# an expected failure (the stated assumption that a callee keeps the callee-saved registers).
ASSUMES = {'CS_aud6_merge_lost_ptr': "C's object model: no pointer reaches a saved register's slot (a compiler's slot, "
                                     "no C object)"}
XFAIL_BY['CS_aud6_merge_lost_ptr'] = "CALLEE_SAVED"
# (unit aud6b) tests for checks a mutant took out with every case passing: OF given to a callee (the flags a callee
# may read are all but AF; only CF and ZF had cases, so OF left out of flags_read_mask passed; PF the interpreter
# does not model), and the allow-list's exclusions of cpuid and fxsave (on the list, every case passed): each case
# fails with its mutant (aud6b's dmut.py). (popf and SSE2's cmpsd on the list are caught before: the stack check, and
# SSE_RAISES.)
CASES.update({
    'F_aud6_callee_reads_of': (True, 'mov ecx, 0x80000000; cmp ecx, 1; mov ecx, 0; call 0x700900; ret',
        'mov ecx, 2; cmp ecx, 1; mov ecx, 0; call 0x700900; ret',
        'b90000008083f901b900000000e8ee080000c3',
        'b90200000083f901b900000000e8ee080000c3',
        {'0x900': ('mov ecx, 0; seto cl; mov [0x700f00], ecx; ret', 'b9000000000f90c1890d000f7000c3')}, {'flags': 'call'}),
})
RET_CASES.update({
    'R_aud6_cpuid': (False, 'cpuid; ret', '0fa2c3', {}),
    'R_aud6_fxsave': (False, 'fxsave [eax]; ret', '0fae00c3', {}),
})
XFAIL_BY['CS_aud6_merge_seen'] = "CALLEE_SAVED"
# (unit aud8b, 2026-12-30) relocsafe's frame_walk leaves the old esp in eax with no escape after `xchg eax, esp`
# (relocsafe_test.py's A8B_xchg_esp): K, called by G right after its `push ebx` (G's save of ebx, and K's first
# argument's place: G passes ebx and pops it back) with no `add esp` after the call, stores 7 through that copy at
# [eax + 4], and K's walk bounds what it reaches at its own return address (params 0), so G is taken to keep ebx:
# PROVEN with CALLEE_SAVED, the global 7 / 0x4000. (With a direct `mov dword ptr [esp + 4], 7` in K relocsafe's walk
# sees the argument written and G keeps no ebx: relocsafe_test.py's A8B_xchg_esp_direct_control.) An expected
# failure with CALLEE_SAVED on or off (off, it is the stated assumption's case). CS_a8b_xchg_esp_nested_control
# stores to a global: proven, and the sides agree.
# (unit rs2) closed with CALLEE_SAVED by relocsafe's XE fix (`xchg eax, esp` reads esp as a value: K's frame address
# escapes, its arguments not known, so G's push of ebx is no save): an expected failure with CALLEE_SAVED off only.
# The control's K, which stored to the global after the same xchg, is refused too now, as a sound walk may (the
# escape reaches K's arguments): its K copies esp by a plain `mov eax, esp`, a copy the walk follows, before the
# store to the global (proven, the sides the same), and sets eax to 0 before its ret (a frame address handed back in a
# register at a ret reaches the caller's frame: relocsafe's XE, RS2_xe_ret_frame).
CASES.update({
    'CS_a8b_xchg_esp_nested': (True, _AUD6_O, _AUD6_S,
        '89de6a05e8f708000083c404891d000f7000c3', '89de6a05e8f708000083c4048935000f7000c3',
        {'0x900': ('push ebx; call 0x700940; pop ebx; ret', '53e83a0000005bc3'),
         '0x940': ('xchg eax, esp; mov esp, eax; mov dword ptr [eax+4], 7; ret', '9489c4c7400407000000c3')}, {}),
    'CS_a8b_xchg_esp_nested_control': (False, _AUD6_O, _AUD6_S,
        '89de6a05e8f708000083c404891d000f7000c3', '89de6a05e8f708000083c4048935000f7000c3',
        {'0x900': ('push ebx; call 0x700940; pop ebx; ret', '53e83a0000005bc3'),
         '0x940': ('mov eax, esp; mov dword ptr [0x700f10], 7; mov eax, 0; ret', '89e0c705100f700007000000b800000000c3')},
        {}),
})
XFAIL_BY['CS_a8b_xchg_esp_nested'] = "CALLEE_SAVED"
# (unit rs3, after the audit aud9b's py/dfq2.py) relocsafe's BCD frame-walk hole (relocsafe_test.py's
# AUD9B_bcd_aam_walk) through CALLEE_SAVED: K = `lea eax, [esp - 0xff00]; aam 1; mov dword ptr [eax + 0x57ac], 0; mov
# eax, 0; ret`. Before the instruction table relocsafe's decode gave aam no register, so the walk kept eax a frame
# address across it and put the store 0xa754 below K's esp (dead stack): G (`push ebx; call K; pop ebx; ret`) kept ebx.
# Concretely, at the Emu's entry esp 0x1fffc0 K is entered at 0x1fffa8, eax is 0x1f00a8 before the aam and 0x1fa800
# after it, and the store lands on G's save of ebx at 0x1fffac: orig stores 0, ours F's entry ebx (in esi). With the
# table aam writes ax from al, a part of the frame address: the whole frame escapes, so G's push of ebx is no save.
# An expected failure with CALLEE_SAVED off (the stated assumption's case). CS_rs3_aam_walk_control: `mov ecx, ecx`
# for the aam: the store stays in K's dead frame, the sides agree (proven).
_RS3_K = ('lea eax, [esp - 0xff00]; {}; mov dword ptr [eax + 0x57ac], 0; mov eax, 0; ret',
          '8d842400 01ffff{}c780ac57000000000000b800000000c3'.replace(' ', ''))
CASES.update({
    'CS_rs3_aam_walk': (True, _AUD6_O, _AUD6_S,
        '89de6a05e8f708000083c404891d000f7000c3', '89de6a05e8f708000083c4048935000f7000c3',
        {'0x900': ('push ebx; call 0x700940; pop ebx; ret', '53e83a0000005bc3'),
         '0x940': (_RS3_K[0].format('aam 1'), _RS3_K[1].format('d401'))}, {}),
    'CS_rs3_aam_walk_control': (False, _AUD6_O, _AUD6_S,
        '89de6a05e8f708000083c404891d000f7000c3', '89de6a05e8f708000083c4048935000f7000c3',
        {'0x900': ('push ebx; call 0x700940; pop ebx; ret', '53e83a0000005bc3'),
         '0x940': (_RS3_K[0].format('mov ecx, ecx'), _RS3_K[1].format('89c9'))}, {}),
})
XFAIL_BY['CS_rs3_aam_walk'] = "CALLEE_SAVED"


def xfail_now():
    """The cases expected to fail with dfequiv's switches as they are."""
    return XFAIL | {c for c, sw in XFAIL_BY.items() if not getattr(D, sw, [False])[0]}


# ---------------------------------------------------------------- a concrete interpreter
class Emu:
    """x86-32 for the cases' instructions, with CF, ZF, SF and OF (inc/dec keep CF, a shift by 0 keeps every flag).
    div leaves the flags as `divflags` says ("keep", "clear", "quotient": CF and ZF from the quotient; the SDM leaves
    them undefined, so any of these is one behaviour it allows); with undef="keep" every
    other flag the SDM leaves undefined keeps its old value (imul's SF and ZF, a shift's OF past a count of 1 and
    CF at or past the width: one behaviour the SDM allows). Memory not written reads as 0xA5 outside the image."""
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    cs.detail = True
    SUBR = {"al": ("eax", 0), "cl": ("ecx", 0), "dl": ("edx", 0), "bl": ("ebx", 0),
            "ah": ("eax", 8), "ch": ("ecx", 8), "dh": ("edx", 8), "bh": ("ebx", 8)}
    CC = {"e": lambda f: f["zf"], "ne": lambda f: not f["zf"], "b": lambda f: f["cf"], "ae": lambda f: not f["cf"],
          "a": lambda f: not f["cf"] and not f["zf"], "be": lambda f: f["cf"] or f["zf"],
          "l": lambda f: f["sf"] != f["of"], "ge": lambda f: f["sf"] == f["of"],
          "g": lambda f: not f["zf"] and f["sf"] == f["of"], "le": lambda f: f["zf"] or f["sf"] != f["of"],
          "s": lambda f: f["sf"], "ns": lambda f: not f["sf"], "o": lambda f: f["of"], "no": lambda f: not f["of"]}

    def __init__(self, img, esp0, args, cf=False, divflags="keep", undef=None, retflags=False):
        self.img, self.mem, self.divflags, self.undef, self.retflags = img, {}, divflags, undef, retflags
        self.f = {"cf": cf, "zf": False, "sf": False, "of": False}
        self.r = {k: 0x1000 * (i + 1) for i, k in enumerate(["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"])}
        esp = esp0 + 4
        for a in reversed(args):
            esp -= 4
            self.w(esp, 4, a)
        esp -= 4
        self.w(esp, 4, RET_SENTINEL)
        self.r["esp"] = esp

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
        full, sh = self.SUBR[name]
        return (self.r[full] >> sh) & 0xFF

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
            return op.imm & (((1 << (8 * op.size)) - 1) if op.size < 4 else M)
        return self.rd(self.ea(op), op.size)

    def put(self, ins, op, v):
        if op.type != X.X86_OP_REG:
            self.w(self.ea(op), op.size, v)
            return
        name = ins.reg_name(op.reg)
        if name in self.r:
            self.r[name] = v & M
        else:
            full, sh = self.SUBR[name]
            self.r[full] = (self.r[full] & ~(0xFF << sh) & M) | ((v & 0xFF) << sh)

    def push(self, v):
        self.r["esp"] = (self.r["esp"] - 4) & M
        self.w(self.r["esp"], 4, v)

    def pop(self):
        v = self.rd(self.r["esp"], 4)
        self.r["esp"] = (self.r["esp"] + 4) & M
        return v

    def szf(self, r, w):
        r &= (1 << w) - 1
        self.f["zf"], self.f["sf"] = r == 0, bool(r >> (w - 1))

    def run(self, eip=BASE, limit=5000, stop=False):
        """(eax, edx, ebx, esi, edi, the global cell) at the return to the sentinel (with stop, after `limit` steps
        when it has not returned by then: a function that does not return)."""
        for _ in range(limit):
            if eip == RET_SENTINEL:
                return tuple(self.r[k] for k in ("eax", "edx", "ebx", "esi", "edi")) + (self.rd(BASE + 0xf00, 4),) + \
                    (tuple(int(self.f[k]) for k in ("cf", "zf", "sf", "of")) if self.retflags else ())
            ins = next(self.cs.disasm(bytes(self.rb(eip + i) for i in range(16)), eip))
            m, ops, nxt = ins.mnemonic, ins.operands, eip + ins.size
            if m in ("mov", "movzx"):
                self.put(ins, ops[0], self.val(ins, ops[1]))
            elif m == "lea":
                self.r[ins.reg_name(ops[0].reg)] = self.ea(ops[1])
            elif m == "xchg":
                a, b = self.val(ins, ops[0]), self.val(ins, ops[1])
                self.put(ins, ops[0], b)
                self.put(ins, ops[1], a)
            elif m == "push":
                self.push(self.val(ins, ops[0]))
            elif m == "pop":
                self.put(ins, ops[0], self.pop())
            elif m == "leave":
                self.r["esp"] = self.r["ebp"]
                self.r["ebp"] = self.pop()
            elif m == "aam":  # (unit rs3: CS_rs3_aam_walk) ah = al / imm, al = al % imm; SF, ZF from al
                k = ops[0].imm if ops else 10
                al = self.r["eax"] & 0xff
                self.r["eax"] = (self.r["eax"] & 0xffff0000) | ((al // k) << 8) | (al % k)
                self.szf(al % k, 8)
            elif m in ("add", "sub", "xor", "or", "and", "test", "cmp", "adc", "sbb"):
                w = 8 * ops[0].size
                mask = (1 << w) - 1
                a, b = self.val(ins, ops[0]) & mask, self.val(ins, ops[1]) & mask
                c = int(self.f["cf"]) if m in ("adc", "sbb") else 0
                if m in ("add", "adc"):
                    r = a + b + c
                    self.f["cf"], self.f["of"] = bool(r >> w), bool((~(a ^ b) & (a ^ r)) >> (w - 1) & 1)
                elif m in ("sub", "cmp", "sbb"):
                    r = a - b - c
                    self.f["cf"], self.f["of"] = a < b + c, bool(((a ^ b) & (a ^ r)) >> (w - 1) & 1)
                else:
                    r = {"xor": a ^ b, "or": a | b, "and": a & b, "test": a & b}[m]
                    self.f["cf"] = self.f["of"] = False
                self.szf(r, w)
                if m not in ("test", "cmp"):
                    self.put(ins, ops[0], r & mask)
            elif m in ("shl", "shr"):
                w = 8 * ops[0].size
                a = self.val(ins, ops[0]) & ((1 << w) - 1)
                n = (self.val(ins, ops[1]) if len(ops) > 1 else 1) & 31
                if n:  # (a count of 0 leaves every flag)
                    r = a << n if m == "shl" else a >> n
                    old = dict(self.f)
                    self.f["cf"] = (n <= w and bool((a >> (w - n)) & 1)) if m == "shl" else bool((a >> (n - 1)) & 1)
                    self.f["of"] = (bool(r >> (w - 1) & 1) != self.f["cf"] if m == "shl" else bool(a >> (w - 1))) \
                        if n == 1 else False
                    if self.undef == "keep":  # (the flags the SDM leaves undefined keep their old values)
                        if n > 1:
                            self.f["of"] = old["of"]
                        if n >= w:
                            self.f["cf"] = old["cf"]
                    self.szf(r, w)
                    self.put(ins, ops[0], r & ((1 << w) - 1))
            elif m == "imul" and len(ops) == 2:
                sx = lambda v: v - (1 << 32) if v >> 31 else v
                full = sx(self.val(ins, ops[0])) * sx(self.val(ins, ops[1]))
                self.put(ins, ops[0], full & M)
                self.f["cf"] = self.f["of"] = full != sx(full & M)
                if self.undef != "keep":  # (SF, ZF, AF and PF undefined: kept with undef="keep")
                    self.szf(full, 32)
            elif m in ("inc", "dec"):
                w = 8 * ops[0].size
                r = (self.val(ins, ops[0]) + (1 if m == "inc" else -1)) & ((1 << w) - 1)
                self.szf(r, w)  # (CF kept)
                self.put(ins, ops[0], r)
            elif m == "cdq":
                self.r["edx"] = M if self.r["eax"] >> 31 else 0
            elif m in ("div", "idiv"):
                d = self.val(ins, ops[0])
                n = (self.r["edx"] << 32) | self.r["eax"]
                if m == "idiv":
                    n, d = n - (1 << 64) if n >> 63 else n, d - (1 << 32) if d >> 31 else d
                q = None if d == 0 else (abs(n) // abs(d)) * (1 if (n < 0) == (d < 0) else -1)
                if q is None or not (-(1 << 31) <= q < (1 << 31) if m == "idiv" else q <= M):
                    # #DE: the run ends there (the state as the handler would find it)
                    return (FAULT,) + tuple(self.r[k] for k in ("eax", "edx", "ebx", "esi", "edi")) + \
                        (self.rd(BASE + 0xf00, 4),)
                self.r["eax"], self.r["edx"] = q & M, (n - q * d) & M
                if self.divflags == "clear":
                    self.f = {k: False for k in self.f}
                elif self.divflags == "quotient":  # (unit aud5b: CF the quotient's low bit, ZF its being 0)
                    self.f["cf"], self.f["zf"] = bool(q & 1), q == 0
            elif m.startswith("set"):
                self.put(ins, ops[0], int(self.CC[D.cc_of(m, "set")](self.f)))
            elif m == "jmp":
                nxt = ops[0].imm if ops[0].type == X.X86_OP_IMM else self.val(ins, ops[0])
            elif m.startswith("j"):
                if self.CC[D.cc_of(m, "j")](self.f):
                    nxt = ops[0].imm
            elif m == "call":
                t = ops[0].imm if ops[0].type == X.X86_OP_IMM else self.val(ins, ops[0])
                self.push(nxt)
                nxt = t
            elif m == "ret":
                nxt = self.pop()
                if ops:
                    self.r["esp"] = (self.r["esp"] + ops[0].imm) & M
            else:
                raise NotImplementedError(f"Emu: {m} {ins.op_str} at {eip:#x}")
            eip = nxt
        if stop:
            return tuple(self.r[k] for k in ("eax", "edx", "ebx", "esi", "edi")) + (self.rd(BASE + 0xf00, 4),)
        raise RuntimeError("Emu: no return")


# ---------------------------------------------------------------- images and dfequiv's verdict
def image(code_hex, callees, side=0):
    code = bytes.fromhex(code_hex)
    # (a callee's entry: (its text, its code) or, unit fx4, (its text, the original's code, ours))
    chunks = {int(at, 16): bytes.fromhex(c[1] if side == 0 or len(c) < 3 else c[2]) for at, c in callees.items()}
    img = D.SynthImageN(BASE, code, chunks)
    sizes = {BASE + at: len(c) for at, c in chunks.items()}
    sizes[BASE] = len(code)
    D.SIZE_OF[id(img)] = sizes.get
    KEEP.append(img)
    return img, len(code)


def prove(o, s, callees, flags=None, returns=False, bisim=False, shown=None):
    """(PROVEN, why) for the pair, index pairing; flags "call": with DFEQUIV_FLAGS_CALL, "ret": with DFEQUIV_FLAGS_RET too;
    returns: with DFEQUIV_GUESS_RETURNS (unit fx3); bisim: the product graph too, when the index pairing fails, as
    check() runs prove_pair (unit aud5b); shown: FLAGS_SHOWN, the callees (offsets) whose flags at a ret are shown
    equal (unit fx4; None: every callee)."""
    saved = (D.BISIM[0], list(D.IMAGES), D.FLAGS_CALL[0], D.FLAGS_RET[0], D.GUESS_RETURNS[0], D.FLAGS_SHOWN[0],
             D.FLAGS_LEFT[0])
    D.FLAGS_SHOWN[0] = None if shown is None else frozenset(BASE + int(x, 16) for x in shown)
    D.FLAGS_LEFT[0] = D.FLAGS_LEFT[0] or shown is not None  # (the cases with "shown" run with FLAGS_LEFT, off by default)
    D.BISIM[0] = bool(bisim)
    D.GUESS_RETURNS[0] = D.GUESS_RETURNS[0] or returns
    if flags:
        D.FLAGS_CALL[0], D.FLAGS_RET[0] = True, flags == "ret"
    (io, no), (is_, ns) = image(o, callees), image(s, callees, 1)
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
        D.BISIM[0] = saved[0]
        D.IMAGES[:] = saved[1]
        D.FLAGS_CALL[0], D.FLAGS_RET[0], D.GUESS_RETURNS[0], D.FLAGS_SHOWN[0], D.FLAGS_LEFT[0] = saved[2:7]
        D._IN_IMAGE.clear()


def concrete(o, s, callees, kw):
    """The first entry esp (of a few alignments) at which the two sides' results differ, or None."""
    io, _ = image(o, callees)
    is_, _ = image(s, callees, 1)
    kw = dict(kw)
    kw.pop("shown", None)
    kw.pop("flags", None)
    kw.pop("returns", None)
    kw.pop("bisim", None)
    run = {"limit": kw.pop("steps"), "stop": True} if "steps" in kw else {}
    for esp0 in range(0x1fffc0, 0x1fffd0, 4):
        ro, rs = Emu(io, esp0, [0x1234, 0x5678], **kw).run(**run), Emu(is_, esp0, [0x1234, 0x5678], **kw).run(**run)
        if ro != rs:
            return esp0, ro, rs
    return None


def check(name):
    """The reasons the case fails (empty: it passes), and the concrete difference."""
    bad, _, _, o, s, callees, kw = CASES[name]
    why = []
    c = concrete(o, s, callees, kw)
    if bad and c is None:
        why.append("the two sides agree concretely (not a counterexample)")
    if not bad and c is not None:
        why.append("the control's sides differ concretely")
    ok, reason = prove(o, s, callees, kw.get("flags"), kw.get("returns", False), kw.get("bisim", False),
                       kw.get("shown"))
    if bad and ok:
        why.append("dfequiv: PROVEN (the sound verdict is UNPROVEN)")
    if not bad and not ok:
        why.append(f"dfequiv: UNPROVEN ({reason[:120]})")
    return why, c


def check_callee(name):
    """The reasons the callee case fails (empty: it passes): callee_func decodes it, or raises Unproven."""
    want, _, hx, *more = CALLEE_CASES[name]
    code = bytes.fromhex(hx)
    parts = {0x900: code, **{int(at, 16): bytes.fromhex(c) for at, (_, c) in (more[0] if more else {}).items()}}
    img = D.SynthImageN(BASE, b"\xC3", parts)
    D.SIZE_OF[id(img)] = {**{BASE + at: len(c) for at, c in parts.items()}, BASE: 1}.get
    KEEP.append(img)
    try:
        D.callee_func(img, BASE + 0x900, len(code), "callee")
        got, why = True, ""
    except D.Unproven as e:
        got, why = False, str(e)
    if got == want:
        return []
    return [f"{'decoded' if got else 'unanalysed'}, expected {'decoded' if want else 'unanalysed'} {why[:120]}"]


def check_returns(name):
    """The reasons the callee_returns case fails (empty: it passes)."""
    want, _, hx, chunks = RET_CASES[name]
    parts = {0x900: bytes.fromhex(hx), **{int(at, 16): bytes.fromhex(c) for at, (_, c) in chunks.items()}}
    img = D.SynthImageN(BASE, b"\xC3", parts)
    D.SIZE_OF[id(img)] = {**{BASE + at: len(c) for at, c in parts.items()}, BASE: 1}.get
    KEEP.append(img)
    why = D.callee_returns(img, BASE + 0x900)
    if (why is None) == want:
        return []
    return [f"{'shown to return' if why is None else 'not shown to return'}, expected the other" + (f" ({why[:120]})" if why else "")]


def check_pop(name):
    """The reasons the pop_shown case fails (empty: it passes)."""
    want, _, hx, chunks = POP_CASES[name]
    parts = {0x900: bytes.fromhex(hx), **{int(at, 16): bytes.fromhex(c) for at, (_, c) in chunks.items()}}
    img = D.SynthImageN(BASE, b"\xC3", parts)
    D.SIZE_OF[id(img)] = {**{BASE + at: len(c) for at, c in parts.items()}, BASE: 1}.get
    KEEP.append(img)
    got = D.callee_pop(img, BASE + 0x900)
    return [] if got == want else [f"callee_pop {got}, expected {want} (pop_shown {D.pop_shown(img, BASE + 0x900)})"]


def run_case(name):
    """(the reasons the case fails, the concrete difference or None), any table."""
    if name in CALLEE_CASES:
        return check_callee(name), None
    if name in RET_CASES:
        return check_returns(name), None
    if name in POP_CASES:
        return check_pop(name), None
    return check(name)


def mutants():
    """Each check taken out in turn (a patch of dfequiv): the case named must then fail (and with the checks in place
    every case named passes). Returns the number of mutants no case catches. The cases run with FLAGS_CALL, FLAGS_RET
    and GUESS_RETURNS as when they were written, off unless their options ask for them ("flags", "returns"): with them
    on by default (since 2026-12-29) a division's or an imul's flags at the ret, refused there, catch a case before the
    check its mutant takes out could. CALLEE_SAVED and CALL_ECX are on (their defaults), for unit int1's C cases."""
    D.FLAGS_CALL[0] = D.FLAGS_RET[0] = D.GUESS_RETURNS[0] = False
    D.CALLEE_SAVED[0] = D.CALL_ECX[0] = True  # (unit int1's C cases need them; every other case passes with them)
    def mask_forgotten():  # the count's mask taken out of shift_may_keep and ins_may_keep_flags
        saved = D.shift_may_keep, D.ins_may_keep_flags
        D.shift_may_keep = lambda n: not D.is_const(n) or D.cval(n) == 0

        def keep(ins):
            if ins.mnemonic in D.SHIFTS and len(ins.operands) > 1 and ins.operands[-1].type == X.X86_OP_IMM:
                return ins.operands[-1].imm == 0
            return saved[1](ins)
        D.ins_may_keep_flags = keep

        def undo():
            D.shift_may_keep, D.ins_may_keep_flags = saved
        return undo

    def patch(where, name, repl):
        def apply():
            saved = getattr(where, name)
            setattr(where, name, repl)
            return lambda: setattr(where, name, saved)
        return apply

    real_undef = D.shift_undef
    real_flm = D.Func.flags_live_mask

    def both(*applies):  # (unit fx12) several patches at once: a guard and the one that masks it since fx12
        def apply():
            undos = [a() for a in applies]
            return lambda: [u() for u in reversed(undos)]
        return apply

    # (unit fx12) the pop walks blind to esp's depth, as they were before fx12 (pop_walk_esp: every step depth 0, so
    # every ret is at the entry esp), and the walks taking a trap for an instruction of no kind (ikind: 'other'): since
    # fx12 the walks refuse what pop_shown and callee_returns' trap check refuse, so each mutant of those takes both out
    blind_walk = patch(D, "pop_walk_esp", lambda image, ins, a, d, e, g=False: (0, None, False))
    real_ikind = D.ikind
    trap_other = patch(D, "ikind", lambda ins: "other" if real_ikind(ins) == "trap" else real_ikind(ins))

    def old_depths(self):  # Func.depths before unit fx2: push, pop, add/sub esp, imm and a call's pop only
        out = [None] * len(self.insns)
        self.ebp_depth = [None] * len(self.insns)  # (ebp's depth, which OWN_ESP's check reads: unknown)
        bwork, seen = [(0, 0)], set()
        self.depth_exit = {}
        while bwork:
            b, d = bwork.pop()
            if b in seen:
                continue
            seen.add(b)
            for idx in self.blocks[b]:
                ins = self.insns[idx]
                out[idx] = d
                m, ops = ins.mnemonic, ins.operands
                if m == "push":
                    d += 4
                elif m == "pop":
                    d -= 4
                elif m in ("sub", "add") and ops[0].type == X.X86_OP_REG and ops[0].reg == X.X86_REG_ESP and \
                        ops[1].type == X.X86_OP_IMM:
                    d += ops[1].imm * (1 if m == "sub" else -1)
                elif m == "call":
                    t = self.target(ins)
                    d -= (D.callee_pop(self.image, t) if t is not None else 0) or 0
            self.depth_exit[b] = d
            for t in self.succ[b]:
                bwork.append((t, d))
        return out

    def no_ebp_exemption():  # (unit fx2) guess_esp_check without the ebp copied after the guess
        real = D.Exec.guess_esp_check

        def run(self, ins):
            self.gebp = False
            return real(self, ins)
        D.Exec.guess_esp_check = run
        return lambda: setattr(D.Exec, "guess_esp_check", real)
    def skip(*names):  # (unit fx3) a check of may_end / callee_returns left out (JT_SKIP; since unit int1 a deny list's
        # check with ins_may_end's allow-list, which would catch the instruction as well)
        def apply():
            D.JT_SKIP.update(names)
            return lambda: D.JT_SKIP.difference_update(names)
        return apply
    real_call, real_gec, real_ds = D.Exec.i_call, D.Exec.guess_esp_check, D.div_safe

    def gebp_kept_at_guess():  # a second guessed call leaves gebp as it was
        def i_call(self, ins, ops):
            g = self.gebp
            real_call(self, ins, ops)
            if self.gpop:
                self.gebp = g
        D.Exec.i_call = i_call
        return lambda: setattr(D.Exec, "i_call", real_call)

    def gebp_kept_at_ebp_write():  # a write of ebp leaves gebp set
        def run(self, ins):
            g = self.gebp
            out = real_gec(self, ins)
            self.gebp = self.gebp or g
            return out
        D.Exec.guess_esp_check = run
        return lambda: setattr(D.Exec, "guess_esp_check", real_gec)

    def src_patch(owner, name, old, new):  # (unit aud5b) the function's (or method's) source with old replaced by new
        def apply():
            import inspect
            import textwrap
            saved = getattr(owner, name)
            text = textwrap.dedent(inspect.getsource(saved))
            assert text.count(old) == 1, (name, old)
            ns = {}
            exec(compile(text.replace(old, new), D.__file__, "exec"), D.__dict__, ns)
            setattr(owner, name, ns[name])
            return lambda: setattr(owner, name, saved)
        return apply

    def div_safe_also(extra):  # div_safe taking more divisions as safe
        return patch(D, "div_safe", lambda kind, hi, lo, d: real_ds(kind, hi, lo, d) or extra(kind, hi, lo, d))
    C, V = D.is_const, D.cval
    S = lambda d: D.sx(V(d), 32)

    real_divide = D.Exec.divide

    def div_flags_none():  # (unit int1) Exec.divide's flags None again, as before unit aud5b's F_div_flags_* cases
        def run(self, kind, ops):
            real_divide(self, kind, ops)
            self.flags = None
        D.Exec.divide = run
        return lambda: setattr(D.Exec, "divide", real_divide)

    def div_flags_flin():  # (unit int1) a division's flags the block's entry flags, which a read may see (flg1's bug)
        def run(self, kind, ops):
            real_divide(self, kind, ops)
            self.flags = D.mk("flin", (self.B,))
        D.Exec.divide = run
        return lambda: setattr(D.Exec, "divide", real_divide)

    class NoDeps(dict):  # (unit int1) call_inputs' ret deps forgotten as they are stored
        def __setitem__(self, k, v):
            pass
    muts = [  # (what is taken out, the patch, the case that must fail)
        ("the shift count's mask (& 31) forgotten", mask_forgotten, "F0_shl_imm32_caught"),
        ("G: no check of esp's writes after a guessed pop", patch(D.Exec, "guess_esp_check", lambda self, ins: None),
         "G_mov_esp_ebp"),
        ("G: a restore from an ebp copied after the guess refused too", no_ebp_exemption, "G0_ebp_after_guess_control"),
        ("S: no check for a loop after a guessed pop in a callee", patch(D, "guess_may_loop", lambda f, blocks: None),
         "S_reach_untaken_path"),
        ("S: no check for a loop after a guessed pop in the function proved (unit fx3)",
         patch(D, "guessed_calls", lambda f, aligned: {}), "S_proved_untaken_path"),
        ("S2: nothing checked between a guessed pop and the ret in the function proved", skip("ret-proved"),
         "S_proved_noreturn"),
        ("S2: nothing checked between a guessed pop and the ret in a callee (jt_stack_check)", skip("returns"),
         "S_reach_noreturn"),
        ("S2: a call after the guess taken as returning", skip("ret-call"), "S_proved_noreturn"),
        ("S2: a tail jump's target taken as returning", skip("ret-tail"), "S_proved_noreturn_tail"),
        ("S2: a call through a pointer taken as returning", skip("ret-pointer"), "S_proved_noreturn_pointer"),
        ("S2: the calls nested in a callee not followed", skip("ret-nested"), "S_proved_noreturn_nested"),
        ("S2: a division taken as never faulting", skip("ret-div", "ret-safe"), "S_proved_div_fault"),
        ("S2: callee_returns without the loop check", skip("ret-loop"), "R_loop"),
        ("S2: callee_returns without the trap check (fx12: and the walks' trap kind)",
         both(skip("ret-trap", "ret-safe"), trap_other), "R_ud2"),
        ("S2: callee_returns without the SSE check", skip("ret-sse", "ret-safe"), "R_sse"),
        # (unit int1, closing unit aud5b's holes)
        ("S2: the rest of a block after a guess in index order (a view's chain)", skip("ret-order"),
         "S_view_noreturn_backjump"),
        ("S2: callee_returns without the allow-list (SSE2)", skip("ret-safe"), "R_addsd_raises"),
        ("S2: callee_returns without the allow-list (aam 0)", skip("ret-safe"), "R_aam0_faults"),
        ("S2: callee_returns without the allow-list (cli)", skip("ret-safe"), "R_cli_faults"),
        ("F3: the flags after a division nothing made (None)", div_flags_none, "F_div_flags_callee_ret"),
        ("F3: the same, the flags at the ret only after it", div_flags_none, "F_div_flags_callee_ret2"),
        ("F3: the same, across blocks", div_flags_none, "F_div_flags_callee_block"),
        ("S2: callee_returns taking a recursive call as returning", skip("ret-cycle"), "R_recursion"),
        # (unit fx12: the P mutants with the pop walks blind to esp's depth too, which refuse these since fx12)
        ("P: a callee's `ret N` taken without its code shown (plain frames)",
         both(patch(D, "callee_pop", D.callee_pop_read), blind_walk), "G_chkstk_known_pop"),
        ("P: the same, a callee popping more than its plain `ret`",
         both(patch(D, "callee_pop", D.callee_pop_read), blind_walk), "G_pop_more_than_ret"),
        ("P: the same, a nested callee's pop in a callee's stack checks",
         both(patch(D, "callee_pop", D.callee_pop_read), blind_walk), "K_nested_chkstk_frame"),
        ("P: stack_pop's `ret N` taken without its code shown (aligned frames)",
         both(patch(D, "stack_pop", D.stack_pop_read), blind_walk), "G_aligned_pop_more"),
        ("P: a tail-jump target's pop read, not shown", both(skip("pop-tail"), blind_walk), "G_tail_to_chkstk"),
        # (unit cs1) POP_INFERRED
        ("P: a pop inferred without the stack check", skip("ipop-check"), "P_inferred_join"),
        ("F3: the flags given to a callee not compared", patch(D.Exec, "call_flags", lambda self, t, inp, tail=False: ((), inp)),
         "F_callee_reads_cf_checked"),
        ("F3: a call through a pointer taken as reading no flags",
         patch(D, "flags_read_mask", lambda img, t, real=D.flags_read_mask: 0 if t is None else real(img, t)),
         "F_pointer_reads_cf"),
        ("F3: the flags a tail jump gives not compared", skip("fl-tail"), "F_tail_reads_cf"),
        ("F3: undefined flags given to a callee that may read them", skip("fl-undef"), "F_imul_given_to_reader"),
        ("F3: the flags a division left taken as the block's entry flags", div_flags_flin, "F_div_given_to_reader"),
        ("F3: the flags of `xor r, r` and `sub r, r` taken as different", skip("fl-zero"), "F0_zero_given_control"),
        ("F3: the flags of `xor r, r` and `sub r, r` at a ret", skip("fl-zero"), "F0_ret_zero_control"),
        ("F3: the flags at a ret not compared", skip("fl-ret"), "F_ret_flags"),
        ("F3: the flags a callee may keep taken as its own", skip("fl-kept"), "F_call_keeps_flags"),
        ("F3: the flags a callee may keep, read after the call", skip("fl-kept"), "F_call_flags_read"),
        # (unit fx4) FLAGS_LEFT
        ("FL: the flags a callee left read whatever the callee", patch(D, "flags_left", lambda n, mask=0: False),
         "F_left_flags_read"),
        ("FL: no block-exit check of the flags a callee left", patch(D.Func, "flags_live_mask",
         lambda self, ends=True: real_flm(self, True) if ends else [0] * len(self.blocks)), "F_left_flags_block"),
        ("F3: the flags after a call unknown (no call result)", patch(D.Exec, "call_result_flags", lambda self, t, node: None),
         "F0_call_result_control"),
        ("F3: liveness: a ret uses no flags", patch(D.Func, "flags_end_use", lambda self, b: 0), "F_ret_flags_block"),
        ("F3: liveness: a call uses no flags", skip("fl-live"), "F_callee_reads_cf_block"),
        ("U: the flags a logical operation or a multiplication leaves undefined", patch(D, "FL_UNDEF", {}), "U_imul_zf"),
        ("U: a shift's OF past a count of 1", patch(D, "shift_undef", lambda name, w, n: 0), "U_shl2_of"),
        ("U: a shift's CF at or past the width", patch(D, "shift_undef", lambda name, w, n: real_undef(name, w, n)
                                                        & ~D.FL_C), "U_shl8_cf"),
        ("U: the flags at a block's exit, by what the successor reads", patch(D.Func, "flags_live_mask",
                                                                               lambda self, ends=True: [0] * len(self.blocks)),
         "U_imul_zf_block"),
        ("DE: a division that may fault is no effect", patch(D, "div_safe", lambda kind, hi, lo, d: True), "DE_dead_idiv"),
        ("DE: every division an effect (precision)", patch(D, "div_safe", lambda kind, hi, lo, d: False),
         "DE0_const_divisor_control"),
        ("D: Func.depths as before (no restore followed)", patch(D.Func, "depths", old_depths), "D_lea_esp_depth"),
        ("D: Func.depths as before, the restore from ebp", patch(D.Func, "depths", old_depths), "D_lea_esp_ebp_depth"),
        ("G: gebp not reset by a second guessed call", gebp_kept_at_guess, "G0_two_guesses_caught"),
        ("G: gebp not cleared by a write of ebp", gebp_kept_at_ebp_write, "G0_ebp_rewritten_caught"),
        ("DE: idiv by -1 safe", div_safe_also(lambda k, hi, lo, d: k == "s" and C(d) and S(d) == -1
                                              and hi == D.mk("cdq", (), (lo,))), "DE0_intmin_neg1_caught"),
        ("DE: div with edx equal to the divisor safe", div_safe_also(lambda k, hi, lo, d: k == "u" and C(d) and V(d)
                                                                     and C(hi) and V(hi) <= V(d)),
         "DE0_hi_eq_divisor_caught"),
        ("DE: idiv by a constant safe whatever edx", div_safe_also(lambda k, hi, lo, d: k == "s" and C(d)
                                                                   and S(d) not in (0, -1)), "DE0_no_cdq_caught"),
        # (unit int1) CALLEE_SAVED: the callee-saved registers and ecx after a call, from the callee's code
        ("C: every callee taken to keep ebx, esi, edi and ebp", patch(D, "saved_kept", lambda image, t: frozenset(D.CS_REGS)),
         "CS_callee_sets_ebx"),
        ("C: the same, ebp (__SEH_prolog's)", patch(D, "saved_kept", lambda image, t: frozenset(D.CS_REGS)),
         "G_callee_sets_ebp"),
        ("C: the same, a callee's own callee", patch(D, "saved_kept", lambda image, t: frozenset(D.CS_REGS)),
         "CS_nested_sets_ebx"),
        ("C: the same, a tail-called target", patch(D, "saved_kept", lambda image, t: frozenset(D.CS_REGS)),
         "CS_tail_sets_ebx"),
        ("C: the same, a saved slot overwritten before the pop", patch(D, "saved_kept",
                                                                       lambda image, t: frozenset(D.CS_REGS)),
         "CS_frame_restore_lost"),
        ("C: a result register's values at the ret not named (ecx)", patch(D, "_RETDEPS", NoDeps()), "CS_ecx_kept"),
        ("C: the same, two callee-saved registers swapped", patch(D, "_RETDEPS", NoDeps()), "CS_swap_deps"),
        ("C: a callee-saved register a callee keeps taken as its result (precision)",
         patch(D, "saved_kept", lambda image, t: frozenset()), "CS0_saved_control"),
        ("DE: idiv with any cdq node in edx safe", div_safe_also(lambda k, hi, lo, d: k == "s" and C(d)
                                                                 and S(d) not in (0, -1) and D.INFO[hi][0] == "cdq"),
         "DE0_cdq_stale_caught"),
        # (unit aud5b) pieces of unit fx3's changes that no case above pinned
        ("F3: a callee's flags at its ret not observed (observable_inputs)",
         src_patch(D, "observable_inputs", "if FLAGS_CALL[0] and res.flags is not None:", "if False:"),
         "F_callee_flags_from_ecx"),
        ("F3: liveness: a call that keeps flags taken as killing them",
         src_patch(D.Func, "flags_live_in", "if not flags_kept(self.image, t):", "if True:"), "F_call_keeps_flags_next"),
        ("F3: the undefined check's mask: a call that keeps flags taken as defining them",
         src_patch(D.Func, "flags_live_mask", "FL_ALL & ~flags_kept(self.image, self.target(ins))", "FL_ALL"),
         "U_imul_zf_through_call"),
        ("S2: callee_returns taking callees nested past the cap as returning",
         src_patch(D, "callee_returns", 'return f"callees nested deeper than {RET_DEPTH}"', "return None"), "R_deep_chain"),
    ]
    missed = 0
    for what, apply, case in muts:
        assert not run_case(case)[0], f"{case} fails with every check in place"
        undo = apply()
        try:
            why, _ = run_case(case)
        finally:
            undo()
        print(f"{'caught' if why else 'MISSED'}  {what}: {case}" + (f" ({'; '.join(why)})" if why else ""))
        missed += not why
    print(f"{len(muts) - missed}/{len(muts)} mutants caught")
    return 1 if missed else 0


def main():
    args = sys.argv[1:]
    for opt, sw in (("--no-flags-call", "FLAGS_CALL"), ("--no-guess-returns", "GUESS_RETURNS"),
                    ("--no-call-ecx", "CALL_ECX"), ("--no-callee-saved", "CALLEE_SAVED")):
        if opt in args:
            args.remove(opt)
            getattr(D, sw)[0] = False
            if sw == "FLAGS_CALL":
                D.FLAGS_RET[0] = False
    if "--callee-saved" in args:  # (dfequiv's default since 2026-12-30: kept for older command lines)
        args.remove("--callee-saved")
        D.CALLEE_SAVED[0] = True
    if "--mutants" in args:
        return mutants()
    names = args or list(CASES) + list(CALLEE_CASES) + list(RET_CASES) + list(POP_CASES)
    xfail = xfail_now()
    print(", ".join(f"{sw} {'on' if getattr(D, sw, [False])[0] else 'off'}"
                    for sw in ("FLAGS_CALL", "FLAGS_RET", "GUESS_RETURNS", "POP_SHOWN", "CALL_ECX", "CALLEE_SAVED")))
    failed = xfailed = assumed = 0
    for name in names:
        if name in CALLEE_CASES or name in RET_CASES or name in POP_CASES:
            why = run_case(name)[0]
            if name in XFAIL:  # (unit aud5b: expected failures in these tables too)
                print(f"{'XPASS' if not why else 'XFAIL'} {name}" + (": " + "; ".join(why) if why else ""))
                xfailed += bool(why)
                continue
            print(f"{'ok  ' if not why else 'FAIL'} {name}" + (": " + "; ".join(why) if why else ""))
            failed += bool(why)
            continue
        why, c = check(name)
        what = (f"differ at esp0 {c[0]:#x}: {tuple(hex(x) for x in c[1])} / {tuple(hex(x) for x in c[2])}"
                if c else "agree concretely")
        if name in ASSUMES and name not in xfail:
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
    print(f"{len(names) - failed - xfailed - assumed}/{len(names) - assumed} passed"
          + (f", {xfailed} expected failures (XFAIL)" if xfailed else "")
          + (f"; {assumed} case{'s' if assumed > 1 else ''} showing an assumption (ASSUMES, not counted)" if assumed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
