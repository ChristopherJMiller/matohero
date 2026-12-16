#!/usr/bin/env python3
"""dfequiv: REPORT-ONLY prototype proving that a non-exact function computes the same thing
as the original when the only differences are instruction scheduling, register renaming and
stack-slot renaming. It changes nothing that counts (tools/offsetmatch.py and
tools/progress.py are untouched and do not import this); a reviewer audits it first.

  tools/dfequiv.py 0xADDR [0xADDR ...]     one verdict per original address (PROVEN / UNPROVEN: why)
  tools/dfequiv.py --scan [--list TSV]     every function of the audit list (addr column of TSV,
                                           default: the 2026-11-30 audit's reorder_only.tsv)
  tools/dfequiv.py --exact N               the first N functions the report scores 100%
                                           (positive control: each must be PROVEN)
  tools/dfequiv.py --exact-aligned         positive control on every 100% function with an
                                           aligned frame (`and esp`)
  tools/dfequiv.py --selftest N            mutation tests on N exact functions
  tools/dfequiv.py --selftest-aligned N    mutation tests on N exact aligned-frame functions
  tools/dfequiv.py --selftest-splice N     inserted-instruction mutants (esp moved around a call)
  tools/dfequiv.py --selftest-commuted     the commuted x87 operand rule (residue_same): synthetic cases, property test
  tools/dfequiv.py --selftest-lincross     LIN_CROSS: synthetic sums and mutants of the five functions it proves
  tools/dfequiv.py --selftest-dforder      r3-dforder: the probe leaves no trace, synthetic cases, mutants, forced id collisions
  tools/dfequiv.py --selftest-new N        mutants for the 2026-12-04 constructs (see below)
  tools/dfequiv.py --selftest-preesc N     the pre-escape alias rule: synthetic pairs, mutants of real functions (see below)
  tools/dfequiv.py --selftest-bisim N      layout mutants for the product-graph proof (see below)
  options: --no-preesc (the alias rule before 2026-12-15), --id-orders N (try N id orders, see "Verdicts independent of the check order"), -v (print the bijections of every proven function), --same-code (tag proven
  functions with same_code, same_code_paired and same_code_layout), --per/--seed (selftests), --no-bisim (the
  index pairing only), --bisim-only (the product graph only)

Honesty over coverage: any construct not modelled (an instruction, an unrecognised jump table, a segment
override, a stack realignment, a tail jump, ...) makes the answer UNPROVEN, never PROVEN.

What is proved (a simulation proof over the control-flow graph)
------------------------------------------------------------------
Both functions are decoded linearly (capstone, as offsetmatch does) and cut into basic blocks.
The CFG must have the same shape (or the same shape once unrolled along the product graph, see
"Product graph" below): the same number of blocks, block i of the original paired
with block i of ours, the same terminator kind and the same successor block indices (a
conditional's taken/fall-through are not exchanged; a table jump's targets entry by entry). Every block must be reachable.

Each block is executed symbolically on both sides from the same entry symbols. Values are
hash-consed expression nodes (one shared table, so structural equality is id equality):
  * integer add/sub/neg/lea/shl-by-constant/imul-by-constant are kept in a linear normal form
    (sum of coefficient*term + constant, mod 2^32), which is exact for wrapping arithmetic; and/or/xor/mul
    sort their operands (commutative); nothing else is re-associated.
  * x87: a stack of expressions; fadd/fmul sort their operands (exact in IEEE); fsub, fdiv,
    their reversed forms, fchs, fabs, fcom*, fnstsw are plain nodes. NO float re-association.
    A float load/store carries its width, a store rounds through an `fst` node.
  * flags: the last flag-setting operation (cmp/test/alu) is a node; a conditional branch is
    (condition, flag node). cmp a,b + jl and cmp b,a + jg are the same branch.
  * memory: loads are `ld(width, address, version)`, where the version is the set of earlier
    stores in the block that MAY alias the address (back to the last call or rep-string
    instruction, a barrier that aliases everything), or the block-entry memory. Stores, calls
    and rep-strings are the block's EFFECTS. Two effects keep their relative order when they
    may conflict (store/store aliasing, or either is a call/rep); effects that provably do not
    alias (same base with disjoint offsets, or a local stack cell against a non-address-taken
    pointer, or two absolute addresses with disjoint ranges) may be exchanged. Effects are
    compared in a canonical topological order of that dependence graph, so a store/call order
    difference that is not provably independent is UNPROVEN.
  * calls: effect with target, the seven registers and the x87 stack (masked by what the callee
    observes, see the audit fixes), and the callee's `ret N` (offsetmatch.callee_pop)
    for the stack adjustment; eax/ecx/edx afterwards are fresh values; ebx/esi/edi/ebp survive.
    Arguments are stores (push) and so effects too.
Register renaming: at every block entry both sides start from the same symbols; at a block exit
every register LIVE into a successor (liveness on the original, capstone's regs_access) must
hold, on our side, a value equal to the original's. The first predecessor processed fixes a
bijection (orig reg -> our reg) for that successor, later predecessors must satisfy it. Our
registers that the original does not carry get a unique junk symbol, so if our code reads one the
proof fails. At `ret`: eax, edx, ebx, esi, edi, ebp (identity), the x87 stack and the stack
depth must agree. Slot renaming: stack cells ([esp+n] below the entry esp, incl. pushed
arguments) are renamed by one function-wide offset bijection, LEARNED from the first mismatching
cell pair and then checked as a whole (injective, same set of cells, no partially overlapping
cells, no indexed or address-taken frame accesses when the map is not the identity; incoming
arguments and the return address cell never move). Globals: a differing address-like constant
pair is accepted when offsetmatch.FoldedCallees.field_ok accepts it (the same annotated-global
offset equality the counting proofs use); a direct call target pair when same_target/equal.

Proof discipline and assumptions (read these when auditing)
-------------------------------------------------------------
  * Two passes: the first learns the slot map (sigma) and the constant pairs (gamma) from the first
    mismatching pair of leaves; the second re-runs the entire proof with both frozen, so a pair learned
    late must also hold for everything compared earlier (a mutation test found that hole).
  * Flags are carried across a block boundary only when the successor reads them before writing
    them (liveness); the two exits' flag nodes must then be equal. Branch conditions are compared as
    (cc, flag node), allowing the operand swap of a cmp.
  * Calls read ecx/edx/eax only as far as BOTH callees read them (liveness at the callee's entry on its
    own decoded code, a call inside it reading all three unless its own callee is known); an indirect
    call is assumed to read ecx only (assumption: no __fastcall edx through a pointer). A callee whose `ret N`
    can't be found is assumed cdecl (0); the check at `ret` (esp equals the entry esp on both sides) catches a
    wrong guess.
  * Incoming-argument cells ([esp+4..] at entry) are not touched by calls and need no ordering against
    them, PROVIDED no pointer into the frame reaches them (no lea of the frame at an offset >= 0, no
    esp/ebp-frame tricks); this assumes the caller never leaks the address of its outgoing arguments.
    Locals (negative offsets) are not aliased by pointers unless a lea of the frame exists anywhere in either
    function. Stack cells in a 64-byte window above esp at any call (the callee's argument area) never move
    (exactly the argument size where it is known, see "Call argument windows").
  * Float constants loaded from .rdata (fld/fadd/... mem) compare by VALUE (immutable pool). Integer
    constants/addresses: offsetmatch's FoldedCallees.field_ok (same offset from the same annotated global,
    R2/R3 tables), but stricter: an anchor at a negative or past-the-end offset (the tagged cases of
    `offsetmatch.py --explain`) is refused (a mutation test showed such an anchor accepting a shifted
    address). Added rules NOT in offsetmatch, reported in the summary: S = two string literals in
    .rdata with equal text (counted as "string literals by content"); function pointers in .text
    equal when same_target/equal accept them.
  * An effect is a store, a call (with its register arguments as a separate `callargs` effect), a tail
    jump, or a rep string instruction. Effects stay in order when they may conflict; a block's effect multiset
    and its dependence order must agree after the learned renaming.

Audit fixes (2026-11-30, mutation tests in --selftest): the x87 stack at a call is part of the
compared call arguments (the CRT's __ftol2/_CIsqrt/... take st0); every call pushes a phantom
return value so an unpopped one (`call f` against `call f ; fstp st(0)`) is a visible difference;
the untouched-entry strip of the x87 stack accounts for net pops (`fstp st(1)` was proven equal
to `fstp st(0)`); the registers compared at a call are those the ORIGINAL's callee may read (our
callee's code is not consulted, so a wrong callee of ours cannot hide a wrong argument); a
callee's liveness is retried on its bounded reachable code when Ghidra's extent cuts a branch;
inc/dec keep CF in the flags liveness; `push esp` is an escape. Register arguments: MSVC gives
internal-linkage functions custom conventions (NuGCutCamsSysFixPtrs takes ecx, edx, edi, ebx; a
mutant moving the ebx argument into edx stayed proven), so a call compares all of ecx, edx, eax,
ebx, esi, edi, ebp, masked by the registers the original's callee may OBSERVE: a single-sided
symbolic run of the callee (observable_inputs) in which a value reaching a store, a call, a
branch, a rep string or eax/edx/x87 at ret is observed, with frame cells tracked along the CFG so
a prologue `push ebx` restored by `pop ebx` is not an observation but `push ebx` into a callee's
argument area is. Assumptions kept: callee-saved registers survive a call (no clobbering custom
convention), a call through a pointer reads ecx at most (no __fastcall pointers; the source's
only __fastcall uses are casts on direct calls).

Aligned frames (MSVC 7.1 `and esp`, 2026-12-03)
----------------------------------------------------
Shape recognised: exactly one `and esp, -8/-16/-32/-64` on each side, in the entry block, the
same mask on both sides, executed when esp is the entry esp minus a known depth d and ebp
holds that very esp (`push ebp ; mov ebp, esp ; [loads through ebp] ; and esp, -N`). Anything
else (a second `and`, another mask, a mask differing between the sides, ebp not the frame
pointer at the `and`) is UNPROVEN.
  * The `and` yields the symbol A = algn(mask, d) = (esp0 - d) & mask: a deterministic function
    of the entry esp, so one symbol for both sides. Two frame bases follow: locals are `A + c`
    (through esp), arguments and the saved ebp are `esp0 + c` (through ebp = esp0 - d, which is
    carried from block to block as that expression when BOTH sides leave a block with it; an
    ebp re-used as a general register is an ordinary register, and `mov esp, ebp` through it
    fails the check at `ret`). `mov esp, ebp` restores the entry frame by plain evaluation;
    `ret` still requires esp == entry esp on both sides.
  * Disjointness is proved, not assumed: A <= esp0 - d. Exec.note_frame admits a plain A cell
    only when it ends at or below A (c + w <= 0), and an entry-region cell only at or above
    esp0 - d while the aligned frame lives (at or above esp otherwise), so a plain A cell and a
    plain entry cell never overlap (may_alias). A cell addressed through esp must not lie below
    esp. A plain A cell is refused after `mov esp, ebp`.
  * Escape is value-flow, per region (Prover.frame_scan / Exec.leak): a register holding a
    frame address read as an operand VALUE, or an lea of one, is a leak of its region ("local"
    for A, "args" for esp0); `mov ebp, esp`, `mov esp, ebp`, `add/sub/and esp, imm` and memory
    operand bases are not. Any leak: pointers may alias the locals and the slot map must be the
    identity (audit 2's rule). Only an "args" leak (`lea r, [ebp+n]`, ebp as an operand, e.g.
    the security cookie's `xor eax, ebp`) lets pointers and callees reach the incoming
    arguments. ASSUMED: a pointer into the A region (an address-taken local) is not used to
    reach the entry region (object bounds; the same assumption as the plain frames' `lea` with
    a negative offset), and a callee does not use the caller's ebp (passed along as a
    callee-saved register) as a pointer.
  * Slot renaming acts on plain A cells only (Prover.renamable); entry-region cells never
    move. The rules are the plain frames': one bijection, learned then verified frozen; no
    non-identity map under an escape; no indexed frame access; the same cell set and widths;
    the argument window of every call pinned (and every call's esp must be a plain A address).
  * Stack depth. `mov esp, ebp` hides a wrong depth from the check at `ret`, so no stack effect
    is guessed in an aligned frame. A direct callee's `ret N` comes from stack_pop (every
    direct branch followed; ASSUMED: the rets behind a jump table pop the same as the ones
    seen). A call through a pointer, or a callee without a readable `ret N` (__alloca_probe),
    pops the symbol upop(block, call number), shared by both sides because the two calls are
    compared as effects (same target and observed arguments, hence the same callee and stack
    effect). The proof then holds for every value of the symbol: cells `A + c + upop` are exact
    against cells of the same form and may-alias against every other frame cell. frame_scan
    solves a symbol only where the ORIGINAL's joins force it (ASSUMED: the original's esp is
    path-independent at every join, as compiler output addressing locals through esp must be);
    our side is run with the original's solution and its joins are checked, not assumed.
  * A callee with an aligned frame is not analysed (all its registers count as observed).

Audit of the aligned frames (2026-12-03, splice mutants: instructions inserted/removed on our
side, the function re-linked). Fixes, for plain frames too where noted:
  * esp at a call (Prover.check_calls; plain frames too). esp is not an effect and is not
    compared between the sides at block edges, so `push a ; sub esp, 4 ; call f ; add esp, 4`
    (the callee reads its stack arguments 4 bytes off) and `add esp, 4 ; call f ; sub esp, 4`
    (the callee's return address lands on the lowest live local) stored the same cells and
    stayed PROVEN (381 of 388 mutants on aligned frames, 336 of 341 on plain ones). Now, per
    call pair: the cells in the callee's argument window sit at the same distance from esp on
    both sides, and no cell of ours lies below our esp unless the original's does; any
    difference is refused while a frame address escapes (objects reached through pointers
    have no cells) or when esp is above the entry esp. A whole frame moved consistently
    (`sub esp` altered, no stack arguments) is still accepted. --selftest-splice re-runs
    these mutants.
  * `mov ebp, esp` is the frame pointer (no leak) only in the prologue, while esp is the plain
    entry frame; inside the aligned frame it is UNPROVEN (it put an aligned-region address in
    ebp, which every callee receives and which crosses blocks as an opaque symbol).
  * A callee that was analysed and READS ebp gets the frame pointer as a value: a leak of its
    region. (Unanalysed callees: ebp is assumed callee-saved, as before.)
  * stack_pop: `leave` (its test was dead), `mov esp, ebp` or `lea esp, [ebp+n]` in a callee
    that never set ebp from esp (__SEH_epilog restores its caller's frame) and `pop esp` give
    "unknown", not the `ret N`.

SSE 16-byte moves (2026-12-04)
----------------------------------
Modelled: movaps and movups between an xmm register and a 16-byte memory operand (both
directions) and between two xmm registers. Every other SSE instruction is unmodelled.
  * An xmm register is four 32-bit cells. A load is four `ld(4, a + 4k, version)`, all taken
    before anything is written; a store is four `st(4, a + 4k, v)` effects. So the memory model
    is the one of the 4-byte accesses: each cell aliases, orders and renames on its own, and a
    16-byte copy is equal to four 4-byte integer copies of the same cells.
  * xmm registers are NOT renamed. (Until 2026-12-05 they carried nothing across a block or a call and
    a read needed a write in the block; see the 2026-12-05 section: unwritten registers are now symbols.) The registers written since
    the last call, by name, with their values, are an argument of every call (a kid of
    `callargs`, never masked) and must be equal at every block exit. By induction the two
    sides' xmm state is the same at every call and block boundary, so no assumption about
    callees reading or returning xmm registers is made. In a callee's analysis
    (observable_inputs) what a block leaves in xmm registers is observed.
  * Alignment. movaps faults unless its address is a multiple of 16; movups never does. Nothing
    is recorded when the address is certainly aligned: a constant multiple of 16, or
    algn(mask, d) + c with the mask -16 or stronger and c a multiple of 16 (a misaligned
    constant address is UNPROVEN). Otherwise the requirement is a fact al16(c mod 16, a - c);
    the residue is a parameter, so neither the slot map nor a paired global rewrites it (two
    stack cells or two paired globals must be congruent mod 16 as they are). The two sides'
    fact SETS must be equal per block (Prover.cmp_al16): one side faults in the block exactly
    when the other does. This is strict in both directions (our movups for the original's
    movaps is UNPROVEN too). As for any faulting load, the effects a block performs before
    the fault are not ordered against it.
  * Coverage then: none. Every movaps of the game (170, in 56 functions) is VuVec::Magnitude
    inlined: `movaps xmm0, [v] ; mulps xmm0, xmm0 ; movaps xmm1, xmm0 ; shufps ; addss ;
    movhlps ; addss ; sqrtss ; movss [m], xmm0`, so those functions now stop at the mulps.
    --selftest-new therefore tests the moves on synthetic code (a copy inserted on both sides).

Jump tables (2026-12-04)
----------------------------
MSVC's switch: `cmp x, N-1 ; ja default ; jmp [x*4 + T]`, and the two-level form
`... ; movzx r, byte ptr [x + B] ; jmp [r*4 + T]` (also `xor r, r ; mov rl, [x + B]`).
  * The CFG. Func.find_table (only for the two functions under proof; a callee with an indirect
    jump stays unanalysed, all its registers observed) GUESSES the tables from the instructions
    falling through to the jump: T from the jump, N from the nearest `ja` and the `cmp` before
    it, B from a byte load between the `ja` and the jump. It reads the N targets from the image
    (T[i], or T[B[i]]); T and B must lie in .text/.rdata (never written), every target inside
    the function. The block is a `jtab` block; its successors are the distinct target blocks in
    index order, so the usual shape check (same kinds, same successor lists) covers it.
  * The guess is then PROVED on the symbolic values, each side on its own (Prover.jt_side):
    the jump's operand is 4*idx + T; idx is the entry value i of a register (direct), or the
    zero-extended byte jtbyte(B's N bytes, i) (two-level; Exec.load gives a byte read at
    i + B that node, a function of i by the table's CONTENT, and the block must read B with
    no other index); the block has ONE predecessor P, ending in `ja`, falling through into
    it, whose flags are a 32-bit cmp(x, K) with K constant and x the value the register holds
    at P's exit; N = K + 1 is the bound the tables were decoded with. Hence i < N.
  * The two sides (Prover.jumptable): P's branch conditions were proved equal by Prover.branch
    ((`a`, cmp(x, K)) on both sides, operands not exchanged), so the two indices are the same
    value; the bounds must be equal, and for every i < N the two targets must be the same
    block number (the composition T[B[i]] in the two-level form, so tables encoded
    differently but leading to the same blocks are equal; a table byte that stays live in a
    register still needs the same byte values). The successors' entry states: exit_to.
  * Not recognised (UNPROVEN): an index re-loaded from memory after the guard (`cmp [ebp-4],
    N ; ja ; mov r, [ebp-4] ; jmp`), a guard other than `ja` after a compare with a constant,
    a table jump with several predecessors, tail jumps through a pointer (`jmp [r + n]`,
    `jmp [import]`), a callee containing a table jump (not analysed; and stack_pop still
    ASSUMES the rets behind its table pop the same).

Call argument windows (2026-12-04)
--------------------------------------
A call's argument window is the stack area its callee may read: [esp, esp + n) at the call.
It is used twice: in a callee's analysis (observable_inputs), a register the callee pushes
INTO the window of one of its own calls is observed; in the proof, cells in the window are
pinned (check_frame, check_calls). The rule was n = the callee's `ret N` if N > 0, else at
least 64 bytes (a safety margin for an unknown argument size). 64 bytes above a cdecl call
usually cover the caller's saved registers, so nearly every function calling a cdecl function
"observed" ebx/esi/edi/ebp, and its callers had to pass identical values in them.
  * known_args(f, call): the window's size when two sources agree. `ret N`, N > 0: N (unless
    the callee's own accesses reach beyond it). Plain `ret`: the caller's cleanup, i.e. the
    first esp-writing instruction after the call in its block being `add esp, N` (else 0),
    AND the callee's exact extent (args_exact) being known and within N. args_exact reads the
    callee's code: no frame address at all, esp moved only by push/pop/call/ret/add/sub imm,
    a consistent stack depth that is 0 at every ret, tail jumps only to exact direct targets.
    A deferred cleanup, a `pop ecx` cleanup, a variadic or unreadable callee, a call through
    a pointer: not known, 64 bytes as before.
  * observable_inputs uses the known size only when no frame address of the analysed function
    escapes (with one, a callee could reach the cells above its arguments through it; the
    64-byte rule and the prologue exemption stay as they were). Single-sided, on the
    original's callee, as the whole analysis is.
  * check_frame / check_calls use it only when it is known on BOTH sides, call by call, with
    the same value, and no frame address escapes in either function (a slot map is refused
    under an escape anyway).
  * ASSUMED, as for the `ret N` window before: a callee does not read above its own
    arguments into its caller's frame (and neither do the callee's callees).
  * Effect on the 85% list: three functions get past their callargs difference
    (FileLoadSingleEffectType, DynoScene::OldSphereCast, cbPtlGSortMenu) and stop at
    another one; none becomes PROVEN. The other callargs differences there are not window
    effects: ecx/edx/eax compared because the callee may return them (edx at ret) or read
    them, callees that cannot be analysed (aligned frames, _ftol2, SSE), cleanups deferred
    past the next push.
  * rep stos. With fewer registers live, esi is now often dead before a `rep stosd`; the rep
    node carried esi for every string instruction (and replaced it afterwards), so the two
    sides' junk symbols made equal code UNPROVEN (the exact Profile::NewGame lost its
    proof). rep stos now neither reads nor writes esi, as the instruction does.

Product graph: tail merging and block layout (2026-12-04)
------------------------------------------------------------
The proof above pairs block i with block i, so any difference in how the compiler merged
identical tails (cross-jumping), duplicated one, ordered the blocks or chose a branch's sense
failed on the CFG shape. When the index-paired proof fails (for any reason), prove_pair tries
a second, independent proof on the product graph (unfold); a function is PROVEN when either
succeeds. --no-bisim gives the former behaviour.
  * States are pairs (original block, our block), from the two entries. Each side's code for
    a state is its block and the blocks behind unconditional jumps and fall-throughs, up to
    the next EVENT (a conditional branch, a table jump, a ret, a tail jump). `jmp` and
    fall-through are not events, so the two sides may be cut into blocks differently (one
    jumps into a merged tail where the other falls into its copy); nothing is split inside
    a block. The events must be of the same kind; the successors are paired taken/taken and
    fall/fall, table targets index by index. A block may be in several states.
  * No new proof rule. unfold returns each function UNROLLED along the states (state n is
    block n of both; the same instructions; successors by state number): the function with
    tails duplicated and blocks laid out again, which computes what the function computes
    (the argument is in unfold's docstring). The two unrolled functions have the same shape
    and go through Prover unchanged: entry symbols, register map, slot map, flags, x87,
    frames, calls, jump tables, two passes with the maps frozen. So every state reached is
    proved, with its own register map; a state reached again (a join or a loop) must
    satisfy the map, flags, x87 stack and esp fixed by its first predecessor (exit_to), with
    no generalisation; every path of either function is a path of its unrolled form.
  * Inverted branches. `jcc T ; F` against `jncc F ; T`: when the two condition codes are
    each other's negation (cc_inverted, a guess from the mnemonics, also through the cmp
    operand swap), our successors are paired the other way round and our unrolled branch
    carries the negated condition (the same function again). Prover.branch then proves the
    two conditions equal as always, so a wrong guess is UNPROVEN.
  * Bounds: a loop made of unconditional jumps only, or more than 4 * (blocks of both) + 64
    states, is UNPROVEN.
  * Jump tables: Prover.jt_side's conditions are checked on the unrolled functions (the
    state of the table jump must have ONE predecessor state, its guard).
  * same_code_paired (at the end of this file) is same_code per state; report-only.
  * --selftest-bisim: equivalent layouts built from exact functions (a tail duplicated on
    either side, a block moved, a branch inverted) must be PROVEN; a mutated copy, a branch
    into the wrong copy or to another block, swapped targets, an effect dropped or doubled
    in a tail, a back-edge moved must be UNPROVEN. --selftest-splice and --selftest-new now
    also put their mutants through the product graph (prove_pair), as check() does for
    --selftest and --selftest-aligned.

Linear forms whose terms sort differently (2026-12-06, LIN_CROSS, --no-lin-cross)
----------------------------------------------------------------
The terms of a `lin` are sorted by node id, so a term of ours holding an unrenamed data address can
sit at another position than the original's. diff() now pairs the terms present on both sides and,
when exactly one term is left on each side (equal coefficients, equal constants), proposes that
pair to learn().
Audit: diff() only proposes; a proposal has an effect only through learn(). learn()'s data-pair
checks (field_ok, same_string, the vtable and table rules, same_target / equal for code pointers,
injectivity of gamma) do not depend on the expression that proposed the pair, so a pair is learned
exactly when it would have been learned if some other expression had proposed it. Slot pairs
(sigma) are validated afterwards by the frozen pass and the whole-map check (bijection on the
cells in use). The frozen pass alone would NOT exclude a consistent wrong renaming: `A - B`
against `B' - A'` is equal under A->B', B->A'. What excludes that is learn() refusing the wrong
pair (and diff() proposing, for two lin nodes, only a pair of terms with equal coefficients, with
all other terms already equal). The rule is exercised by --selftest-lincross: synthetic sums
(an EQUAL only with the rule, and mutants that must stay unequal in both modes) and mutants of
the five functions that became PROVEN through it.

Verdicts independent of the check order (2026-12-06, r3-dforder)
----------------------------------------------------------------
Found by the 2026-12-06 audit of LIN_CROSS: a verdict depended on which functions had been checked
before in the same process (0x596a30 was PROVEN in tools/progress.py's one-process scan and UNPROVEN
alone; 0x45e160 and 0x45e290 likewise before). Cause: node ids were a counter over the process-global
table, and everything that sorts by id (the operands of a commutative node, the terms of a lin, canon,
the order proposals are tried in) therefore depended on the history. Only PROPOSALS depend on ids:
equality of two expressions is canonical (a commutative node and a lin are built from sorted
operands, whichever order the operands came in), so which pair diff() proposes to learn(), and in
what order the unmatched effects are tried, decided whether a wrong slot or constant pair was
learned first (greedy, never undone), not whether a proof exists.
Changes (all in proposals; learn(), the frozen second pass and the whole-map checks are untouched):
  1. An id is a hash of the node's content (op, params, kids' ids) and the id order's salt, not a
     count (_node_id; ESP0 = 0, FSB = 1 as before). The same expressions have the same ids in any
     process whatever was checked before, so every id-driven choice is a function of the two
     functions alone. The callee-analysis caches (_INPUTS, _ARGBYTES, _STACKPOP, _ANALYSED) are
     kept per salt, because they are filled by symbolic runs on nodes.
  2. cmp_effects() tries the unmatched effects in PROGRAM order of each side (the position in
     the block's effect list), not in canon's id order: the first difference in the code is the
     first pair proposed. This made 0x458b20 and 0x523790 independent of the order.
  3. VER_CROSS (--no-ver-cross): a memory version is its base and the stores since, sorted by id, and
     diff() compared two versions position by position, so one unrenamed store of ours sat against
     an unrelated store of the original and a frame-slot pair that was not the difference was
     proposed (0x596a30, the /GS cookie store). diff() now pairs the stores the two sides do not
     share, smallest expression first (expr_size: a structural order), and proposes the first
     constant pair that learn() would accept. The same for a lin with several terms left on each
     side (the LIN_CROSS rule only handled one), and for a commutative node whose two operands
     both differ (the COMM_CROSS rule needs one operand equal crosswise). "Would accept" is
     Prover.learnable(): learn() itself run on a snapshot of the maps and put back (PROBE,
     --no-probe), so the checks are learn()'s own and the proposal is then made, and learned,
     through learn() as always. A proposal learn() would refuse can no longer end a unify() that
     another candidate would have finished, which is what made the verdict depend on the id order.
  4. check() tries the id orders in SALTS in turn (default [0]; --id-orders N tries 0..N-1): each is
     the whole proof with all its checks (the argument windows, the 64-byte windows and the
     constant-address rule, as before) and the first PROOF stands; the reason of the first order
     otherwise. A salt only permutes ids, hence only which pair is proposed first. A further order
     is tried only when the attempt chose among unequal expressions (ORDER_USED: unify() met a
     difference, or cmp_effects() had unmatched effects): a failure before that (shape, counts,
     sizes, unsupported constructs) is the same under any order. Measured 2026-12-06 over the 723
     partial functions: the verdicts under id orders 0, 1 and 2 are the same 110 PROVEN, one
     process or each function alone or in reverse order alike; so SALTS stays [0] and costs nothing
     extra (--id-orders N tries more, one more run per failing function that reached a proposal).
Soundness: a proof under any one id order is a complete proof, because the checks are not made by
the order. A proposal has an effect only through learn(), whose data-pair checks (field_ok,
same_string, the vtable and table rules, same_target / equal for code pointers, injectivity of
gamma, frame cells that are neither arguments nor already mapped) do not depend on which
expression proposed the pair; the frozen second pass re-runs every comparison with the learned maps
and requires equality, and the slot map and constant map are validated as a whole. So accepting the
first of several proofs is accepting a valid proof. Changes 2 and 3 only reorder or add proposals,
as COMM_CROSS and LIN_CROSS do: a wrong pair proposed is refused by learn() or leaves the second
pass unequal. learnable() leaves no trace (gamma, sigma and the string count are restored, the
memo cleared; eh_cache only holds pure answers about two stubs). Hash ids cannot merge two nodes
(a collision probes on to a free id).
Audit (2026-12-15, Fable; files in build/scratch/audit/): sound. diff() has two callers, unify()
and cmp_effects(), and both pass its answer to learn() only; diff() returns None only for a == b, so
no new branch can report two different expressions equal; learnable() answers False once frozen, so
the verification pass is the one before the change. Measured: the 723 partials give the same 110
PROVEN (75 same code, 6 more by layout) in progress.py's order, in reverse, each function on a
fresh table, and under salts 1, 2 and 0..2; the parent gives 108 in order and 107 in reverse.
0x530af0 (the same instructions, stores to locals and loads of globals scheduled differently) and
0x564c50 (two such exchanges, and `inc [m] ; lea eax, m` for `lea eax, m ; inc [eax]` with eax dead:
rightly not same code) were read against both disassemblies. Over 4152 mutants of our side of 14
functions whose proofs use the new proposals (addresses, displacements, immediates, registers,
non-commutative operands, stores dropped, duplicated and exchanged): 80 PROVEN, each one read and
equivalent (an alias encoding, a dead register or dead `add esp`, `cmp a, b ; je`, `fld st(0) ;
fmul st(1)`, exchanged independent instructions). With ids cut to 14 bits (collisions by the
thousand, probed on) 483 partials checked gave the verdicts of the 62-bit ids. Required and added:
--selftest-dforder (the probe is watched for traces and compared with learn(); synthetic versions,
commutative nodes and sums; mutants of 0x530af0, 0x564c50 and 0x596a30; the same under 16-bit ids
with the table checked injective).
Known limit (completeness, not soundness): "nothing lost" holds for the partials, the functions
that are counted through this tool. Over the functions already counted otherwise, 14 exact ones
are newly PROVEN and of the 406 effective ones 4 are gained and 6 lost: 0x410630, 0x411e90,
0x412db0, 0x415300 and 0x416180 store a sum of six byte loads of unrenamed globals (creation-order
ids happened to line the terms up; hash ids do not, and the probe stops at three terms: with the
bound at 8 the five are PROVEN again, measured but not adopted here), and 0x46da70, where the
program-order effect matching learns a frame-slot pair first.

Pointers that predate the frame's escape (2026-12-15, r6alias; --no-preesc switches it off)
-------------------------------------------------------------------------------------------
Before: as soon as ONE frame address escaped anywhere in either function (Prover.escape), every
non-frame pointer may alias every plain local cell (may_alias, `escape`), in every block. So in
MtxMul (0x423b20), whose only `lea` of the frame is the last call's argument, the loads through the
incoming matrix pointers got a memory version that depended on how many stores to the local result
matrix preceded them. Now: a non-frame address does not alias a plain local cell (a pure frame cell
below the entry esp, the same cells the no-escape rule frees) when every term of the address is
PRE-ESCAPE (Exec.alias, Exec.preq). The terms are atoms of the linear form; constants alone are not
(an absolute address keeps today's answer), nor are indexed frame cells, fs: or any other shape.
  * A value is pre-escape when it cannot be a frame address nor derived from one: a constant; an
    entry register or incoming-argument value the facts name (below); a load (`ld`, integer) or a call
    result (`cr`) made while NO frame address may have escaped on ANY path to that instruction; and
    pure arithmetic (PRE_OPS: linear forms, and/or/xor/shifts/mul/sx/zx/partial registers/cdq/div) of
    pre-escape values. Anything else (esp0/algn terms, x87 and flag derived values, setcc, rep results,
    sbb/adc, unknown ops, an `in` symbol the facts do not name, `dead`) is not.
  * "A frame address may have escaped": from the instruction that creates one on. Plain frames: the
    instructions of Func.esc_idx (find_escape's anyesc: a lea of esp/ebp, esp read as a value incl.
    `mov ebp, esp` and `push esp`, the /GS cookie's `xor r, esp`), the instruction itself counts as
    escaped. Aligned frames: the value-flow leaks of Prover.frame_scan (Exec.leak), at the instruction
    that reads the value. Either way the escape point is exactly what already decides Prover.escape.
  * Facts per block, ONE side at a time on its own CFG (a view of the product graph too), by a forward
    dataflow (preesc_solve): esc_in[b] is a MAY property (an OR over all predecessors), pre_in[b] a
    MUST one (an AND over all predecessors: the registers that hold a pre-escape value on every path),
    the entry block starting with nothing escaped and every register but esp (ebp too in aligned
    frames, where it is the frame pointer) pre-escape. The transfer function of a block is ONE
    symbolic run of it from fresh entry symbols (preesc_run): each exit register's requirement (the
    entry registers it needs, plus "noesc": no escape before the block). Other blocks start at the top
    and the iteration only moves down: the maximal fixed point is the meet over all paths, back edges
    included (a loop whose body escapes loses a pointer register reloaded after the escape in the
    body, and keeps a callee-saved one).
  * A load after an escape is not pre-escape even from a pre-escape address (memory may hold a frame
    pointer by then); a value loaded before the escape stays the value loaded (the register holds it);
    the same load again after the escape (the model hash-conses it to the same node) takes the node
    off the pre-escape list for the rest of the block (Exec.load), so a reload is never pre-escape.
    A call result is pre-escape when no escape may have happened before the call; eax/ecx/edx after
    it are new nodes, ebx/esi/edi/ebp keep their node (and so their status: the existing
    callee-saved assumption).
  * Each side uses its OWN facts for its own memory versions; if one side has no facts (the guard
    below) it keeps today's answer, and a verdict that rests on the two sides judging a pair of
    accesses differently simply fails to compare equal (versions differ). Nothing else moves: the
    effect order (conflict, canon), the slot map, call windows, check_calls and every `escape` test
    still use the combined flag; the two passes, the frozen maps, id orders and check order are
    untouched (the facts are a function of the code alone, no node ids are sorted or compared).
  * ASSUMED, as for a function with no escape at all (which this rule extends instead of adding to):
    nobody holds a pointer into a frame that does not exist yet, i.e. no stale pointer to a dead
    activation, no callee that hands back an address of the caller's frame without being given one.
    "esp read as a value" includes its 16-bit sub-register (find_escape: `push sp`, `mov [m], sp`,
    `movzx r, sp`, ... are escapes; the 2026-12-15 audit found them laundering a frame address through
    memory). Two routes are covered ONLY by this assumption: a callee returning the address of its own
    argument cell (or leaving a frame address in that cell), and a function meeting its own stale
    `&local` pointer from an earlier activation.
    Not modelled, so the rule is OFF for the function (preesc_guard): an fs: operand (SEH frames
    escape from the prologue on), an EH handler stub as an immediate, a memory operand on ebp when
    nothing in the function writes ebp (a callee such as __EH_prolog may have set it to a frame
    pointer), an unknown stack depth, an analysis run that raises Unsupported.
  * Tests: --selftest-preesc (synthetic pairs with and without the rule; mutants of real functions
    that move a store across a pointer load, classified independently of the analysis; an escape at the
    entry of both sides; synthetic pairs inserted into real hosts, aligned frames included).

Incoming-argument cells: the 2026-12-04 rules and their audit
----------------------------------------------------------------
Rules (each with a switch): the /GS cookie idiom is no escape of the argument cells
(Func.cookie_xors, --no-cookie); blocks not reachable from an instruction taking an argument's
address have no pointer to the arguments (Func.pre_args, --no-pre-args); a store through a
non-frame address is not to an argument cell no pointer reaches (ARG_STORES, --no-arg-stores).
Audit (synthetic pairs that differ and were PROVEN; now in --selftest-cookie):
  * pre_args on the product graph: a view copied the function's set, which holds the
    FUNCTION's block numbers, and a state whose chain starts in a pre block and runs on (by
    `jmp` or fall-through) into the block taking &argument counted as pre: an argument read
    moved across the call that received &argument was PROVEN. A state is pre only when every
    block of its chain is (unfold).
  * the cookie value still readable: after `mov al, 0` (taken as the write that kills eax),
    after a call whose callee never touches r (entry_fate "kept"; the search for r's death
    ended at the call), and from the cookie cell by `pop` ([esp] is no operand). r must now be
    overwritten byte by byte by plain writes, or whole by a callee on every path, before
    any read; a `pop` at the cell's depth, any other pop form and `leave` refuse the idiom.
ASSUMED, as before these rules and now relied on by them too: object bounds (a pointer to a
local, or an indexed [esp+r*k+c] access, reaches neither the cookie cell nor an incoming
argument: two synthetic pairs that break this are PROVEN, with these rules and, with a call
in place of the store, without them); the caller leaks no address of its outgoing arguments
(so `*p = x` through an argument's VALUE is not a store to an argument cell).

SSE single-precision float code and fs: operands (2026-12-05, corrected after the audit)
------------------------------------------------------------------------------------------------
Modelled (Exec.sse; each xmm register is four 32-bit lanes, as the 16-byte moves above):
  * packed and scalar add, mul, sub, div, min, max, sqrt, rcp, rsqrt (ps/ss), cmpXXps/ss
    (eq lt le unord neq nlt nle ord), xorps/andps/orps/andnps (and pxor/pand/por/pandn on xmm),
    shufps (exact lane selection from the immediate), movhlps, movlhps, unpcklps, unpckhps, movss
    (a load zeroes lanes 1-3; a register copy and the ops above on a scalar keep lanes 1-3), cvtsi2ss,
    cvtss2si, cvttss2si, comiss/ucomiss (a flag node). Doubles, integer lanes, movd/movq, cvt*sd,
    movmskps, pshufd, ...: UNPROVEN.
  * Per lane, single precision: a lane op is a node of its own (sadd, smul, ssub, sdiv, smin, smax,
    ssqrt, srcp, srsqrt, scmp, andn, scvtsi, ...). An SSE result and an x87 result are never equal
    nodes (x87 stores go through `fst`, loads are `fld`), so single-precision SSE against extended
    x87 code is UNPROVEN, as are an x87 constant and an SSE constant.
  * NO SSE operation is commutative. With two NaN operands an SSE add/mul returns the FIRST
    (destination) operand's NaN, unlike x87, so `addss a, b` and `addss b, a` differ in which NaN
    (payload) comes out; the operands stay in order (sadd/smul are not in COMM). xorps/andps/orps
    are bit operations (bitop: exact and commutative; xorps r, r is zero). Nothing is re-associated.
  * Memory: a 16-byte memory operand is four 4-byte loads (alignment facts as for movaps: every
    packed memory operand of the legacy SSE encoding faults unless 16-aligned), a scalar one a
    4-byte load. A load from a constant address of .rdata (the compiler's constant pool) is the
    node sconstmem(width, bytes): equal by VALUE, like the fld constants.
  * xmm registers across blocks: a register the block did not write holds the symbol
    xin(block, reg, lane). Registers WRITTEN in a block are compared by name at its exit and at
    every call (never renamed; a register our side writes and the original does not is UNPROVEN).
    By induction over executions the unwritten registers are equal on both sides at every block
    entry (the entry of the function is the same machine state, and a block exit compares every
    register it wrote), so a free symbol per block entry is a sound abstraction. A register read
    after a call with no write since (what the callee left in it) is UNPROVEN: paired callees
    matched by name may leave different contents.
  * ASSUMED: MXCSR (rounding, denormal and exception masks) is the same on both sides; .rdata
    constants are immutable.
fs: operands (SEH):
  * ASSUMED: only `fs:[0]` (displacement 0, no base, no index) is the SEH chain and a separate address
    space (FSB). Any other fs: operand (fs:[0x18] is the TEB's own linear address, which ordinary
    stores can alias) and any other segment are UNPROVEN. The game uses fs:[0] only.
  * Loads are versioned like any load (the stores since the last call that may alias, so the barrier
    of every call); a store is an effect ordered against every call, rep string and other fs:[0] store;
    it may be exchanged with ordinary stores (never aliasing, also not under an escaped frame; may_alias).
    A function with an fs: store is a forced frame escape and argument escape (find_escape): the
    slot map is the identity and pointers may reach every frame cell.
  * In a function with an fs: operand (Prover.imgrule) may_alias also knows that a constant address
    with both ends inside a section of the same exe is never a stack cell, escape or not: an SEH
    function escapes its frame from the prologue on, and every global load then depended on every
    frame store before it. For other functions check() tries it only as a third attempt, after the
    proofs without it failed (applied everywhere it moved the first-learned slot pair of
    DrawLine_Now, an exact function proven before, and lost its proof).
  * EH handlers. Every constant that is the address of a handler stub (`mov eax, FuncInfo ; jmp rel32`
    in .text; Exec records them as immediates) is paired in program order with ours per block and
    must pass Prover.eh_handler, whether the two values are equal or differ (an equal value names a
    different stub in each exe). A pair passes only when both stubs jump to `___CxxFrameHandler`
    (both named so in the Ghidra export and the map; ASSUMED the CRT's handler is the same code in
    both builds), the FuncInfo structures (VC7.1, 7 dwords) have the same magic and state count and no
    try blocks and no IP-to-state map (a catch is UNPROVEN), and for every state the same previous
    state and either no unwind action on both sides or two funclets that PROVE equivalent as
    functions: a nested index-paired Prover run over an 0x80-byte decoding window of each funclet
    (a longer funclet, or one needing the product graph, is UNPROVEN), ebp (the parent's frame) the
    input. The funclets address the parent's frame through ebp; that the two ebp are the same frame
    relies on the parent's proof (the registration record and every frame cell at the same offsets,
    the slot map being the identity under the forced escape). State numbers are plain stores of the
    parent (`mov [esp+N], state`) and are compared as such. A function whose funclet differs in code
    (ours calls a two-argument delete where the original calls a one-argument one, a tail jump for a
    call) is UNPROVEN: reccmp does not compare funclets.
  * Not modelled (UNPROVEN): a fault, other than the existing assumption that the effects before a
    faulting access are not ordered against it, entering the handler at a point other than a call.
  * --selftest-sse / --selftest-fs: synthetic sequences inserted on both sides of exact functions
    (controls PROVEN, every mutant UNPROVEN) and one-byte mutants of the SSE / fs: functions that
    prove, including the EH data (funclet instructions, FuncInfo fields, the stub's jump target).
    Known equivalent mutants that stay PROVEN (printed as CHECK, each verified by hand): a movaps
    turned into movups whose address is certainly aligned anyway (a constant multiple of 16, a frame
    cell of an aligned frame) or whose fault condition another movaps of the block already carries
    (`[ecx]` beside `[ecx+0x10]`).

Known gaps (UNPROVEN, not wrong): SSE outside the list above (doubles, integer lanes, movd/movq);
xmm registers renamed; a C++ catch (try blocks) and any EH funclet that differs in code; jump tables in
the forms listed above as not recognised; aligned frames that
re-save ebp and use it as a general register, or whose slots moved while a local's address
escapes; a block split by an instruction the other side lacks, a branch the other side lacks
(a duplicated or folded test), a loop entered with different register maps; dead-code or extra stores;
registers differing only in dead values at a call (ecx/edx/eax are all compared at calls);
imported (indirect) calls with a `ret N` the tool can't see leave the stack depth wrong, which the
check at `ret` catches. See the soundness notes in the hand-back report.
"""

import argparse
import bisect
import collections
import copy
import csv
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import offsetmatch as om  # noqa: E402

DESCRIBE_DEPTH = 3
PRE_ARGS = [True]  # False: an argument-address instruction anywhere reaches every block (--no-pre-args)
ARG_STORES = [True]  # False: any store may alias an unreachable argument cell (--no-arg-stores)
LIBRARY_START = 0x5B4A34  # the statically linked CRT starts here (tools/progress.py)
COMM_CROSS = [True]  # False: --no-comm-cross
PROBE = [True]  # False: --no-probe (no choice among proposals by what learn() would accept)
VER_CROSS = [True]  # False: no pairing of the unshared stores of two memory versions
LIN_CROSS = [True]  # False: --no-lin-cross (linear forms whose terms sort differently)
MISSED_SIZES = [True]  # False: no size for the functions Ghidra missed (--no-missed-sizes)
COOKIE = [True]  # False: every `xor r, esp` is an escape (--no-cookie; the rule before 2026-12-04)
IMGRULE = [False]  # the constant-address rule of may_alias for every function (check's third attempt)
PREESC = [True]  # False: --no-preesc (a frame escape anywhere makes every pointer alias the locals, as before 2026-12-15)
ESCAPE_ARGS = [False]  # set per proof: a pointer may reach the incoming-argument cells
M = 0xFFFFFFFF
AUDIT = Path("/tmp/claude-1000/-home-chris-Games-BiHeroes/0195b2e3-44fe-469b-9bab-7c5f97f28eb2/"
             "scratchpad/audit3/reorder_only.tsv")


class Unproven(Exception):
    pass


# ---------------------------------------------------------------- expression table
NODES = {}  # key -> id
INFO = {}  # id -> key (op, params, kids)
ORDER_USED = [False]  # set when a proposal was chosen among unequal expressions (the only place ids matter)
SALT = [0]  # which id order is in force (see "Verdicts independent of the check order")
COMM = {"and", "or", "xor", "mul", "add", "fadd", "fmul", "mullo", "mulhi"}
FL_COMM = {"add", "and", "or", "xor", "test", "imul", "adc"}


def _node_id(key):
    """The id of a new node: a hash of its content (op, params, kids' ids) and the salt, never a
    count of the nodes made before it. Every place that sorts by id (commutative operands, the
    terms of a linear form, canon, ...) so sees an order that is a function of the expressions
    alone. 0 and 1 are the two roots below."""
    h = hashlib.blake2b(repr(key).encode(), digest_size=8, salt=SALT[0].to_bytes(8, "little")).digest()
    i = max(int.from_bytes(h, "little") >> 2, 2)
    while i in INFO:  # (a collision of 62 bits: probe on, never merge two keys)
        i += 1
    return i


def mk(op, params=(), kids=()):
    if op in COMM and len(kids) == 2 and kids[0] > kids[1]:
        kids = (kids[1], kids[0])
    if op == "fl" and params[0] in FL_COMM and len(kids) == 2 and kids[0] > kids[1]:
        kids = (kids[1], kids[0])
    key = (op, params, tuple(kids))
    i = NODES.get(key)
    if i is None:
        i = NODES[key] = _node_id(key)
        INFO[i] = key
    return i


def const(n):
    return mk("c", (n & M,))


def is_const(e):
    return INFO[e][0] == "c"


def cval(e):
    return INFO[e][1][0]


ESP0, FSB = 0, 1  # esp0; fsbase, the base of the fs: segment (an address space of its own)
for _i, _k in enumerate((("esp0", (), ()), ("fsbase", (), ()))):
    NODES[_k] = _i
    INFO[_i] = _k
ALIGN_MASKS = (-8, -16, -32, -64)


def is_fb(k):
    """A frame base: the entry esp, or the aligned stack pointer A = (esp0 - d) & mask of an
    `and esp, mask` executed d bytes below the entry esp (node `algn`, params (mask, d): a
    deterministic function of the entry esp, so both sides share the symbol)."""
    return k == ESP0 or INFO[k][0] == "algn"


def has_fb(t):
    return any(is_fb(k) for k in t)


def pure(a):
    """(base, signed offset) of a plain frame cell address `base + c`, else None."""
    t, c = decomp(a)
    if len(t) == 1:
        (k, v), = t.items()
        if v == 1 and is_fb(k):
            return k, sx(c, 32)
    return None


_SIZE = {}


def expr_size(e):
    """The number of nodes in an expression tree (a structural measure; memoised per id order)."""
    n = _SIZE.get(e)
    if n is None:
        n = _SIZE[e] = 1 + sum(expr_size(k) for k in INFO[e][2])
    return n


def lin(terms, c):
    terms = {k: v & M for k, v in terms.items() if v & M}
    c &= M
    if not terms:
        return const(c)
    if c == 0 and len(terms) == 1:
        (k, v), = terms.items()
        if v == 1:
            return k
    ks = sorted(terms)
    return mk("lin", (c, tuple(terms[k] for k in ks)), tuple(ks))


def decomp(e):
    op, params, kids = INFO[e]
    if op == "c":
        return {}, params[0]
    if op == "lin":
        return dict(zip(kids, params[1])), params[0]
    return {e: 1}, 0


def add(a, b, sign=1):
    ta, ca = decomp(a)
    tb, cb = decomp(b)
    t = dict(ta)
    for k, v in tb.items():
        t[k] = (t.get(k, 0) + sign * v) & M
    return lin(t, ca + sign * cb)


def scale(a, k):
    t, c = decomp(a)
    return lin({x: v * k for x, v in t.items()}, c * k)


def bitop(op, a, b):
    if is_const(a) and is_const(b):
        x, y = cval(a), cval(b)
        return const({"and": x & y, "or": x | y, "xor": x ^ y}[op])
    if op == "xor" and a == b:
        return const(0)
    if op in ("and", "or") and a == b:
        return a
    for x, y in ((a, b), (b, a)):
        if is_const(y):
            if op == "and" and cval(y) == M:
                return x
            if op == "and" and cval(y) == 0:
                return y
            if op in ("or", "xor") and cval(y) == 0:
                return x
    return mk(op, (4,), (a, b))


def sx(v, bits):
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


# ---------------------------------------------------------------- registers
R32 = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
SUB = {}
for _i, _n in enumerate(R32):
    SUB[_n] = (_n, 4, 0)
    SUB[_n[1:]] = (_n, 2, 0)
for _n in "abcd":
    SUB[_n + "l"] = ("e" + _n + "x", 1, 0)
    SUB[_n + "h"] = ("e" + _n + "x", 1, 8)
CC_ALIAS = {"z": "e", "nz": "ne", "nge": "l", "ng": "le", "nl": "ge", "nle": "g", "c": "b", "nc": "ae",
            "nae": "b", "nb": "ae", "na": "be", "nbe": "a", "pe": "p", "po": "np"}
CC_SWAP = {"e": "e", "ne": "ne", "l": "g", "g": "l", "le": "ge", "ge": "le", "b": "a", "a": "b",
           "be": "ae", "ae": "be"}


def cc_of(mnemonic, prefix):
    c = mnemonic[len(prefix):]
    return CC_ALIAS.get(c, c)


# ---------------------------------------------------------------- decoding and CFG
_LIBNAMES = []


def is_eh_stub(image, v):
    """v is the address of a C++ EH handler stub: `mov eax, imm32 ; jmp rel32` in .text."""
    if not 0x401000 <= v < 0x10000000:
        return False
    sec = image.section(v)
    if sec is None or sec[0] != ".text":
        return False
    try:
        b = bytes(image.read(v, 10))
    except Exception:
        return False
    return len(b) == 10 and b[0] == 0xB8 and b[5] == 0xE9


def lib_names():
    """(original, ours): function address -> name, from the Ghidra export and the linker map. Only
    used to recognise the statically linked CRT's `___CxxFrameHandler` in both builds."""
    if not _LIBNAMES:
        o, s = {}, {}
        for r in csv.DictReader(open(om.FUNCS)):
            o[int(r["address"], 16)] = r["name"]
        for line in open(om.MAP, encoding="latin-1"):
            m = re.match(r"\s+0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8}) f", line)
            if m:
                s[int(m.group(2), 16)] = m.group(1)
        _LIBNAMES.extend((o, s))
    return _LIBNAMES


def our_sizes():
    addrs = set()
    for line in open(om.MAP, encoding="latin-1"):
        m = re.match(r"\s+0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8}) f", line)
        if m:
            addrs.add(int(m.group(2), 16))
    return sorted(addrs)


INDIRECT_INPUTS = ("ecx",)  # assumption: an indirect call is a thiscall/cdecl/stdcall (no fastcall edx)
# Registers a callee may take arguments in. MSVC gives internal-linkage functions custom
# conventions with arguments in ANY register (NuGCutCamsSysFixPtrs takes ecx, edx, edi, ebx), so
# the callee-saved ones are compared at calls too, masked by what the callee observes.
ARG_REGS = ("ecx", "edx", "eax", "ebx", "esi", "edi", "ebp")
SIZE_OF = {}  # id(image) -> function(va) -> size
_INPUTS = {}
_ARGBYTES = {}


_STACKPOP = {}
_ANALYSED = set()  # call_inputs keys whose callee was analysed (its answer is not the fallback)


def stack_pop(image, target):
    """Aligned frames: bytes the function at target pops (`ret N`), or None when unknown.
    om.callee_pop gives up after 400 instructions or at a jump table; this follows every direct
    branch (30000 instructions) and steps over an indirect jump, on the assumption that every
    `ret` of one function pops the same amount (so the ones behind a jump table agree with the
    ones seen). None also for a callee that sets esp from anything but ebp (__alloca_probe:
    `xchg eax, esp`), whose stack effect is not a `ret N`."""
    key = (id(image), target)
    if key in _STACKPOP:
        return _STACKPOP[key]
    rets, seen, work, bad = set(), set(), [target], False
    framed = restores = False  # `mov ebp, esp` seen / esp restored from ebp
    while work and not bad and len(seen) < 30000:
        va = work.pop()
        while va not in seen and len(seen) < 30000:
            seen.add(va)
            try:
                ins = om.decode_detail(image, va)
            except Exception:
                ins = None
            if ins is None or ins.bytes[0] == 0xcc:
                bad = True
                break
            m = ins.mnemonic
            if m == "ret":
                rets.add(ins.operands[0].imm if ins.operands else 0)
                break
            if m.startswith(("j", "loop")):
                if ins.operands and ins.operands[0].type == om.OP_IMM:
                    work.append(ins.operands[0].imm)
                elif m != "jmp":
                    bad = True
                if m == "jmp":
                    break
            elif m not in ("push", "call", "cmp", "test") and ins.operands and ins.operands[0].type == 1 \
                    and ins.reg_name(ins.operands[0].reg) in ("esp", "sp"):
                o = ins.operands
                std = len(o) == 2 and (
                    (m in ("add", "sub", "and") and o[1].type == 2) or
                    (m == "mov" and o[1].type == 1 and ins.reg_name(o[1].reg) == "ebp") or
                    (m == "lea" and ins.reg_name(o[1].mem.base) in ("ebp", "esp") and not o[1].mem.index))
                if not std:
                    bad = True  # (`pop esp` too)
                    break
                if m != "and" and (m == "mov" or (m == "lea" and ins.reg_name(o[1].mem.base) == "ebp")):
                    restores = True
            elif m == "xchg" and "esp" in ins.op_str or m == "enter":
                bad = True
                break
            elif m == "leave":
                restores = True
            elif (m == "mov" and ins.op_str == "ebp, esp") or (m == "lea" and ins.op_str.startswith("ebp, [esp")):
                framed = True
            va += ins.size
    # esp restored from an ebp this function never set up as its frame pointer (__SEH_epilog:
    # `pop ... ; leave ; push ecx ; ret` unwinds its CALLER's frame): not a plain `ret N` effect.
    # (The former test for `leave` looked for "esp" in its empty operand string.)
    if restores and not framed:
        bad = True
    out = next(iter(rets)) if len(rets) == 1 and not bad and not work else None
    _STACKPOP[key] = out
    return out


def call_inputs(image, target, depth=0):
    """Registers among eax/ecx/edx the function at target may read before writing them (its
    liveness at entry, on its own decoded CFG). Anything unknown: all three."""
    key = (id(image), target)
    if key in _INPUTS:
        return _INPUTS[key]
    allr = ARG_REGS
    _INPUTS[key] = allr  # recursion guard
    size = SIZE_OF.get(id(image), lambda va: None)(target) or 0x400  # no function there: its reachable code
    if depth > 6:
        return allr
    out = allr
    for bound in sorted({size, 0x400}):  # Ghidra's extent can end before a branch target: retry bounded
        try:
            f = Func(image, target, bound, "callee")
            obs, lower, exact = observable_inputs(f, depth)
            _ARGBYTES[key] = (lower, exact)
            out = tuple(r for r in allr if r in obs)
            _ANALYSED.add(key)
            break
        except Unproven:
            continue
    _INPUTS[key] = out
    return out


FULL_WRITE = ("mov", "lea", "pop", "movzx", "movsx")  # write the whole destination register, unconditionally


def entry_fate(image, target, r, depth=0):
    """What the function at target does with the entry value of r (eax, ecx or edx):
    "read" when some path may read any part of it, else "kept" when some path reaches a
    `ret` without having overwritten the whole register (the caller gets the value back),
    else "written". Plain liveness over the decoded code; an inner direct call is followed
    (three levels; when it keeps r the scan goes on behind it); only FULL_WRITE instructions
    with the 32-bit register as destination, `xor r, r` and `sub r, r` are writes; anything
    else touching r (a partial or conditional write, an indirect call or jump, a tail jump,
    undecodable code) reads it. (2026-12-04 audit: this was entry_reads, where a `ret` ended
    a path as if r were dead, so a callee that never touches edx let the cookie idiom's
    `esp ^ cookie` survive the call in edx; and `mov al, 0` counted as a write of eax.)"""
    import capstone
    X = capstone.x86
    md = getattr(entry_fate, "md", None)
    if md is None:
        md = entry_fate.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
    seen, todo, steps, kept = set(), [target], 0, False
    while todo:
        pc = todo.pop()
        while pc not in seen:
            seen.add(pc)
            steps += 1
            try:
                ins = next(md.disasm(bytes(image.read(pc, 16)), pc), None)
            except Exception:
                ins = None
            if ins is None or steps > 4000:
                return "read"
            m, ops = ins.mnemonic, ins.operands
            if m == "ret":
                kept = True
                break
            direct = ops[0].imm if ops and ops[0].type == X.X86_OP_IMM else None
            if m == "call":
                inner = "read" if direct is None or depth >= 3 else entry_fate(image, direct, r, depth + 1)
                if inner == "read":
                    return "read"
                if inner == "written":
                    break
                pc += ins.size  # kept: r comes back from the inner call as it went in
                continue
            if m.startswith("j") or m.startswith("loop"):
                if direct is None:
                    return "read"
                todo.append(direct)
                if m == "jmp":
                    break
                pc += ins.size
                continue
            if m in ("xor", "sub", "sbb") and len(ops) == 2 and ops[0].type == ops[1].type == X.X86_OP_REG \
                    and ops[0].reg == ops[1].reg and m != "sbb" and ins.reg_name(ops[0].reg) == r:
                break
            rd, wr = ins.regs_access()
            names = {SUB.get(ins.reg_name(x), (None,))[0] for x in rd}
            for op in ops:
                if op.type == X.X86_OP_REG and (op.access & 1 or op.access == 0):
                    names.add(SUB.get(ins.reg_name(op.reg), (None,))[0])
                elif op.type == X.X86_OP_MEM:
                    names |= {SUB.get(ins.reg_name(x), (None,))[0] for x in (op.mem.base, op.mem.index) if x}
            if r in names or m.startswith("rep") or m in ("int3", "hlt"):
                return "read"
            if any(SUB.get(ins.reg_name(x), (None,))[0] == r for x in wr):
                if m in FULL_WRITE and ops and ops[0].type == X.X86_OP_REG and ins.reg_name(ops[0].reg) == r:
                    break
                return "read"  # a partial or conditional write leaves (part of) the value
            pc += ins.size
    return "kept" if kept else "written"


def call_argbytes(image, target):
    """Bytes of stack arguments the callee reads directly ([esp+4..] at its entry), or None when
    unknown (undecodable, a frame address reaching its arguments, a tail jump)."""
    call_inputs(image, target)
    return _ARGBYTES.get((id(image), target), (None, None))[0]


def call_argexact(image, target):
    """The EXACT extent of the callee's own stack arguments, [esp+4, esp+4+n) at its entry, or
    None when its code does not settle it (args_exact)."""
    call_inputs(image, target)
    return _ARGBYTES.get((id(image), target), (None, None))[1]


def args_exact(f, depths, runs):
    """Bytes of stack arguments the function reads or writes, when its code settles that: every
    access to its frame is an explicit [esp + n] whose n is certain. Required:
      * no frame address anywhere (find_escape: no lea of the frame, esp never read as a
        value, no ebp frame), no table jump, no aligned frame;
      * a tail jump only at depth 0 to a direct target whose own extent is exact (the target
        then sees this function's arguments as its own: the larger of the two extents);
      * esp is written only by push/pop of a 32-bit operand (not esp), call, ret,
        `add/sub esp, imm` and the padding `lea esp, [esp]` (so not by leave, enter, pushfd,
        `mov esp, r`, ...);
      * every frame access is a plain [esp + n] (no index register);
      * the modelled stack depth agrees on every edge and is 0 at every ret, and every block
        reaches a ret. The model takes a direct callee's `ret N` and assumes 0 for one it
        cannot read (a call through a pointer, om.callee_pop None); a wrong 0 leaves the
        modelled depth too large from there to the ret, where it is caught.
    What is not covered is a callee of f reading above its own arguments into f's frame; no
    compiled function does (the assumption already behind the exact `ret N` window)."""
    X = f.cs.x86
    if f.escape or f.escape_args or f.align or f.jt or any(d is None for d in depths):
        return None
    for ins in f.insns:
        if not any(ins.reg_name(r) in ("esp", "sp") for r in ins.regs_access()[1]):
            continue
        m, ops = ins.mnemonic, ins.operands
        if m in ("call", "ret"):
            continue
        if m in ("push", "pop") and len(ops) == 1 and ops[0].size == 4 and not (ops[0].type == X.X86_OP_REG and ops[0].reg == X.X86_REG_ESP):
            continue
        if m in ("add", "sub") and ops[0].type == X.X86_OP_REG and ops[0].reg == X.X86_REG_ESP and ops[1].type == X.X86_OP_IMM:
            continue
        if m == "lea" and ops[0].reg == X.X86_REG_ESP and ops[1].mem.base == X.X86_REG_ESP and not ops[1].mem.index \
                and ops[1].mem.disp == 0 and not ops[1].mem.segment:
            continue  # `lea esp, [esp]`: MSVC's 4- and 7-byte padding before a loop
        return None
    for b in range(len(f.blocks)):
        d = f.depth_exit.get(b)
        if d is None or any(depths[f.blocks[t][0]] != d for t in f.succ[b]) or (f.kind[b] in ("ret", "tail") and d != 0):
            return None
    tails = []
    for b in range(len(f.blocks)):
        if f.kind[b] == "tail":
            t = f.target(f.insns[f.blocks[b][-1]])
            tails.append(call_argexact(f.image, t) if t is not None else None)
    if any(x is None for x in tails):
        return None
    reach = {b for b in range(len(f.blocks)) if f.kind[b] in ("ret", "tail")}
    work = list(reach)
    while work:
        for q in f.preds[work.pop()]:
            if q not in reach:
                reach.add(q)
                work.append(q)
    if len(reach) != len(f.blocks):
        return None
    for res in runs:
        for a, w in res.frame:
            if decomp(a)[0] != {ESP0: 1}:
                return None  # an indexed frame access ([esp + r*4 + n]): its extent is not known
    return max([sx(decomp(a)[1], 32) + w - 4 for res in runs for a, w in res.frame
                if set(decomp(a)[0]) == {ESP0} and sx(decomp(a)[1], 32) >= 4] + [0] + tails)


ARGWIN = [True]  # --old-arg-windows: the 64-byte minimum everywhere (for audit comparisons)


def known_args(f, k):
    """The size of the stack-argument area of the call f.insns[k], when it is KNOWN from two
    agreeing sources, else None (the 64-byte minimum window then applies):
      * a callee with `ret N`, N > 0 (stdcall/thiscall): N, unless the callee's own accesses
        (args_exact) reach beyond N;
      * a callee with a plain `ret` (cdecl, or thiscall without stack arguments): the caller's
        cleanup `add esp, N`, the first instruction after the call, in its block, that writes
        esp (0 when that is something else or the block ends), provided the callee's accesses
        are exactly known (args_exact) and stay within N. A merged cleanup only makes N
        larger. A cleanup the compiler deferred past another push, a `pop ecx` cleanup of a
        callee that reads its argument, a variadic callee (it takes the address of its
        arguments), a callee the analysis cannot read: None.
    A call through a pointer is never known."""
    if not ARGWIN[0]:
        return None
    ins = f.insns[k]
    t = f.target(ins)
    if t is None:
        return None
    pop = om.callee_pop(f.image, t)
    if pop is None:
        return None
    a = call_argexact(f.image, t)
    if pop > 0:
        return pop if max(a or 0, call_argbytes(f.image, t) or 0) <= pop else None
    X = f.cs.x86
    if a is None:
        return None
    n = 0
    for j in range(k + 1, len(f.insns)):
        nxt = f.insns[j]
        if j in f.block_of or nxt.address != f.insns[j - 1].address + f.insns[j - 1].size:
            break  # the block ends
        if not any(nxt.reg_name(r) in ("esp", "sp") for r in nxt.regs_access()[1]):
            continue
        if nxt.mnemonic == "add" and nxt.operands[0].type == X.X86_OP_REG and nxt.operands[0].reg == X.X86_REG_ESP \
                and nxt.operands[1].type == X.X86_OP_IMM:
            n = nxt.operands[1].imm
        break
    return n if a <= n else None


def observable_inputs(f, depth):
    """Entry registers (ARG_REGS) whose value the function may observe, by one symbolic run of
    each block from fresh entry symbols and a dependence fixpoint over the CFG: a register is
    observed when its entry value reaches a store's value or address, a call's target or an
    argument its callee observes, a rep string, a branch condition, or eax/edx at ret. Values
    saved in frame cells are tracked per cell along the CFG, so a prologue `push ebx`
    restored by `pop ebx` is not an observation of ebx, while `push ebx` as an argument is (its
    cell lies in the callee's argument area: its `ret N`, the stack bytes it reads itself, the
    `add esp, N` after the call, or 64 bytes; exactly the known argument size (known_args)
    when no frame address of this function escapes, so that the registers it saves above the
    arguments of an inner cdecl call are not taken as read by that call). With a frame address escaping, cells from the lowest address-taken offset up are
    reachable by pointers and count, except the prologue's own pushes. Unmodelled: Unproven."""
    import types
    X = f.cs.x86
    if f.align:
        raise Unproven("callee: aligned frame (its registers are all taken as observed)")
    depths = f.depths()
    if any(d is None for d in depths):
        raise Unproven("callee: unknown stack depth")
    saved = ESCAPE_ARGS[0]
    ESCAPE_ARGS[0] = f.escape_args
    try:
        runs = []  # (every call inside asks call_inputs/call_argbytes for its own callee)
        for b, blk in enumerate(f.blocks):
            regs = {r: mk("in", (b, r)) for r in R32 if r != "esp"}
            regs["esp"] = lin({ESP0: 1}, -depths[blk[0]])
            runs.append(Exec(f, "c", b, {"regs": regs, "flags": mk("flin", (b,))}, types.SimpleNamespace(escape=f.escape)).run())
    finally:
        ESCAPE_ARGS[0] = saved
    windows = []
    for idx, ins in enumerate(f.insns):
        if ins.mnemonic == "call":
            t = f.target(ins)
            n = (om.callee_pop(f.image, t) if t is not None else None) or 0  # stdcall: exact
            known = known_args(f, idx) if not f.escape else None
            if n <= 0 and known is not None:
                # a cdecl callee whose argument size is known (the caller's cleanup and the
                # callee's own accesses agree), and no pointer into this frame exists: the
                # cells above the arguments (saved registers, locals) are not the callee's
                n = known
            elif n <= 0:
                # cdecl or indirect: the callee's direct reads and the `add esp, N` cleanup are
                # lower bounds (an indexed or pointer read of the arguments is not in them), so
                # they may only widen the 64-byte fallback. Second audit: an indirect call got an
                # EMPTY window here, so `push ebx ; call [eax+8]` never observed ebx.
                n = (call_argbytes(f.image, t) if t is not None else None) or 0
                nxt = f.insns[idx + 1] if idx + 1 < len(f.insns) else None
                if nxt is not None and nxt.mnemonic == "add" and nxt.operands[0].type == X.X86_OP_REG \
                        and nxt.operands[0].reg == X.X86_REG_ESP and nxt.operands[1].type == X.X86_OP_IMM:
                    n = max(n, nxt.operands[1].imm)
                n = max(64, n)
            lo = -depths[idx]
            windows.append((lo, lo + n))
    argbytes = None
    if not f.escape_args and "tail" not in f.kind:
        argbytes = max([sx(decomp(a)[1], 32) + w - 4 for res in runs for a, w in res.frame
                        if set(decomp(a)[0]) == {ESP0} and sx(decomp(a)[1], 32) >= 4] + [0])
    exact = args_exact(f, depths, runs)
    prologue = set()  # cells of the leading pushes of block 0
    for idx in f.blocks[0]:
        ins = f.insns[idx]
        m = ins.mnemonic
        if m == "call" or m.startswith("j") or any(o.type == X.X86_OP_MEM for o in ins.operands[:1]) and m != "push":
            break
        if m == "push" and ins.operands[0].type == X.X86_OP_REG:
            prologue.add(-(depths[idx] + 4))
        elif m == "push":
            break
    taken = set()
    for res in runs:
        taken |= res.taken
    reach = min(taken) if (f.escape and taken) else None

    def frame_cell(a):
        t, c = decomp(a)
        return sx(c, 32) if set(t) == {ESP0} else None

    def observable_cell(c, w):
        if any(lo < c + w and c < hi for lo, hi in windows):
            return True
        if f.escape:
            return (reach is None or c + w > reach) and c not in prologue
        return False

    cur = [None]  # the block being traced: (effect -> position, its frame stores in order)

    def roots(e, out, seen):
        if e in seen:
            return
        seen.add(e)
        op, params, kids = INFO[e]
        if op == "in":
            out.add(("reg", params[0], params[1]))
            return
        if op == "flin":
            out.add(("fl", params[0]))
            return
        if op == "fin":
            out.add(("x87", params[0]))
            return
        if op in ("ld", "fld", "fild"):
            c = frame_cell(kids[0])
            vop, _, vkids = INFO[kids[1]]
            killed = vop == "ver" and any(INFO[v][0] == "st" and INFO[v][2][0] == kids[0] and INFO[v][1][0] == params[0]
                                          for v in vkids[1:])  # a store to the very cell earlier in the block
            if c is not None and not killed:
                # Audit 2026-12-04: a load taken after a call/rep barrier names only the stores
                # since that barrier, and ("mem", ...) is the BLOCK-ENTRY content of the cell, so
                # `mov [esp+4], ebx ; call f ; mov eax, [esp+4] ; ret` in one block lost ebx
                # (as did `pop esi` after a call when esi then reaches a tail jump's callee).
                # The block's own stores to the cell before the barrier are its sources too,
                # back to the latest one covering the whole cell.
                bar = vkids[0] if vop == "ver" else kids[1]
                pos, fst = cur[0]
                covered = False
                for i, sc, sw, val in reversed(fst if bar in pos else []):
                    if i < pos[bar] and sc < c + params[0] and c < sc + sw:
                        roots(val, out, seen)
                        if sc <= c and c + params[0] <= sc + sw:
                            covered = True
                            break
                if not covered:
                    out.add(("mem", c, params[0]))
        for k in kids:
            roots(k, out, seen)

    def rts(*es):
        out, seen = set(), set()
        for e in es:
            roots(e, out, seen)
        return out
    nb = len(f.blocks)
    exit_regs, exit_flags, exit_x87, obs, fstores = [], [], [], [], []
    for b, res in enumerate(runs):
        cur[0] = ({eff: i for i, eff in enumerate(res.effects)},
                  [(i, frame_cell(INFO[eff][2][0]), INFO[eff][1][0], INFO[eff][2][1]) for i, eff in enumerate(res.effects)
                   if INFO[eff][0] == "st" and frame_cell(INFO[eff][2][0]) is not None])
        exit_regs.append({r: rts(v) for r, v in res.regs.items() if r != "esp"})
        exit_flags.append(rts(res.flags) if res.flags is not None else set())
        exit_x87.append(rts(*res.fnorm[1]))
        o, fs = set(), {}
        for eff in res.effects:
            op, params, kids = INFO[eff]
            if op == "st":
                o |= rts(kids[0])
                c = frame_cell(kids[0])
                if c is not None and not observable_cell(c, params[0]):
                    fs[(c, params[0])] = rts(kids[1])  # the block's last store to the cell wins
                else:
                    o |= rts(kids[1])
            elif op == "callargs":
                inp = res.callinfo.get(eff, ARG_REGS)
                o |= rts(*[k for k, r in zip(kids, ARG_REGS) if r in inp], *kids[len(ARG_REGS):])
            else:
                o |= rts(eff)
        if f.kind[b] == "jcc":
            o |= rts(res.flags) if res.flags is not None else set()
        if f.kind[b] == "ret":
            o |= rts(res.regs["eax"], res.regs["edx"], *res.fnorm[1])
        if res.jaddr is not None:
            o |= rts(res.jaddr)
        o |= rts(res.xmm, *res.al16)  # what is left in xmm registers; the addresses a movaps faults on
        obs.append(o)
        fstores.append(fs)
    D = [{r: set() for r in R32 if r != "esp"} for _ in range(nb)]
    for r in ARG_REGS:
        D[0][r] = {r}
    FD = [set() for _ in range(nb)]
    XD = [set() for _ in range(nb)]
    ME = [{} for _ in range(nb)]  # block entry: frame cell (offset, width) -> entry registers it may hold
    O = set()

    def resolve(rs, b):
        out = set()
        for x in rs:
            if x[0] == "reg":
                out |= D[x[1]][x[2]]
            elif x[0] == "fl":
                out |= FD[x[1]]
            elif x[0] == "x87":
                out |= XD[x[1]]
            else:
                _, c, w = x
                for (sc, sw), deps in ME[b].items():
                    if sc < c + w and c < sc + sw:
                        out |= deps
        return out
    changed = True
    while changed:
        changed = False
        for b in range(nb):
            new = O | resolve(obs[b], b)
            if new != O:
                O = new
                changed = True
            mem_out = dict(ME[b])
            for cell, rs in fstores[b].items():
                mem_out[cell] = resolve(rs, b)
            for s in f.succ[b]:
                for r, rs in exit_regs[b].items():
                    new = D[s][r] | resolve(rs, b)
                    if new != D[s][r]:
                        D[s][r] = new
                        changed = True
                for cell, deps in mem_out.items():
                    new = ME[s].get(cell, set()) | deps
                    if new != ME[s].get(cell, set()):
                        ME[s][cell] = new
                        changed = True
                new = FD[s] | resolve(exit_flags[b], b)
                if new != FD[s]:
                    FD[s] = new
                    changed = True
                new = XD[s] | resolve(exit_x87[b], b)
                if new != XD[s]:
                    XD[s] = new
                    changed = True
    return O, argbytes, exact


class Func:
    """One function of one exe: instructions, basic blocks, liveness."""

    def __init__(self, image, start, size, label, jtab=False):
        import capstone
        self.cs = capstone
        self.image, self.start, self.label = image, start, label
        # jump tables (only for the two functions under proof, jtab=True: the prover verifies
        # each guess of find_table; a callee with an indirect jump stays unanalysed)
        self.jt = {}  # address of the `jmp [idx*4 + T]` -> (T, bound, byte table or None, targets)
        prev = {}  # address -> address of the instruction decoded just before it (fall-through)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        # Reachable code only (Ghidra's extent can end early or include jump-table data).
        lo, hi = start, start + size
        got_ = {}
        todo = [start]
        while todo:
            pc = todo.pop()
            while lo <= pc < hi and pc not in got_:
                try:
                    data = image.read(pc, 16)
                except Exception:
                    break
                ins = next(md.disasm(data, pc), None)
                if ins is None or ins.bytes[0] == 0xcc:
                    raise Unproven(f"{label}: undecodable byte at {pc:#x}")
                got_[pc] = ins
                m = ins.mnemonic
                if ins.opcode[0] == 0xFF and (ins.modrm >> 3) & 7 in (3, 5) or ins.opcode[0] in (0x9A, 0xEA):
                    # capstone names a far call/jump (FF /3, FF /5: m16:32) plain `call`/`jmp`;
                    # the second audit's /n mutants of `call [mem]` (FF /2 -> /3) stayed PROVEN
                    raise Unproven(f"{label}: far call/jump at {pc:#x}")
                nxt = pc + ins.size
                if m == "ret":
                    break
                if m == "jmp" or m.startswith("j") or m.startswith("loop"):
                    ops = ins.operands
                    if ops and ops[0].type == capstone.x86.X86_OP_IMM:
                        todo.append(ops[0].imm)
                    elif m == "jmp" and jtab:
                        tab = self.find_table(ins, prev, got_, lo, hi)
                        if tab is not None:
                            self.jt[pc] = tab
                            todo.extend(tab[3])
                    if m == "jmp":
                        break
                prev[nxt] = pc
                pc = nxt
        self.insns = [got_[a] for a in sorted(got_)]
        if not self.insns:
            # a call target outside its extent (a mutated rel32 in the second audit's fuzzing)
            # crashed build_blocks with an IndexError instead of giving UNPROVEN
            raise Unproven(f"{label}: no code at {start:#x}")
        pc = (self.insns[-1].address + self.insns[-1].size - start) if self.insns else 0
        self.end = start + pc
        self.index = {i.address: k for k, i in enumerate(self.insns)}
        self.build_blocks()
        self.escape, self.escape_args = self.find_escape()
        # `and esp, imm` instructions (index, mask): an aligned frame. find_escape's syntactic
        # answer is (True, True) for these (`mov ebp, esp`); the prover replaces it by a value-flow
        # one (Prover.frame_scan).
        X = capstone.x86
        self.align = [(k, i.operands[1].imm) for k, i in enumerate(self.insns)
                      if i.mnemonic == "and" and i.operands[0].type == X.X86_OP_REG
                      and i.operands[0].reg == X.X86_REG_ESP and i.operands[1].type == X.X86_OP_IMM]

    def target(self, ins):
        ops = ins.operands
        if ops and ops[0].type == self.cs.x86.X86_OP_IMM:
            return ops[0].imm
        return None

    def find_table(self, ins, prev, got_, lo, hi):
        """A GUESS at MSVC's switch tables behind `jmp dword ptr [idx*4 + T]`, from the
        instructions that fall through to it: the nearest `ja` and, before it, `cmp x, N-1`
        give the bound N; a byte load `[r + B]` between the `ja` and the jmp makes it the
        two-level form (index i -> T[B[i]]). Returns (T, N, B or None, the N target addresses
        in index order) or None (not recognised: the jump stays an unmodelled indirect jump).
        Only the control-flow graph is built from the guess; Prover.jumptable then proves, on
        the symbolic values, that the jump reads exactly these tables with an index below N."""
        X = self.cs.x86
        op = ins.operands[0]
        if op.type != X.X86_OP_MEM or op.mem.base or not op.mem.index or op.mem.scale != 4 or op.mem.segment:
            return None
        table = op.mem.disp & M
        between, a = [], prev.get(ins.address)
        while a is not None and got_[a].mnemonic != "ja" and len(between) < 6:
            between.append(got_[a])
            a = prev.get(a)
        if a is None or got_[a].mnemonic != "ja":
            return None
        c = prev.get(a)
        for _ in range(4):  # (mov/push/pop between the cmp and the ja)
            if c is None or got_[c].mnemonic == "cmp":
                break
            c = prev.get(c)
        if c is None or got_[c].mnemonic != "cmp" or got_[c].operands[1].type != X.X86_OP_IMM:
            return None
        n = (got_[c].operands[1].imm & M) + 1
        if not 1 <= n <= 1024:
            return None
        btab = None
        for i in between:
            for o in i.operands:
                if o.type == X.X86_OP_MEM and o.size == 1 and o.mem.base and not o.mem.index \
                        and not o.mem.segment and self.readonly(o.mem.disp & M):
                    btab = o.mem.disp & M
        try:
            if btab is not None:
                if not self.readonly(btab + n - 1):
                    return None
                sel = list(self.image.read(btab, n))
            else:
                sel = list(range(n))
            m = max(sel) + 1
            if not self.readonly(table) or not self.readonly(table + 4 * m - 1):
                return None
            raw = self.image.read(table, 4 * m)
        except Exception:
            return None
        ent = [int.from_bytes(raw[4 * k:4 * k + 4], "little") for k in range(m)]
        targets = [ent[k] for k in sel]
        if not all(lo <= t < hi for t in targets):
            return None
        return table, n, btab, targets

    def readonly(self, va):
        """In .text or .rdata: bytes the program never writes (the assumption already made for
        the float constants of .rdata)."""
        sec = self.image.section(va)
        return sec is not None and sec[0] in (".text", ".rdata")

    def build_blocks(self):
        n = len(self.insns)
        leaders = {0}
        for k in range(1, n):
            if self.insns[k - 1].address + self.insns[k - 1].size != self.insns[k].address:
                leaders.add(k)
                if self.insns[k - 1].mnemonic not in ("ret", "jmp"):
                    raise Unproven(f"{self.label}: code runs off the reachable region at "
                                   f"{self.insns[k - 1].address:#x}")
        for k, ins in enumerate(self.insns):
            m = ins.mnemonic
            if m == "ret" or m.startswith("j") or m in ("loop", "loope", "loopne"):
                if k + 1 < n:
                    leaders.add(k + 1)
                if m != "ret":
                    t = self.target(ins)
                    if ins.address in self.jt:
                        for t in self.jt[ins.address][3]:
                            if t not in self.index:
                                raise Unproven(f"{self.label}: jump table at {ins.address:#x} leads to undecoded code")
                            leaders.add(self.index[t])
                        continue
                    if t is None:
                        raise Unproven(f"{self.label}: indirect jump at {ins.address:#x} (jump table not recognised, or a tail jump through a pointer)")
                    if t not in self.index:
                        if m != "jmp":
                            raise Unproven(f"{self.label}: conditional jump out of the function at {ins.address:#x}")
                        continue
                    leaders.add(self.index[t])
        starts = sorted(leaders)
        self.blocks = []
        self.block_of = {}
        for bi, s in enumerate(starts):
            e = starts[bi + 1] if bi + 1 < len(starts) else n
            self.blocks.append(list(range(s, e)))
            self.block_of[s] = bi
        self.succ, self.kind, self.cond = [], [], []
        self.jtab = {}  # block of a table jump -> the target block of every index, in index order
        for bi, blk in enumerate(self.blocks):
            last = self.insns[blk[-1]]
            m = last.mnemonic
            nxt = bi + 1 if bi + 1 < len(self.blocks) else None
            if m == "ret":
                self.kind.append("ret")
                self.succ.append([])
            elif last.address in self.jt:
                self.jtab[bi] = [self.block_of[self.index[t]] for t in self.jt[last.address][3]]
                self.kind.append("jtab")
                self.succ.append(list(dict.fromkeys(self.jtab[bi])))  # each once, in index order
            elif m == "jmp" and self.target(last) not in self.index:
                self.kind.append("tail")
                self.succ.append([])
            elif m == "jmp":
                self.kind.append("jmp")
                self.succ.append([self.block_of[self.index[self.target(last)]]])
            elif m.startswith("j") or m.startswith("loop"):
                if m.startswith("loop") or m in ("jecxz", "jcxz"):
                    raise Unproven(f"{self.label}: {m} not modelled")
                if nxt is None:
                    raise Unproven(f"{self.label}: conditional jump falls off the end")
                self.kind.append("jcc")
                self.succ.append([self.block_of[self.index[self.target(last)]], nxt])
                self.cond.append(cc_of(m, "j"))
            else:
                if nxt is None:
                    raise Unproven(f"{self.label}: falls off the end")
                self.kind.append("fall")
                self.succ.append([nxt])
        # reverse post-order from block 0
        seen, order = set(), []

        def dfs(b):
            seen.add(b)
            for s in self.succ[b]:
                if s not in seen:
                    dfs(s)
            order.append(b)
        sys.setrecursionlimit(10000)
        dfs(0)
        self.rpo = order[::-1]
        if len(seen) != len(self.blocks):
            raise Unproven(f"{self.label}: {len(self.blocks) - len(seen)} unreachable block(s)")
        self.preds = collections.defaultdict(list)
        for b, ss in enumerate(self.succ):
            for s in ss:
                self.preds[s].append(b)

    def find_escape(self):
        """(any, args): `any` is True when a frame address may be stored or computed (so a
        pointer can reach the stack cells): lea of an esp/ebp-based address, esp read as a
        register, or an ebp frame. `args` is True when such a pointer may reach the INCOMING
        argument cells: an lea whose offset from the entry esp is >= 4, an unknown esp depth,
        esp read as a register, or an ebp frame."""
        cs = self.cs
        esp, ebp = cs.x86.X86_REG_ESP, cs.x86.X86_REG_EBP
        depth = self.depths()
        anyesc = argesc = False
        cookie = self.cookie_xors(depth) if COOKIE[0] else set()
        at = self.argesc_at = []  # the instructions that make argesc True
        esc = set()  # the instructions that make anyesc True (Func.esc_idx, the pre-escape analysis)
        self.esc_idx = frozenset()
        for k, ins in enumerate(self.insns):
            m = ins.mnemonic
            if k in cookie:
                anyesc = True  # (pointers may still reach the locals; only the arguments are spared)
                esc.add(k)
                continue
            if "fs:" in ins.op_str and ins.operands and ins.operands[0].type == cs.x86.X86_OP_MEM:
                anyesc = argesc = True  # an fs: store (the SEH chain): the frame is reachable by the handler
                at.append(k)
                esc.add(k)
            if m == "lea":
                mem = ins.operands[1].mem
                if mem.base in (esp, ebp) and ins.operands[0].reg != esp:
                    anyesc = True
                    esc.add(k)
                    if mem.base == ebp or mem.index or depth[k] is None or mem.disp - depth[k] >= 0:
                        argesc = True
                        at.append(k)
                continue
            if m == "push" and ins.operands[0].type == cs.x86.X86_OP_REG and self.reg32(ins.operands[0].reg) == "esp":
                anyesc = argesc = True  # the frame address escapes as a value
                at.append(k)
                esc.add(k)
            if m in ("push", "pop", "ret", "call"):
                continue
            if m in ("add", "sub") and ins.operands[0].type == cs.x86.X86_OP_REG and ins.operands[0].reg == esp \
                    and ins.operands[1].type == cs.x86.X86_OP_IMM:
                continue
            for op in ins.operands:
                if op.type == cs.x86.X86_OP_REG and self.reg32(op.reg) == "esp":
                    anyesc = argesc = True
                    at.append(k)
                    esc.add(k)
        # Blocks that run before any pointer to the incoming arguments exists: not reachable
        # from a block holding one of the instructions above (that block itself is not one of
        # them). There, as in a function without such an instruction, no callee and no pointer
        # reaches an argument cell (Exec.version). Plain frames only (PRE_ARGS, 2026-12-04).
        self.pre_args = set()
        if argesc and PRE_ARGS[0] and all(d is not None for d in depth):
            block_of = {i: b for b, blk in enumerate(self.blocks) for i in blk}
            late, todo = set(), [block_of[k] for k in at if k in block_of]
            while todo:
                b = todo.pop()
                if b not in late:
                    late.add(b)
                    todo.extend(self.succ[b])
            if len(at) == len([k for k in at if k in block_of]):
                self.pre_args = set(range(len(self.blocks))) - late
        self.esc_idx = frozenset(esc)
        return anyesc, argesc

    def cookie_xors(self, depth):
        """The indices of the `xor r, esp` instructions of a /GS frame, when the whole idiom is
        recognised; an empty set otherwise (every `xor r, esp` is then an escape, as before).
        The idiom reads esp as a value, but the value never becomes a pointer anybody can use:
          * prologue, once: `mov r, [A] ; xor r, esp`, then, in the same block and before any
            call, branch or other access of r, `mov [esp+c], r` into a local cell C (below the
            entry esp); after the store r is next written without being read, or the block
            reaches a call whose callee writes r before reading it on every path
            (entry_fate "written"; a call that keeps r is searched past; a call through a pointer
            is taken to read ecx at most, as everywhere here);
          * every epilogue: `mov ecx, [C]`, then, with nothing between that touches ecx and no
            call, `xor ecx, esp`, then only `add esp, imm` / `pop r` (not ecx) up to a direct
            `call T` / `jmp T`, T beginning `cmp ecx, [A]` with the
            prologue's A (`__security_check_cookie`, which compares ecx and returns or ends
            the process); at least one;
          * no other instruction addresses C as [esp+n], and there is no other `xor r, esp`.
        So esp ^ cookie exists only in r (dead after the store), in C and in ecx on the way
        into the check. C belongs to no object of the function, so a pointer to a local does
        not reach it in bounds: the assumption that already keeps an lea of a local from
        reaching the incoming arguments. (2026-12-04; mutants in --selftest-cookie.)"""
        X = self.cs.x86
        esp = X.X86_REG_ESP
        ins = self.insns
        where = {i: b for b, blk in enumerate(self.blocks) for i in blk}

        def is_reg(op, name=None):
            return op.type == X.X86_OP_REG and (name is None or ins[0].reg_name(op.reg) == name)

        def frame(op, k):  # the offset from the entry esp of a plain [esp+n] operand
            if op.type != X.X86_OP_MEM or op.mem.base != esp or op.mem.index or op.mem.segment or depth[k] is None:
                return None
            return op.mem.disp - depth[k]

        def touches(i, r):  # (reads r, writes r), sub-registers included
            rd, wr = i.regs_access()
            f = lambda regs: any(SUB.get(i.reg_name(x), (None,))[0] == r for x in regs)
            return f(rd), f(wr)

        xors = [k for k, i in enumerate(ins) if i.mnemonic == "xor" and len(i.operands) == 2
                and is_reg(i.operands[0]) and is_reg(i.operands[1], "esp")]
        pro, C, A = None, None, None
        for k in xors:
            r = ins[k].reg_name(ins[k].operands[0].reg)
            p = ins[k - 1] if k and where.get(k - 1) == where.get(k) else None
            if r not in ("eax", "ecx", "edx") or p is None or p.mnemonic != "mov" or not is_reg(p.operands[0], r):
                continue
            src = p.operands[1]
            if src.type != X.X86_OP_MEM or src.mem.base or src.mem.index or src.mem.segment:
                continue
            if pro is not None:
                return set()
            # the store of r into its cell
            s = None
            for j in range(k + 1, len(ins)):
                i = ins[j]
                if where.get(j) != where.get(k) or i.mnemonic in ("call", "ret") or i.mnemonic.startswith("j"):
                    break
                if i.mnemonic == "mov" and is_reg(i.operands[1], r) and frame(i.operands[0], j) is not None \
                        and i.operands[0].size == 4:
                    s = j
                    break
                if any(touches(i, r)):
                    break
            if s is None or frame(ins[s].operands[0], s) > -4:
                return set()
            # r is dead after the store: every byte of it overwritten (FULL_WRITE instructions
            # with a register destination, or a callee on every path) before anything reads
            # that byte. `live` is the bytes of r still holding esp ^ cookie: MSVC leaves the
            # upper three in eax across a void callee and `mov al, [mem]` (FileLoadSingleEffectType
            # 0x517f18), where reading al afterwards is no read of them. A call that keeps r
            # (entry_fate "kept"; a call through a pointer is taken to read ecx at most and to
            # keep eax and edx) does not end the search: the value is still in r behind it.
            # (Audit, 2026-12-04: a call ended it as dead, so a callee that never touches edx
            # left the value readable; and a partial write (`mov al, 0`, `sete al`) counted as
            # a write of the whole register.)
            dead, live = False, {0, 1, 2, 3}
            for j in range(s + 1, len(ins)):
                i = ins[j]
                if where.get(j) != where.get(k) or i.mnemonic == "ret" or i.mnemonic.startswith("j"):
                    break
                if i.mnemonic == "call":
                    t = self.target(i)
                    fate = ("read" if r == "ecx" else "kept") if t is None else entry_fate(self.image, t, r)
                    if fate == "kept":
                        continue
                    dead = fate == "written"
                    break
                rd, wr = i.regs_access()
                part = lambda regs: {b for x in regs for n in [SUB.get(i.reg_name(x))] if n and n[0] == r
                                     for b in range(n[2] // 8, n[2] // 8 + n[1])}
                if part(rd) & live:
                    break
                if part(wr) and i.mnemonic in FULL_WRITE and is_reg(i.operands[0]):
                    live -= part(wr)
                    if not live:
                        dead = True
                        break
            if not dead:
                return set()
            pro, C, A = k, frame(ins[s].operands[0], s), src.mem.disp & M
            store = s
        if pro is None:
            return set()
        epi, loads = set(), set()
        for k in xors:
            if k == pro:
                continue
            if not is_reg(ins[k].operands[0], "ecx"):
                return set()
            ld = None  # the load of C: the last instruction before the xor that touches ecx
            for j in range(k - 1, -1, -1):
                p = ins[j]
                if where.get(j) != where.get(k) or p.mnemonic == "call":
                    break
                if any(touches(p, "ecx")):
                    if p.mnemonic == "mov" and is_reg(p.operands[0], "ecx") and frame(p.operands[1], j) == C \
                            and p.operands[1].size == 4:
                        ld = j
                    break
            if ld is None:
                return set()
            ok = False
            for j in range(k + 1, len(ins)):
                i = ins[j]
                if where.get(j) != where.get(k):
                    break
                m, ops = i.mnemonic, i.operands
                if m == "add" and is_reg(ops[0], "esp") and ops[1].type == X.X86_OP_IMM:
                    continue
                if m == "pop" and is_reg(ops[0]) and i.reg_name(ops[0].reg) in ("ebx", "esi", "edi", "ebp"):
                    continue
                if m in ("call", "jmp") and self.target(i) is not None:
                    try:
                        head = bytes(self.image.read(self.target(i), 6))
                    except Exception:
                        head = b""
                    ok = head == b"\x3b\x0d" + A.to_bytes(4, "little")
                break
            if not ok:
                return set()
            epi.add(k)
            loads.add(ld)
        if not epi:
            return set()
        for k, i in enumerate(ins):
            if k == store or k in loads:
                continue
            if i.mnemonic.startswith("pop") or i.mnemonic == "leave":
                # a pop reads [esp], which is no operand (audit, 2026-12-04: `add esp, 4 ; pop edx`
                # read the cookie cell and `xor edx, [A]` made the frame address of it)
                if i.mnemonic != "pop" or depth[k] is None or -depth[k] < C + 4 and -depth[k] + 4 > C:
                    return set()
            for op in i.operands:
                c = frame(op, k)
                if op.type == X.X86_OP_MEM and op.mem.base == esp and not op.mem.index and depth[k] is None:
                    return set()
                if c is not None and c < C + 4 and c + max(op.size, 1) > C:
                    return set()
        return epi | {pro}

    def depths(self):
        """Bytes pushed below the entry esp before each instruction (None when unknown)."""
        cs = self.cs
        esp = cs.x86.X86_REG_ESP
        at = {0: 0}
        out = [None] * len(self.insns)
        work = [0]
        # linear walk per block, blocks in discovery order
        blocks_at = {self.blocks[b][0]: b for b in range(len(self.blocks))}
        bwork = [(0, 0)]
        seen = {}
        self.depth_exit = {}  # block -> depth after its last instruction
        while bwork:
            b, d = bwork.pop()
            if b in seen:
                continue
            seen[b] = d
            for idx in self.blocks[b]:
                ins = self.insns[idx]
                out[idx] = d
                m = ins.mnemonic
                if d is None:
                    continue
                if m == "push":
                    d += 4
                elif m == "pop":
                    d -= 4
                elif m in ("sub", "add") and ins.operands[0].type == cs.x86.X86_OP_REG and \
                        ins.operands[0].reg == esp and ins.operands[1].type == cs.x86.X86_OP_IMM:
                    d += ins.operands[1].imm * (1 if m == "sub" else -1)
                elif m == "call":
                    t = self.target(ins)
                    pop = om.callee_pop(self.image, t) if t is not None else 0
                    d = d - (pop or 0)
            self.depth_exit[b] = d
            for t in self.succ[b]:
                bwork.append((t, d))
        return out

    def reg32(self, reg):
        name = self.insns[0].reg_name(reg) if self.insns else None
        return SUB.get(name, (None,))[0]

    def liveness(self):
        """live_in[block] (set of 32-bit register names, esp excluded), computed on this side."""
        use, kill = [], []
        for bi, blk in enumerate(self.blocks):
            u, k = set(), set()
            for idx in blk:
                ins = self.insns[idx]
                m = ins.mnemonic
                reads, writes = ins.regs_access()
                rd = {self.reg32_name(r) for r in reads}
                wr = {self.reg32_name(r) for r in writes}
                full = set()
                for r in writes:
                    nm = ins.reg_name(r)
                    if nm in SUB and SUB[nm][1] == 4:
                        full.add(SUB[nm][0])
                # capstone's aggregate misses some reads (`test [mem], reg`): add the operands'
                for op in ins.operands:
                    if op.type == self.cs.x86.X86_OP_REG:
                        nm = ins.reg_name(op.reg)
                        if (op.access & 1 or op.access == 0) and nm in SUB:  # (test/cmp report access 0)
                            rd.add(SUB[nm][0])
                    elif op.type == self.cs.x86.X86_OP_MEM:
                        for r in (op.mem.base, op.mem.index):
                            if r:
                                rd.add(self.reg32_name(r))
                if m in ("xor", "sub", "sbb") and len(ins.operands) == 2 and ins.operands[0].type == 1 \
                        and ins.operands[1].type == 1 and ins.operands[0].reg == ins.operands[1].reg:
                    rd = set()
                    wr = full = {self.reg32_name(ins.operands[0].reg)}
                if m == "call":
                    ins_set = call_inputs(self.image, self.target(ins)) if self.target(ins) is not None \
                        else INDIRECT_INPUTS
                    rd |= set(ins_set)
                    wr |= {"eax", "ecx", "edx"}
                    full = {"eax", "ecx", "edx"}
                if m == "ret" or (self.kind[bi] == "tail" and idx == blk[-1]):
                    rd |= {"eax", "ecx", "edx", "ebx", "esi", "edi", "ebp"} if m != "ret" \
                        else {"eax", "edx", "ebx", "esi", "edi", "ebp"}
                rd.discard(None)
                wr.discard(None)
                u |= {r for r in rd if r not in k}
                partial = wr - full
                u |= {r for r in partial if r not in k}
                k |= full
            use.append(u - {"esp"})
            kill.append(k - {"esp"})
        live_in = [set() for _ in self.blocks]
        changed = True
        while changed:
            changed = False
            for b in reversed(range(len(self.blocks))):
                out = set()
                for s in self.succ[b]:
                    out |= live_in[s]
                new = use[b] | (out - kill[b])
                if new != live_in[b]:
                    live_in[b] = new
                    changed = True
        return live_in

    def flags_live_in(self):
        """Blocks whose entry flags may be read before any instruction overwrites them."""
        use, kill = [], []
        for blk in self.blocks:
            u = k = kcf = False  # kcf: only inc/dec wrote the flags so far (CF survives them)
            for idx in blk:
                ins = self.insns[idx]
                m = ins.mnemonic
                reads, writes = ins.regs_access()
                rn = {ins.reg_name(r) for r in reads}
                wn = {ins.reg_name(r) for r in writes}
                if m.startswith("rep"):
                    rn.discard("eflags")
                if "eflags" in rn and not k:
                    prefix = next((p for p in ("set", "cmov", "j") if m.startswith(p)), None)
                    reads_cf = prefix is None or cc_of(m, prefix) in ("b", "ae", "a", "be")
                    if not kcf or reads_cf:
                        u = True
                if m in ("inc", "dec"):
                    kcf = True
                elif "eflags" in wn or m == "call":
                    k = True
            use.append(u)
            kill.append(k)
        live = [False] * len(self.blocks)
        changed = True
        while changed:
            changed = False
            for b in reversed(range(len(self.blocks))):
                new = use[b] or (not kill[b] and any(live[t] for t in self.succ[b]))
                if new != live[b]:
                    live[b] = new
                    changed = True
        return live

    def reg32_name(self, reg):
        nm = self.insns[0].reg_name(reg)
        e = SUB.get(nm)
        return e[0] if e else None


# ---------------------------------------------------------------- product graph (tail merging, layout)
CC_NEG = {"e": "ne", "l": "ge", "g": "le", "b": "ae", "a": "be", "s": "ns", "p": "np", "o": "no"}
CC_NEG.update({v: k for k, v in list(CC_NEG.items())})
BISIM = [True]  # False: index pairing only (--no-bisim); "only": the product graph only (--bisim-only)


def cc_inverted(co, cs):
    """A GUESS, from the two condition codes alone, that our branch is the original's with
    the sense inverted (`je T ; F` laid out as `jne F ; T`). Only the pairing of the
    successors is chosen by it; Prover.branch then proves the conditions equal."""
    if co == cs or CC_SWAP.get(cs) == co:
        return False
    n = CC_NEG.get(cs)
    return n is not None and (n == co or CC_SWAP.get(n) == co)


def chain(f, b):
    """The blocks run from block b up to the next EVENT: a conditional branch, a table jump,
    a ret or a tail jump. An unconditional `jmp` inside the function and a fall-through into
    a jump target are not events (they are layout); the chain follows them."""
    seq = [b]
    while f.kind[seq[-1]] in ("jmp", "fall"):
        nxt = f.succ[seq[-1]][0]
        if nxt in seq:
            raise Unproven(f"{f.label}: a loop without a conditional branch (block {nxt})")
        seq.append(nxt)
    return seq


def unfold(o, s):
    """The product graph of two functions, as two UNFOLDED functions (views) with the same
    control-flow shape, for the index-paired proof (Prover) to run on.

    A state is a pair (original block, our block), the two entries first. Each side's code
    for the state is its chain(): its block and the blocks behind unconditional jumps and
    fall-throughs, up to the next event. The two events must be of the same kind; their
    successors are paired into new states: taken with taken and fall-through with
    fall-through (exchanged, with our condition negated, when cc_inverted guesses an
    inverted branch), table targets index by index. A state already seen is not expanded
    again. State n becomes block n of BOTH views: the same instructions as the function's
    (Func.insns is shared; a block is a list of instruction indices, and an instruction may
    now be in several blocks), successors by state number.

    Why a proof on the views is a proof on the functions. A view is the function unrolled:
    view block n runs exactly the instructions the function runs from block b to its next
    event (the skipped `jmp`s do nothing), ends in that event, and its successor for every
    outcome of the event is a state whose component on this side is the function's
    successor block for that outcome. So by induction every path of the function from its
    entry is a path of the view through the same instructions, and the other way round:
    the view computes what the function computes (it is the function with tails duplicated
    and blocks laid out again, which a compiler may do). For an inverted branch the view of
    ours has `jcc T ; F` as `jncc F ; T`: the same function again. Nothing here compares the
    two sides; Prover does, on the views, with every rule it has (it sees two functions of
    the same shape and proves every block pair, i.e. every state reached, and every edge).
    One block of a function may be in several states (a tail the other side duplicated):
    each is proved on its own, with its own entry symbols and register map. A state reached
    again along another edge or around a loop must satisfy the register map, flags, x87
    stack and esp its first predecessor fixed (Prover.exit_to): a revisit with different
    maps is UNPROVEN, there is no generalisation.

    Per-instruction facts stay the function's: Func.escape, align, jt, index, and block_of
    (known_args ends a call's cleanup search at the REAL block's end)."""
    limit = 4 * (len(o.blocks) + len(s.blocks)) + 64
    num, pairs = {}, []

    def state(bo, bs):
        n = num.get((bo, bs))
        if n is None:
            if len(pairs) >= limit:
                raise Unproven(f"product graph: more than {limit} states")
            n = num[(bo, bs)] = len(pairs)
            pairs.append((bo, bs))
        return n
    state(0, 0)
    cond_o = {b: o.cond[k] for k, b in enumerate(x for x in range(len(o.blocks)) if o.kind[x] == "jcc")}
    cond_s = {b: s.cond[k] for k, b in enumerate(x for x in range(len(s.blocks)) if s.kind[x] == "jcc")}
    chains, kinds, succs, conds, jtabs, inv = [], [], [], [[], []], {}, []
    n = 0
    while n < len(pairs):
        bo, bs = pairs[n]
        co, cs_ = chain(o, bo), chain(s, bs)
        eo, es = co[-1], cs_[-1]
        kind = o.kind[eo]
        if kind != s.kind[es]:
            raise Unproven(f"product graph: state {n} (original block {bo} at {o.insns[o.blocks[bo][0]].address:#x}, "
                           f"our block {bs} at {s.insns[s.blocks[bs][0]].address:#x}): the original runs to a "
                           f"{kind}, ours to a {s.kind[es]}")
        flip = False
        if kind == "jcc":
            (to, fo), (ts, fs) = o.succ[eo], s.succ[es]
            cco, ccs = cond_o[eo], cond_s[es]
            flip = cc_inverted(cco, ccs)
            if flip:
                ts, fs, ccs = fs, ts, CC_NEG[ccs]
            succ = [state(to, ts), state(fo, fs)]
            conds[0].append(cco)
            conds[1].append(ccs)
        elif kind == "jtab":
            jo, js = o.jtab[eo], s.jtab[es]
            if len(jo) != len(js):
                raise Unproven(f"product graph: state {n}: jump table bounds differ ({len(jo)} / {len(js)})")
            jtabs[n] = [state(x, y) for x, y in zip(jo, js)]
            succ = list(dict.fromkeys(jtabs[n]))
        else:
            succ = []
        chains.append((co, cs_))
        kinds.append(kind)
        succs.append(succ)
        inv.append(flip)
        n += 1
    views = []
    for side, f in enumerate((o, s)):
        v = copy.copy(f)
        v.real = f
        v.chains = [c[side] for c in chains]
        v.blocks = [[i for b in c[side] for i in f.blocks[b]] for c in chains]
        v.kind, v.succ, v.cond, v.jtab = list(kinds), [list(x) for x in succs], conds[side], dict(jtabs)
        v.inverted = list(inv)
        v.pairs = list(pairs)
        # pre_args is a set of the FUNCTION's block numbers; a view's block is a state. A state
        # runs before any pointer to the arguments exists only when every block of its chain
        # does. (2026-12-04 audit: the copied set was read with state numbers, and a chain of a
        # pre block followed by the block taking the argument's address counted as pre, so an
        # argument read moved across a call that received &argument was PROVEN; selftest-cookie 4.)
        v.pre_args = {n for n, c in enumerate(v.chains) if all(b in f.pre_args for b in c)}
        seen, order = set(), []
        stack = [(0, iter(v.succ[0]))]
        seen.add(0)
        while stack:  # reverse post-order from state 0
            b, it = stack[-1]
            for t in it:
                if t not in seen:
                    seen.add(t)
                    stack.append((t, iter(v.succ[t])))
                    break
            else:
                order.append(b)
                stack.pop()
        v.rpo = order[::-1]
        if len(seen) != len(v.blocks):
            raise Unproven("internal: product graph state not reachable")
        v.preds = collections.defaultdict(list)
        for b, ss in enumerate(v.succ):
            for t in ss:
                v.preds[t].append(b)
        views.append(v)
    return views[0], views[1]


def check_index(ctx, addr):
    """check() by the index pairing alone: the selftests choose their exact functions with
    it, so that the functions (and so the mutants) are the ones from before the product
    graph; the mutants themselves get the whole check."""
    saved, BISIM[0] = BISIM[0], False
    try:
        return check(ctx, addr)
    finally:
        BISIM[0] = saved


def prove_pair(ctx, o, s, addr, ra):
    """Prove two decoded functions equivalent: block i against block i first (the proof as
    it was), and when that fails, on the product graph (unfold). Each is a proof on its own.
    Returns (the Prover that succeeded, the two functions or views it ran on); Unproven
    otherwise (the first proof's reason, then the product graph's)."""
    first = None
    if BISIM[0] != "only":
        try:
            p = Prover(o, s, ctx.callees, addr, ra)
            p.prove()
            return p, o, s
        except Unproven as ex:
            if not BISIM[0]:
                raise
            first = ex
    try:
        vo, vs = unfold(o, s)
        p = Prover(vo, vs, ctx.callees, addr, ra)
        p.prove()
        return p, vo, vs
    except Unproven as ex:
        if first is None:
            raise
        raise Unproven(f"{first} [product graph: {ex}]")



# ---------------------------------------------------------------- symbolic execution
class Unsupported(Unproven):
    pass


class Result:
    pass


PRE_NOESC = frozenset({"noesc"})
PRE_REGS_ALIGNED = ["eax", "ecx", "edx", "ebx", "esi", "edi"]  # (ebp is the frame pointer there)
# nodes that are pure arithmetic of their kids: a pre-escape value stays pre-escape through them
# (a frame address cannot come out of values that were not derived from one). Not: loads of other
# kinds (fld/fild/fist), setcc, flags, adc/sbb, divisions' neighbours, rep results, xmm lanes.
PRE_OPS = frozenset({"lin", "add", "sub", "and", "or", "xor", "andn", "not", "neg", "shl", "shr", "sar", "mul",
                     "mullo", "mulhi", "sx", "zx", "lo8", "lo16", "hi8", "hi8w", "m8l", "m8h", "m16", "cdq",
                     "divq", "divr"})


class Exec:
    """Executes one block of one side from entry symbols."""

    def __init__(self, func, side, bi, entry, ctx):
        self.f, self.side, self.B, self.ctx = func, side, bi, ctx
        self.regs = dict(entry["regs"])
        self.flags = entry["flags"]
        self.stack = []  # x87, bottom first
        self.base = 0
        self.fsw = None
        self.effects = []  # effect node ids in program order
        self.barrier = mk("ver0", (bi,))
        self.since = []  # aliasing store ids since the barrier (checked per load)
        self.stores = []  # (id, addr, w) after the barrier
        self.allstores = []  # (id, addr, w) since the block start
        self.ncall = 0
        self.frame = []  # (offset, width) of every frame access
        self.callinfo = {}  # callargs effect -> registers its callee reads
        self.callesp = []  # esp offset (from the entry esp) at each call
        self.cs = func.cs
        self.aligned = getattr(ctx, "aligned", False)
        self.leaks = set()  # aligned mode: "args" / "local", a frame address used as a value
        self.jaddr = None
        # a block ending in a two-level table jump: its byte table (address, the N bytes)
        tab = func.jt.get(func.insns[func.blocks[bi][-1]].address)
        self.jtb = (tab[2], bytes(func.image.read(tab[2], tab[1]))) if tab and tab[2] is not None else None
        self.jtbytes = set()  # the indices the byte table was read with
        self.xmm = {}  # xmm register -> four 32-bit cells, written in this block since the last call
        self.nxcall = 0  # calls so far in the block
        self.eh = []  # EH handler stubs used as immediates, in program order
        self.al16 = set()  # `al16` facts: addresses a movaps requires to be 16-aligned
        self.upop = getattr(ctx, "upop", {}).get(side, {})  # aligned mode: solved unknown stack effects
        # pre-escape facts (see "Pointers that predate the frame's escape"): pq_ent maps the entry
        # nodes known to be pre-escape to the set of entry registers their preness needs (a
        # frozenset; empty in a proof, where the facts are settled), pq_fresh the loads and call
        # results made while no frame address could have escaped; esc_now: a frame address may have
        # escaped by now (on some path into this point). None: the machinery is off for this run.
        self.pq_ent = self.pq_fresh = None
        self.esc_now = True
        self.pq_sym = False  # analysis run: the entry facts are symbolic
        self._rq = {}
        pq = entry.get("pq")
        if pq is None:
            facts = (getattr(ctx, "pre", None) or {}).get(side)
            if facts is not None and PREESC[0]:
                pq = ({entry["regs"][r]: frozenset() for r in facts["pre_in"][bi]
                       if INFO[entry["regs"][r]][0] == "in"}, facts["esc_in"][bi])
        else:
            self.pq_sym = True
        if pq is not None:
            self.pq_ent, esc_in = pq
            self.pq_fresh = {}
            self.esc_now = bool(esc_in)

    # --- register access
    def rd_reg(self, name):
        full, w, sh = SUB[name]
        v = self.regs[full]
        if w == 4:
            return v
        op, params, kids = INFO[v]
        if w == 2:
            if op == "m16":
                return kids[1]
            return mk("lo16", (), (v,))
        if sh == 0:
            if op == "m8l":
                return kids[1]
            return mk("lo8", (), (v,))
        if op == "m8h":
            return kids[1]
        if op == "m16":
            return mk("hi8w", (), (kids[1],))
        return mk("hi8", (), (v,))

    def wr_reg(self, name, val):
        full, w, sh = SUB[name]
        if w == 4:
            self.regs[full] = val
        elif w == 2:
            self.regs[full] = mk("m16", (), (self.regs[full], val))
        elif sh == 0:
            self.regs[full] = mk("m8l", (), (self.regs[full], val))
        else:
            self.regs[full] = mk("m8h", (), (self.regs[full], val))

    # --- memory
    def addr(self, op):
        mem = op.mem
        if mem.segment:
            # fs:[disp] (the SEH chain, fs:[0]) is a separate address space: the symbol FSB plus
            # the displacement, nothing else (no base or index register, no other segment)
            if mem.segment != self.cs.x86.X86_REG_FS or mem.base or mem.index or mem.disp != 0:
                raise Unsupported(f"segment override at an operand")
            return add(const(mem.disp), FSB)
        a = const(mem.disp)
        if mem.base:
            a = add(a, self.regs[self.f.reg32_name(mem.base)])
        if mem.index:
            a = add(a, scale(self.regs[self.f.reg32_name(mem.index)], mem.scale))
        return a

    def alias(self, a1, w1, a2, w2):
        esc = self.ctx.escape
        if esc and self.pq_ent is not None and not self.pq_sym:
            # a pointer that predates every frame escape cannot point into the frame (PREESC)
            t1, t2 = decomp(a1)[0], decomp(a2)[0]
            f1, f2 = has_fb(t1), has_fb(t2)
            if f1 != f2:
                t = t2 if f1 else t1
                if t and all(self.preq(k) is not None for k in t):
                    esc = False
        return may_alias(a1, w1, a2, w2, esc, getattr(self.ctx, "imgrule", False))

    def fresh_req(self):
        """The preness requirement of a value loaded from memory / returned by a call NOW: None
        (not pre-escape) when a frame address may have escaped on some path into this point, else
        the empty set (a proof: the facts are settled) or {"noesc"} (analysis: it holds when no
        frame address escaped before the block)."""
        if self.esc_now:
            return None
        return PRE_NOESC if self.pq_sym else frozenset()

    def preq(self, n):
        """The entry registers (and "noesc") whose preness makes the value n pre-escape (it
        cannot be a frame address nor derived from one); None when it may be. Constants, entry
        symbols the facts name, loads and call results made before any escape, and pure
        arithmetic of such values (PRE_OPS) are pre-escape; everything else is not."""
        c = self._rq
        r = c.get(n, 0)
        if r != 0:
            return r
        op, params, kids = INFO[n]
        if n in self.pq_ent:
            r = self.pq_ent[n]
        elif n in self.pq_fresh:
            r = self.pq_fresh[n]
        elif op == "c":
            r = frozenset()
        elif op in PRE_OPS:
            r = frozenset()
            for k in kids:
                kr = self.preq(k)
                if kr is None:
                    r = None
                    break
                r = r | kr
        else:
            r = None
        c[n] = r
        return r

    def leak(self, v):
        """Aligned mode: a value holding a frame address is read as a VALUE (not as the base of
        a memory operand): pointers may now reach that region."""
        if self.aligned:
            for k in decomp(v)[0]:
                if k == ESP0:
                    self.leaks.add("args")
                    self.esc_now = True  # (aligned frames: the escape point is the leak, value-flow)
                elif INFO[k][0] == "algn":
                    self.leaks.add("local")
                    self.esc_now = True

    def note_frame(self, a, w):
        t, c = decomp(a)
        if self.aligned and has_fb(t):
            self.frame.append((a, w))
            p = pure(a)
            te, ce = decomp(self.regs["esp"])
            al = [k for k in te if INFO[k][0] == "algn"]
            if set(te) == {ESP0} and te[ESP0] == 1:
                mode = "entry"  # before the `and esp`, or after `mov esp, ebp`
            elif len(al) == 1 and te[al[0]] == 1 and all(k == al[0] or INFO[k][0] == "upop" for k in te):
                mode = "aligned"  # esp = A + c (+ unknown stack effects of earlier calls)
            else:
                raise Unsupported("frame access with esp unknown")
            if p is not None and p[0] == ESP0:
                # an entry-region cell: at or above esp, or (aligned) at or above the esp the
                # `and` started from. A <= that esp (the `and` only clears bits), so the entry
                # region is disjoint from the aligned region [.., A).
                if p[1] < (sx(ce, 32) if mode == "entry" else -INFO[al[0]][1][1]):
                    raise Unsupported("entry-frame access below esp / below the pre-alignment esp")
                return
            if p is not None:
                if mode == "entry":
                    raise Unsupported("aligned-frame access outside the aligned frame's lifetime")
                if p[1] + w > 0:
                    raise Unsupported("aligned-frame access at or above the aligned base")
            if t == te and sx(c - ce, 32) < 0:
                raise Unsupported("frame access below esp (aligned frame)")
            # (a frame address with other terms than esp's, e.g. a pointer taken before a call
            # with an unknown stack effect, is not checked against esp)
            return
        if ESP0 in t:
            self.frame.append((a, w))
            if set(t) == {ESP0}:
                # a cell below the stack pointer is not this function's to keep (an exception
                # frame or APC may overwrite it): the second audit's `add esp, 8` -> `add esp,
                # 0xc` / `or esp, 8` in the ebp-framed PCSetQualityLevel left [ebp-4] below esp
                # and stayed PROVEN
                te, ce = decomp(self.regs["esp"])
                if set(te) != {ESP0} or sx(c, 32) < sx(ce, 32):
                    raise Unsupported("frame access below esp, or esp unknown")

    def version(self, a, w):
        if arg_cell(a) or (self.B in getattr(self.f, "pre_args", ()) and not self.aligned
                           and not self.f.align and arg_cell(a, pre=True)):
            parts = [mk("ver0", (self.B,))]
            # Only a store through the frame can be to this cell: no pointer to the incoming
            # arguments exists here (the premise of arg_cell and of pre_args), so a store through
            # any other address (`[esi+0x10]`, a global) is to something else (ARG_STORES,
            # 2026-12-04: FileLoadSingleEffectType reads `version` before or after
            # `effect->listid = list`).
            src = [x for x in self.allstores if has_fb(decomp(x[1])[0])] if ARG_STORES[0] else self.allstores
        else:
            parts = [self.barrier]
            src = self.stores
        for sid, sa, sw in src:
            if self.alias(a, w, sa, sw):
                parts.append(sid)
        if len(parts) > 1:
            return mk("ver", (), tuple(parts[:1]) + tuple(sorted(parts[1:])))
        # No aliasing store: the barrier, or for an incoming-argument cell (no callee can reach
        # it) the block-entry memory. Returning the barrier there made an argument read after a
        # call differ from the same read before it (2026-12-03: ShaderGenWriteHeader).
        return parts[0]

    def load(self, a, w, kind="ld"):
        if kind == "sld":
            # an SSE load: a constant-pool cell of .rdata compares by VALUE (as for fld), as a
            # lane (never equal to an x87 constant); anything else is a plain 4-byte load
            if is_const(a):
                sec = self.f.image.section(cval(a))
                if sec is not None and sec[0] == ".rdata":
                    return mk("sconstmem", (w, bytes(self.f.image.read(cval(a), w))))
            kind = "ld"
        if kind == "fld" and is_const(a):
            sec = self.f.image.section(cval(a))
            if sec is not None and sec[0] == ".rdata":
                # an immutable constant-pool float: its value, not its address
                return mk("fconstmem", (w, bytes(self.f.image.read(cval(a), w))))
        if kind == "ld" and w == 1 and self.jtb is not None:
            t, c = decomp(a)
            if c == self.jtb[0] and list(t.values()) == [1]:
                # the byte table of this block's table jump, read at i + B: the value B[i] as a
                # function of i, by the table's CONTENT (read-only bytes). Valid for i < N only:
                # Prover.jt_side proves that for the jump's index and refuses any other index.
                i = next(iter(t))
                self.jtbytes.add(i)
                return mk("jtbyte", (self.jtb[1],), (i,))
        self.note_frame(a, w)
        n = mk(kind, (w,), (a, self.version(a, w)))
        if kind == "ld" and self.pq_ent is not None:
            r = self.fresh_req()
            if r is not None:
                self.pq_fresh[n] = r
            elif n in self.pq_fresh:
                # the same load again AFTER an escape (hash-consing: the model says the cell still holds
                # the value): by the rule a reload after the escape is not pre-escape, so the node
                # stops being pre-escape for the rest of the block (conservative; not retroactive)
                del self.pq_fresh[n]
                self._rq.clear()
        return n

    def store(self, a, w, v):
        self.note_frame(a, w)
        sid = mk("st", (w,), (a, v))
        self.effects.append(sid)
        self.stores.append((sid, a, w))
        self.allstores.append((sid, a, w))

    def barrier_effect(self, node):
        self.effects.append(node)
        self.barrier = node
        self.stores = []

    # --- operands
    def rd(self, op, w=None):
        t = op.type
        if t == self.cs.x86.X86_OP_REG:
            name = self.f.insns[0].reg_name(op.reg)
            if self.aligned and name in SUB:
                self.leak(self.regs[SUB[name][0]])
            return self.rd_reg(name)
        if t == self.cs.x86.X86_OP_IMM:
            width = w or op.size
            v = op.imm & (M if width == 4 else (1 << (8 * width)) - 1)
            if width == 4 and is_eh_stub(self.f.image, v):
                self.eh.append(v)  # an EH handler address: Prover.block pairs and compares them
            return const(v)
        if t == self.cs.x86.X86_OP_MEM:
            return self.load(self.addr(op), op.size)
        raise Unsupported("operand type")

    def wr(self, op, val):
        if op.type == self.cs.x86.X86_OP_REG:
            self.wr_reg(self.f.insns[0].reg_name(op.reg), val)
        elif op.type == self.cs.x86.X86_OP_MEM:
            self.store(self.addr(op), op.size, val)
        else:
            raise Unsupported("write to non-lvalue")

    # --- x87
    def need(self, n):
        while len(self.stack) <= n:
            self.stack.insert(0, mk("fin", (self.B, self.base)))
            self.base += 1

    def st(self, i):
        self.need(i)
        return self.stack[-1 - i]

    def set_st(self, i, v):
        self.need(i)
        self.stack[-1 - i] = v

    def fpush(self, v):
        self.stack.append(v)
        if len(self.stack) - self.base > 8 + self.ncall:  # every call pushes a phantom `cf`
            raise Unsupported("x87 stack overflow")

    def fpop(self):
        self.need(0)
        return self.stack.pop()

    def fnorm(self):
        """(net pushes, values top-first) with the untouched entry values stripped from the
        bottom: the value at exit depth i sits at entry depth i - net, so it is untouched only
        when it is fin(i - net) (an audit found `fstp st(1)` proven equal to `fstp st(0)` when
        the strip compared against fin(i))."""
        top = self.stack[::-1]
        net = len(self.stack) - self.base
        while top and len(top) - 1 - net >= 0 and top[-1] == mk("fin", (self.B, len(top) - 1 - net)):
            top.pop()
        return (net, tuple(top))

    # --- the block
    def run(self):
        blk = self.f.blocks[self.B]
        escidx = self.f.esc_idx if self.pq_ent is not None and not self.aligned else ()
        for idx in blk:
            ins = self.f.insns[idx]
            if idx in escidx:
                self.esc_now = True  # from this instruction on a frame address may be in a register or in memory
            self.step(ins)
        if self.f.kind[self.B] == "tail":
            t = self.f.target(self.f.insns[blk[-1]])
            inp = call_inputs(self.f.image, t)
            args = mk("callargs", (self.ncall,), tuple(snap(self.regs[r]) for r in ARG_REGS)
                      + (self.x87args(), self.xmmargs()))
            self.effects.append(args)
            self.callinfo[args] = inp
            node = mk("tail", (), (mk("callt", (t,)),))
            self.barrier_effect(node)
        res = Result()
        res.regs, res.flags, res.effects = self.regs, self.flags, self.effects
        res.fnorm = self.fnorm()
        res.frame = self.frame
        res.callinfo = self.callinfo
        res.callesp = self.callesp
        res.leaks = self.leaks
        res.xmm, res.al16 = self.xmmargs(), self.al16
        res.eh = self.eh
        res.jaddr, res.jtbytes = self.jaddr, self.jtbytes
        res.taken = taken_offsets(list(self.effects) + [v for r, v in self.regs.items() if r != "esp"])
        return res

    def esp_add(self, n):
        self.regs["esp"] = add(self.regs["esp"], const(n))

    def setflags(self, name, w, kids):
        self.flags = mk("fl", (name, w), tuple(kids))

    def step(self, ins):
        m = ins.mnemonic
        ops = ins.operands
        cs = self.cs
        X = cs.x86
        h = getattr(self, "i_" + m.replace(" ", "_"), None)
        if h is not None:
            h(ins, ops)
            return
        if m.startswith("set"):
            cc = cc_of(m, "set")
            self.wr(ops[0], mk("setcc", (cc,), (self.need_flags(),)))
            return
        if m == "jmp" and ins.address in self.f.jt:
            self.jaddr = self.addr(ops[0])  # the table cell read (Prover.jumptable)
            return
        if m.startswith("j"):
            return  # terminator, handled by the prover
        if m in ("nop", "int3", "ret"):
            return
        if m.startswith("f"):
            return self.x87(ins, ops)
        if self.sse(ins, ops):
            return
        raise Unsupported(f"instruction {ins.mnemonic} {ins.op_str} at {ins.address:#x}")

    def need_flags(self):
        if self.flags is None:
            raise Unsupported("flags used with no definition in the block")
        return self.flags

    # --- integer instructions
    def i_mov(self, ins, ops):
        X = self.cs.x86
        if self.aligned and ops[0].type == X.X86_OP_REG and ops[1].type == X.X86_OP_REG and \
                {ops[0].reg, ops[1].reg} == {X.X86_REG_ESP, X.X86_REG_EBP}:
            # `mov ebp, esp` / `mov esp, ebp`: the frame pointer, not a leak (ebp is read as a
            # value nowhere else without being recorded by rd)
            name = lambda o: self.f.insns[0].reg_name(o.reg)
            if ops[0].reg == X.X86_REG_EBP:
                # only the prologue's `mov ebp, esp` (esp still the plain entry frame). A later
                # one would put an aligned-region address in ebp with no leak recorded, and
                # ebp is handed to every callee and carried opaquely across blocks.
                pe = pure(self.regs["esp"])
                if pe is None or pe[0] != ESP0:
                    raise Unsupported("mov ebp, esp inside the aligned frame")
            self.regs[name(ops[0])] = self.regs[name(ops[1])]
            return
        self.wr(ops[0], self.rd(ops[1], ops[0].size))

    def i_movzx(self, ins, ops):
        v = self.rd(ops[1])
        w = ops[1].size
        self.wr(ops[0], zext(v, w))

    def i_movsx(self, ins, ops):
        v = self.rd(ops[1])
        w = ops[1].size
        if is_const(v):
            self.wr(ops[0], const(sx(cval(v), 8 * w)))
        else:
            self.wr(ops[0], mk("sx", (w,), (v,)))

    def i_lea(self, ins, ops):
        a = self.addr(ops[1])
        if ops[0].reg != self.cs.x86.X86_REG_ESP:
            self.leak(a)
        self.wr(ops[0], a)

    def i_push(self, ins, ops):
        v = self.rd(ops[0], 4)
        self.esp_add(-4)
        self.store(self.regs["esp"], 4, v)

    def i_pop(self, ins, ops):
        v = self.load(self.regs["esp"], 4)
        self.esp_add(4)
        self.wr(ops[0], v)

    def alu(self, name, ins, ops):
        w = ops[0].size
        a, b = self.rd(ops[0]), self.rd(ops[1], w)
        if name in ("adc", "sbb"):
            f = self.need_flags()
            r = mk(name, (w,), (a, b, f))
            fl = mk("fl", (name, w), (a, b, f))
        else:
            if w == 4 and name == "add":
                r = add(a, b)
            elif w == 4 and name == "sub":
                r = add(a, b, -1)
            elif w == 4 and name in ("and", "or", "xor"):
                r = bitop(name, a, b)
            else:
                r = mk(name, (w,), (a, b))
                if a == b and name in ("xor", "sub"):
                    r = const(0)
                full = (1 << (8 * w)) - 1
                for x, y in ((a, b), (b, a)):
                    if is_const(y) and name == "or" and cval(y) == full:
                        r = y
                    elif is_const(y) and name == "and" and cval(y) == 0:
                        r = y
                    elif is_const(y) and name in ("or", "xor") and cval(y) == 0:
                        r = x
            fl = mk("fl", (name, w), (a, b))
        self.flags = fl
        self.wr(ops[0], r)

    def i_add(self, ins, ops):
        if self.aligned and ops[0].type == 1 and ops[0].reg == self.cs.x86.X86_REG_ESP and ops[1].type == 2:
            a, b = self.regs["esp"], const(ops[1].imm)  # (not a leak of the frame address)
            self.flags = mk("fl", ("add", 4), (a, b))
            self.regs["esp"] = add(a, b)
            return
        self.alu("add", ins, ops)

    def i_sub(self, ins, ops):
        if ops[0].type == 1 and ops[0].reg == self.cs.x86.X86_REG_ESP and ops[1].type == 2:
            if self.aligned:
                self.flags = mk("fl", ("sub", 4), (self.regs["esp"], const(ops[1].imm)))
            self.esp_add(-ops[1].imm)
            return
        self.alu("sub", ins, ops)

    def i_and(self, ins, ops):
        if ops[0].type == 1 and ops[0].reg == self.cs.x86.X86_REG_ESP:
            if not self.aligned:
                raise Unsupported("stack realignment (and esp)")
            # MSVC 7.1's aligned frame: `push ebp ; mov ebp, esp ; and esp, -N`. esp must be the
            # entry esp minus a known depth d and ebp must hold that very esp (so `mov esp, ebp`
            # restores the entry frame). The result is the symbol A(mask, d).
            pe = pure(self.regs["esp"])
            if ops[1].type != 2 or sx(ops[1].imm, 32) not in ALIGN_MASKS:
                raise Unsupported("stack realignment with an unrecognised mask")
            if pe is None or pe[0] != ESP0 or pe[1] > 0 or self.regs["ebp"] != self.regs["esp"]:
                raise Unsupported("stack realignment in an unrecognised frame shape")
            mask = const(ops[1].imm)
            self.flags = mk("fl", ("and", 4), (self.regs["esp"], mask))
            self.regs["esp"] = mk("algn", (sx(ops[1].imm, 32), -pe[1]))
            return
        self.alu("and", ins, ops)

    def i_or(self, ins, ops):
        self.alu("or", ins, ops)

    def i_xor(self, ins, ops):
        self.alu("xor", ins, ops)

    def i_adc(self, ins, ops):
        self.alu("adc", ins, ops)

    def i_sbb(self, ins, ops):
        self.alu("sbb", ins, ops)

    def i_cmp(self, ins, ops):
        w = ops[0].size
        self.flags = mk("fl", ("cmp", w), (self.rd(ops[0]), self.rd(ops[1], w)))

    def i_test(self, ins, ops):
        w = ops[0].size
        self.flags = mk("fl", ("test", w), (self.rd(ops[0]), self.rd(ops[1], w)))

    def incdec(self, ins, ops, d):
        w = ops[0].size
        a = self.rd(ops[0])
        old = self.flags if self.flags is not None else mk("flin", (self.B,))
        r = add(a, const(d)) if w == 4 else mk("add", (w,), (a, const(d & ((1 << 8 * w) - 1))))
        self.flags = mk("fl", ("inc" if d > 0 else "dec", w), (a, old))
        self.wr(ops[0], r)

    def i_inc(self, ins, ops):
        self.incdec(ins, ops, 1)

    def i_dec(self, ins, ops):
        self.incdec(ins, ops, -1)

    def i_neg(self, ins, ops):
        w = ops[0].size
        a = self.rd(ops[0])
        self.flags = mk("fl", ("neg", w), (a,))
        self.wr(ops[0], scale(a, -1) if w == 4 else mk("neg", (w,), (a,)))

    def i_not(self, ins, ops):
        w = ops[0].size
        a = self.rd(ops[0])
        self.wr(ops[0], add(scale(a, -1), const(-1)) if w == 4 else mk("not", (w,), (a,)))

    def shift(self, name, ins, ops):
        w = ops[0].size
        a = self.rd(ops[0])
        n = self.rd(ops[1], 1) if len(ops) > 1 else const(1)
        self.flags = mk("fl", (name, w), (a, n))
        if name == "shl" and w == 4 and is_const(n):
            r = scale(a, 1 << (cval(n) & 31))
        else:
            r = mk(name, (w,), (a, n))
        self.wr(ops[0], r)

    def i_shl(self, ins, ops):
        self.shift("shl", ins, ops)

    def i_sal(self, ins, ops):
        self.shift("shl", ins, ops)

    def i_shr(self, ins, ops):
        self.shift("shr", ins, ops)

    def i_sar(self, ins, ops):
        self.shift("sar", ins, ops)

    def i_imul(self, ins, ops):
        if len(ops) == 1:
            if ops[0].size != 4:
                raise Unsupported("imul r/m8,16")
            a, b = self.regs["eax"], self.rd(ops[0])
            self.regs["eax"] = mk("mullo", (1,), tuple(sorted((a, b))))
            self.regs["edx"] = mk("mulhi", (1,), tuple(sorted((a, b))))
            self.flags = mk("fl", ("imul1", 4), (a, b))
            return
        if ops[0].size != 4:
            raise Unsupported("imul 16-bit")
        if len(ops) == 2:
            a, b = self.rd(ops[0]), self.rd(ops[1])
        else:
            a, b = self.rd(ops[1]), self.rd(ops[2], 4)
        r = scale(a, cval(b)) if is_const(b) else scale(b, cval(a)) if is_const(a) else mk("mul", (4,), (a, b))
        self.flags = mk("fl", ("imul", 4), (a, b))
        self.wr(ops[0], r)

    def i_mul(self, ins, ops):
        if ops[0].size != 4:
            raise Unsupported("mul r/m8,16")
        a, b = self.regs["eax"], self.rd(ops[0])
        self.regs["eax"] = mk("mullo", (0,), tuple(sorted((a, b))))
        self.regs["edx"] = mk("mulhi", (0,), tuple(sorted((a, b))))
        self.flags = mk("fl", ("mul1", 4), (a, b))

    def divide(self, kind, ops):
        if ops[0].size != 4:
            raise Unsupported("div r/m8,16")
        d = self.rd(ops[0])
        hi, lo = self.regs["edx"], self.regs["eax"]
        self.regs["eax"] = mk("divq", (kind,), (hi, lo, d))
        self.regs["edx"] = mk("divr", (kind,), (hi, lo, d))
        self.flags = None

    def i_idiv(self, ins, ops):
        self.divide("s", ops)

    def i_div(self, ins, ops):
        self.divide("u", ops)

    def i_cdq(self, ins, ops):
        self.regs["edx"] = mk("cdq", (), (self.regs["eax"],))

    def i_xchg(self, ins, ops):
        a, b = self.rd(ops[0]), self.rd(ops[1])
        self.wr(ops[0], b)
        self.wr(ops[1], a)

    def i_call(self, ins, ops):
        op = ops[0]
        if op.type == self.cs.x86.X86_OP_IMM:
            tgt = mk("callt", (op.imm,))
            pop = stack_pop(self.f.image, op.imm) if self.aligned else om.callee_pop(self.f.image, op.imm)
            if pop is None and self.aligned:
                pop = self.unknown_pop()
            elif pop is None:
                pop = 0  # unknown (no ret found, indirect jump): assume cdecl; the check at `ret` catches a wrong guess
        else:
            tgt = self.rd(op, 4)
            pop = self.unknown_pop() if self.aligned else 0
        inp = call_inputs(self.f.image, op.imm) if op.type == self.cs.x86.X86_OP_IMM else INDIRECT_INPUTS
        if self.aligned and "ebp" in inp and (id(self.f.image), op.imm) in _ANALYSED:
            # the callee was analysed and reads ebp: the frame pointer is a value handed to it,
            # a leak of its region like any other read of ebp. (A callee that could not be
            # analysed is ASSUMED to treat ebp as callee-saved, see the docstring.)
            self.leak(self.regs["ebp"])
        # the x87 stack is an argument too (the CRT's _ftol/_CIsqrt/... read st0): an audit
        # mutant changed `fmul st(1)` before __ftol2 and stayed proven without it
        args = mk("callargs", (self.ncall,), tuple(snap(self.regs[r]) for r in ARG_REGS)
                  + (self.x87args(), self.xmmargs()))
        self.xmm = {}  # caller-saved: the callee leaves unknown values (xlanes) there
        self.nxcall += 1
        self.effects.append(args)
        self.callinfo[args] = inp
        self.callesp.append((self.regs["esp"], op.imm if op.type == self.cs.x86.X86_OP_IMM else None,
                             known_args(self.f, self.f.index[ins.address])))
        node = mk("call", (self.ncall,), (tgt,))
        self.ncall += 1
        self.barrier_effect(node)
        fr = self.fresh_req() if self.pq_ent is not None else None
        for r in ("eax", "ecx", "edx"):
            self.regs[r] = mk("cr", (self.B, r), (node,))
            if fr is not None:
                self.pq_fresh[self.regs[r]] = fr
        self.flags = None
        if isinstance(pop, tuple):
            self.regs["esp"] = add(self.regs["esp"], pop[0])
        else:
            self.esp_add(pop)
        # The callee may leave a float in st0: push it eagerly (a phantom when it returns none,
        # symmetric on both sides). Materialising it lazily let `call f ; fstp st(0)` prove equal
        # to `call f` alone (an x87 stack leak; audit mutant on SpecialObj::GetTransform).
        self.fpush(mk("cf", (self.B,), (node,)))

    def unknown_pop(self):
        """Aligned frames: the stack effect of a call through a pointer, or of a callee whose
        `ret N` can't be read, is the symbol upop(block, call number): the SAME symbol on both
        sides, because the two calls are compared as effects (same target, same observed
        arguments), so the callees and their stack effects are the same. No value is assumed for
        it; Prover.frame_scan solves it where the paths into a join force it."""
        u = mk("upop", (self.B, self.ncall))
        return (self.upop.get(u, u),)

    def x87args(self):
        net, top = self.fnorm()
        return mk("x87", (net,), top)

    # --- SSE: 16-byte moves only
    def xmmargs(self):
        """The xmm registers written in this block since the last call, by NAME (no renaming):
        part of a call's arguments and of the state compared at every block exit."""
        names = tuple(sorted(self.xmm))
        return mk("xmm", names, tuple(v for n in names for v in self.xmm[n]))

    def align16(self, a):
        """movaps faults (#GP) unless its memory operand is 16-aligned. Nothing to record when
        that is certain (a constant multiple of 16; the aligned frame base of a mask of -16 or
        stronger plus a multiple of 16). Otherwise the requirement is the fact al16(c mod 16,
        a - c): `a - c + (c mod 16)` is a multiple of 16. The residue is a parameter, so neither
        the slot map nor a paired global moves it; the two sides' fact sets are compared per
        block (Prover.cmp_al16)."""
        t, c = decomp(a)
        if not t:
            if c % 16:
                raise Unsupported("movaps on a misaligned constant address")
            return
        if len(t) == 1 and c % 16 == 0:
            (k, v), = t.items()
            if v == 1 and INFO[k][0] == "algn" and INFO[k][1][0] in (-16, -32, -64):
                return
        self.al16.add(mk("al16", (c & 15,), (lin(t, 0),)))

    def sse_mov(self, ins, ops, aligned):
        """movaps/movups xmm<-m128, m128<-xmm, xmm<-xmm: a copy of four 32-bit cells, so the
        memory model is the one of the 4-byte accesses (four loads taken before any of the four
        stores; each cell aliases on its own). An xmm register can only be read after a write
        in the same block and since the last call."""
        X = self.cs.x86
        if len(ops) != 2:
            raise Unsupported(f"{ins.mnemonic} form")

        def xname(o):
            n = ins.reg_name(o.reg)
            if not re.fullmatch(r"xmm[0-7]", n or ""):
                raise Unsupported(f"{ins.mnemonic} operand {n}")
            return n
        d, s_ = ops
        if d.type == X.X86_OP_MEM and s_.type == X.X86_OP_MEM:
            raise Unsupported(f"{ins.mnemonic} form")
        if s_.type == X.X86_OP_REG:
            v = self.xget(xname(s_))
        elif s_.type == X.X86_OP_MEM and s_.size == 16:
            a = self.addr(s_)
            if aligned:
                self.align16(a)
            v = tuple(self.load(add(a, const(4 * k)), 4, "sld") for k in range(4))
        else:
            raise Unsupported(f"{ins.mnemonic} form")
        if d.type == X.X86_OP_REG:
            self.xmm[xname(d)] = v
        elif d.type == X.X86_OP_MEM and d.size == 16:
            a = self.addr(d)
            if aligned:
                self.align16(a)
            for k in range(4):
                self.store(add(a, const(4 * k)), 4, v[k])
        else:
            raise Unsupported(f"{ins.mnemonic} form")

    def i_movaps(self, ins, ops):
        self.sse_mov(ins, ops, True)

    def i_movups(self, ins, ops):
        self.sse_mov(ins, ops, False)

    # --- SSE arithmetic, shuffles, scalar moves (2026-12-05)
    SSE_ARITH = {"add": "sadd", "mul": "smul", "sub": "ssub", "div": "sdiv", "min": "smin", "max": "smax"}

    def xname(self, ins, o):
        n = ins.reg_name(o.reg) if o.type == self.cs.x86.X86_OP_REG else None
        if not re.fullmatch(r"xmm[0-7]", n or ""):
            raise Unsupported(f"{ins.mnemonic} operand {ins.op_str}")
        return n

    def xlanes(self, n):
        """The lanes of xmm register n as this block finds it: the block's own value, else a
        symbol for the value it holds on entry (no call yet in the block) or that the last call
        left in it. Both are the same on the two sides: every block exit compares the registers
        the block wrote, and two equal calls leave the same registers (as for eax/ecx/edx)."""
        if not self.nxcall:
            return tuple(mk("xin", (self.B, n, k)) for k in range(4))
        # after a call with no write since: whatever the callee left (paired callees matched by
        # name may leave different contents): not readable
        raise Unsupported(f"{n} read after a call with no write since")

    def xget(self, n):
        return self.xmm[n] if n in self.xmm else self.xlanes(n)

    def xsrc(self, ins, o, packed):
        """The source operand's lanes: a register's four lanes, a 16-byte memory operand (which
        faults unless 16-aligned, like movaps) as four 4-byte loads, or for a scalar op a 4-byte
        load as lane 0 alone (the other lanes are never read)."""
        X = self.cs.x86
        if o.type == X.X86_OP_REG:
            return self.xget(self.xname(ins, o))
        if o.type != X.X86_OP_MEM:
            raise Unsupported(f"{ins.mnemonic} operand {ins.op_str}")
        a = self.addr(o)
        if packed:
            if o.size != 16:
                raise Unsupported(f"{ins.mnemonic} memory operand size {o.size}")
            self.align16(a)
            return tuple(self.load(add(a, const(4 * k)), 4, "sld") for k in range(4))
        if o.size != 4:
            raise Unsupported(f"{ins.mnemonic} memory operand size {o.size}")
        return (self.load(a, 4, "sld"),)

    def sse(self, ins, ops):
        """SSE single precision, lane-wise on the four 32-bit cells of each xmm register (see the
        docstring). Returns False for an instruction that is not one of these."""
        m = ins.mnemonic
        X = self.cs.x86
        mm = re.fullmatch(r"(add|mul|sub|div|min|max|sqrt|rcp|rsqrt)(ps|ss)", m)
        if mm:
            kind, form = mm.groups()
            packed = form == "ps"
            if len(ops) != 2:
                raise Unsupported(f"{m} form")
            dn = self.xname(ins, ops[0])
            src = self.xsrc(ins, ops[1], packed)
            if kind in ("sqrt", "rcp", "rsqrt"):
                # unary: the destination's old value is not read; scalar keeps lanes 1-3
                f = lambda x: mk("s" + kind, (), (x,))
                if packed:
                    self.xmm[dn] = tuple(f(x) for x in src)
                else:
                    self.xmm[dn] = (f(src[0]),) + tuple(self.xget(dn)[1:])
                return True
            d = self.xget(dn)
            op = self.SSE_ARITH[kind]
            if packed:
                self.xmm[dn] = tuple(mk(op, (), (d[k], src[k])) for k in range(4))
            else:
                self.xmm[dn] = (mk(op, (), (d[0], src[0])),) + tuple(d[1:])
            return True
        if m in ("xorps", "andps", "orps", "andnps", "pxor", "pand", "por", "pandn"):
            if len(ops) != 2:
                raise Unsupported(f"{m} form")
            dn = self.xname(ins, ops[0])
            src = self.xsrc(ins, ops[1], True)
            zero_idiom = (m in ("xorps", "pxor") and ops[1].type == X.X86_OP_REG
                          and ins.reg_name(ops[1].reg) == dn)
            d = src if zero_idiom else self.xget(dn)  # xor r, r never reads r's old value
            base = {"xorps": "xor", "pxor": "xor", "andps": "and", "pand": "and", "orps": "or", "por": "or"}.get(m)
            if base:
                self.xmm[dn] = tuple(bitop(base, d[k], src[k]) for k in range(4))
            else:  # andn: (~dest) & source
                self.xmm[dn] = tuple(mk("andn", (), (d[k], src[k])) for k in range(4))
            return True
        mc = re.fullmatch(r"cmp(eq|lt|le|unord|neq|nlt|nle|ord)(ps|ss)", m)
        if mc:
            pred, form = mc.groups()
            packed = form == "ps"
            if len(ops) != 2:
                raise Unsupported(f"{m} form")
            dn = self.xname(ins, ops[0])
            src = self.xsrc(ins, ops[1], packed)
            d = self.xget(dn)
            if packed:
                self.xmm[dn] = tuple(mk("scmp", (pred,), (d[k], src[k])) for k in range(4))
            else:
                self.xmm[dn] = (mk("scmp", (pred,), (d[0], src[0])),) + tuple(d[1:])
            return True
        if m == "shufps":
            if len(ops) != 3 or ops[2].type != X.X86_OP_IMM:
                raise Unsupported("shufps form")
            dn = self.xname(ins, ops[0])
            src = self.xsrc(ins, ops[1], True)
            d = self.xget(dn)
            im = ops[2].imm & 0xFF
            self.xmm[dn] = (d[im & 3], d[(im >> 2) & 3], src[(im >> 4) & 3], src[(im >> 6) & 3])
            return True
        if m in ("movhlps", "movlhps", "unpcklps", "unpckhps"):
            if len(ops) != 2:
                raise Unsupported(f"{m} form")
            dn = self.xname(ins, ops[0])
            if m in ("movhlps", "movlhps"):
                src = self.xget(self.xname(ins, ops[1]))
            else:
                src = self.xsrc(ins, ops[1], True)
            d = self.xget(dn)
            self.xmm[dn] = {"movhlps": (src[2], src[3], d[2], d[3]),
                            "movlhps": (d[0], d[1], src[0], src[1]),
                            "unpcklps": (d[0], src[0], d[1], src[1]),
                            "unpckhps": (d[2], src[2], d[3], src[3])}[m]
            return True
        if m == "movss":
            if len(ops) != 2:
                raise Unsupported("movss form")
            d, s_ = ops
            if d.type == X.X86_OP_MEM:
                if d.size != 4:
                    raise Unsupported("movss memory size")
                self.store(self.addr(d), 4, self.xget(self.xname(ins, s_))[0])
            elif s_.type == X.X86_OP_MEM:
                if s_.size != 4:
                    raise Unsupported("movss memory size")
                self.xmm[self.xname(ins, d)] = (self.load(self.addr(s_), 4, "sld"), const(0), const(0), const(0))
            else:  # register to register: lane 0 only, lanes 1-3 keep the destination's
                dn = self.xname(ins, d)
                self.xmm[dn] = (self.xget(self.xname(ins, s_))[0],) + tuple(self.xget(dn)[1:])
            return True
        if m == "cvtsi2ss":
            dn = self.xname(ins, ops[0])
            if ops[1].type == X.X86_OP_MEM and ops[1].size != 4:
                raise Unsupported("cvtsi2ss memory size")
            v = self.rd(ops[1], 4)
            self.xmm[dn] = (mk("scvtsi", (), (v,)),) + tuple(self.xget(dn)[1:])
            return True
        if m in ("cvttss2si", "cvtss2si"):
            src = self.xsrc(ins, ops[1], False)
            self.wr(ops[0], mk("s" + m, (), (src[0],)))
            return True
        if m in ("comiss", "ucomiss"):
            a = self.xget(self.xname(ins, ops[0]))
            b = self.xsrc(ins, ops[1], False)
            self.setflags("s" + m, 4, (a[0], b[0]))
            return True
        return False

    def rep(self, ins, ops, kind):
        r = self.regs
        # rep stos reads eax, ecx, edi and leaves esi alone; rep movs reads esi, edi, ecx.
        # (esi was a kid of every rep node and was replaced after it. With esi dead on both
        # sides before a rep stos, the two junk symbols made equal code UNPROVEN: Profile::
        # NewGame, once a callee further down no longer counted as reading esi, 2026-12-04.)
        stos = kind.startswith("stos")
        node = mk("rep", (self.ncall, kind), (mk("undef") if stos else r["esi"], r["edi"], r["ecx"],
                                              snap(r["eax"]) if stos else mk("undef")))
        self.ncall += 1
        self.barrier_effect(node)
        if not stos:
            r["esi"] = mk("repesi", (kind,), (node,))
        r["edi"] = mk("repedi", (kind,), (node,))
        r["ecx"] = const(0)

    def i_rep_movsd(self, ins, ops):
        self.rep(ins, ops, "movsd")

    def i_rep_movsb(self, ins, ops):
        self.rep(ins, ops, "movsb")

    def i_rep_stosd(self, ins, ops):
        self.rep(ins, ops, "stosd")

    def i_rep_stosb(self, ins, ops):
        self.rep(ins, ops, "stosb")

    def i_movsd(self, ins, ops):
        raise Unsupported("movsd without rep")

    # --- x87
    FOPS = {"fadd": "fadd", "fmul": "fmul", "fsub": "fsub", "fsubr": "fsubr", "fdiv": "fdiv", "fdivr": "fdivr"}

    def fcombine(self, name, d, s):
        if name == "fadd":
            return mk("fadd", (), (d, s))
        if name == "fmul":
            return mk("fmul", (), (d, s))
        if name == "fsub":
            return mk("fsub", (), (d, s))
        if name == "fsubr":
            return mk("fsub", (), (s, d))
        if name == "fdiv":
            return mk("fdiv", (), (d, s))
        if name == "fdivr":
            return mk("fdiv", (), (s, d))

    def x87(self, ins, ops):
        m = ins.mnemonic
        X = self.cs.x86
        sti = lambda o: int(self.f.insns[0].reg_name(o.reg)[3])
        isreg = lambda o: o.type == X.X86_OP_REG
        ismem = lambda o: o.type == X.X86_OP_MEM
        if m == "fld":
            if ismem(ops[0]):
                if ops[0].size not in (4, 8):
                    raise Unsupported("fld m80")
                self.fpush(self.load(self.addr(ops[0]), ops[0].size, "fld"))
            else:
                self.fpush(self.st(sti(ops[0])))
        elif m == "fild":
            self.fpush(self.load(self.addr(ops[0]), ops[0].size, "fild"))
        elif m == "fld1":
            self.fpush(mk("fconst", ("1",)))
        elif m == "fldz":
            self.fpush(mk("fconst", ("0",)))
        elif m in ("fst", "fstp"):
            v = self.st(0)
            if ismem(ops[0]):
                if ops[0].size not in (4, 8):
                    raise Unsupported("fst m80")
                self.store(self.addr(ops[0]), ops[0].size, mk("fst", (ops[0].size,), (v,)))
            else:
                self.set_st(sti(ops[0]), v)
            if m == "fstp":
                self.fpop()
        elif m in ("fist", "fistp"):
            v = self.st(0)
            self.store(self.addr(ops[0]), ops[0].size, mk("fist", (ops[0].size,), (v,)))
            if m == "fistp":
                self.fpop()
        elif m == "fxch":
            i = sti(ops[-1]) if ops else 1
            a, b = self.st(0), self.st(i)
            self.set_st(0, b)
            self.set_st(i, a)
        elif m == "fchs":
            self.set_st(0, mk("fchs", (), (self.st(0),)))
        elif m == "fabs":
            self.set_st(0, mk("fabs", (), (self.st(0),)))
        elif m == "fsqrt":
            self.set_st(0, mk("fsqrt", (), (self.st(0),)))
        elif re.fullmatch(r"f(add|mul|sub|subr|div|divr)p?", m):
            pop = m.endswith("p")
            name = m[:-1] if pop else m
            if ismem(ops[0]):
                if ops[0].size not in (4, 8):
                    raise Unsupported("fadd m16/32int")
                s = self.load(self.addr(ops[0]), ops[0].size, "fld")
                self.set_st(0, self.fcombine(name, self.st(0), s))
            elif len(ops) == 2:
                d, s = sti(ops[0]), sti(ops[1])
                self.set_st(d, self.fcombine(name, self.st(d), self.st(s)))
                if pop:
                    self.fpop()
            else:
                i = sti(ops[0])
                if pop:
                    self.set_st(i, self.fcombine(name, self.st(i), self.st(0)))
                    self.fpop()
                else:
                    self.set_st(0, self.fcombine(name, self.st(0), self.st(i)))
        elif re.fullmatch(r"fi(add|mul|sub|subr|div|divr)", m) and ismem(ops[0]):
            s_ = self.load(self.addr(ops[0]), ops[0].size, "fild")
            self.set_st(0, self.fcombine("f" + m[2:], self.st(0), s_))
        elif re.fullmatch(r"fu?com(p|pp)?", m):
            kind = "fucom" if m.startswith("fu") else "fcom"
            a = self.st(0)
            if m.endswith("pp"):
                b = self.st(1)
            elif ops and ismem(ops[0]):
                b = self.load(self.addr(ops[0]), ops[0].size, "fld")
            elif ops:
                b = self.st(sti(ops[0]))
            else:
                b = self.st(1)
            self.fsw = mk("fsw", (), (mk("fcmp", (kind,), (a, b)),))
            if m.endswith("pp"):
                self.fpop()
                self.fpop()
            elif m.endswith("p"):
                self.fpop()
        elif m in ("fnstsw", "fstsw"):
            if self.fsw is None:
                raise Unsupported("fnstsw without a compare in the block")
            self.wr_reg("ax", self.fsw)
        elif m == "fninit" or m.startswith(("fldcw", "fnstcw", "fstcw")):
            raise Unsupported(m)
        else:
            raise Unsupported(f"x87 {m}")


def taken_offsets(roots):
    """Offsets c of every frame address `esp0 + c` that is used as a VALUE (stored, passed,
    kept in a register) or as the base of an indexed access: address-taken stack objects."""
    out, seen = set(), set()

    def go(e, is_addr):
        if (e, is_addr) in seen:
            return
        seen.add((e, is_addr))
        op, params, kids = INFO[e]
        if op == "lin" and ESP0 in kids and (not is_addr or len(kids) > 1):
            out.add(sx(params[0], 32))
        if op == "esp0" and not is_addr:
            out.add(0)
        for i, k in enumerate(kids):
            go(k, i == 0 and op in ("ld", "fld", "fild", "st") and op != "lin")
    for r in roots:
        go(r, False)
    return out


def snap(v):
    """A register read by a call/tail jump: an undefined value (never written since the entry
    of the function: `dead`) cannot be an argument of a correct program, so both sides' junk
    compare equal."""
    return mk("undef") if INFO[v][0] == "dead" else v


def zext(v, w):
    if is_const(v):
        return const(cval(v) & ((1 << 8 * w) - 1))
    op, params, kids = INFO[v]
    if w == 1 and op == "lo8":
        return bitop("and", kids[0], const(0xFF))
    if w == 2 and op == "lo16":
        return bitop("and", kids[0], const(0xFFFF))
    return mk("zx", (w,), (v,))


def arg_cell(a, escape=None, pre=False):
    """An incoming-argument cell ([esp+4..] at entry) of a function whose frame addresses never
    escape: nothing but this function's own code can reach it, not even a callee. (Assumption:
    the caller did not leak the address of its outgoing arguments; documented in the report.)"""
    if ESCAPE_ARGS[0] and not pre:
        return False
    t, c = decomp(a)
    return set(t) == {ESP0} and 4 <= sx(c, 32) < 0x10000


IMAGES = []  # the two exes' images (Ctx)
_IN_IMAGE = {}


def in_image(c, w):
    """The constant address c (w bytes) lies in a section of either exe: never a stack cell."""
    k = (c, w)
    r = _IN_IMAGE.get(k)
    if r is None:
        r = _IN_IMAGE[k] = any(img.section(c) is not None and img.section((c + w - 1) & M) is not None for img in IMAGES)
    return r


def is_fs(a):
    return FSB in decomp(a)[0]


def may_alias(a1, w1, a2, w2, escape, imgrule=False):
    t1, c1 = decomp(a1)
    t2, c2 = decomp(a2)
    if (FSB in t1) != (FSB in t2):
        return False  # fs: memory never aliases ordinary memory or the stack, escaped or not
    if t1 == t2:
        d = sx(c2 - c1, 32)
        return -w2 < d < w1
    f1, f2 = has_fb(t1), has_fb(t2)
    if f1 and f2:
        p1, p2 = pure(a1), pure(a2)
        if p1 is not None and p2 is not None and p1[0] != p2[0]:
            # a plain cell of the aligned region against a plain cell of the entry region:
            # disjoint (Exec.note_frame admits A cells only in [esp, A) and entry cells only at
            # or above the pre-alignment esp, and A <= that esp)
            return False
        return True
    if f1 != f2:
        # a constant address inside either exe's image (.data/.bss/.rdata) is not on the stack, even
        # when a frame address has escaped (SEH frames escape through `mov fs:[0], esp`)
        tc, cc, wc = (t2, c2, w2) if f1 else (t1, c1, w1)
        if imgrule and not tc and in_image(cc, wc):
            return False
        if escape:
            return True
        t, c = (t1, c1) if f1 else (t2, c2)
        if pure(a1 if f1 else a2) is not None and sx(c, 32) < 0:
            return False  # a plain local cell cannot be reached by a pointer from elsewhere
        return True
    return True


def preesc_guard(f):
    """The shapes the pre-escape rule does not model (it is off for the function: today's answer
    everywhere): any fs: operand (SEH frames escape from the prologue on), an EH handler stub as
    an immediate, a memory operand on ebp when nothing in the function sets ebp (a callee such as
    __EH_prolog may hand back a frame pointer in it: the entry ebp would then not be the
    caller's), an unknown stack depth."""
    if not PREESC[0]:
        return False
    X = f.cs.x86
    ebp_mem = ebp_set = False
    for ins in f.insns:
        if "fs:" in ins.op_str:
            return False
        for op in ins.operands:
            if op.type == X.X86_OP_IMM and ins.mnemonic in ("mov", "push") and is_eh_stub(f.image, op.imm & M):
                return False
            if op.type == X.X86_OP_MEM and X.X86_REG_EBP in (op.mem.base, op.mem.index):
                ebp_mem = True
        if ins.mnemonic != "pop" and any(ins.reg_name(r) in ("ebp", "bp") for r in ins.regs_access()[1]):
            ebp_set = True
    if ebp_mem and not ebp_set:
        return False
    return True


def preesc_run(f, b, regs, regs_all, ctx):
    """One analysis run of block b of f from the entry registers `regs` (fresh symbols for
    regs_all): (an instruction of the block may create a frame address, {register: the entry
    registers its exit value being pre-escape needs, or None})."""
    ent = {regs[r]: frozenset({r}) for r in regs_all}
    ex = Exec(f, "c", b, {"regs": regs, "flags": mk("flin", (b,)), "pq": (ent, None)}, ctx)
    ex.run()
    return ex.esc_now, {r: ex.preq(ex.regs[r]) for r in regs_all}


def preesc_solve(f, trans, regs_all):
    """The dataflow over f's CFG from the per-block transfer functions `trans`:
      esc_in[b]  MAY: a frame address may have been created on some path into block b;
      pre_in[b]  MUST: the registers that, on every path into b, hold a value that cannot be a
                 frame address nor derived from one ("pre-escape").
    Entry block: nothing escaped, every register of regs_all pre-escape. The other blocks start
    at the top (nothing escaped, all pre-escape) and the iteration only moves down (escape up,
    pre-escape down): the maximal fixed point, which is the meet over all paths (a loop's back
    edge is a path). A requirement "noesc" holds when no frame address escaped before the block."""
    n = len(f.blocks)
    top = frozenset(regs_all)
    esc_in, pre_in = [False] * n, [top] * n
    esc_out, pre_out = [False] * n, [top] * n
    changed = True
    while changed:
        changed = False
        for b in f.rpo:
            e, p = False, top
            for q in f.preds.get(b, ()):
                e = e or esc_out[q]
                p = p & pre_out[q]
            ie, reqs = trans[b]
            oe = e or ie
            op_ = frozenset(r for r in regs_all if reqs[r] is not None
                            and all((x in p) if x != "noesc" else not e for x in reqs[r]))
            if (e, p, oe, op_) != (esc_in[b], pre_in[b], esc_out[b], pre_out[b]):
                esc_in[b], pre_in[b], esc_out[b], pre_out[b] = e, p, oe, op_
                changed = True
    return {"esc_in": esc_in, "pre_in": pre_in}


def preesc_facts(f):
    """Pointers that predate the frame's escape (PREESC), ONE side, plain frames (aligned frames:
    Prover.frame_scan gathers the same transfer functions). See preesc_solve for the facts. The
    transfer function of a block comes from ONE symbolic run of it (Exec, from fresh entry
    symbols): a register's exit value is pre-escape when it is built (PRE_OPS) from constants,
    pre-escape entry registers, and loads and call results made while no frame address had
    escaped. Returns None (the rule is off for this function) for what preesc_guard refuses, an
    aligned frame, or anything the analysis run does not support."""
    import types
    if not preesc_guard(f) or f.align:
        return None
    depths = f.depths()
    if any(d is None for d in depths):
        return None
    regs_all = [r for r in R32 if r != "esp"]
    trans = []
    try:
        for b, blk in enumerate(f.blocks):
            regs = {r: mk("in", (b, r)) for r in regs_all}
            regs["esp"] = lin({ESP0: 1}, -depths[blk[0]])
            trans.append(preesc_run(f, b, regs, regs_all, types.SimpleNamespace(escape=f.escape)))
    except (Unproven, RecursionError):
        return None
    return preesc_solve(f, trans, regs_all)


# ---------------------------------------------------------------- the prover
class Prover:
    def __init__(self, orig, ours, callees, fo, fr):
        self.o, self.s = orig, ours
        self.callees = callees
        self.fo, self.fr = fo, fr
        self.sigma = {}  # our frame offset -> orig frame offset
        self.gamma = {}  # our address-like constant -> orig one
        self.memo = {}
        self.escape = orig.escape or ours.escape
        # the constant-address rule of may_alias: only for functions with an fs: operand (an SEH
        # frame escapes from the prologue on); it is not applied elsewhere so that no earlier verdict moves
        self.imgrule = IMGRULE[0] or any(i.op_str.find("fs:") >= 0 for f in (orig, ours) for i in f.insns)
        ESCAPE_ARGS[0] = orig.escape_args or ours.escape_args
        # pre-escape facts, each side on its own CFG (None: today's alias answer on that side)
        self.pre = {}
        self.scan_trans = {}
        self.note = []
        self.strings = 0
        self.frozen = False
        self.aligned = bool(orig.align or ours.align)
        self.leaks = set()
        if self.aligned:
            for name, f in (("original", orig), ("ours", ours)):
                if len(f.align) != 1 or f.align[0][0] not in f.blocks[0]:
                    raise Unproven(f"stack realignment: {name} has {len(f.align)} `and esp` (one, in the entry block, is recognised)")
            if orig.align[0][1] != ours.align[0][1]:
                raise Unproven(f"stack realignment: masks differ ({orig.align[0][1] & M:#x} / {ours.align[0][1] & M:#x})")
            ESCAPE_ARGS[0] = True
            lo, so = self.frame_scan(orig, "original", "o")
            ls, ss = self.frame_scan(ours, "ours", "s", given=so)
            self.leaks = lo | ls
            self.upop = {"o": so, "s": ss}
            for side, f in (("o", orig), ("s", ours)):
                if side in self.scan_trans and preesc_guard(f):
                    self.pre[side] = preesc_solve(f, self.scan_trans[side], PRE_REGS_ALIGNED)
            # value-flow escape: any frame address used as a value lets pointers reach the locals
            # (and forbids a non-identity slot map); only an ENTRY-region address used as a value
            # (lea [ebp+n], ebp read as an operand) lets them reach the incoming arguments
            self.escape = bool(self.leaks)
            ESCAPE_ARGS[0] = "args" in self.leaks
        elif self.escape:
            self.pre = {"o": preesc_facts(orig), "s": preesc_facts(ours)}

    def renamable(self, kids):
        """The slot map acts on cells of the aligned region only (aligned frames), or of the
        entry-esp frame (plain frames)."""
        if self.aligned:
            return any(INFO[k][0] == "algn" for k in kids)
        return ESP0 in kids

    def frame_scan(self, f, name, side, given=None):
        """Aligned frames, one side, by one run of every block with esp/ebp carried along the
        CFG: (1) the frame addresses used as values (Exec.leak); (2) the unknown stack effects
        (Exec.unknown_pop) that the ORIGINAL's CFG forces. The original's real esp is the same
        on every path into a block (assumption: it is compiler output that addresses its locals
        through esp, so esp is static), so two paths whose modelled esp differ give a linear
        equation in the upop symbols; it is solved for one symbol (coefficient 1) and
        substituted. `push a ; call [vtbl+8]` on one arm of an `if` gives upop = 4; a cdecl
        `call [p] ; add esp, 8` in a loop gives upop = 0. What is not forced stays a symbol:
        cells addressed through esp after such a call are `A + c + upop`, exact against each
        other, may-alias against every other frame cell, never renamed.
        OUR side solves nothing: it is run with the original's solution (`given`; the symbols
        are shared call by call), and a join whose paths then disagree is UNPROVEN. So nothing
        is assumed about our code's stack discipline (a mutant dropping a cdecl cleanup on one
        arm would otherwise have "solved" its callee into popping the arguments).
        A symbol must not survive into a block from which its call can run again (the name
        would then stand for two executions)."""
        import types
        sub = dict(given or {})
        ctx = types.SimpleNamespace(escape=True, aligned=True, upop={side: sub} if given is not None else {})

        def ap(e):
            for _ in range(200):
                t, c = decomp(e)
                hit = [k for k in t if k in sub]
                if not hit:
                    return e
                out = lin({k: v for k, v in t.items() if k not in sub}, c)
                for k in hit:
                    out = add(out, scale(sub[k], t[k]))
                e = out
            raise Unproven(f"{name}: stack effects not solvable")
        pos = {b: i for i, b in enumerate(f.rpo)}
        entry = {0: (ESP0, mk("in", (0, "ebp")))}
        leaks = set()
        trans = {}  # pre-escape analysis: block -> transfer function (preesc_run), one run per block
        for b in f.rpo:
            if b not in entry:
                raise Unproven(f"{name}: block {b} has no processed predecessor")
            regs = {r: mk("in", (b, r)) for r in R32}
            regs["esp"], regs["ebp"] = ap(entry[b][0]), entry[b][1]
            try:
                if PREESC[0] and trans is not None:
                    ent = {regs[r]: frozenset({r}) for r in PRE_REGS_ALIGNED}
                    ex = Exec(f, side, b, {"regs": regs, "flags": mk("flin", (b,)), "pq": (ent, None)}, ctx)
                    res = ex.run()
                    trans[b] = (ex.esc_now, {r: ex.preq(ex.regs[r]) for r in PRE_REGS_ALIGNED})
                else:
                    res = Exec(f, side, b, {"regs": regs, "flags": mk("flin", (b,))}, ctx).run()
            except Unproven as e:
                raise Unproven(f"{name} block {b} ({f.insns[f.blocks[b][0]].address:#x}): {e}")
            leaks |= res.leaks
            for t in f.succ[b]:
                if t not in entry:
                    entry[t] = (res.regs["esp"], res.regs["ebp"])
                    continue
                td, cd = decomp(add(ap(entry[t][0]), ap(res.regs["esp"]), -1))
                if not td and cd == 0:
                    continue
                cand = [k for k, v in td.items() if INFO[k][0] == "upop" and v in (1, M)]
                if given is not None or len(cand) == 0 or any(INFO[k][0] != "upop" for k in td):
                    raise Unproven(f"{name}: block {b} -> {t}: stack depth differs between paths")
                pick = max(cand, key=lambda k: (pos[INFO[k][1][0]], INFO[k][1][1]))
                rest = lin({k: v for k, v in td.items() if k != pick}, cd)
                val = scale(rest, -1 if td[pick] == 1 else 1)
                if is_const(val) and (sx(cval(val), 32) < 0 or cval(val) % 4):
                    raise Unproven(f"{name}: block {b} -> {t}: a callee's stack effect would be {sx(cval(val), 32)}")
                sub[pick] = val
        sub = {k: ap(v) for k, v in sub.items()}
        # reachability (one or more edges)
        reach = {b: set(f.succ[b]) for b in range(len(f.blocks))}
        changed = True
        while changed:
            changed = False
            for b in reach:
                new = set().union(*[reach[t] for t in reach[b]]) - reach[b] if reach[b] else set()
                if new:
                    reach[b] |= new
                    changed = True
        for b in entry:
            for k in decomp(ap(entry[b][0]))[0]:
                if INFO[k][0] == "upop" and INFO[k][1][0] in reach[b]:
                    raise Unproven(f"{name}: an unknown callee stack effect (block {INFO[k][1][0]}) is live around a loop")
        if len(trans) == len(f.blocks):
            self.scan_trans[side] = [trans[b] for b in range(len(f.blocks))]
        return leaks, sub

    # --- renaming of our expressions into the original's names
    def ren(self, e):
        r = self.memo.get(e)
        if r is not None:
            return r
        op, params, kids = INFO[e]
        if op == "c":
            r = const(self.gamma.get(params[0], params[0]))
        elif op == "callt":
            r = mk("callt", (self.gamma.get(params[0], params[0]),))
        elif op == "lin":
            nk = [self.ren(k) for k in kids]
            c = params[0]
            if has_fb(kids):
                c = self.sigma.get(c, c) if self.renamable(kids) else c
            else:
                c = self.gamma.get(c, c)
            t = {}
            for k, co in zip(nk, params[1]):
                tt, cc = decomp(k)
                for x, y in tt.items():
                    t[x] = (t.get(x, 0) + y * co) & M
                c += cc * co
            r = lin(t, c)
        elif kids:
            r = rebuild(op, params, tuple(self.ren(k) for k in kids))
        else:
            r = e
        self.memo[e] = r
        return r

    def diff(self, a, b):
        """First differing leaf pair of two expression ids, or None when equal."""
        if a == b:
            return None
        oa, pa, ka = INFO[a]
        ob, pb, kb = INFO[b]
        if oa != ob:
            return ("x", a, b)
        if oa == "c":
            return ("const", pa[0], pb[0], False)
        if oa == "callt":
            return ("callt", pa[0], pb[0])
        if oa == "lin":
            if ka == kb:
                if has_fb(ka) and not self.renamable(ka):
                    return ("x", a, b)  # an entry-region cell of an aligned frame never moves
                return ("const", pa[0], pb[0], has_fb(ka)) if pa[1] == pb[1] else ("x", a, b)
        if oa == "lin" and LIN_CROSS[0] and ka != kb and len(ka) == len(kb) and pa[0] == pb[0]:
            # The same for a linear form. Terms are sorted by node id, and a term of ours still
            # holding an unrenamed data address can sort to another position than the original's
            # (FPSPlayer::PickupCounter: `ld(4*ld(..) + 0x605a54) + ld(esi+0x1398)` against
            # `ld(esi+0x1398) + ld(4*ld(..) + 0x60767c)`), so the positional compare met two
            # unrelated terms and learned nothing. Pair the terms present on both sides (with
            # equal coefficients); when exactly one term is left on each side, with equal
            # coefficients, diff that pair. Only which pair is proposed to learn() changes; its
            # checks and the frozen second pass, which requires equality, are untouched.
            # 2026-12-06, LIN_CROSS.
            ca, cb = dict(zip(ka, pa[1])), dict(zip(kb, pb[1]))
            ra = [k for k in ka if cb.get(k) != ca[k]]
            rb = [k for k in kb if ca.get(k) != cb[k]]
            if len(ra) == 1 and len(rb) == 1 and ca[ra[0]] == cb[rb[0]]:
                d = self.diff(ra[0], rb[0])
                if d is not None and d[0] != "x":
                    return d
            elif PROBE[0] and 1 < len(ra) == len(rb) <= 3:
                # several terms left on each side (two data addresses of ours unrenamed): which
                # one pairs with which is not given by the ids. Propose the first pair (equal
                # coefficients) that learn() would accept.
                for x in sorted(ra, key=expr_size):
                    for y in sorted(rb, key=expr_size):
                        if ca[x] == cb[y] and INFO[x][0] == INFO[y][0]:
                            d = self.diff(x, y)
                            if d is not None and d[0] != "x" and self.learnable(d):
                                return d
        if oa == "ver" and VER_CROSS[0] and ka != kb and len(ka) == len(kb) and pa == pb:
            # A memory version is its base and the stores since, sorted by node id: stores of ours
            # holding an unrenamed constant sit at other positions than the original's, so the
            # positional compare below met two unrelated stores (the cookie store of one side
            # against another store of the other) and proposed a slot pair that was not the
            # difference. Pair the stores the two sides do not share, the smallest first (a
            # structural order: the size of the expression, not its id), and propose the first
            # constant pair found. Only which pair is proposed changes.
            ra = sorted((collections.Counter(ka[1:]) - collections.Counter(kb[1:])).elements(), key=expr_size)[:4]
            rb = sorted((collections.Counter(kb[1:]) - collections.Counter(ka[1:])).elements(), key=expr_size)[:4]
            cands = []
            for x, y in ([(ka[0], kb[0])] if ka[0] != kb[0] else []) + [(x, y) for x in ra for y in rb if INFO[x][0] == INFO[y][0]]:
                d = self.diff(x, y)
                if d is not None and d[0] != "x":
                    if not PROBE[0] or self.learnable(d):
                        return d
                    cands.append(d)
            if cands:
                return cands[0]
        if len(ka) != len(kb) or pa != pb:
            return ("x", a, b)
        orders = [(ka, kb)]
        if (oa in COMM or (oa == "fl" and pa[0] in FL_COMM)) and len(ka) == 2:
            # One operand already equal crosswise: the difference is in the other pair. (Operands
            # are sorted by node id, and a constant of ours renamed to the original's can sort to
            # the other side: `antinode_reverse_time + antinode_time` in
            # AISysCheckAntinode_Rectangle paired the known constant with the unknown one and
            # nothing could be learned. Only which pair is proposed to learn() changes; the frozen
            # second pass still requires equality. 2026-12-04, COMM_CROSS.)
            if COMM_CROSS[0] and ka[0] != kb[0] and ka[1] != kb[1]:
                d = self.diff(ka[0], kb[1]) if ka[1] == kb[0] else self.diff(ka[1], kb[0]) if ka[0] == kb[1] else None
                if d is not None and d[0] != "x":
                    return d
            orders.append((ka, (kb[1], kb[0])))
        if PROBE[0] and len(orders) == 2:
            # a commutative node with both operands differing (two constants of ours unrenamed):
            # the operand pairing is not given by the ids. Propose the first constant pair, over both
            # pairings, that learn() would accept.
            cands = []
            for xs, ys in orders:
                for x, y in zip(xs, ys):
                    d = self.diff(x, y)
                    if d is not None and d[0] != "x" and d not in cands:
                        cands.append(d)
            if len(cands) > 1:
                for d in cands:
                    if self.learnable(d):
                        return d
        first = None
        for xs, ys in orders:
            for x, y in zip(xs, ys):
                d = self.diff(x, y)
                if d is not None:
                    if d[0] != "x":
                        return d
                    first = first or d
                    break
        return first or ("x", a, b)

    def learnable(self, d):
        """Whether learn(d) would succeed now, leaving no trace: learn() run on a snapshot of the
        maps and put back. Used only to choose among several proposals (diff's *_CROSS branches);
        the proposal that is finally made still goes through learn() itself."""
        if self.frozen:
            return False
        gamma, sigma, strings = dict(self.gamma), dict(self.sigma), self.strings
        try:
            return self.learn(d)
        finally:
            self.gamma, self.sigma, self.strings = gamma, sigma, strings
            self.memo.clear()

    def learn(self, d):
        if self.frozen:
            return False
        kind = d[0]
        if kind == "const":
            _, vo, vr, frame = d
            if frame:
                if sx(vo, 32) >= 0 or sx(vr, 32) >= 0:
                    return False  # incoming arguments and the return address never move
                if vr in self.sigma or vo in self.sigma.values():
                    return False
                self.sigma[vr] = vo
                self.memo.clear()
                return True
            so, sr = self.o.image.section(vo), self.s.image.section(vr)
            if so is None or sr is None:
                return False
            if so[0] == ".text" and sr[0] == ".text":
                # a function pointer: a matched pair of functions, or functions with the same code
                if not (self.callees.same_target(vo, vr) or self.callees.equal(vo, vr)
                        or self.eh_handler(vo, vr)):
                    return False
                if vr in self.gamma or vo in self.gamma.values():
                    return False
                self.gamma[vr] = vo
                self.memo.clear()
                return True
            if vr in self.gamma or vo in self.gamma.values():
                return False
            why = self.callees.field_ok(vo, vr, self.fo, self.fr)
            if why is not None and why.endswith("]"):
                why = None  # stricter than offsetmatch: no negative / past-the-end anchors (tagged for review there)
            if why is None and not self.same_string(vo, vr):
                return False
            self.gamma[vr] = vo
            self.memo.clear()
            return True
        if kind == "callt":
            _, vo, vr = d
            if vr in self.gamma or vo in self.gamma.values():
                return False
            if self.callees.same_target(vo, vr) or self.callees.equal(vo, vr):
                self.gamma[vr] = vo
                self.memo.clear()
                return True
        return False

    def eh_handler(self, vo, vr):
        """Two C++ exception handler stubs of an SEH frame (the address a prologue pushes before
        `mov fs:[0], esp`): `mov eax, FuncInfo ; jmp __CxxFrameHandler` on both sides, the same
        handler routine, and FuncInfo structures (VC7.1: magic, maxState, unwind map, try
        blocks, IP map) that agree: same magic and state count, no try blocks, no IP map, and
        per state the same previous state and an unwind action that is either absent on both
        sides or a funclet pair proved equivalent here (a nested proof of the two funclets as
        functions: ebp is their input, the parent's frame)."""
        key = (vo, vr)
        cache = self.__dict__.setdefault("eh_cache", {})
        if key not in cache:
            saved = ESCAPE_ARGS[0]
            try:
                cache[key] = self._eh_handler(vo, vr)
            except Exception:
                cache[key] = False
            finally:
                ESCAPE_ARGS[0] = saved
        return cache[key]

    def _eh_handler(self, vo, vr):
        import struct
        info = []
        for img, v in ((self.o.image, vo), (self.s.image, vr)):
            b = bytes(img.read(v, 10))
            if b[0] != 0xB8 or b[5] != 0xE9:
                return False
            fi = struct.unpack("<I", b[1:5])[0]
            jt = (v + 10 + struct.unpack("<i", b[6:10])[0]) & M
            hdr = struct.unpack("<7I", bytes(img.read(fi, 28)))
            info.append((fi, jt, hdr))
        (fo_, jo, ho), (fr_, jr, hr) = info
        no, ns = lib_names()
        if not (no.get(jo) == ns.get(jr) == "___CxxFrameHandler"):
            return False
        if ho[0] != 0x19930520 or hr[0] != ho[0] or ho[1] != hr[1] or ho[1] > 64:
            return False
        if ho[3] or hr[3] or ho[5] or hr[5]:  # try blocks, IP-to-state map: not modelled
            return False
        n = ho[1]
        um_o = struct.unpack("<%dI" % (2 * n), bytes(self.o.image.read(ho[2], 8 * n))) if n else ()
        um_r = struct.unpack("<%dI" % (2 * n), bytes(self.s.image.read(hr[2], 8 * n))) if n else ()
        for k in range(n):
            to, ao, tr, ar = um_o[2 * k], um_o[2 * k + 1], um_r[2 * k], um_r[2 * k + 1]
            if to != tr or bool(ao) != bool(ar):
                return False
            if ao:
                fo = Func(self.o.image, ao, 0x80, "eh-orig")
                fr = Func(self.s.image, ar, 0x80, "eh-ours")
                Prover(fo, fr, self.callees, ao, ar).prove()
        return True

    def same_string(self, vo, vr):
        """Rule S (not in offsetmatch): both addresses in .rdata, holding the same non-empty
        NUL-terminated string of printable bytes (a string literal; pointer identity of two
        literals is never relied on by this code base's matched functions). Counted and reported."""
        try:
            if self.o.image.section(vo)[0] != ".rdata" or self.s.image.section(vr)[0] != ".rdata":
                return False
            a = bytes(self.o.image.read(vo, min(4096, self.o.image.section(vo)[2] - vo)))
            b = bytes(self.s.image.read(vr, min(4096, self.s.image.section(vr)[2] - vr)))
        except Exception:
            return False
        ea, eb = a.find(b"\0"), b.find(b"\0")
        if ea < 1 or ea != eb or a[:ea] != b[:eb]:
            return False
        if not all(32 <= c < 127 or c in (9, 10, 13) for c in a[:ea]):
            return False
        self.strings += 1
        return True

    def unify(self, eo, es):
        for _ in range(400):
            r = self.ren(es)
            d = self.diff(eo, r)
            if d is None:
                return True
            ORDER_USED[0] = True
            if not self.learn(d):
                return False
        return False

    def same(self, eo, es):
        return self.ren(es) == eo

    # --- effects
    def canon(self, effs):
        """Canonical topological order of an effect list (node ids), by dependence."""
        n = len(effs)
        deps = [[] for _ in range(n)]
        for j in range(n):
            for i in range(j):
                if conflict(effs[i], effs[j], self.escape, self.imgrule):
                    deps[j].append(i)
        done, order = set(), []
        while len(order) < n:
            ready = [j for j in range(n) if j not in done and all(i in done for i in deps[j])]
            j = min(ready, key=lambda k: effs[k])
            done.add(j)
            order.append(effs[j])
        return order

    def mask_calls(self, effs, mine, ref):
        """callargs effects keep only the registers the ORIGINAL's callee may read (its liveness
        over-approximates the true read-set). Our callee's read-set is not consulted: it is only
        as right as our callee is, and an audit mutant that stubbed our callee to `ret` and changed
        the caller's ecx stayed proven under the former intersection rule. The x87 stack kid is
        always kept."""
        out = []
        for x in effs:
            if INFO[x][0] == "callargs" and x in mine:
                n = INFO[x][1][0]
                keep = set(mine[x])
                for y, inp in ref.items():
                    if INFO[y][1][0] == n:
                        keep = set(inp)
                kids = INFO[x][2]
                x = mk("callargs", (n,), tuple(k if r in keep else mk("undef") for k, r in zip(kids, ARG_REGS)) + kids[len(ARG_REGS):])
            out.append(x)
        return out

    def cmp_effects(self, eo, es, info_o=None, info_s=None):
        if info_o is not None:
            eo = self.mask_calls(eo, info_o, info_o)
            es = self.mask_calls(es, info_s, info_o)
        for _ in range(400):
            if len(eo) != len(es):
                raise Unproven(f"effect count {len(eo)} against {len(es)}")
            co = self.canon(eo)
            cs = self.canon([self.ren(x) for x in es])
            if co == cs:
                return
            # the unmatched effects, in PROGRAM order of each side (the order proposals are tried in,
            # and so which slot or constant pair is learned first, must not follow node ids)
            ORDER_USED[0] = True
            pos_o, pos_s = {}, {}
            for i, x in enumerate(eo):
                pos_o.setdefault(x, i)
            for i, x in enumerate(es):
                pos_s.setdefault(self.ren(x), i)
            um_o = sorted((collections.Counter(co) - collections.Counter(cs)).elements(), key=lambda x: pos_o[x])
            um_s = sorted((collections.Counter(cs) - collections.Counter(co)).elements(), key=lambda x: pos_s[x])
            learned = False
            for strict in (True, False):
                for x in um_o:
                    for y in um_s:
                        if INFO[x][0] != INFO[y][0]:
                            continue
                        if strict and INFO[x][0] == "st" and (INFO[x][1] != INFO[y][1]
                                                              or self.ren(INFO[y][2][1]) != INFO[x][2][1]):
                            continue  # first pair stores of the same value (a cell move)
                        d = self.diff(x, y)
                        if d is not None and d[0] != "x" and self.learn(d):
                            learned = True
                            break
                    if learned:
                        break
                if learned:
                    break
            if not um_o and not um_s:
                raise Unproven("the same effects in an order that matters (conflicting stores/calls exchanged)")
            if not learned:
                raise Unproven(f"effect differs: {describe(um_o[0])}  /  {describe(um_s[0])}")
        raise Unproven("effect comparison did not converge")

    def cmp_al16(self, fo, fs):
        """The alignment requirements (Exec.align16) of the block must be the same SET of facts
        on both sides: then one side faults in the block exactly when the other does. (As for
        any faulting load, the effects done before the fault are not ordered against it.)"""
        so = set(fo)
        for _ in range(64):
            ss = {self.ren(x) for x in fs}
            if ss == so:
                return
            for x, y in ((x, y) for x in sorted(so - ss) for y in sorted(fs) if self.ren(y) not in so):
                if self.unify(x, y):
                    break
            else:
                d = sorted(so ^ ss)[0]
                raise Unproven(f"movaps alignment requirements differ ({describe(d)} on one side only)")
        raise Unproven("movaps alignment comparison did not converge")

    # --- one block pair
    def prove(self):
        """Learn the slot and constant maps in a first pass, then re-run the whole proof with
        the maps frozen: a pair learned late must also hold for everything compared earlier."""
        self.frozen = False
        self.learned_log = 0
        self.run()
        self.frozen = True
        snap_maps = (dict(self.sigma), dict(self.gamma))
        self.memo.clear()
        self.run()
        if (self.sigma, self.gamma) != snap_maps:
            raise Unproven("internal: maps changed in the verification pass")

    def run(self):
        o, s = self.o, self.s
        if len(o.blocks) != len(s.blocks):
            raise Unproven(f"{len(o.blocks)} blocks against {len(s.blocks)}")
        for b in range(len(o.blocks)):
            if o.kind[b] != s.kind[b] or o.succ[b] != s.succ[b]:
                raise Unproven(f"block {b}: control-flow shape differs "
                               f"({o.kind[b]}{o.succ[b]} / {s.kind[b]}{s.succ[b]})")
        live = o.liveness()
        self.live = live
        self.flags_live = [a or b for a, b in zip(o.flags_live_in(), s.flags_live_in())]
        entry = {}  # block -> dict(o=entry, s=entry, phi=map)
        regs0 = {r: mk("in", (0, r)) for r in R32 if r != "esp"}
        self.phi = {}
        self.entry_esp = {0: (const(0), const(0))}
        e_o = {"regs": dict(regs0, esp=ESP0), "flags": mk("flin", (0,))}
        e_s = {"regs": dict(regs0, esp=ESP0), "flags": mk("flin", (0,))}
        self.entries = {0: (e_o, e_s)}
        self.phi[0] = {r: r for r in R32 if r != "esp"}
        self.frame_o, self.frame_s = [], []
        self.taken_o, self.taken_s = set(), set()
        self.callesp_o, self.callesp_s = [], []
        self.stats = collections.Counter()
        self.res = {}
        for b in o.rpo:
            if b not in self.entries:
                raise Unproven(f"block {b}: no processed predecessor")
            try:
                self.block(b)
            except Unproven as e:
                raise Unproven(f"block {b} ({o.insns[o.blocks[b][0]].address:#x}/"
                               f"{s.insns[s.blocks[b][0]].address:#x}): {e}")
        self.check_calls()
        self.check_frame()

    def block(self, b):
        o, s = self.o, self.s
        e_o, e_s = self.entries[b]
        ro = Exec(o, "o", b, e_o, self).run()
        rs = Exec(s, "s", b, e_s, self).run()
        self.frame_o += ro.frame
        self.frame_s += rs.frame
        self.callesp_o += ro.callesp
        self.callesp_s += rs.callesp
        self.res[b] = (ro, rs)
        self.taken_o |= ro.taken
        self.taken_s |= rs.taken
        if self.aligned and not (ro.leaks | rs.leaks) <= self.leaks:
            raise Unproven("internal: a frame address escapes that the frame scan did not see")
        self.stats["effects"] += len(ro.effects)
        self.stats["insns"] += len(o.blocks[b])
        self.cmp_effects(ro.effects, rs.effects, ro.callinfo, rs.callinfo)
        self.cmp_al16(ro.al16, rs.al16)
        # EH handler stubs used as constants: every pair, equal values or not, must pass the FuncInfo
        # comparison (an equal value on both sides names a different stub in each exe)
        if len(ro.eh) != len(rs.eh):
            raise Unproven("EH handler constants: a different number on the two sides")
        for vo, vr in zip(ro.eh, rs.eh):
            if not self.eh_handler(vo, vr):
                raise Unproven(f"EH handler {vo:#x} / {vr:#x}: the FuncInfo, unwind map or funclets differ")
        if not self.unify(ro.xmm, rs.xmm):
            raise Unproven(f"xmm registers at the block's exit: {describe(ro.xmm)}  /  {describe(rs.xmm)}")
        kind = o.kind[b]
        if kind == "jcc":
            self.branch(b, ro, rs)
        if kind == "jtab":
            self.jumptable(b, ro, rs)
        if kind in ("ret", "tail"):
            self.ret(b, ro, rs, kind)
            return
        for t in o.succ[b]:
            self.exit_to(b, t, ro, rs)

    def branch(self, b, ro, rs):
        co, cs_ = self.o.cond[self.cond_index(self.o, b)], self.s.cond[self.cond_index(self.s, b)]
        fo, fs = ro.flags, rs.flags
        if fo is None or fs is None:
            raise Unproven("branch on undefined flags")
        pairs = [(cs_, fs)]
        op, params, kids = INFO[fs]
        if op == "fl" and params[0] == "cmp" and cs_ in CC_SWAP:
            pairs.append((CC_SWAP[cs_], mk("fl", params, (kids[1], kids[0]))))
        for c, f in pairs:
            if c == co and self.unify(fo, f):
                return
        raise Unproven(f"branch condition j{co} on {describe(fo)} against j{cs_} on {describe(fs)}")

    def jumptable(self, b, ro, rs):
        """A block ending in `jmp [idx*4 + T]`. Each side on its own (jt_side): the jump reads
        the tables Func.find_table decoded, with the index the guarding `ja` of the block's only
        predecessor P left below the bound N. The two indices are the same value: Prover.branch
        proved P's conditions equal, (`a`, cmp(x, N-1)) on both sides, and x is the index on
        each side. Then: the same N, and for every i < N the two targets are the same block
        (blocks are paired by number). The successors' entry states are proved by exit_to as
        for any other edge."""
        ns = []
        for side, (f, name, res) in enumerate(((self.o, "the original", ro), (self.s, "ours", rs))):
            try:
                ns.append(self.jt_side(f, b, res, side))
            except Unproven as e:
                raise Unproven(f"jump table of {name}: {e}")
        if ns[0] != ns[1]:
            raise Unproven(f"jump table bounds differ ({ns[0]} / {ns[1]})")
        to, ts = self.o.jtab[b], self.s.jtab[b]
        if len(to) != ns[0] or len(ts) != ns[0]:
            raise Unproven("internal: jump table length")
        for i, (x, y) in enumerate(zip(to, ts)):
            if x != y:
                raise Unproven(f"jump table entry {i} leads to block {x} in the original, to block {y} in ours")

    def jt_side(self, f, b, res, side):
        """One side of a table jump; returns the proved bound N. Checked on the symbolic values:
          * the jump's memory operand is 4*idx + T with T the decoded table;
          * two-level form: idx is the zero-extended byte loaded from i + B, B the decoded byte
            table (both tables lie in .text/.rdata, never written, so the stores before the load
            do not matter). Exec.load makes that byte the node jtbyte(the N bytes of B, i), so
            it compares by the table's content wherever it flows (it often stays live in a
            register), and the block reads B with no other index. Direct form: idx is i;
          * i is the block-entry value of a register r;
          * the block has ONE predecessor P, which ends in `ja` and reaches the block by falling
            through; P's flags are cmp(x, K) on 32 bits with K a constant, and r holds x at P's
            exit. So i <= K unsigned, and N = K + 1 must be the bound the tables were decoded
            with."""
        last = f.insns[f.blocks[b][-1]]
        table, n, btab, _ = f.jt[last.address]
        t, c = decomp(res.jaddr)
        if c != table or list(t.values()) != [4]:
            raise Unproven(f"the jump reads {describe(res.jaddr)}, not the decoded table")
        idx = next(iter(t))
        if btab is not None:
            op, params, kids = INFO[idx]
            if op == "zx" and params == (1,):
                v = kids[0]  # movzx r, byte ptr [i + B]
            elif op == "m8l" and kids[0] == const(0):
                v = kids[1]  # xor r, r ; mov rl, byte ptr [i + B]
            else:
                raise Unproven(f"the index {describe(idx)} is not a zero-extended table byte")
            if INFO[v][0] != "jtbyte":
                raise Unproven(f"the index {describe(idx)} is not read from the decoded byte table")
            idx = INFO[v][2][0]
        elif INFO[idx][0] in ("zx", "m8l"):
            raise Unproven("a byte-table index with no byte table decoded")
        if INFO[idx][0] != "in" or INFO[idx][1][0] != b:
            raise Unproven(f"the index {describe(idx)} is not a register value at the block's entry")
        if any(x != idx for x in res.jtbytes):
            raise Unproven("the byte table is also read with an index that is not the guarded one")
        regs = [r for r in R32 if r != "esp" and self.entries[b][side]["regs"][r] == idx]
        preds = f.preds[b]
        if len(preds) != 1 or f.kind[preds[0]] != "jcc" or f.succ[preds[0]][1] != b or f.succ[preds[0]][0] == b:
            raise Unproven("the table jump is not guarded by one fall-through predecessor")
        P = preds[0]
        if f.cond[self.cond_index(f, P)] != "a":
            raise Unproven("the guard before the table jump is not `ja`")
        fl = self.res[P][side].flags
        if fl is None or INFO[fl][0] != "fl" or INFO[fl][1] != ("cmp", 4) or not is_const(INFO[fl][2][1]):
            raise Unproven("the guard before the table jump is not a 32-bit compare with a constant")
        x, k = INFO[fl][2]
        if not any(self.res[P][side].regs[r] == x for r in regs):
            raise Unproven("the guard before the table jump does not compare the index")
        if cval(k) + 1 != n:
            raise Unproven("the guard's bound is not the one the table was decoded with")
        return n

    def cond_index(self, f, b):
        return sum(1 for x in range(b) if f.kind[x] == "jcc")

    def ret(self, b, ro, rs, kind="ret"):
        for r in ("eax", "edx", "ebx", "esi", "edi", "ebp") if kind == "ret" else ("ebx", "esi", "edi", "ebp"):
            if not self.unify(ro.regs[r], rs.regs[r]):
                raise Unproven(f"register {r} at ret: {describe(ro.regs[r])}  /  {describe(rs.regs[r])}")
        no, ns = ro.fnorm, rs.fnorm
        if no[0] != ns[0] or len(no[1]) != len(ns[1]) or not all(self.unify(x, y) for x, y in zip(no[1], ns[1])):
            raise Unproven(f"x87 stack at ret: {[describe(x) for x in no[1]]} / {[describe(x) for x in ns[1]]}")
        last = lambda f: f.insns[f.blocks[b][-1]]
        pop_o = last(self.o).operands[0].imm if kind == "ret" and last(self.o).operands else 0
        pop_s = last(self.s).operands[0].imm if kind == "ret" and last(self.s).operands else 0
        if pop_o != pop_s:
            raise Unproven("ret N differs")
        for side, res in (("orig", ro), ("ours", rs)):
            if res.regs["esp"] != ESP0:
                raise Unproven(f"{side}: esp at ret is {describe(res.regs['esp'])}, not the entry esp "
                               f"(a callee's `ret N` unknown or an unbalanced push)")

    def exit_to(self, b, t, ro, rs):
        live = self.live[t]
        phi = self.phi.get(t)
        fresh = phi is None
        if fresh:
            phi, used = {}, set()
        # Aligned frames: ebp is the frame pointer (entry esp - 4). When both sides leave the
        # block with ebp holding the SAME plain entry-region address, the successor starts with
        # that address in ebp on both sides (not an opaque symbol), so [ebp+n] stays an explicit
        # entry-region cell and `mov esp, ebp` restores the entry frame.
        carry = None
        if self.aligned:
            p = pure(ro.regs["ebp"])
            if ro.regs["ebp"] == rs.regs["ebp"] and p is not None and p[0] == ESP0:
                carry = ro.regs["ebp"]
            if fresh and carry is not None:
                phi["ebp"] = "ebp"
                used.add("ebp")
            if not fresh:
                ent = self.entries[t][0]["regs"]["ebp"]
                if pure(ent) is not None or carry is not None:
                    if carry != ent:
                        raise Unproven(f"block {b} -> {t}: ebp is the frame pointer on one path only")
        for r in sorted(live):
            if r == "ebp" and carry is not None:
                continue
            eo = ro.regs[r]
            if not fresh:
                if not self.unify(eo, rs.regs[phi[r]]):
                    raise Unproven(f"block {b} -> {t}: {r} (mapped to {phi[r]}) is {describe(eo)} in the original "
                                   f"but {describe(rs.regs[phi[r]])} in ours")
                continue
            order = [r] + [x for x in R32 if x not in (r, "esp")]
            pick = None
            for c in order:
                if c not in used and self.same(eo, rs.regs[c]):
                    pick = c
                    break
            if pick is None:
                for c in order:
                    if c not in used and self.unify(eo, rs.regs[c]):
                        pick = c
                        break
            if pick is None:
                raise Unproven(f"block {b} -> {t}: no register of ours holds the original's {r} = {describe(eo)}")
            phi[r] = pick
            used.add(pick)
        if self.flags_live[t]:
            if ro.flags is None or rs.flags is None or not self.unify(ro.flags, rs.flags):
                raise Unproven(f"block {b} -> {t}: the flags read in block {t} differ at the exit of block {b}")
        # the x87 stack and esp
        no, ns = ro.fnorm, rs.fnorm
        if no[0] != ns[0] or len(no[1]) != len(ns[1]) or not all(self.unify(x, y) for x, y in zip(no[1], ns[1])):
            raise Unproven(f"block {b} -> {t}: x87 stack {[describe(x) for x in no[1]]} / {[describe(x) for x in ns[1]]}")
        esp = (ro.regs["esp"], rs.regs["esp"])
        if t in self.entries:
            eo_, es_ = self.entries[t]
            if eo_["regs"]["esp"] != esp[0] or es_["regs"]["esp"] != esp[1]:
                raise Unproven(f"block {b} -> {t}: stack depth differs between paths")
            return
        self.phi[t] = phi
        inv = {v: k for k, v in phi.items()}
        eo = {"regs": {}, "flags": mk("flin", (t,))}
        es = {"regs": {}, "flags": mk("flin", (t,))}
        for r in R32:
            if r == "esp":
                eo["regs"][r], es["regs"][r] = esp
                continue
            if r in phi:
                eo["regs"][r] = mk("in", (t, r))
            else:
                eo["regs"][r] = mk("dead", (t, r, "o"))
            es["regs"][r] = mk("in", (t, inv[r])) if r in inv else mk("dead", (t, r, "s"))
        if carry is not None:
            eo["regs"]["ebp"] = es["regs"]["ebp"] = carry
        # an x87 value in the entry stack is a symbol of the block, not carried as an expression
        # (x87 entry symbols fin(t, k) are shared by both sides; their exit values were proven equal)
        self.entries[t] = (eo, es)

    def check_calls(self):
        """The stack pointer at every call must agree with the cell correspondence. esp is not
        an effect and is not compared at block edges, so without this a side could run a call
        with esp moved against the cells it stored: `push a ; sub esp, 4 ; call f ; add esp, 4`
        (the callee reads its arguments 4 bytes off) or `add esp, 4 ; call f ; sub esp, 4` (the
        callee's return address overwrites the lowest live local) stored the same cells as the
        original and stayed PROVEN (audit of the aligned frames, 2026-12-03; plain frames too).
        Per call pair, with d = our esp - the original's:
          * a cell of ours in the callee's argument window [esp, esp+n) must be the cell the
            original has at the same distance from ITS esp (and the other way round);
          * a cell of ours below our esp (the callee's to overwrite) must map to a cell below
            the original's esp.
        Cells: the plain cells of the renamable region (below the entry esp, or the aligned
        region). With d = 0 and the identity map this holds trivially; with d = 0 the first
        rule is check_frame's pinned argument window. With d != 0 and a frame address escaping
        (objects reached through pointers have no cells here), or esp above the entry esp:
        UNPROVEN."""
        if len(self.callesp_o) != len(self.callesp_s):
            raise Unproven("internal: call counts differ")
        cache = {}

        def cells(accs, ours):
            out = {}
            for a, w in accs:
                p = pure(a)
                if p is None or not self.renamable((p[0],)) or p[1] >= 0:
                    continue
                img = pure(self.ren(a)) if ours else p
                if img is None or img[0] != p[0]:
                    raise Unproven("internal: a renamed stack cell left its region")
                out[p] = img[1]
            return out
        indexed = None
        for (eo, to, ko), (es, ts, ks) in zip(self.callesp_o, self.callesp_s):
            if eo == es:
                if not any(a != b for a, b in self.sigma.items()):
                    continue
                d = 0
                po = ps = pure(eo)
                if po is None:
                    continue  # (aligned frames: check_frame refuses; plain frames: as before)
            else:
                po, ps = pure(eo), pure(es)
                if po is None or ps is None or po[0] != ps[0]:
                    td, d = decomp(add(es, eo, -1))
                    if td:
                        raise Unproven("esp at a call differs between the sides by a non-constant")
                    raise Unproven("esp at a call differs between the sides (unknown stack effects before it)")
                d = ps[1] - po[1]
            if d and not self.renamable((ps[0],)):
                raise Unproven("esp at a call outside the aligned frame differs between the sides")
            if d and self.escape:
                # an address-taken object has no cells of its own here: bytes written through
                # the pointer (an argument object built in place, a buffer at the bottom of
                # the frame) would move against esp unseen
                raise Unproven("esp at a call differs between the sides while a frame address escapes")
            if d > 0 and ps[1] > 0:
                # (plain frames) esp above the entry esp: the callee's return address would
                # overwrite ours
                raise Unproven("esp at a call is above the entry esp")
            if "s" not in cache:
                cache["s"] = cells(self.frame_s, True)
                cache["o"] = cells(self.frame_o, False)
                cache["inv"] = {(k[0], v): k[1] for k, v in cache["s"].items()}
                indexed = any(has_fb(decomp(a)[0]) and pure(a) is None for a, w in self.frame_o + self.frame_s)
            if d and indexed:
                raise Unproven("esp at a call differs between the sides, with indexed frame accesses")
            n = 64 if to is None else max(64, om.callee_pop(self.o.image, to) or 0, call_argbytes(self.o.image, to) or 0)
            if ko is not None and ko == ks and not self.escape:
                n = ko  # the argument size is known on both sides (known_args) and agrees
            for (k, x), y in cache["s"].items():
                if k != ps[0]:
                    continue
                if ps[1] <= x < ps[1] + n and y != x - d:
                    raise Unproven(f"esp at a call is {d:+#x} from the original's but the argument-area cell "
                                   f"{x:+#x} of ours maps to {y:+#x}")
                if x < ps[1] and y >= po[1]:
                    raise Unproven(f"esp at a call is {d:+#x} from the original's: our cell {x:+#x} lies below esp "
                                   f"(the callee overwrites it), the original's {y:+#x} does not")
            for (k, z) in cache["o"]:
                if k == po[0] and po[1] <= z < po[1] + n and cache["inv"].get((k, z), z + d) != z + d:
                    raise Unproven(f"esp at a call is {d:+#x} from the original's but the original's argument-area "
                                   f"cell {z:+#x} is our {cache['inv'][(k, z)]:+#x}")
            if d:
                for (k, z) in cache["o"]:
                    if k == po[0] and po[1] <= z < po[1] + n and (k, z) not in cache["inv"]:
                        raise Unproven(f"esp at a call is {d:+#x} from the original's and the original's "
                                       f"argument-area cell {z:+#x} has no cell of ours")

    def check_frame(self):
        """The learned slot map must be one bijection of the stack cells in use."""
        def cells(accs, rename):
            out = {}
            for a, w in accs:
                a = rename(a)
                p = pure(a)
                if p is None:
                    out.setdefault(("indexed", sx(decomp(a)[1], 32)), set()).add(w)
                elif not self.renamable((p[0],)):
                    out.setdefault(("entry", p[1]), set()).add(w)  # aligned frame: never renamed
                else:
                    out.setdefault(p[1], set()).add(w)
            return out
        if not self.sigma:
            return  # identity: the effects and loads compared equal at the same offsets
        if self.escape:
            # A frame address escapes (lea/push of esp, esp in a register, an ebp frame): a callee
            # or a stored pointer may reach any cell, including ones this function never touches
            # itself, so the cell set below is not the object extent and the map can't be checked.
            # Second audit: `lea eax,[esp+0x4c]` changed to +0x48 in NuGScnShadowReceivers (the
            # pointer handed to the initialising callee, with the consumer's lea unchanged) stayed
            # PROVEN under the former neighbour rule: the only trace of the object was the lea'd
            # value, and two address-taken offsets collapsed onto one after the map.
            raise Unproven("stack cells renamed while a frame address escapes")
        co = cells(self.frame_o, lambda a: a)
        cs_ = cells(self.frame_s, self.ren)
        if any(isinstance(k, tuple) and k[0] == "indexed" for k in list(co) + list(cs_)) and self.sigma:
            raise Unproven("indexed frame access with moved stack cells")
        if set(co) != set(cs_) or any(co[k] != cs_[k] for k in co):
            only = sorted((set(co) ^ set(cs_)), key=str)[:4]
            raise Unproven(f"stack cells differ after the learned map (cells {only})")
        # each side: cells are equal or disjoint (no partial overlap), and our map is injective
        for name, cells_ in (("original", co), ("ours", cs_)):
            keys = sorted(k for k in cells_ if not isinstance(k, tuple))
            for i, k in enumerate(keys):
                if len(cells_[k]) != 1:
                    raise Unproven(f"{name}: stack cell {k:+#x} accessed with several widths")
                if i and keys[i - 1] + next(iter(cells_[keys[i - 1]])) > k:
                    raise Unproven(f"{name}: stack cells {keys[i - 1]:+#x} and {k:+#x} overlap")
        # a callee reads its stack arguments by position: cells at or above esp at a call (a
        # 64-byte window, the argument area) must not be renamed
        # (64 bytes at least, more when the callee reads more; exactly the argument size when
        # it is known on BOTH sides and agrees, known_args. No frame address escapes here.)
        wo, ws = [], []
        for co_, cs2 in zip(self.callesp_o, self.callesp_s):
            known = co_[2] if co_[2] is not None and co_[2] == cs2[2] else None
            for (v, tgt, _), image, out in ((co_, self.o.image, wo), (cs2, self.s.image, ws)):
                p = pure(v)
                if p is not None and self.renamable((p[0],)):
                    n = 64 if tgt is None else max(64, om.callee_pop(image, tgt) or 0, call_argbytes(image, tgt) or 0)
                    out.append((p[1], n if known is None else known))
                elif self.aligned:
                    raise Unproven("a call outside the aligned region with moved stack cells")
        for s_off, o_off in self.sigma.items():
            so = sx(s_off, 32)
            oo = sx(o_off, 32)
            if so != oo and (any(e <= so < e + n for e, n in ws) or any(e <= oo < e + n for e, n in wo)):
                raise Unproven(f"a renamed stack cell ({so:+#x} -> {oo:+#x}) lies in a call's argument area")
        offs_s = {pure(a) for a, w in self.frame_s if pure(a) is not None and self.renamable((pure(a)[0],))}
        mapped = {(k, sx(decomp(self.ren(lin({k: 1}, c)))[1], 32)) for k, c in offs_s}
        if len(mapped) != len(offs_s):
            raise Unproven("the learned slot map is not injective on our cells")
        # gamma and sigma must stay injective as learned (checked on insertion)


def conflict(a, b, escape, imgrule=False):
    """True when effects a (earlier) and b may not be exchanged."""
    oa, pa, ka = INFO[a]
    ob, pb, kb = INFO[b]
    if oa != "st" or ob != "st":
        for x, y in ((a, b), (b, a)):
            if INFO[x][0] == "st" and arg_cell(INFO[x][2][0], escape):
                return False
        return True
    return may_alias(ka[0], pa[0], kb[0], pb[0], escape, imgrule)


def rebuild(op, params, kids):
    """Re-create a node after its children were renamed (re-sorts commutative operands)."""
    if op == "ver":
        kids = (kids[0],) + tuple(sorted(kids[1:]))
    return mk(op, params, kids)


def describe(e, depth=0):
    op, params, kids = INFO[e]
    if op == "c":
        return f"{params[0]:#x}"
    if op == "in":
        return f"{params[1]}@b{params[0]}"
    if op == "esp0":
        return "esp0"
    if op == "jtbyte":
        return f"jtbyte({len(params[0])} bytes,{describe(kids[0], depth + 1)})"
    if op == "lin":
        parts = []
        for k, c in zip(kids, params[1]):
            parts.append((f"{sx(c, 32)}*" if c != 1 else "") + describe(k, depth + 1))
        if params[0]:
            parts.append(f"{sx(params[0], 32):+#x}")
        return "(" + " + ".join(parts) + ")"
    if depth > DESCRIBE_DEPTH:
        return op + "(..)"
    inner = ",".join([str(x) for x in params] + [describe(k, depth + 1) for k in kids])
    return f"{op}({inner})"


# ---------------------------------------------------------------- driver
class Patched:
    """Our image with some bytes overwritten (for --selftest's mutations)."""

    def __init__(self, base, patch):
        self.base, self.patch = base, patch
        self.sections = base.sections

    def read(self, va, n):
        data = bytearray(self.base.read(va, n))
        for a, b in self.patch.items():
            if va <= a < va + n:
                data[a - va] = b
        return bytes(data)

    def section(self, va):
        return self.base.section(va)

    def in_rdata(self, va):
        return self.base.in_rdata(va)


class Ctx:
    def __init__(self):
        self.report = {e["address"]: e for e in json.load(open(ROOT / "build" / "report.json"))["data"]}
        entries = list(self.report.values())
        self.orig_img, self.ours_img = om.Image(om.ORIG), om.Image(om.RECOMP)
        IMAGES[:] = [self.orig_img, self.ours_img]
        gvars = om.variables()
        ext = om.extents(gvars)
        folded = om.folded_functions(self.orig_img, self.ours_img)
        self.callees = om.FoldedCallees(self.orig_img, self.ours_img, gvars, ext, folded, entries)
        self.sizes = {int(r["address"], 16): int(r["size"]) for r in csv.DictReader(open(om.FUNCS))}
        # Functions Ghidra missed (callbacks reached only through tables) that we've annotated:
        # the bytes up to the next known function start, less trailing int3/nop padding, which
        # is the size tools/progress.py counts them with. Without it they were all "no size for
        # one side" (2026-12-04). The size only bounds the decoding of the reachable code.
        starts = sorted(set(self.sizes) | {int(k, 16) for k in self.report})
        for i, a in enumerate(starts):
            if MISSED_SIZES[0] and a not in self.sizes and a < LIBRARY_START and i + 1 < len(starts):
                code = self.orig_img.read(a, min(starts[i + 1], LIBRARY_START) - a)
                self.sizes[a] = len(code.rstrip(b"\xcc\x90")) or len(code)
        self.map = our_sizes()
        self.pairing = {}  # addr -> the two functions (or views) of its last successful proof
        SIZE_OF[id(self.orig_img)] = lambda va: self.sizes.get(va)
        SIZE_OF[id(self.ours_img)] = self.our_size

    def our_size(self, ra):
        i = bisect.bisect_right(self.map, ra)
        if i >= len(self.map):
            return None
        data = self.ours_img.read(ra, self.map[i] - ra)
        return len(data.rstrip(b"\xcc\x90"))


_INPUTS_WIDE = {}  # observable_inputs under the 64-byte windows (check's fallback), kept apart


_PERSALT = ("NODES", "INFO", "_INPUTS", "_INPUTS_WIDE", "_ARGBYTES", "_STACKPOP", "_ANALYSED", "_SIZE")
_SALT_STATE = {}
SALTS = [0]  # the id orders check() tries, in this order; the first proof stands (--id-orders N: 0..N-1)


def set_salt(n):
    """Switch to the id order `n`: its own node table and its own analysis caches (the callee
    analyses run on nodes too, so a cache filled under one order is never read under another)."""
    if n == SALT[0]:
        return
    g = globals()
    _SALT_STATE[SALT[0]] = {k: g[k] for k in _PERSALT}
    st = _SALT_STATE.get(n)
    if st is None:
        roots = {("esp0", (), ()): 0, ("fsbase", (), ()): 1}
        st = {"NODES": dict(roots), "INFO": {v: k for k, v in roots.items()}, "_INPUTS": {}, "_INPUTS_WIDE": {},
              "_ARGBYTES": {}, "_STACKPOP": {}, "_ANALYSED": set(), "_SIZE": {}}
    g.update(st)
    SALT[0] = n


def check(ctx, addr, verbose=False, patch=None):
    """(True, summary) when proven, (False, reason) otherwise: the first proof over SALTS (each
    is a complete proof on its own id order), else the first order's reason."""
    first = None
    try:
        for n, salt in enumerate(SALTS):
            set_salt(salt)
            ORDER_USED[0] = False
            ok, info = _check_salt(ctx, addr, verbose, patch)
            if ok:
                return ok, info + (f" (id order {salt})" if n else "")
            first = first or (ok, info)
            if not ORDER_USED[0]:
                break  # no proposal was ever chosen: another id order cannot change this verdict
        return first
    finally:
        set_salt(SALTS[0])


def _check_salt(ctx, addr, verbose=False, patch=None):
    """check() under the id order in force.

    Tried with the known argument windows first, then, if that fails, with the 64-byte
    minimum windows everywhere (--old-arg-windows). Each mode is a sound proof on its own
    (the narrower windows compare fewer callee inputs at calls; the 64-byte ones compare more
    and pin the cells there), so a proof in either one stands. The fallback keeps functions
    the narrower windows lose: with fewer cells observed at a call, a store reordered across
    a push is no longer pinned to its cell there, and the slot pairing can go wrong
    (xCreaturePerm 0x46c240). Its observable_inputs cache is kept apart from the main one,
    because those results depend on the window mode. Not with a patch (the selftests test
    one mode at a time) or when the mode is already the 64-byte one."""
    global _INPUTS
    ok, info = _check_once(ctx, addr, verbose, patch)
    if ok:
        return ok, info
    if not patch and ARGWIN[0]:
        saved = _INPUTS
        _INPUTS = _INPUTS_WIDE
        ARGWIN[0] = False
        try:
            ok2, info2 = _check_once(ctx, addr, verbose, patch)
        finally:
            ARGWIN[0] = True
            _INPUTS = saved
        if ok2:
            return True, info2 + " (with the 64-byte argument windows)"
    # third attempt (2026-12-05): the constant-address rule of may_alias for any function. A sound
    # proof on its own; kept as a fallback because applied everywhere it lost the exact DrawLine_Now.
    IMGRULE[0] = True
    try:
        ok3, info3 = _check_once(ctx, addr, verbose, patch)
    finally:
        IMGRULE[0] = False
    if ok3:
        return True, info3 + " (with the constant-address aliasing rule)"
    return ok, info


def _check_once(ctx, addr, verbose=False, patch=None):
    """check() in the current window mode."""
    e = ctx.report.get(f"{addr:#x}")
    if e is None or not e.get("recomp") or e.get("stub"):
        return False, "not in the report (no matched function of ours)"
    ra = int(e["recomp"], 16)
    size, osz = ctx.our_size(ra), ctx.sizes.get(addr)
    if not size or not osz:
        return False, "no size for one side"
    try:
        o = Func(ctx.orig_img, addr, max(osz, size) + 0x20, "orig", jtab=True)
        img = ctx.ours_img
        if patch:
            img = Patched(ctx.ours_img, patch)
            SIZE_OF[id(img)] = ctx.our_size
            _INPUTS.clear()
            _ARGBYTES.clear()
        s = Func(img, ra, size, "ours", jtab=True)
        p, o, s = prove_pair(ctx, o, s, addr, ra)
    except Unproven as ex:
        return False, str(ex)
    except RecursionError:
        return False, "recursion limit"
    except Exception as ex:  # an unmodelled operand (a segment register, ...) must not end a scan
        return False, f"internal error, {type(ex).__name__}: {ex}"
    regmaps = collections.Counter()
    for t, phi in p.phi.items():
        for r in p.live[t]:
            if phi.get(r) != r:
                regmaps[f"{r}->{phi[r]}"] += 1
    if patch is None:
        ctx.pairing[addr] = (o, s)
    info = (f"{len(o.blocks)} blocks, {p.stats['insns']} insns, {p.stats['effects']} effects; "
            f"stack cells moved {len([1 for a, b in p.sigma.items() if a != b])}, "
            f"constants paired {len(p.gamma)} ({p.strings} string literals by content), register renames {dict(regmaps) or 'none'}")
    if hasattr(o, "pairs"):
        info += (f"; by the product graph ({len(o.real.blocks)} / {len(s.real.blocks)} blocks in {len(o.pairs)} states"
                 f", {sum(o.inverted)} inverted branches)")
    if verbose and hasattr(o, "pairs"):
        info += "\n    states (original block/our block): " + " ".join(f"{n}={a}/{b}" for n, (a, b) in enumerate(o.pairs))
    if verbose:
        info += "\n    slot map (ours->orig): " + ", ".join(f"{sx(a, 32):+#x}->{sx(b, 32):+#x}" for a, b in sorted(p.sigma.items()))
        info += "\n    per-block register map (orig->ours, live regs): " + "; ".join(
            f"b{t}: " + ",".join(f"{r}->{p.phi[t][r]}" for r in sorted(p.live[t]) if p.phi[t][r] != r)
            for t in sorted(p.phi) if any(p.phi[t].get(r) != r for r in p.live[t]))
    return True, info


def has_and_esp(image, va, size):
    """`and esp, imm8` (83 E4 ib) at an instruction boundary of the function's linear decode."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    try:
        data = image.read(va, min(size, 0x40))
    except Exception:
        return False
    return any(i.mnemonic == "and" and i.op_str.startswith("esp,") for i in md.disasm(data, va))


def rw(f, ins):
    """(register reads, register writes, memory read?, memory write?, x87?) of one instruction,
    over-approximated (32-bit parents plus eflags)."""
    cs = f.cs
    reads, writes = ins.regs_access()
    rd = {ins.reg_name(r) for r in reads}
    wr = {ins.reg_name(r) for r in writes}
    rd = {SUB[n][0] if n in SUB else n for n in rd}
    wr = {SUB[n][0] if n in SUB else n for n in wr}
    mem_r = mem_w = False
    mems = []
    m = ins.mnemonic
    read_only = m in ("cmp", "test", "push", "imul", "mul", "div", "idiv", "call", "jmp", "movzx", "movsx", "bt") \
        or (m.startswith("f") and not m.startswith(("fst", "fist", "fnst", "fbstp")))
    for k, op in enumerate(ins.operands):
        if op.type == cs.x86.X86_OP_REG:
            n = ins.reg_name(op.reg)
            if n in SUB and (op.access & 1 or op.access == 0):
                rd.add(SUB[n][0])
        elif op.type == cs.x86.X86_OP_MEM:
            for r in (op.mem.base, op.mem.index):
                if r:
                    rd.add(ins.reg_name(r))
            if m != "lea":
                mem_r = True
                mems.append((op.mem.base, op.mem.index, op.mem.scale, op.mem.disp, op.size))
                if k == 0 and not read_only:
                    mem_w = True
    if ins.mnemonic in ("push", "call"):
        mem_w = True
    if ins.mnemonic in ("pop", "ret"):
        mem_r = True
    if ins.mnemonic.startswith("rep") or ins.mnemonic in ("movsd", "stosd", "movsb", "stosb"):
        mem_r = mem_w = True
    return rd, wr, mem_r, mem_w, ins.mnemonic.startswith("f"), mems


def independent(f, a, b):
    ra, wa, mra, mwa, xa, ma = rw(f, a)
    rb, wb, mrb, mwb, xb, mb = rw(f, b)
    if xa and xb:
        return False
    if (wa & (rb | wb)) or (wb & ra):
        return False
    if (mwa and (mrb or mwb)) or (mwb and (mra or mwa)):
        # a write: independent only when every pair of operands is the same base+index with
        # disjoint displacements (and not a push/pop/string/call, whose address is implicit)
        if a.mnemonic in ("push", "pop", "call") or b.mnemonic in ("push", "pop", "call") or \
                a.mnemonic.startswith("rep") or b.mnemonic.startswith("rep") or not ma or not mb:
            return False
        for x in ma:
            for y in mb:
                if x[:3] != y[:3] or not (x[3] + x[4] <= y[3] or y[3] + y[4] <= x[3]):
                    return False
    return True


def selftest(ctx, count, per, seed):
    """Mutation tests on exact functions of our build: (1) swapping two adjacent instructions
    of a block (independent ones must stay PROVEN, dependent ones should become UNPROVEN);
    (2) flipping a condition, an immediate, a displacement or a register field (must be
    UNPROVEN)."""
    import random
    rng = random.Random(seed)
    base = []
    for k, e in ctx.report.items():
        if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 500:
            base.append(int(k, 16))
    rng.shuffle(base)
    stats = collections.Counter()
    odd = []
    done = 0
    for addr in base:
        if done >= count:
            break
        ok, _ = check_index(ctx, addr)
        if not ok:
            continue
        done += 1
        e = ctx.report[f"{addr:#x}"]
        ra = int(e["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        pairs = []
        for blk in f.blocks:
            for x, y in zip(blk, blk[1:]):
                a, b = f.insns[x], f.insns[y]
                if any(i.mnemonic in ("call", "ret", "nop") or i.mnemonic.startswith("j") for i in (a, b)):
                    continue
                pairs.append((a, b))
        rng.shuffle(pairs)
        for a, b in pairs[:per]:
            patch = {a.address + k: v for k, v in enumerate(bytes(b.bytes) + bytes(a.bytes))}
            ind = independent(f, a, b)
            ok2, why = check(ctx, addr, patch=patch)
            key = ("swap independent" if ind else "swap dependent", "PROVEN" if ok2 else "UNPROVEN")
            stats[key] += 1
            if (ind and not ok2) or (not ind and ok2):
                odd.append((key, addr, f"{a.mnemonic} {a.op_str} ; {b.mnemonic} {b.op_str}", why[:140]))
        muts = []
        for ins in f.insns:
            raw = bytes(ins.bytes)
            m = ins.mnemonic
            if m in ("ret", "nop") or ins.mnemonic == "call":
                continue
            if m.startswith("j") and m != "jmp":
                if raw[0] == 0x0f:
                    muts.append((ins, 1, raw[1] ^ 1, "flip condition"))
                else:
                    muts.append((ins, 0, raw[0] ^ 1, "flip condition"))
                continue
            if m == "jmp":
                continue
            if ins.disp_offset and ins.op_str.count("[") and ins.disp_size:
                muts.append((ins, ins.disp_offset, raw[ins.disp_offset] ^ 4, "change a displacement"))
            if ins.imm_offset and ins.imm_size:
                muts.append((ins, ins.imm_offset, raw[ins.imm_offset] ^ 4, "change an immediate"))
            if ins.modrm_offset and any(o.type == 1 for o in ins.operands) and not m.startswith("f"):
                muts.append((ins, ins.modrm_offset, raw[ins.modrm_offset] ^ 0x08, "change a register field"))
            # x87 (the audit's classes): st(i) of a register form, fsub<->fsubr / fdiv<->fdivr,
            # and a `call ; fstp st(0)` whose pop is removed (an x87 stack leak)
            if m.startswith("f") and ins.operands and all(o.type == 1 for o in ins.operands) and len(raw) == 2:
                muts.append((ins, 1, raw[1] ^ 1, "x87 st(i) changed"))
            if m in ("fsub", "fsubp", "fsubr", "fsubrp", "fdiv", "fdivp", "fdivr", "fdivrp"):
                muts.append((ins, 1, raw[1] ^ 0x08, "fsub/fdiv reversed"))
            k = f.index[ins.address]
            if m == "fstp" and ins.op_str == "st(0)" and k and f.insns[k - 1].mnemonic == "call":
                muts.append((ins, 0, 0x90, "x87 return not popped"))  # dd d8 -> nop + clc (both flag-only)
        rng.shuffle(muts)
        for ins, off, val, kind in muts[:per]:
            patch = {ins.address + off: val}
            if kind == "x87 return not popped":
                patch[ins.address + 1] = 0xF8  # clc: the flags are undefined after the call anyway
            ok2, why = check(ctx, addr, patch=patch)
            stats[(kind, "PROVEN" if ok2 else "UNPROVEN")] += 1
            if ok2:
                odd.append(((kind, "PROVEN"), addr, f"{ins.address:#x} {ins.mnemonic} {ins.op_str}", why[:100]))
        # our callee stubbed to `ret` with the caller's ecx changed before it: the verdict must
        # rest on the ORIGINAL callee's read-set (the audit found it leaning on ours)
        for blk in f.blocks:
            idx = list(blk)
            for k, i in enumerate(idx):
                ins = f.insns[i]
                if ins.mnemonic != "call" or bytes(ins.bytes)[0] != 0xE8 or om.callee_pop(ctx.ours_img, ins.operands[0].imm) != 0:
                    continue
                for j in reversed(idx[:k]):
                    w = f.insns[j]
                    raw = bytes(w.bytes)
                    if w.mnemonic == "mov" and raw[0] == 0x8B and len(raw) == 2 and w.operands[0].type == 1 and \
                            w.reg_name(w.operands[0].reg) == "ecx" and w.operands[1].type == 1:
                        src = w.reg_name(w.operands[1].reg)
                        alt = "esi" if src != "esi" else "edi"
                        patch = {w.address + 1: 0xC0 | (1 << 3) | R32.index(alt), ins.operands[0].imm: 0xC3}
                        ok2, why = check(ctx, addr, patch=patch)
                        orig_reads = call_inputs(ctx.orig_img, ctx.callees.orig_of.get(ins.operands[0].imm, 0))
                        kind = "stubbed callee, ecx changed" + ("" if "ecx" in orig_reads else " (orig ignores ecx)")
                        stats[(kind, "PROVEN" if ok2 else "UNPROVEN")] += 1
                        if ok2 and "ecx" in orig_reads:
                            odd.append(((kind, "PROVEN"), addr, f"{w.address:#x} mov ecx, {src} -> {alt}; callee {ins.operands[0].imm:#x} := ret", why[:100]))
                        break
                    if "ecx" in {w.reg_name(r) for r in w.regs_access()[1]} or w.mnemonic == "call":
                        break
    print(f"{done} exact functions mutated")
    for k in sorted(stats):
        print(f"  {k[0]:26s} {k[1]:9s} {stats[k]}")
    for o in odd:
        print("  CHECK", o)


def selftest_aligned(ctx, count, per, seed):
    """Mutation tests on exact functions with an aligned frame (`and esp`), proven first. On
    top of --selftest's classes (adjacent swaps, condition/displacement/immediate/register
    flips), the frame-specific ones: an esp-relative displacement (moves a local), an
    ebp-relative displacement (moves an argument read), the `and esp` mask, the `sub esp`
    (altered or dropped), a store moved across the adjacent call, a pushed call argument.
    Every PROVEN mutant is printed (CHECK) for classification."""
    import random
    rng = random.Random(seed)
    base = [int(k, 16) for k, e in ctx.report.items()
            if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub")
            and 40 <= ctx.sizes.get(int(k, 16), 0) <= 2500 and has_and_esp(ctx.orig_img, int(k, 16), ctx.sizes[int(k, 16)])]
    rng.shuffle(base)
    stats = collections.Counter()
    odd = []
    done = 0
    X = None
    for addr in base:
        if done >= count:
            break
        ok, _ = check_index(ctx, addr)
        if not ok:
            continue
        done += 1
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        X = f.cs.x86
        muts = collections.defaultdict(list)  # class -> [(patch, text)]

        def one(ins, off, val, kind, note=""):
            muts[kind].append(({ins.address + off: val & 0xFF}, f"{ins.address:#x} {ins.mnemonic} {ins.op_str} {note}"))
        for blk in f.blocks:
            for x, y in zip(blk, blk[1:]):
                a, b = f.insns[x], f.insns[y]
                if any(i.mnemonic in ("ret", "nop") or i.mnemonic.startswith("j") for i in (a, b)):
                    continue
                if "call" in (a.mnemonic, b.mnemonic):
                    st, cl = (a, b) if b.mnemonic == "call" else (b, a)
                    if st.mnemonic == "call":
                        continue
                    is_store = (st.mnemonic == "mov" and st.operands[0].type == X.X86_OP_MEM) or \
                        st.mnemonic in ("fstp", "fst", "fistp") and st.operands[0].type == X.X86_OP_MEM
                    if not is_store:
                        continue
                    cb = bytearray(cl.bytes)
                    if cb[0] == 0xE8:  # rel32 moves with the instruction
                        delta = len(st.bytes) if cl is b else -len(st.bytes)
                        rel = (int.from_bytes(cb[1:5], "little") + delta) & M
                        cb[1:5] = rel.to_bytes(4, "little")
                    new = (bytes(cb) + bytes(st.bytes)) if cl is b else (bytes(st.bytes) + bytes(cb))
                    muts["store moved across a call"].append(
                        ({a.address + k: v for k, v in enumerate(new)},
                         f"{st.address:#x} {st.mnemonic} {st.op_str} {'after' if cl is b else 'before'} call {cl.op_str}"))
                    continue
                patch = {a.address + k: v for k, v in enumerate(bytes(b.bytes) + bytes(a.bytes))}
                kind = "swap independent" if independent(f, a, b) else "swap dependent"
                muts[kind].append((patch, f"{a.address:#x} {a.mnemonic} {a.op_str} ; {b.mnemonic} {b.op_str}"))
            last_call = -1
            for pos, i in enumerate(blk):
                if f.insns[i].mnemonic != "call":
                    continue
                for j in blk[last_call + 1:pos]:
                    p = f.insns[j]
                    raw = bytes(p.bytes)
                    if p.mnemonic != "push":
                        continue
                    if 0x50 <= raw[0] <= 0x57 and raw[0] not in (0x54, 0x55):
                        alt = raw[0] ^ 1
                        if alt in (0x54, 0x55):
                            alt = raw[0] ^ 2
                        one(p, 0, alt, "pushed argument changed", f"-> push {R32[alt - 0x50]}")
                    elif raw[0] == 0x6A:
                        one(p, 1, raw[1] ^ 4, "pushed argument changed", "(imm ^ 4)")
                    elif p.disp_offset and p.disp_size:
                        one(p, p.disp_offset, raw[p.disp_offset] ^ 4, "pushed argument changed", "(disp ^ 4)")
                last_call = pos
        for ins in f.insns:
            raw = bytes(ins.bytes)
            m = ins.mnemonic
            if m in ("ret", "nop", "call", "jmp"):
                continue
            if m.startswith("j"):
                one(ins, 1 if raw[0] == 0x0f else 0, raw[1 if raw[0] == 0x0f else 0] ^ 1, "flip condition")
                continue
            if m == "and" and ins.op_str.startswith("esp,") and len(raw) == 3:
                for v in (raw[2] ^ 0x08, 0xE0, 0xFC, 0xF4):
                    if v != raw[2]:
                        one(ins, 2, v, "and esp mask changed", f"-> {v:#x}")
                muts["and esp dropped"].append(({ins.address + k: 0x90 for k in range(3)}, f"{ins.address:#x} and esp -> nops"))
                continue
            if m == "sub" and ins.op_str.startswith("esp,") and ins.imm_offset:
                for bit in (4, 8, 0x10, 0x40):
                    one(ins, ins.imm_offset, raw[ins.imm_offset] ^ bit, "sub esp altered", f"(imm ^ {bit:#x})")
                muts["sub esp dropped"].append(({ins.address + k: 0x90 for k in range(len(raw))}, f"{ins.address:#x} sub esp -> nops"))
                continue
            if m == "add" and ins.op_str.startswith("esp,") and ins.imm_offset:
                for bit in (4, 8):
                    one(ins, ins.imm_offset, raw[ins.imm_offset] ^ bit, "add esp altered", f"(imm ^ {bit:#x})")
                muts["add esp altered"].append(({ins.address + k: 0x90 for k in range(len(raw))}, f"{ins.address:#x} add esp -> nops"))
                continue
            mem = [o for o in ins.operands if o.type == X.X86_OP_MEM]
            if mem and ins.disp_offset and ins.disp_size and m != "lea":
                base_ = ins.reg_name(mem[0].mem.base) if mem[0].mem.base else None
                bit = rng.choice((4, 8, 0x10))
                if base_ == "esp":
                    one(ins, ins.disp_offset, raw[ins.disp_offset] ^ bit, "esp-relative displacement", f"(disp ^ {bit:#x})")
                elif base_ == "ebp":
                    one(ins, ins.disp_offset, raw[ins.disp_offset] ^ bit, "ebp-relative displacement", f"(disp ^ {bit:#x})")
                else:
                    one(ins, ins.disp_offset, raw[ins.disp_offset] ^ 4, "other displacement")
            elif mem and ins.disp_offset and ins.disp_size:
                one(ins, ins.disp_offset, raw[ins.disp_offset] ^ 4, "lea displacement")
            if ins.imm_offset and ins.imm_size:
                one(ins, ins.imm_offset, raw[ins.imm_offset] ^ 4, "change an immediate")
            if ins.modrm_offset and any(o.type == 1 for o in ins.operands) and not m.startswith("f"):
                one(ins, ins.modrm_offset, raw[ins.modrm_offset] ^ 0x08, "change a register field")
        for kind in sorted(muts):
            lst = muts[kind]
            rng.shuffle(lst)
            for patch, text in lst[:per]:
                ok2, why = check(ctx, addr, patch=patch)
                stats[(kind, "PROVEN" if ok2 else "UNPROVEN")] += 1
                if ok2 or kind == "swap independent":
                    if ok2 != (kind == "swap independent") or ok2 and kind != "swap independent":
                        odd.append((kind, "PROVEN" if ok2 else "UNPROVEN", f"{addr:#x}", text, why[:110]))
    print(f"{done} exact aligned-frame functions mutated")
    for k in sorted(stats):
        print(f"  {k[0]:28s} {k[1]:9s} {stats[k]}")
    for o in odd:
        print("  CHECK", o)


class Spliced:
    """Our image with one function's code replaced by a longer or shorter one (--selftest-splice)."""

    def __init__(self, base, va, code):
        self.base, self.va, self.code = base, va, code
        self.sections = base.sections

    def read(self, va, n):
        lo, hi = self.va, self.va + len(self.code)
        if va + n <= lo or va >= hi:
            return self.base.read(va, n)
        out = bytearray()
        for a in range(va, va + n):
            out += self.code[a - lo:a - lo + 1] if lo <= a < hi else bytes(self.base.read(a, 1))
        return bytes(out)

    def section(self, va):
        return self.base.section(va)

    def in_rdata(self, va):
        return self.base.in_rdata(va)


def relink(items, va):
    """Code for a list of instructions (capstone, from one Func) and raw byte strings (inserted
    instructions), laid out at va: every direct jump is re-encoded rel32 to its target's new
    place, every direct call to its unchanged target."""
    def kind(it):
        if isinstance(it, bytes):
            return "raw"
        if it.mnemonic == "call" and it.bytes[0] == 0xE8:
            return "call"
        if it.mnemonic.startswith("j") and it.operands and it.operands[0].type == 2:
            return "jmp" if it.mnemonic == "jmp" else "jcc"
        return "raw"
    size = [len(it) if isinstance(it, bytes) else {"raw": it.size, "call": 5, "jmp": 5, "jcc": 6}[kind(it)] for it in items]
    pos, a, where = [], va, {}
    for it, n in zip(items, size):
        pos.append(a)
        if not isinstance(it, bytes):
            where.setdefault(it.address, a)
        a += n
    out = bytearray()
    for it, p, n in zip(items, pos, size):
        k = kind(it)
        if k == "raw":
            out += it if isinstance(it, bytes) else bytes(it.bytes)
            continue
        t = it.operands[0].imm
        rel = ((t if k == "call" else where.get(t, t)) - (p + n)) & M
        b = bytes(it.bytes)
        head = b"\xE8" if k == "call" else b"\xE9" if k == "jmp" else bytes([0x0F, b[1] if b[0] == 0x0F else b[0] + 0x10])
        out += head + rel.to_bytes(4, "little")
    return bytes(out)


def selftest_splice(ctx, count, seed):
    """Mutants that need an inserted instruction (the 2026-12-03 audit of the aligned frames):
    esp moved around a call on our side. `sub esp, 4 ; call ; add esp, 4` shifts the callee's
    stack arguments, `add esp, 4 ; call ; sub esp, 4` puts its return address on the lowest
    cell of the frame; neither changes a store, a load or a register. On up to 3 calls of
    `count` exact functions with an aligned frame and `count` with a plain one, proven first.
    Every PROVEN mutant is printed (CHECK): it is equivalent only when the callee takes no
    stack argument and (second form) the 4 bytes at esp are unused."""
    import random
    rng = random.Random(seed)
    exact = [int(k, 16) for k, e in ctx.report.items()
             if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 2500]
    rng.shuffle(exact)
    stats, odd, done = collections.Counter(), [], collections.Counter()
    for addr in exact:
        frame = "aligned" if has_and_esp(ctx.orig_img, addr, ctx.sizes[addr]) else "plain"
        if done[frame] >= count or not check_index(ctx, addr)[0]:
            continue
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        size = ctx.our_size(ra)
        f = Func(ctx.ours_img, ra, size, "ours", jtab=True)
        calls = [k for k, i in enumerate(f.insns) if i.mnemonic == "call"][:3]
        if not calls or f.jt:  # (relink does not move a jump table's targets)
            continue
        done[frame] += 1
        o = Func(ctx.orig_img, addr, max(ctx.sizes[addr], size) + 0x20, "orig", jtab=True)
        sub4, add4 = b"\x83\xEC\x04", b"\x83\xC4\x04"
        for k in calls:
            for name, pre, post in (("sub esp,4 ; call ; add esp,4", sub4, add4), ("add esp,4 ; call ; sub esp,4", add4, sub4)):
                items = list(f.insns)
                code = relink(items[:k] + [pre, items[k], post] + items[k + 1:], ra)
                img = Spliced(ctx.ours_img, ra, code)
                SIZE_OF[id(img)] = ctx.our_size
                _INPUTS.clear()
                _ARGBYTES.clear()
                try:
                    prove_pair(ctx, o, Func(img, ra, len(code), "ours", jtab=True), addr, ra)
                    ok = True
                except Unproven:
                    ok = False
                except Exception:
                    ok = False
                stats[(frame, name, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok:
                    odd.append((frame, name, f"{addr:#x}", f"{f.insns[k].address:#x} call {f.insns[k].op_str}"))
    print(f"{done['aligned']} aligned-frame and {done['plain']} plain-frame exact functions mutated")
    for k in sorted(stats):
        print(f"  {k[0]:8s} {k[1]:30s} {k[2]:9s} {stats[k]}")
    for x in odd:
        print("  CHECK", x)


def splice_index(ctx, keep, addr):
    """The re-linked, unchanged code proves by the index pairing (a selftest's precondition)."""
    saved, BISIM[0] = BISIM[0], False
    try:
        return splice_check(ctx, keep, addr, [], [])
    finally:
        BISIM[0] = saved


def splice_check(ctx, keep, addr, ins_o, ins_s):
    """Prove addr with raw instructions inserted on both sides: ins_o / ins_s are lists of
    (instruction index, bytes), the code re-linked in place. True when PROVEN."""
    ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
    size = ctx.our_size(ra)
    sides = []
    for img, va, extent, ins, sizer in ((ctx.orig_img, addr, max(ctx.sizes[addr], size) + 0x20, ins_o, ctx.sizes.get),
                                        (ctx.ours_img, ra, size, ins_s, ctx.our_size)):
        f = Func(img, va, extent, "base", jtab=True)
        items = []
        for k, it in enumerate(f.insns):
            items += [raw for at, raw in ins if at == k] + [it]
        code = relink(items, va)
        new = Spliced(img, va, code)
        keep.append(new)  # (the caches are keyed by id(image): no id may be reused)
        SIZE_OF[id(new)] = sizer
        sides.append((new, va, len(code)))
    try:
        (io, vo, no), (is_, vs, ns) = sides
        prove_pair(ctx, Func(io, vo, no, "orig", jtab=True), Func(is_, vs, ns, "ours", jtab=True), addr, ra)
        return True
    except (Unproven, RecursionError):
        return False
    except Exception:
        return False


# ---------------------------------------------------------------- --selftest-bisim
def lay_items(f):
    """f's instructions as layout items: lab (a label, here ("a", address)), ins, and for a
    direct jump `to`: the label of its target inside the function, or the absolute address
    of a tail jump's target. An item may also carry raw (bytes replacing the instruction)
    or head (the opcode of a jump that has no instruction: E9, or 0F 8x)."""
    out = []
    for i in f.insns:
        to = None
        if i.mnemonic.startswith("j") and f.target(i) is not None:
            to = ("a", f.target(i)) if f.target(i) in f.index else f.target(i)
        out.append({"lab": ("a", i.address), "ins": i, "to": to})
    return out


def lay_link(items, va):
    """Code for layout items placed one after the other at va: jumps rel32 to their labels'
    new places, direct calls and tail jumps to their unchanged targets."""
    def head(it):
        if it.get("head"):
            return it["head"]
        b = bytes(it["ins"].bytes)
        if it["ins"].mnemonic == "jmp":
            return b"\xE9"
        return bytes([0x0F, b[1] if b[0] == 0x0F else b[0] + 0x10])

    def size(it):
        if it.get("to") is not None:
            return len(head(it)) + 4
        if it.get("raw") is not None:
            return len(it["raw"])
        return 5 if it["ins"].mnemonic == "call" and it["ins"].bytes[0] == 0xE8 else it["ins"].size
    where, a = {}, va
    for it in items:
        if it.get("lab") is not None:
            if it["lab"] in where:
                raise ValueError("label twice")
            where[it["lab"]] = a
        a += size(it)
    out = bytearray()
    for it in items:
        end = va + len(out) + size(it)
        if it.get("to") is not None:
            t = it["to"] if isinstance(it["to"], int) else where[it["to"]]
            out += head(it) + ((t - end) & M).to_bytes(4, "little")
        elif it.get("raw") is not None:
            out += it["raw"]
        elif it["ins"].mnemonic == "call" and it["ins"].bytes[0] == 0xE8:
            out += b"\xE8" + ((it["ins"].operands[0].imm - end) & M).to_bytes(4, "little")
        else:
            out += bytes(it["ins"].bytes)
    return bytes(out)


def lay_first(f, b):
    return f.insns[f.blocks[b][0]].address


def lay_at(items, lab):
    return next(k for k, it in enumerate(items) if it.get("lab") == lab)


def lay_dup(f, items, T, P, tag):
    """Block T copied to the end of the function (labels (tag, address)), and predecessor P
    alone sent to the copy: its jump retargeted, or a `jmp copy` inserted where it fell
    through. The copy ends as T does, with a `jmp` to T's fall-through successor added
    where T falls through. An equivalent layout (T duplicated when it has other
    predecessors, moved otherwise)."""
    items = [dict(it) for it in items]
    tl = (tag, lay_first(f, T))
    cp = []
    for i in f.blocks[T]:
        it = dict(items[lay_at(items, ("a", f.insns[i].address))])
        it["lab"] = (tag, f.insns[i].address)
        cp.append(it)
    if f.kind[T] in ("fall", "jcc"):
        cp.append({"lab": None, "ins": None, "head": b"\xE9", "to": ("a", lay_first(f, f.succ[T][-1]))})
    k = lay_at(items, ("a", f.insns[f.blocks[P][-1]].address))
    if f.kind[P] == "jmp" or (f.kind[P] == "jcc" and f.succ[P][0] == T):
        items[k]["to"] = tl
    else:
        items.insert(k + 1, {"lab": None, "ins": None, "head": b"\xE9", "to": tl})
    return items + cp


def lay_invert(f, items, B, negate=True):
    """`jcc T ; F` as `jncc F ; jmp T` (negate=False: the condition kept, i.e. the two
    targets swapped: not equivalent)."""
    items = [dict(it) for it in items]
    k = lay_at(items, ("a", f.insns[f.blocks[B][-1]].address))
    b = bytes(items[k]["ins"].bytes)
    code = b[1] if b[0] == 0x0F else b[0] + 0x10
    taken = items[k]["to"]
    items[k]["head"] = bytes([0x0F, code ^ 1 if negate else code])
    items[k]["to"] = ("a", lay_first(f, f.succ[B][1]))
    items.insert(k + 1, {"lab": None, "ins": None, "head": b"\xE9", "to": taken})
    return items


def lay_flip(it):
    """One byte of a plain instruction changed (a displacement, an immediate or a register
    field, as --selftest does), or None."""
    ins = it.get("ins")
    if ins is None or it.get("to") is not None or it.get("raw") is not None:
        return None
    m, raw = ins.mnemonic, bytearray(ins.bytes)
    if m in ("ret", "nop", "call") or m.startswith("j"):
        return None
    if ins.disp_offset and ins.op_str.count("[") and ins.disp_size:
        raw[ins.disp_offset] ^= 4
    elif ins.imm_offset and ins.imm_size:
        raw[ins.imm_offset] ^= 4
    elif ins.modrm_offset and any(o.type == 1 for o in ins.operands) and not m.startswith("f"):
        raw[ins.modrm_offset] ^= 0x08
    else:
        return None
    return bytes(raw)


def lay_effect(it):
    """A push, a direct call or a store to memory (an effect of the block)."""
    ins = it.get("ins")
    if ins is None or it.get("to") is not None:
        return False
    m = ins.mnemonic
    if m == "push" or (m == "call" and ins.bytes[0] == 0xE8):
        return True
    return m in ("mov", "fstp", "fst", "fistp") and bool(ins.operands) and ins.operands[0].type == 3


def bisim_check(ctx, keep, addr, base, items_o, items_s):
    """prove_pair on addr with one or both sides laid out again (None: the side as it is).
    (True, "") or (False, reason)."""
    ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
    sides = []
    try:
        for f, img, va, items, sizer, label in ((base[0], ctx.orig_img, addr, items_o, ctx.sizes.get, "orig"),
                                                (base[1], ctx.ours_img, ra, items_s, ctx.our_size, "ours")):
            if items is None:
                sides.append(f)
                continue
            code = lay_link(items, va)
            new = Spliced(img, va, code)
            keep.append(new)  # (the caches are keyed by id(image): no id may be reused)
            SIZE_OF[id(new)] = sizer
            sides.append(Func(new, va, len(code), label, jtab=True))
        prove_pair(ctx, sides[0], sides[1], addr, ra)
        return True, ""
    except (Unproven, RecursionError) as ex:
        return False, str(ex)
    except Exception as ex:
        return False, f"internal error, {type(ex).__name__}: {ex}"


def selftest_bisim(ctx, count, per, seed):
    """Mutation tests for the product-graph proof (unfold), on `count` exact functions that
    prove, have no jump table and at least 4 blocks. The code of one side is laid out again
    (lay_link) and proved against the other side as it is.
    Equivalent layouts, which must be PROVEN:
      * a tail duplicated on our side (block T copied to the end, ONE predecessor sent to the
        copy: the original cross-jumped where ours did not), and on the original's side
        (ours cross-jumped where the original did not; a cross-jump undone);
      * a block moved (T has one predecessor: the copy replaces it);
      * a branch inverted (`jcc T ; F` as `jncc F ; jmp T`);
      * two tails duplicated at once.
    Mutants, which must be UNPROVEN, each built on a tail duplicated on our side (so that
    the index pairing has no say and the product graph decides):
      * one copy of the duplicated tail mutated (a byte of one instruction: the copy, or the
        tail the other predecessors still share);
      * a branch sent into the wrong copy (two tails duplicated, the predecessor of the first
        sent to the copy of the second);
      * a branch sent to another block (any jump, any other block or copy);
      * a branch's targets swapped (the inversion without negating the condition);
      * an effect (push, call, store) dropped from, or run twice in, the tail or its copy;
      * a loop back-edge (a jump to a lower address) sent elsewhere.
    Every result that is not the expected one is printed (CHECK), with the reason for an
    unproven control. A mutant that is PROVEN is not necessarily a hole (two tails with
    the same code, a jump sent to an equivalent block): each needs a look."""
    import random
    rng = random.Random(seed)
    exact = [int(k, 16) for k, e in ctx.report.items()
             if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 1500]
    rng.shuffle(exact)
    stats, odd, keep, done = collections.Counter(), [], [], 0

    def run(kind, expect, addr, base, io, is_, what):
        ok, why = bisim_check(ctx, keep, addr, base, io, is_)
        stats[(kind, "PROVEN" if ok else "UNPROVEN")] += 1
        if ok != expect:
            odd.append((kind, "PROVEN" if ok else "UNPROVEN", f"{addr:#x}", what, why[-200:]))
        return ok
    for addr in exact:
        if done >= count:
            break
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        size = ctx.our_size(ra)
        try:
            o = Func(ctx.orig_img, addr, max(ctx.sizes[addr], size) + 0x20, "orig", jtab=True)
            f = Func(ctx.ours_img, ra, size, "ours", jtab=True)
        except Unproven:
            continue
        if o.jt or f.jt or len(f.blocks) < 4 or len(o.blocks) != len(f.blocks) or not check(ctx, addr)[0]:
            continue
        base = (o, f)
        if not bisim_check(ctx, keep, addr, base, lay_items(o), lay_items(f))[0]:
            continue  # (the re-linked code itself must prove)
        cands = [(T, P) for T in range(1, len(f.blocks)) for P in f.preds[T] if f.kind[T] != "tail"]
        shared = [(T, P) for T, P in cands if len(f.preds[T]) > 1]
        if not shared:
            continue
        done += 1
        rng.shuffle(cands)
        rng.shuffle(shared)
        items = lay_items(f)
        for T, P in shared[:per]:
            what = f"block {T} at {lay_first(f, T):#x} for predecessor {P}"
            run("control: tail duplicated (ours)", True, addr, base, None, lay_dup(f, items, T, P, "c"), what)
            run("control: tail duplicated (original)", True, addr, base, lay_dup(o, lay_items(o), T, P, "c"), None, what)
        for T, P in [x for x in cands if len(f.preds[x[0]]) == 1][:per]:
            run("control: block moved (ours)", True, addr, base, None, lay_dup(f, items, T, P, "c"),
                f"block {T} at {lay_first(f, T):#x}")
        jccs = [b for b in range(len(f.blocks)) if f.kind[b] == "jcc"]
        rng.shuffle(jccs)
        for B in jccs[:per]:
            what = f"branch at {f.insns[f.blocks[B][-1]].address:#x}"
            run("control: branch inverted (ours)", True, addr, base, None, lay_invert(f, items, B), what)
            run("control: branch inverted (original)", True, addr, base, lay_invert(o, lay_items(o), B), None, what)
        two = [(a, b) for a in shared for b in shared if a[0] != b[0]]
        rng.shuffle(two)
        for (T1, P1), (T2, P2) in two[:per]:
            if P1 == P2:
                continue
            what = f"blocks {T1} (predecessor {P1}) and {T2} (predecessor {P2})"
            good = lay_dup(f, lay_dup(f, items, T1, P1, "c"), T2, P2, "d")
            if not run("control: two tails duplicated (ours)", True, addr, base, None, good, what):
                continue
            bad = lay_dup(f, lay_dup(f, items, T1, P1, "c"), T2, P2, "d")
            # P1's jump, which lay_dup sent to the copy of T1, into the copy of T2
            hit = [it for it in bad if it.get("to") == ("c", lay_first(f, T1))]
            if len(hit) == 1:
                hit[0]["to"] = ("d", lay_first(f, T2))
                run("branch into the wrong copy", False, addr, base, None, bad, what)
        for T, P in shared[:per]:
            dup = lay_dup(f, items, T, P, "c")
            what = f"block {T} at {lay_first(f, T):#x} duplicated for predecessor {P}"
            if not bisim_check(ctx, keep, addr, base, None, dup)[0]:
                continue
            tail = [k for k, it in enumerate(dup) if it.get("lab") and it["lab"][1] in
                    {f.insns[i].address for i in f.blocks[T]}]
            # one copy mutated
            flips = [k for k in tail if lay_flip(dup[k]) is not None]
            rng.shuffle(flips)
            for k in flips[:2]:
                bad = [dict(it) for it in dup]
                bad[k]["raw"] = lay_flip(dup[k])
                ins = dup[k]["ins"]
                run("one copy of the tail mutated", False, addr, base, None, bad,
                    f"{what}; {ins.address:#x} {ins.mnemonic} {ins.op_str} in the {'copy' if dup[k]['lab'][0] == 'c' else 'shared tail'}")
            # an effect dropped / run twice
            effs = [k for k in tail if lay_effect(dup[k])]
            rng.shuffle(effs)
            for k in effs[:2]:
                ins = dup[k]["ins"]
                w2 = f"{what}; {ins.address:#x} {ins.mnemonic} {ins.op_str} in the {'copy' if dup[k]['lab'][0] == 'c' else 'shared tail'}"
                bad = [dict(it) for it in dup]
                bad[k]["raw"] = b""
                run("an effect of the tail dropped", False, addr, base, None, bad, w2)
                bad = [dict(it) for it in dup]
                bad.insert(k + 1, dict(dup[k], lab=None))
                run("an effect of the tail run twice", False, addr, base, None, bad, w2)
            # a branch to another block; a back-edge elsewhere
            leaders = [("a", lay_first(f, b)) for b in range(1, len(f.blocks))] + [("c", lay_first(f, T))]

            def others(to):  # (T and its copy are the same code: not a wrong target for each other)
                return [x for x in leaders if x[1] != to[1]]
            jumps = [k for k, it in enumerate(dup) if isinstance(it.get("to"), tuple)]
            rng.shuffle(jumps)
            for k in jumps[:2]:
                bad = [dict(it) for it in dup]
                bad[k]["to"] = rng.choice(others(dup[k]["to"]))
                run("a branch sent to another block", False, addr, base, None, bad,
                    f"{what}; jump at {dup[k]['ins'].address if dup[k]['ins'] else 0:#x} to {bad[k]['to'][0]}:{bad[k]['to'][1]:#x}")
            back = [k for k in jumps if dup[k].get("ins") is not None and dup[k]["to"][1] <= dup[k]["ins"].address]
            for k in back[:2]:
                bad = [dict(it) for it in dup]
                bad[k]["to"] = rng.choice(others(dup[k]["to"]))
                run("a loop back-edge sent elsewhere", False, addr, base, None, bad,
                    f"{what}; jump at {dup[k]['ins'].address:#x} to {bad[k]['to'][0]}:{bad[k]['to'][1]:#x}")
            # a branch's targets swapped
            for B in jccs[:2]:
                run("a branch's targets swapped", False, addr, base, None, lay_invert(f, dup, B, negate=False),
                    f"{what}; branch at {f.insns[f.blocks[B][-1]].address:#x}")
    print(f"{done} exact functions laid out again")
    for k in sorted(stats):
        print(f"  {k[0]:38s} {k[1]:9s} {stats[k]}")
    for x in odd:
        print("  CHECK", x)


# movaps xmm0, [ecx+0x20] ; movaps [edx+0x40], xmm0 and the pieces of its mutants
SSE_LOAD, SSE_STORE = b"\x0F\x28\x41\x20", b"\x0F\x29\x42\x40"
SSE_CASES = [
    # (class, expected PROVEN, original's instructions, ours)
    ("control: the same 16-byte copy", True, [SSE_LOAD, SSE_STORE], [SSE_LOAD, SSE_STORE]),
    ("control: movups copy", True, [b"\x0F\x10\x41\x20", b"\x0F\x11\x42\x40"], [b"\x0F\x10\x41\x20", b"\x0F\x11\x42\x40"]),
    ("control: through xmm1 on both sides", True, [SSE_LOAD, b"\x0F\x28\xC8", b"\x0F\x29\x4A\x40"],
     [SSE_LOAD, b"\x0F\x28\xC8", b"\x0F\x29\x4A\x40"]),
    ("control: independent store moved (same base, disjoint)", True,
     [SSE_LOAD, b"\x89\x41\x30", SSE_STORE], [b"\x89\x41\x30", SSE_LOAD, SSE_STORE]),
    ("control: store just below the loaded cells moved", True,
     [SSE_LOAD, b"\x89\x41\x1C", SSE_STORE], [b"\x89\x41\x1C", SSE_LOAD, SSE_STORE]),
    ("control: store just above the stored cells moved", True,
     [SSE_LOAD, SSE_STORE, b"\x89\x42\x50"], [SSE_LOAD, b"\x89\x42\x50", SSE_STORE]),
    ("load moved after a store into its last cell", False,
     [SSE_LOAD, b"\x89\x41\x2C", SSE_STORE], [b"\x89\x41\x2C", SSE_LOAD, SSE_STORE]),
    ("load moved after a store straddling its first cell", False,
     [SSE_LOAD, b"\x89\x41\x1E", SSE_STORE], [b"\x89\x41\x1E", SSE_LOAD, SSE_STORE]),
    ("16-byte store moved after a store straddling its end", False,
     [SSE_LOAD, SSE_STORE, b"\x89\x42\x4E"], [SSE_LOAD, b"\x89\x42\x4E", SSE_STORE]),
    ("load displacement +4", False, [SSE_LOAD, SSE_STORE], [b"\x0F\x28\x41\x24", SSE_STORE]),
    ("load displacement +16", False, [SSE_LOAD, SSE_STORE], [b"\x0F\x28\x41\x30", SSE_STORE]),
    ("store displacement +4", False, [SSE_LOAD, SSE_STORE], [SSE_LOAD, b"\x0F\x29\x42\x44"]),
    ("store displacement +16", False, [SSE_LOAD, SSE_STORE], [SSE_LOAD, b"\x0F\x29\x42\x50"]),
    ("source and destination exchanged", False, [SSE_LOAD, SSE_STORE], [b"\x0F\x28\x42\x40", b"\x0F\x29\x41\x20"]),
    ("load moved after a store into its source", False,
     [SSE_LOAD, b"\x89\x41\x24", SSE_STORE], [b"\x89\x41\x24", SSE_LOAD, SSE_STORE]),
    ("16-byte store moved after a store into its cells", False,
     [SSE_LOAD, SSE_STORE, b"\x89\x42\x48"], [SSE_LOAD, b"\x89\x42\x48", SSE_STORE]),
    ("16-byte store moved across a store through another pointer", False,
     [SSE_LOAD, SSE_STORE, b"\x89\x41\x48"], [SSE_LOAD, b"\x89\x41\x48", SSE_STORE]),
    ("movaps load for the original's movups (may fault)", False,
     [b"\x0F\x10\x41\x20", SSE_STORE], [SSE_LOAD, SSE_STORE]),
    ("movaps store for the original's movups (may fault)", False,
     [SSE_LOAD, b"\x0F\x11\x42\x40"], [SSE_LOAD, SSE_STORE]),
    ("movups for the original's movaps (strict: the fault is lost)", False,
     [SSE_LOAD, SSE_STORE], [b"\x0F\x10\x41\x20", SSE_STORE]),
    ("movaps on a stack cell 4 bytes off", False,
     [b"\x0F\x28\x44\x24\x10", SSE_STORE], [b"\x0F\x28\x44\x24\x14", SSE_STORE]),
    ("another xmm register (strict: xmm state is compared by name)", False,
     [SSE_LOAD, SSE_STORE], [b"\x0F\x28\x49\x20", b"\x0F\x29\x4A\x40"]),
    ("copy of the wrong register (xmm1 never written)", False,
     [SSE_LOAD, SSE_STORE], [SSE_LOAD, b"\x0F\x29\x4A\x40"]),
    ("an xmm value left over that the original does not leave", False,
     [SSE_LOAD, SSE_STORE], [SSE_LOAD, SSE_STORE, b"\x0F\x28\x49\x20"]),
]


LINCROSS_FUNCS = (0x411cf0, 0x414990, 0x415e80, 0x4788b0, 0x4e9250)
# Known equivalent mutants of those functions, excluded by site, as offsets from the start of OUR copy
# (our absolute addresses move whenever the build relinks: they went stale twice, 13 "PROVEN" mutants
# that were these same sites; the offsets move only if the function's own code changes):
#  0x4788b0: `mov ecx, [0x841ee0]` at +0x233 and +0x3b0 loads `this` for LevelManager::SetLights
#    (orig 0x46faa0), which overwrites ecx in its second instruction and never reads `this`: a dead load.
#  0x4e9250: the loads at +0x54e and +0x554 (`mov ecx, [0x609f20] ; mov edx, [0x609f1c] ; add edx, ecx ;
#    shl edx, 1`) feed one add, a commutative sum: exchanging them gives the same sum.
LINCROSS_EQUIV_SITES = {0x4788b0: {0x233, 0x3b0}}
LINCROSS_EQUIV_SWAPS = {0x4e9250: {frozenset((0x54e, 0x554))}}


def selftest_lincross(ctx):
    """LIN_CROSS: (1) hand-built sums through Prover.unify and the frozen compare (the globals of
    Nidhiki_ProcessConstraction, proven first): the original's terms and ours sort differently;
    each case's EQUAL / not equal is expected for LIN_CROSS on and off, and at least one case is
    EQUAL only with the rule; (2) mutants of the five functions that became PROVEN through the
    rule (another address at one site, two addresses exchanged, two sites changed, add/sub and
    inc/dec swapped, a scale, an immediate): all must be UNPROVEN, minus the known equivalent
    sites above. Prints one summary line per part."""
    import itertools
    import struct
    cls = Prover
    keep = {}
    oprove = cls.prove

    def prove(self):
        oprove(self)
        keep["p"] = self
    cls.prove = prove
    saved = LIN_CROSS[0]
    try:
        LIN_CROSS[0] = True
        assert check(ctx, 0x411cf0)[0], "0x411cf0 must be PROVEN first"
        pr = keep["p"]
        CDo, SDo, TMo, CBo = 0x5f9b90, 0x5f9b94, 0x5f9bb0, 0x63fd18
        CDs, SDs, TMs, CBs = 0x604e08, 0x604e0c, 0x604e24, 0x626c74
        tag = [100]
        s = lambda t, c=0: lin(t, c)
        bad = []
        rows = []

        def run(name, build, expect_new, expect_old):
            # (when ids were a counter, creating OUR loads first, then the common term, then the
            # ORIGINAL's loads made the two linear forms sort their terms differently; since
            # r3-dforder the ids are hashes and the order is whatever the hashes give)
            tag[0] += 1
            V = mk("ver0", (tag[0],))
            L = lambda x: mk("ld", (4,), (const(x), V))
            for x in (CDs, SDs, TMs, CBs):
                L(x)
            X = mk("ld", (4,), (lin({mk("ld", (4,), (const(0x1234), V)): 1}, 0x20), V))
            for x in (CDo, SDo, TMo, CBo):
                L(x)
            eo, es = build(L, X, V, mk)
            got = []
            for mode in (True, False):
                LIN_CROSS[0] = mode
                pr.gamma = {}
                pr.sigma = {}
                pr.memo.clear()
                pr.frozen = False
                first = pr.unify(eo, es)
                pr.frozen = True
                pr.memo.clear()
                got.append(bool(first and pr.same(eo, es)))
            LIN_CROSS[0] = True
            pr.frozen = False
            want = (expect_new, expect_old)
            rows.append((name, tuple(got), want))
            if tuple(got) != want:
                bad.append((name, tuple(got), want))
                print(f"  CHECK synthetic {name}: got (rule, no rule) = {tuple(got)}, expected {want}")

        run("X + CD, right global", lambda L, X, V, mk: (s({L(CDo): 1, X: 1}), s({L(CDs): 1, X: 1})), True, False)
        run("X + CD, X + ld(4*X + CD) both right", lambda L, X, V, mk: (s({X: 1, mk("ld", (4,), (s({X: 4}, CDo), V)): 1}), s({X: 1, mk("ld", (4,), (s({X: 4}, CDs), V)): 1})), True, True)
        run("X + CD against X + SD (another global)", lambda L, X, V, mk: (s({L(CDo): 1, X: 1}), s({L(SDs): 1, X: 1})), False, False)
        run("X + CD against X + Timer (another global)", lambda L, X, V, mk: (s({L(CDo): 1, X: 1}), s({L(TMs): 1, X: 1})), False, False)
        run("X - CD against CD - X (swapped roles)", lambda L, X, V, mk: (s({X: 1, L(CDo): -1}), s({X: -1, L(CDs): 1})), False, False)
        run("CD - SD against SD - CD (swapped roles)", lambda L, X, V, mk: (s({L(CDo): 1, L(SDo): -1}), s({L(SDs): 1, L(CDs): -1})), False, False)
        run("X + CD - SD against X + SD - CD (two terms differ)", lambda L, X, V, mk: (s({X: 1, L(CDo): 1, L(SDo): -1}), s({X: 1, L(SDs): 1, L(CDs): -1})), False, False)
        run("X + CD - CB against X + CB - CD (two terms differ)", lambda L, X, V, mk: (s({X: 1, L(CDo): 1, L(CBo): -1}), s({X: 1, L(CBs): 1, L(CDs): -1})), False, False)
        run("X + 4*CD against X + 2*CD (a coefficient)", lambda L, X, V, mk: (s({X: 1, L(CDo): 4}), s({X: 1, L(CDs): 2})), False, False)
        run("2*X + CD against X + CD (a coefficient)", lambda L, X, V, mk: (s({X: 2, L(CDo): 1}), s({X: 1, L(CDs): 1})), False, False)
        run("4*X + CD against X + 4*CD (coefficients exchanged)", lambda L, X, V, mk: (s({X: 4, L(CDo): 1}), s({X: 1, L(CDs): 4})), False, False)
        run("X + CD + 4 against X + CD + 8 (a constant)", lambda L, X, V, mk: (s({X: 1, L(CDo): 1}, 4), s({X: 1, L(CDs): 1}, 8)), False, False)
        run("X + ld(4*X + CD) against X + ld(4*X + SD)", lambda L, X, V, mk: (s({X: 1, mk("ld", (4,), (s({X: 4}, CDo), V)): 1}), s({X: 1, mk("ld", (4,), (s({X: 4}, SDs), V)): 1})), False, False)
        run("X + ld(4*X + CD) against X + ld(8*X + CD)", lambda L, X, V, mk: (s({X: 1, mk("ld", (4,), (s({X: 4}, CDo), V)): 1}), s({X: 1, mk("ld", (4,), (s({X: 8}, CDs), V)): 1})), False, False)
        run("X + ld(CD + 4) against X + ld(CD + 8) (a constant inside)", lambda L, X, V, mk: (s({X: 1, L(CDo + 4): 1}), s({X: 1, L(CDs + 8): 1})), False, False)
        # two terms left on each side: paired (r3-dforder) by what learn() accepts, so EQUAL with the rule
        run("X + CD + CB, both right (two terms left: paired)", lambda L, X, V, mk: (s({X: 1, L(CDo): 1, L(CBo): 1}), s({X: 1, L(CBs): 1, L(CDs): 1})), True, False)
        only_rule = sum(1 for _, g, _w in rows if g[0] and not g[1])
        print(f"lincross synthetic: {len(rows)} cases, {len(bad)} unexpected, {only_rule} EQUAL only with LIN_CROSS")
        # (2) mutants of the five functions, rule on
        LIN_CROSS[0] = True
        P4 = lambda v: struct.pack("<I", v & 0xffffffff)
        total = proven = excluded = 0
        for a in LINCROSS_FUNCS:
            keep.clear()
            ok, _ = check(ctx, a)
            if not ok:
                print(f"  CHECK {a:#x}: not PROVEN with the rule")
                bad.append((a, "baseline"))
                continue
            gamma = dict(keep["p"].gamma)
            img = keep["p"].s.image
            data = sorted(vr for vr in gamma if img.section(vr) and img.section(vr)[0] != ".text")
            e = ctx.report[f"{a:#x}"]
            ra = int(e["recomp"], 16)
            f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
            sites = []
            for ins in f.insns:
                raw = bytes(ins.bytes)
                if ins.mnemonic == "call" or ins.mnemonic.startswith("j"):
                    continue
                for t in data:
                    i = raw.find(P4(t))
                    if i >= 0:
                        sites.append((ins, i, t))
            muts = []

            def put(p, at, bs):
                for k, b in enumerate(bs):
                    p[at + k] = b
            for ins, i, t in sites:
                alts = sorted((x for x in data if x != t), key=lambda x: abs(x - t))[:5] + [t + 4, t - 4, t + 8, t - 8]
                for x in dict.fromkeys(alts):
                    p = {}
                    put(p, ins.address + i, P4(x))
                    muts.append(("other", {ins.address}, p))
            for x, y in itertools.combinations(data, 2):
                p = {}
                for ins, i, t in sites:
                    if t == x:
                        put(p, ins.address + i, P4(y))
                    if t == y:
                        put(p, ins.address + i, P4(x))
                if p:
                    muts.append(("swap-all", set(), p))
            for (i1, b1, t1), (i2, b2, t2) in itertools.combinations(sites, 2):
                if i1.address == i2.address or abs(f.insns.index(i1) - f.insns.index(i2)) > 12:
                    continue
                p = {}
                put(p, i1.address + b1, P4(t1 + 4))
                put(p, i2.address + b2, P4(t2 + 4))
                muts.append(("two+4", {i1.address, i2.address}, p))
                if t1 != t2:
                    p = {}
                    put(p, i1.address + b1, P4(t2))
                    put(p, i2.address + b2, P4(t1))
                    muts.append(("two-swap", {i1.address, i2.address}, p))
            for ins in f.insns:
                raw = bytes(ins.bytes)
                k = 0
                while raw[k] in (0x66, 0x67, 0xf2, 0xf3, 0x2e, 0x36, 0x3e, 0x26, 0x64, 0x65):
                    k += 1
                op = raw[k]
                if ins.mnemonic in ("sub", "add"):
                    sub = ins.mnemonic == "sub"
                    if op in (0x29, 0x2b, 0x2d, 0x01, 0x03, 0x05) and (op >= 0x28) == sub:
                        muts.append(("sub/add", {ins.address}, {ins.address + k: op - 0x28 if sub else op + 0x28}))
                    elif op in (0x81, 0x83) and ((raw[k + 1] >> 3) & 7) == (5 if sub else 0) and "esp" not in ins.op_str:
                        muts.append(("sub/add", {ins.address}, {ins.address + k + 1: raw[k + 1] ^ 0x28}))
                if ins.mnemonic in ("add", "sub", "lea") and ins.imm_offset and ins.imm_size and "esp" not in ins.op_str:
                    muts.append(("constant", {ins.address}, {ins.address + ins.imm_offset: raw[ins.imm_offset] ^ 4}))
                if ins.mnemonic == "lea" and ins.disp_offset and ins.disp_size and "esp" not in ins.op_str:
                    muts.append(("constant", {ins.address}, {ins.address + ins.disp_offset: raw[ins.disp_offset] ^ 4}))
                if ins.mnemonic in ("inc", "dec") and 0x40 <= op <= 0x4f:
                    muts.append(("inc/dec", {ins.address}, {ins.address + k: op ^ 8}))
                mo = ins.modrm_offset
                if mo and (raw[mo] >> 6) != 3 and (raw[mo] & 7) == 4 and ((raw[mo + 1] >> 3) & 7) != 4:
                    sib = raw[mo + 1]
                    for ns in range(4):
                        if ns != sib >> 6:
                            muts.append(("scale", {ins.address}, {ins.address + mo + 1: (sib & 0x3f) | (ns << 6)}))
            n = pv = ex = 0
            for kind, at, p in muts:
                rel = {x - ra for x in at}
                if kind in ("other", "two+4") and rel & LINCROSS_EQUIV_SITES.get(a, set()):
                    ex += 1
                    continue
                if kind == "two-swap" and frozenset(rel) in LINCROSS_EQUIV_SWAPS.get(a, set()):
                    ex += 1
                    continue
                n += 1
                okm, _why = check(ctx, a, patch=p)
                if okm:
                    pv += 1
                    bad.append((a, kind, sorted(at)))
                    print(f"  CHECK {a:#x} PROVEN mutant [{kind}] at {sorted(hex(x) for x in at)}")
            print(f"lincross mutants {a:#x}: {n} mutants, {pv} PROVEN, {ex} known-equivalent sites excluded")
            total += n
            proven += pv
            excluded += ex
        print(f"lincross selftest: synthetic {len(rows)} cases ({only_rule} only with the rule), mutants {total} on "
              f"{len(LINCROSS_FUNCS)} functions, {proven} PROVEN, {excluded} excluded; {'OK' if not bad else 'FAILED: ' + str(len(bad))}")
    finally:
        cls.prove = oprove
        LIN_CROSS[0] = saved


# ---------------------------------------------------------------- selftest: r3-dforder (the audit's)
# The functions whose proof came with, or rests on, the r3-dforder proposals (hash ids, program-order
# effect matching, VER_CROSS, the learnable() probe): 0x530af0 and 0x564c50 were new proofs, 0x596a30
# is the one VER_CROSS is needed for. A function that is no longer in the report or no longer
# PROVEN (it became exact, or our build changed) is skipped with a note, not a failure.
DFORDER_FUNCS = (0x530af0, 0x564c50, 0x596a30)
DFORDER_PROBE_FUNCS = (0x421230, 0x4da4d0, 0x5335c0, 0x53fd30, 0x540430, 0x563a40)  # learnable() runs in their proofs
DFORDER_SYN_BASE = 0x411cf0  # its proof supplies real data-address pairs for the synthetic cases


def selftest_dforder(ctx, per=120, seed=1):
    """r3-dforder (required by its 2026-12-15 audit). Four parts, one summary line each:
    (1) no trace: every learnable() call of the proofs below is wrapped and gamma, sigma, the
        string count and the frozen flag are compared before and after (they must be the same
        objects' same contents), and the answer must be the one learn() then gives for that
        proposal on a copy;
    (2) synthetic memory versions, commutative nodes and linear forms built from real data-address
        pairs: the equivalent ones must be EQUAL with the rules under several id orders (other
        `ver0` tags, hence other hashes), the non-equivalent ones (stores' values exchanged, a
        store at another address or width, another count, non-commutative operands exchanged,
        another coefficient) never EQUAL, rules on or off;
    (3) mutants of OUR side of DFORDER_FUNCS in the classes that are never equivalent there
        (another data address at one site, two data addresses exchanged everywhere, a store
        dropped, two stores exchanged): all must be UNPROVEN;
    (4) forced id collisions: the same proofs and a sample of the same mutants on a fresh node
        table whose ids are 16 bits wide (thousands of collisions, all resolved by probing): the
        table must stay injective (one id per key, one key per id) and no mutant may be PROVEN."""
    import itertools
    import random
    import struct
    g = globals()
    cls = Prover
    keep = {}
    oprove, olearnable = cls.prove, cls.learnable
    probes = collections.Counter()
    bad = []

    def prove(self):
        oprove(self)
        keep["p"] = self

    def learnable(self, d):
        before = (dict(self.gamma), dict(self.sigma), self.strings, self.frozen)
        want = None
        if not self.frozen:
            twin = copy.copy(self)
            twin.gamma, twin.sigma, twin.memo = dict(self.gamma), dict(self.sigma), {}
            want = bool(cls.learn(twin, d))
        r = olearnable(self, d)
        probes["calls"] += 1
        probes["yes" if r else "no"] += 1
        if (self.gamma, self.sigma, self.strings, self.frozen) != before or self.memo:
            probes["trace"] += 1
        if want is not None and bool(r) != want:
            probes["answer"] += 1
        return r
    cls.prove, cls.learnable = prove, learnable
    saved = (VER_CROSS[0], PROBE[0], LIN_CROSS[0])
    P4 = lambda v: struct.pack("<I", v & 0xffffffff)

    def mutants(a):
        e = ctx.report[f"{a:#x}"]
        ra = int(e["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        img = keep["p"].s.image
        data = sorted(vr for vr in keep["p"].gamma if img.section(vr) and img.section(vr)[0] != ".text")
        muts = []
        sites = []

        def put(p, at, bs):
            for k, b in enumerate(bs):
                p[at + k] = b

        def store(i):
            return (i.mnemonic == "mov" and "[" in i.op_str.split(",")[0]) or (i.mnemonic == "fstp" and "[" in i.op_str)
        for n, ins in enumerate(f.insns):
            raw = bytes(ins.bytes)
            if ins.mnemonic == "call" or ins.mnemonic.startswith("j"):
                continue
            where = f"{ins.address:#x} {ins.mnemonic} {ins.op_str}"
            for t in data:
                i = raw.find(P4(t))
                if i >= 0:
                    sites.append((ins, i, t))
                    for x in dict.fromkeys(sorted((x for x in data if x != t), key=lambda x: abs(x - t))[:4] + [t + 4, t - 4]):
                        p = {}
                        put(p, ins.address + i, P4(x))
                        muts.append(("another address", f"{where}: {t:#x} -> {x:#x}", p))
            if store(ins):
                p = {ins.address + j: 0x90 for j in range(len(raw))}
                if ins.mnemonic == "fstp":
                    p[ins.address], p[ins.address + 1] = 0xDD, 0xD8  # fstp st(0): the x87 stack as before
                muts.append(("store dropped", where, p))
                for ins2 in f.insns[n + 1:n + 14]:
                    if store(ins2) and ins2.mnemonic == ins.mnemonic and len(ins2.bytes) == len(raw) and bytes(ins2.bytes) != raw:
                        p = {}
                        put(p, ins.address, bytes(ins2.bytes))
                        put(p, ins2.address, raw)
                        muts.append(("two stores exchanged", f"{where} / {ins2.address:#x} {ins2.mnemonic} {ins2.op_str}", p))
        for x, y in itertools.combinations(data, 2):
            p = {}
            for ins, i, t in sites:
                if t in (x, y):
                    put(p, ins.address + i, P4(y if t == x else x))
            if p:
                muts.append(("two addresses exchanged everywhere", f"{x:#x} <-> {y:#x}", p))
        return muts

    def run_mutants(a, n, tag):
        keep.clear()
        if f"{a:#x}" not in ctx.report or not check(ctx, a)[0]:
            print(f"  note {a:#x}: not PROVEN now{tag} (skipped)")
            return 0, 0
        muts = mutants(a)
        random.Random(seed * 1000003 + a).shuffle(muts)
        pv = 0
        for kind, where, p in muts[:n]:
            if check(ctx, a, patch=p)[0]:
                pv += 1
                bad.append((a, kind, where))
                print(f"  CHECK {a:#x} PROVEN mutant{tag} [{kind}] {where}")
        return len(muts[:n]), pv
    try:
        VER_CROSS[0] = PROBE[0] = LIN_CROSS[0] = True
        # (2) synthetic
        keep.clear()
        syn = [0, 0, 0, 0]  # equivalent cases run, of those EQUAL without the rules, non-equivalent cases run, cases
        if f"{DFORDER_SYN_BASE:#x}" in ctx.report and check(ctx, DFORDER_SYN_BASE)[0]:
            pr = keep["p"]
            img = pr.s.image
            pairs = [(vo, vr) for vr, vo in sorted(pr.gamma.items()) if img.section(vr) and img.section(vr)[0] == ".data"
                     and vo != vr and (vo + 4) not in pr.gamma.values() and (vr + 4) not in pr.gamma]
            good = []

            def alone(vo, vr):
                pr.gamma, pr.sigma, pr.frozen = {}, {}, False
                pr.memo.clear()
                return pr.learn(("const", vo, vr, False))
            for vo, vr in pairs:  # pairs learn() takes alone, and refuses crosswise against the ones kept
                if alone(vo, vr) and all(not alone(vo, r2) and not alone(o2, vr) for o2, r2 in good):
                    good.append((vo, vr))
                if len(good) == 3:
                    break
            if len(good) < 3:
                print(f"  note: only {len(good)} usable data pairs in {DFORDER_SYN_BASE:#x}'s proof: synthetic part skipped")
            else:
                (o1, s1), (o2, s2), (o3, s3) = good

                def case(name, build, equal):
                    syn[3] += 1
                    for tag in range(900, 908):
                        B = mk("ver0", (tag,))
                        L = lambda x: mk("ld", (4,), (const(x), B))
                        X, Y, Z = (mk("ld", (4,), (lin({mk("in", (tag, "esi")): 1}, k), B)) for k in (0x20, 0x24, 0x28))
                        st = lambda a, v, w=4: mk("st", (w,), (const(a), v))
                        ver = lambda *ss: mk("ver", (), (B,) + tuple(sorted(ss)))
                        eo, es = build(L, st, ver, X, Y, Z)
                        got = []
                        for mode in (True, False):
                            VER_CROSS[0] = PROBE[0] = mode
                            pr.gamma, pr.sigma, pr.frozen = {}, {}, False
                            pr.memo.clear()
                            first = pr.unify(eo, es)
                            pr.frozen = True
                            pr.memo.clear()
                            got.append(bool(first and pr.same(eo, es)))
                        VER_CROSS[0] = PROBE[0] = True
                        pr.frozen = False
                        if equal:
                            syn[0] += 1
                            syn[1] += got[1]
                        else:
                            syn[2] += 1
                        if got[0] != equal or (got[1] and not equal):
                            bad.append((name, tag, tuple(got)))
                            print(f"  CHECK synthetic {name} (tag {tag}): (rules, no rules) = {tuple(got)}, expected {'EQUAL with the rules' if equal else 'never EQUAL'}")
                case("ver: two stores to two globals", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, X), st(s2, Y))), True)
                case("ver: three stores to three globals", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y), st(o3, Z)), ver(st(s1, X), st(s2, Y), st(s3, Z))), True)
                case("ver: the two stores' values exchanged", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, Y), st(s2, X))), False)
                case("ver: a store at another global", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, X), st(s3, Y))), False)
                case("ver: a store 4 bytes further", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, X), st(s2 + 4, Y))), False)
                case("ver: a store of another width", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, X), st(s2, Y, 2))), False)
                case("ver: a store of another value", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, X), st(s2, Z))), False)
                case("ver: a store on one side only", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y)), ver(st(s1, X), st(s2, Y), st(s3, Z))), False)
                case("ver: the same count, one store replaced", lambda L, st, ver, X, Y, Z: (ver(st(o1, X), st(o2, Y), st(o3, Z)), ver(st(s1, X), st(s2, Y), st(s2, Z))), False)
                case("xor of two globals", lambda L, st, ver, X, Y, Z: (mk("xor", (4,), (L(o1), L(o2))), mk("xor", (4,), (L(s1), L(s2)))), True)
                case("xor against and", lambda L, st, ver, X, Y, Z: (mk("xor", (4,), (L(o1), L(o2))), mk("and", (4,), (L(s1), L(s2)))), False)
                case("xor of two globals, one another global", lambda L, st, ver, X, Y, Z: (mk("xor", (4,), (L(o1), L(o2))), mk("xor", (4,), (L(s1), L(s3)))), False)
                case("shl: operands exchanged", lambda L, st, ver, X, Y, Z: (mk("shl", (4,), (L(o1), L(o2))), mk("shl", (4,), (L(s2), L(s1)))), False)
                case("sum of three globals", lambda L, st, ver, X, Y, Z: (lin({L(o1): 1, L(o2): 1, L(o3): 1}, 0), lin({L(s1): 1, L(s2): 1, L(s3): 1}, 0)), True)
                case("sum of three globals, one coefficient -1", lambda L, st, ver, X, Y, Z: (lin({L(o1): 1, L(o2): 1, L(o3): 1}, 0), lin({L(s1): 1, L(s2): 1, L(s3): -1}, 0)), False)
                case("o1 - o2 + o3 against s2 - s1 + s3", lambda L, st, ver, X, Y, Z: (lin({L(o1): 1, L(o2): -1, L(o3): 1}, 0), lin({L(s2): 1, L(s1): -1, L(s3): 1}, 0)), False)
        else:
            print(f"  note: {DFORDER_SYN_BASE:#x} is not PROVEN now: synthetic part skipped")
        print(f"dforder synthetic: {syn[3]} cases, {syn[0]} equivalent runs (EQUAL with the rules; {syn[1]} also without), "
              f"{syn[2]} non-equivalent runs (never EQUAL)")
        # (1) and (3): the proofs and their mutants, the probe watched throughout
        total = proven = 0
        for a in DFORDER_PROBE_FUNCS:
            if f"{a:#x}" in ctx.report:
                check(ctx, a)
        for a in DFORDER_FUNCS:
            n, pv = run_mutants(a, per, "")
            total += n
            proven += pv
        print(f"dforder mutants: {total} on {len(DFORDER_FUNCS)} functions, {proven} PROVEN")
        # (4) forced collisions: a fresh table, ids of 16 bits
        coll = [0]

        def narrow(key):
            h = hashlib.blake2b(repr(key).encode(), digest_size=8).digest()
            i = max(int.from_bytes(h, "little") & 0xFFFF, 2)
            while i in INFO:
                coll[0] += 1
                i += 1
            return i
        state = {k: g[k] for k in _PERSALT}
        oid = g["_node_id"]
        roots = {("esp0", (), ()): 0, ("fsbase", (), ()): 1}
        g.update({"NODES": dict(roots), "INFO": {v: k for k, v in roots.items()}, "_INPUTS": {}, "_INPUTS_WIDE": {},
                  "_ARGBYTES": {}, "_STACKPOP": {}, "_ANALYSED": set(), "_SIZE": {}, "_node_id": narrow})
        try:
            ctotal = cproven = 0
            for a in DFORDER_FUNCS:
                n, pv = run_mutants(a, max(per // 4, 10), " (16-bit ids)")
                ctotal += n
                cproven += pv
            inj = len(g["NODES"]) == len(g["INFO"]) and all(g["INFO"][i] == k for k, i in g["NODES"].items())
            nodes = len(g["NODES"])
        finally:
            g.update(state)
            g["_node_id"] = oid
        if not inj or not coll[0]:
            bad.append(("collisions", inj, coll[0]))
        print(f"dforder collisions: {nodes} nodes, {coll[0]} probe steps, table injective: {inj}; {ctotal} mutants, {cproven} PROVEN")
        if probes["trace"] or probes["answer"] or not probes["calls"]:
            bad.append(("probe", dict(probes)))
        print(f"dforder probe: {probes['calls']} learnable() calls ({probes['yes']} yes, {probes['no']} no), "
              f"{probes['trace']} left a trace, {probes['answer']} disagreed with learn()")
        print(f"dforder selftest: {'OK' if not bad else 'FAILED: ' + str(len(bad))}")
    finally:
        cls.prove, cls.learnable = oprove, olearnable
        VER_CROSS[0], PROBE[0], LIN_CROSS[0] = saved


def selftest_new(ctx, count, seed):
    """Mutants for the constructs added on 2026-12-04, on `count` exact, proven functions each.
    SSE: no exact function of the build uses movaps/movups as a plain copy (each is followed
    by mulps), so the cases are SYNTHETIC: a 16-byte copy inserted at the entry, on both sides,
    with one of the two sides altered (SSE_CASES; controls must be PROVEN, mutants UNPROVEN).
    Jump tables: selftest_jtab. Call arguments: selftest_args. Every result that is not the
    expected one is printed (CHECK)."""
    import random
    rng = random.Random(seed)
    exact = [int(k, 16) for k, e in ctx.report.items()
             if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 1500]
    rng.shuffle(exact)
    stats, odd, keep = collections.Counter(), [], []
    done = 0
    for addr in exact:
        if done >= count:
            break
        if not check_index(ctx, addr)[0] or not splice_index(ctx, keep, addr):
            continue  # (the second: the re-linked code itself must prove)
        done += 1
        for name, expect, co, cs_ in SSE_CASES:
            ok = splice_check(ctx, keep, addr, [(0, x) for x in co], [(0, x) for x in cs_])
            stats[("sse", name, "PROVEN" if ok else "UNPROVEN")] += 1
            if ok != expect:
                odd.append(("sse", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
    print(f"{done} exact functions with an inserted 16-byte copy")
    jdone = selftest_jtab(ctx, count, rng, exact, stats, odd)
    print(f"{jdone} exact functions with a jump table mutated")
    adone, saved = selftest_args(ctx, count, exact, stats, odd, keep)
    print(f"{adone} exact functions with calls mutated")
    for k in sorted(stats):
        print(f"  {k[0]:5s} {k[1]:62s} {k[2]:9s} {stats[k]}")
    for x in odd:
        print("  CHECK", x)
    for (callee, reg), n in sorted(saved.items()):
        print(f"  UNOBSERVED {reg} at {n} call(s) of {callee:#x} {ctx.report.get(f'{callee:#x}', {}).get('name', '?')}")


def cookie_points(f):
    """(prologue xor, its register, the store into the cookie cell, the cell's offset from the
    entry esp, one epilogue xor) of a function whose /GS idiom Func.cookie_xors accepts."""
    depth = f.depths()
    ck = sorted(f.cookie_xors(depth))
    if not ck:
        return None
    X = f.cs.x86
    pro = ck[0]
    r = f.insns[pro].reg_name(f.insns[pro].operands[0].reg)
    for s in range(pro + 1, len(f.insns)):
        i = f.insns[s]
        if i.mnemonic == "mov" and i.operands[0].type == X.X86_OP_MEM and i.operands[1].type == X.X86_OP_REG \
                and i.reg_name(i.operands[1].reg) == r:
            return pro, r, s, i.operands[0].mem.disp - depth[s], ck[1], depth
    return None


def cookie_mutants(f):
    """[(name, [(index, bytes)])]: instructions inserted into f that each break one clause of
    Func.cookie_xors (the cookie value read again, a second xor with esp, the cookie cell read
    or its address taken, ecx copied on the way to the check)."""
    pro, r, s, C, epi, depth = cookie_points(f)
    disp = ((C + depth[s + 1]) & M).to_bytes(4, "little")
    return [
        ("the cookie value copied after its store", [(s + 1, {"eax": b"\x8B\xD0", "ecx": b"\x8B\xD1", "edx": b"\x8B\xC2"}[r])]),
        ("a second `xor edx, esp`", [(s + 1, b"\x33\xD4")]),
        ("the cookie cell read (`mov edx, [C]`)", [(s + 1, b"\x8B\x94\x24" + disp)]),
        ("the cookie cell's address taken (`lea edx, [C]`)", [(s + 1, b"\x8D\x94\x24" + disp)]),
        ("ecx copied before the check (`mov edx, ecx`)", [(epi + 1, b"\x8B\xD1")]),
    ]


def cookie_mutants_audit(f):
    """More of the same, from the 2026-12-04 audit, for the recogniser only (they clobber
    registers or call, so a whole proof says nothing about them): each left `esp ^ cookie`
    readable and was accepted.
      * a partial write of r, then r copied (`mov al, 0` counted as the write that kills eax);
      * a call that keeps r, then r copied (the search for r's death stopped at any call whose
        callee does not read r; a callee that never touches r hands the value back);
      * the cookie cell popped (`add esp, n ; pop edx ; sub esp, n + 4`: [esp] is no operand)."""
    pro, r, s, C, epi, depth = cookie_points(f)
    copy_ = {"eax": b"\x8B\xD0", "ecx": b"\x8B\xD1", "edx": b"\x8B\xC2"}[r]
    low = {"eax": b"\xB0\x00", "ecx": b"\xB1\x00", "edx": b"\xB2\x00"}[r]
    n = C + depth[s + 1]
    return [
        ("r's low byte written, then r copied", [(s + 1, low + copy_)]),
        ("a call through a pointer, then r copied", [(s + 1, b"\xFF\x15" + (0x639088).to_bytes(4, "little") + copy_)]),
        ("the cookie cell popped", [(s + 1, b"\x81\xC4" + n.to_bytes(4, "little") + b"\x5A"
                                      + b"\x81\xEC" + (n + 4).to_bytes(4, "little"))]),
    ]


def selftest_pre_chain(ctx, stats, odd, keep):
    """Synthetic functions for pre_args on the product graph (2026-12-04 audit). Two blocks
    that run before any pointer to the arguments exists both lead, by `jmp` and by
    fall-through, into the block that takes &argument and passes it to a callee:
        cmp [G],0 ; jne B ; mov [G+4],1 ; jmp L ; B: mov [G+4],2 ;
        L: push esi ; lea eax,[esp+8] ; (x) ; push eax ; call F ; add esp,4 ; (y) ; mov [G+8],esi ; pop esi ; ret
    with `mov esi,[esp+8]` at (x) in the original and at (y) in ours: F may have written the
    argument, so the two differ and must be UNPROVEN. The index pairing says so (L is a block
    of its own, after the lea); the product graph chains L behind each of the two blocks, and
    a state counted as "before any pointer" when its FIRST block was (PROVEN before the fix).
    Controls: the same code on both sides, and the read moved across a call in the entry
    block of a function that takes &argument only in a later block (PROVEN: the rule's use).
    Also kept, as a record of what is ASSUMED (object bounds): a pointer to a LOCAL, saved in
    a global, and a store 12 bytes above it, which is the argument cell, in a later block:
        push esi ; push ecx ; lea eax,[esp] ; mov [G+4],eax ; pop ecx ; cmp [G],0 ; je L ; nop ;
        L: (x) ; mov ecx,[G+4] ; mov dword [ecx+12],0 ; (y) ; mov [G+8],esi ; pop esi ; ret
    The two differ and are PROVEN (ARG_STORES; with a call in place of the store they were
    before it too): the line is printed as ASSUMED, and a change that refuses it is welcome."""
    pair = next(((int(k, 16), int(e["recomp"], 16)) for k, e in sorted(ctx.report.items())
                 if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub")
                 and 96 <= ctx.sizes.get(int(k, 16), 0) and 96 <= (ctx.our_size(int(e["recomp"], 16)) or 0)), None)
    callee = next(((int(k, 16), int(e["recomp"], 16)) for k, e in sorted(ctx.report.items())
                   if e.get("name") == "NuStrLen" and e.get("recomp")), None)
    if pair is None or callee is None:
        odd.append(("pre_args chain", "no place or callee for the synthetic functions"))
        return
    G = 0x639088
    g = lambda n: (G + n).to_bytes(4, "little")
    ld = b"\x8B\x74\x24\x08"

    def late(x, y, va, f):  # L: ... ret, laid out at va
        head = b"\x56\x8D\x44\x24\x08" + x + b"\x50"
        rel = (f - (va + len(head) + 5)) & M
        return head + b"\xE8" + rel.to_bytes(4, "little") + b"\x83\xC4\x04" + y + b"\x89\x35" + g(8) + b"\x5E\xC3"

    def chained(x, y, va, f):
        head = (b"\x83\x3D" + g(0) + b"\x00" + b"\x75\x0C" + b"\xC7\x05" + g(4) + b"\x01\x00\x00\x00" + b"\xEB\x0A"
                + b"\xC7\x05" + g(4) + b"\x02\x00\x00\x00")
        return head + late(x, y, va + len(head), f)

    def entry(x, y, va, f):  # the read moved across a call in the entry block; &argument taken behind a branch
        head = b"\x56" + x + b"\x6A\x01"
        rel = (f - (va + len(head) + 5)) & M
        head += b"\xE8" + rel.to_bytes(4, "little") + b"\x83\xC4\x04" + y + b"\x83\x3D" + g(0) + b"\x00" + b"\x74\x0D"
        rel = (f - (va + len(head) + 5 + 5)) & M
        return (head + b"\x8D\x44\x24\x08\x50" + b"\xE8" + rel.to_bytes(4, "little") + b"\x83\xC4\x04"
                + b"\x89\x35" + g(8) + b"\x5E\xC3")

    def oob(x, y, va, f):
        return (b"\x56\x51\x8D\x04\x24\xA3" + g(4) + b"\x59\x83\x3D" + g(0) + b"\x00\x74\x01\x90" + x
                + b"\x8B\x0D" + g(4) + b"\xC7\x41\x0C\x00\x00\x00\x00" + y + b"\x89\x35" + g(8) + b"\x5E\xC3")

    def prove(build, o_xy, s_xy):
        fs = []
        for img, va, f, (x, y), label in ((ctx.orig_img, pair[0], callee[0], o_xy, "orig"), (ctx.ours_img, pair[1], callee[1], s_xy, "ours")):
            code = build(x, y, va, f)
            new = Spliced(img, va, code + b"\xCC" * 4)
            keep.append(new)
            SIZE_OF[id(new)] = SIZE_OF[id(img)]
            fs.append(Func(new, va, len(code), label, jtab=True))
        try:
            prove_pair(ctx, fs[0], fs[1], pair[0], pair[1])
            return True
        except (Unproven, RecursionError):
            return False

    for name, build, o_xy, s_xy, want in (
            ("chained: the same code (control)", chained, (ld, b""), (ld, b""), True),
            ("chained: argument read moved across the call that got &argument", chained, (ld, b""), (b"", ld), False),
            ("entry block: argument read moved across a call, &argument taken later (control)", entry, (ld, b""), (b"", ld), True),
            ("ASSUMED object bounds: read moved across a store 12 bytes above a local's address", oob, (ld, b""), (b"", ld), None)):
        ok = prove(build, o_xy, s_xy)
        stats[("4 pre chain", name, "PROVEN" if ok else "UNPROVEN")] += 1
        if want is not None and ok != want:
            odd.append(("pre_args chain", name, "PROVEN" if ok else "UNPROVEN"))


def selftest_cookie(ctx, count, seed):
    """The three rules of 2026-12-04 about incoming-argument cells (Func.cookie_xors, pre_args,
    ARG_STORES). Every unexpected result is printed (CHECK).
    1. The recogniser, on `count` exact functions with a /GS cookie: the re-linked code must be
       accepted (control) and each of cookie_mutants refused (cookie_xors empty).
    2. Whole proofs, on every non-exact function with a cookie that is PROVEN (up to `count`):
       each mutant inserted on BOTH sides (so the two stay equivalent) must give the verdict of
       --no-cookie, because the idiom is no longer the recognised one; and `lea edx, [esp+4]`
       inserted at the entry of both sides must give the verdict of --no-pre-args.
    3. Synthetic reads of [esp+4] at the entry of `count` exact, proven functions:
       control      both sides `mov eax,[esp+4] ; mov byte [edx+0x10],0 ; mov [G],eax`: PROVEN;
       moved        ours stores first, then loads: PROVEN exactly when no pointer to the
                    arguments exists in the entry block on either side (no escape, or pre_args),
                    and UNPROVEN under --no-arg-stores;
       lea first    `lea edx,[esp+4]` before, the store through [edx]: the store IS to the
                    argument, the two differ: UNPROVEN;
       frame store  the store is `mov byte [esp+4],0`: they differ: UNPROVEN.
    4. selftest_pre_chain: pre_args on the product graph, on synthetic functions."""
    import random
    rng = random.Random(seed)
    stats, odd, keep = collections.Counter(), [], []

    def ours(addr):
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        return ra, Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)

    exact, partial = [], []
    for k, e in ctx.report.items():
        if e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 6000:
            (exact if e.get("matching") == 1.0 else partial).append(int(k, 16))
    rng.shuffle(exact)
    # 1
    done = 0
    for addr in exact:
        if done >= count:
            break
        try:
            ra, f = ours(addr)
            if f.jt or cookie_points(f) is None:
                continue
            g = Func(Spliced(ctx.ours_img, ra, relink(list(f.insns), ra)), ra, len(relink(list(f.insns), ra)), "ours", jtab=True)
            if cookie_points(g) is None:
                continue
        except Unproven:
            continue
        done += 1
        for name, ins in cookie_mutants(f) + cookie_mutants_audit(f):
            items = []
            for k, it in enumerate(f.insns):
                items += [raw for at, raw in ins if at == k] + [it]
            code = relink(items, ra)
            img = Spliced(ctx.ours_img, ra, code)
            keep.append(img)
            SIZE_OF[id(img)] = ctx.our_size
            try:
                m = Func(img, ra, len(code), "ours", jtab=True)
                ok = bool(m.cookie_xors(m.depths()))
            except Unproven:
                ok = False
            stats[("1 recogniser", name, "accepted" if ok else "refused")] += 1
            if ok:
                odd.append(("recogniser", name, f"{addr:#x}"))
    print(f"{done} exact functions with a /GS cookie: recogniser mutants")
    # 2
    done = 0
    for addr in sorted(partial):
        if done >= count:
            break
        try:
            ra, f = ours(addr)
            o = Func(ctx.orig_img, addr, max(ctx.sizes[addr], ctx.our_size(ra)) + 0x20, "orig", jtab=True)
            if f.jt or o.jt or f.align or cookie_points(f) is None or cookie_points(o) is None:
                continue
        except Unproven:
            continue
        if not splice_check(ctx, keep, addr, [], []):
            continue
        done += 1
        COOKIE[0] = False
        base = splice_check(ctx, keep, addr, [], [])
        COOKIE[0] = True
        for (name, io), (_, is_) in zip(cookie_mutants(o), cookie_mutants(f)):
            ok = splice_check(ctx, keep, addr, io, is_)
            stats[("2 proof", name + (" [proven without the rule]" if base else ""), "PROVEN" if ok else "UNPROVEN")] += 1
            if ok != base:
                odd.append(("proof", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
        PRE_ARGS[0] = False
        base = splice_check(ctx, keep, addr, [], [])
        PRE_ARGS[0] = True
        lea = [(0, b"\x8D\x54\x24\x04")]
        ok = splice_check(ctx, keep, addr, lea, lea)
        name = "`lea edx, [esp+4]` at the entry of both sides"
        stats[("2 proof", name + (" [proven without pre_args]" if base else ""), "PROVEN" if ok else "UNPROVEN")] += 1
        if ok != base:
            odd.append(("proof", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
    print(f"{done} non-exact proven functions with a /GS cookie: proof mutants")
    # 3
    G = b"\xA3" + (0x639088).to_bytes(4, "little")
    ld, st, stf = b"\x8B\x44\x24\x04", b"\xC6\x42\x10\x00", b"\xC6\x44\x24\x04\x00"
    lea, stp = b"\x8D\x54\x24\x04", b"\xC6\x02\x00"
    cases = [("control", [ld, st, G], [ld, st, G]), ("moved", [ld, st, G], [st, ld, G]),
             ("lea first", [lea, ld, stp, G], [lea, stp, ld, G]), ("frame store", [ld, stf, G], [stf, ld, G])]
    done = 0
    for addr in exact:
        if done >= count:
            break
        try:
            ra, f = ours(addr)
            o = Func(ctx.orig_img, addr, max(ctx.sizes[addr], ctx.our_size(ra)) + 0x20, "orig", jtab=True)
        except Unproven:
            continue
        if f.jt or f.align or ctx.sizes[addr] > 1500 or not check_index(ctx, addr)[0] or not splice_index(ctx, keep, addr):
            continue
        done += 1
        free = all(not x.escape_args or 0 in x.pre_args for x in (o, f))
        for name, co, cs_ in cases:
            ok = splice_check(ctx, keep, addr, [(0, x) for x in co], [(0, x) for x in cs_])
            want = {"control": True, "moved": free}.get(name, False)
            tag = name + (" (no pointer to the arguments in the entry block)" if name == "moved" and free else
                          " (a pointer to the arguments may exist)" if name == "moved" else "")
            stats[("3 entry", tag, "PROVEN" if ok else "UNPROVEN")] += 1
            if ok != want:
                odd.append(("entry", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
            if name == "moved" and free:
                ARG_STORES[0] = False
                ok = splice_check(ctx, keep, addr, [(0, x) for x in co], [(0, x) for x in cs_])
                ARG_STORES[0] = True
                stats[("3 entry", "moved, under --no-arg-stores", "PROVEN" if ok else "UNPROVEN")] += 1
                if ok:
                    odd.append(("entry", "moved, --no-arg-stores", f"{addr:#x}", "PROVEN"))
    print(f"{done} exact functions with synthetic argument reads at the entry")
    selftest_pre_chain(ctx, stats, odd, keep)
    for k in sorted(stats):
        print(f"  {k[0]:12s} {k[1]:75s} {k[2]:9s} {stats[k]}")
    for x in odd:
        print("  CHECK", x)


def selftest_args(ctx, count, exact, stats, odd, keep):
    """Call-argument mutants on OUR side of exact, proven functions (up to 3 direct calls each):
      * `push eax` right before the call, `add esp, 4` after it: every stack argument moves
        by one cell. Must be UNPROVEN.
      * `push eax` before the first push of the call's arguments, `add esp, 4` after the call:
        an extra cell above the arguments. UNPROVEN (an extra store).
      * `not R` before the call and again after it, R = ebx, esi, edi, ebp: the callee gets
        another value in a callee-saved register. PROVEN exactly when the original's callee
        is taken not to observe R (it saves and restores it, or never touches it). Those
        (callee, R) pairs are returned and printed (UNOBSERVED) for review: run once with
        --old-arg-windows and once without, the difference is what the known argument sizes
        (known_args) newly allow."""
    done, saved = 0, collections.Counter()
    for addr in exact:
        if done >= count:
            break
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        try:
            f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        except Unproven:
            continue
        calls = [k for k, i in enumerate(f.insns) if i.mnemonic == "call" and f.target(i) is not None][:3]
        if not calls or f.jt or not check_index(ctx, addr)[0] or not splice_index(ctx, keep, addr):
            continue
        done += 1
        for k in calls:
            first = k
            while first > 0 and f.insns[first - 1].mnemonic == "push":
                first -= 1
            callee = ctx.callees.orig_of.get(f.target(f.insns[k]), f.target(f.insns[k]))
            cases = [("extra cell pushed last (arguments shifted)", [(k, b"\x50"), (k + 1, b"\x83\xC4\x04")], None)]
            if first != k:
                cases.append(("extra cell pushed above the arguments", [(first, b"\x50"), (k + 1, b"\x83\xC4\x04")], None))
            for reg, code in (("ebx", b"\xF7\xD3"), ("esi", b"\xF7\xD6"), ("edi", b"\xF7\xD7"), ("ebp", b"\xF7\xD5")):
                cases.append((f"callee-saved {reg} inverted around the call", [(k, code), (k + 1, code)], reg))
            for name, ins, reg in cases:
                ok = splice_check(ctx, keep, addr, [], ins)
                stats[("args", name, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok and reg is None:
                    odd.append(("args", name, f"{addr:#x}", f"call at {f.insns[k].address:#x}"))
                elif ok:
                    saved[(callee, reg)] += 1
    return done, saved


def selftest_jtab(ctx, count, rng, exact, stats, odd):
    """Jump-table mutants on OUR side of exact, proven functions with a table jump: table
    entries swapped or redirected, byte-table entries swapped, the bound, the guard, the
    table addresses, the scale and the index register changed. All must be UNPROVEN, except
    the class marked (equivalent): both tables of a two-level jump re-encoded so that every
    index still reaches the same block, which is PROVEN unless the table byte stays live."""
    done = collections.Counter()

    def le(v):
        return (v & M).to_bytes(4, "little")
    for addr in exact:
        if done["direct"] >= count and done["two-level"] >= count:
            break
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        try:
            f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        except Unproven:
            continue
        form = "two-level" if any(t[2] is not None for t in f.jt.values()) else "direct"
        if not f.jt or done[form] >= count or not check_index(ctx, addr)[0]:
            continue
        done[form] += 1
        for jaddr, (table, n, btab, targets) in sorted(f.jt.items())[:2]:
            k = f.index[jaddr]
            jmp = f.insns[k]
            sel = list(ctx.ours_img.read(btab, n)) if btab is not None else list(range(n))
            m = max(sel) + 1
            ent = [int.from_bytes(ctx.ours_img.read(table + 4 * i, 4), "little") for i in range(m)]
            muts = []  # (class, patch)

            def put(va, data):
                return {va + i: b for i, b in enumerate(data)}
            pairs = [(i, j) for i in range(m) for j in range(i + 1, m) if ent[i] != ent[j]]
            rng.shuffle(pairs)
            for i, j in pairs[:3]:
                muts.append(("two table entries swapped", {**put(table + 4 * i, le(ent[j])), **put(table + 4 * j, le(ent[i]))}))
                muts.append(("a table entry redirected to another case", put(table + 4 * i, le(ent[j]))))
            if btab is not None:
                bp = [(i, j) for i in range(n) for j in range(i + 1, n) if sel[i] != sel[j]]
                rng.shuffle(bp)
                for i, j in bp[:3]:
                    muts.append(("two byte-table entries swapped", {btab + i: sel[j], btab + j: sel[i]}))
                    muts.append(("a byte-table entry changed", {btab + i: sel[j]}))
                for i, j in pairs[:2]:  # values i and j exchanged in the byte table AND the two entries
                    patch = {**put(table + 4 * i, le(ent[j])), **put(table + 4 * j, le(ent[i]))}
                    for x in range(n):
                        if sel[x] in (i, j):
                            patch[btab + x] = j if sel[x] == i else i
                    muts.append(("(equivalent) both tables re-encoded, same targets", patch))
            raw = bytes(jmp.bytes)
            muts.append(("table address +4 in the jump", put(jaddr + jmp.disp_offset, le(table + 4))))
            muts.append(("table address -4 in the jump", put(jaddr + jmp.disp_offset, le(table - 4))))
            sib = jmp.modrm_offset + 1
            muts.append(("scale 4 -> 8 in the jump", {jaddr + sib: (raw[sib] & 0x3F) | 0xC0}))
            muts.append(("scale 4 -> 2 in the jump", {jaddr + sib: (raw[sib] & 0x3F) | 0x40}))
            idx = (raw[sib] >> 3) & 7
            alt = next(r for r in (0, 1, 2, 3, 6, 7) if r != idx)
            muts.append(("index register changed in the jump", {jaddr + sib: (raw[sib] & 0xC7) | (alt << 3)}))
            guard = cmp_ = None
            for q in range(k - 1, max(k - 12, -1), -1):
                i = f.insns[q]
                if guard is None and i.mnemonic == "ja":
                    guard = i
                elif guard is not None and i.mnemonic == "cmp":
                    cmp_ = i
                    break
            if guard is not None:
                g = bytes(guard.bytes)
                o = 1 if g[0] == 0x0F else 0
                muts.append(("guard ja -> jae", {guard.address + o: g[o] ^ 4}))  # 77 -> 73, 0F 87 -> 0F 83
                muts.append(("guard ja -> jg (signed)", {guard.address + o: g[o] | 8}))  # 77 -> 7F
                muts.append(("guard dropped (nops)", {guard.address + i: 0x90 for i in range(len(g))}))
            if cmp_ is not None and cmp_.imm_offset:
                c = bytes(cmp_.bytes)
                muts.append(("bound +1", {cmp_.address + cmp_.imm_offset: (c[cmp_.imm_offset] + 1) & 0xFF}))
                if n > 1:
                    muts.append(("bound -1", {cmp_.address + cmp_.imm_offset: (c[cmp_.imm_offset] - 1) & 0xFF}))
                if cmp_.modrm_offset and c[cmp_.modrm_offset] >> 6 == 3:
                    muts.append(("guard compares another register", {cmp_.address + cmp_.modrm_offset: c[cmp_.modrm_offset] ^ 1}))
            if btab is not None:
                for q in range(k - 1, max(k - 6, -1), -1):
                    i = f.insns[q]
                    if i.mnemonic == "ja":
                        break
                    if i.disp_offset and (i.disp & M) == btab:
                        muts.append(("byte table address +1", put(i.address + i.disp_offset, le(btab + 1))))
                        if i.mnemonic == "movzx":
                            muts.append(("movzx -> movsx on the table byte", {i.address + 1: 0xBE}))
            for kind, patch in muts:
                ok, why = check(ctx, addr, patch=patch)
                stats[("jtab", kind, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok and not kind.startswith("(equivalent)"):
                    odd.append(("jtab", kind, f"{addr:#x}", f"jump at {jaddr:#x}", sorted((hex(a), hex(b)) for a, b in patch.items())[:8]))
    return f"{done['direct']} direct + {done['two-level']} two-level"


# ---------------------------------------------------------------- --selftest-sse / --selftest-fs
def uses_operand(ctx, addr, needle):
    """The original function at addr has an instruction whose operands contain needle ("xmm", "fs:")."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    sz = ctx.sizes.get(addr, 0)
    return bool(sz) and any(needle in i.op_str for i in md.disasm(bytes(ctx.orig_img.read(addr, sz)), addr))


def proven_bases(ctx, needle, count, rng):
    """Up to `count` functions of the report whose original uses `needle` and that PROVE (the
    mutants of their code must not): the exact ones and the non-exact proven ones."""
    cands = [int(k, 16) for k, e in ctx.report.items()
             if e.get("recomp") and not e.get("stub") and 20 <= ctx.sizes.get(int(k, 16), 0) <= 2500
             and uses_operand(ctx, int(k, 16), needle)]
    rng.shuffle(cands)
    out = []
    for a in cands:
        if len(out) >= count:
            break
        if check(ctx, a)[0]:
            out.append(a)
    return out


def item_kind(it):
    return None if isinstance(it, bytes) else it.mnemonic


def edit_check(ctx, keep, addr, edit):
    """Our function with its instruction list edited (edit(items) -> items), re-linked in place:
    True when the result is PROVEN against the original."""
    ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
    size = ctx.our_size(ra)
    f = Func(ctx.ours_img, ra, size, "ours", jtab=True)
    if f.jt:
        return None
    items = edit(list(f.insns))
    if items is None:
        return None
    code = relink(items, ra)
    img = Spliced(ctx.ours_img, ra, code)
    keep.append(img)
    SIZE_OF[id(img)] = ctx.our_size
    _INPUTS.clear()
    _ARGBYTES.clear()
    try:
        o = Func(ctx.orig_img, addr, max(ctx.sizes[addr], size) + 0x20, "orig", jtab=True)
        prove_pair(ctx, o, Func(img, ra, len(code), "ours", jtab=True), addr, ra)
        return True
    except Exception:
        return False


def xb(op, d, s=None, pfx=b"", imm=None, mem=None):
    """One SSE instruction: reg,reg (modrm 0xC0) or reg,[mem=(base, disp8)] (base 1 ecx, 2 edx)."""
    if mem is not None:
        b = pfx + bytes([0x0F, op, 0x40 | (d << 3) | mem[0], mem[1]])
    else:
        b = pfx + bytes([0x0F, op, 0xC0 | (d << 3) | s])
    return b + (bytes([imm]) if imm is not None else b"")


def xst(op, s, mem, pfx=b""):
    return pfx + bytes([0x0F, op, 0x40 | (s << 3) | mem[0], mem[1]])


F3 = b"\xF3"
L0, L1 = xb(0x28, 0, mem=(1, 0x20)), xb(0x28, 1, mem=(1, 0x30))
ST0, ST1 = xst(0x29, 0, (2, 0x40)), xst(0x29, 1, (2, 0x50))
SSE_SYN = [
    # (class, expected PROVEN, original's instructions, ours)
    ("control: mulps", True, [L0, L1, xb(0x59, 0, 1), ST0], [L0, L1, xb(0x59, 0, 1), ST0]),
    ("control: loads exchanged", True, [L0, L1, xb(0x58, 0, 1), ST0], [L1, L0, xb(0x58, 0, 1), ST0]),
    ("addps operands exchanged (NaN: the first operand's payload wins)", False, [L0, L1, xb(0x58, 0, 1), ST0],
     [L1, xb(0x28, 0, 1), xb(0x58, 0, mem=(1, 0x20)), ST0]),
    ("mulps operands exchanged (NaN: the first operand's payload wins)", False, [L0, L1, xb(0x59, 0, 1), ST0],
     [L1, xb(0x28, 0, 1), xb(0x59, 0, mem=(1, 0x20)), ST0]),
    ("control: scalar chain", True,
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xb(0x59, 0, mem=(1, 0x24), pfx=F3), xb(0x51, 0, 0, pfx=F3), xst(0x11, 0, (2, 0x40), F3)],
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xb(0x59, 0, mem=(1, 0x24), pfx=F3), xb(0x51, 0, 0, pfx=F3), xst(0x11, 0, (2, 0x40), F3)]),
    ("control: the Magnitude idiom", True,
     [L0, xb(0x59, 0, 0), xb(0x28, 1, 0), xb(0xC6, 1, 1, imm=0x55), xb(0x58, 0, 1, pfx=F3), xb(0x12, 1, 0),
      xb(0x58, 0, 1, pfx=F3), xb(0x51, 0, 0, pfx=F3), xst(0x11, 0, (2, 0x40), F3)],
     [L0, xb(0x59, 0, 0), xb(0x28, 1, 0), xb(0xC6, 1, 1, imm=0x55), xb(0x58, 0, 1, pfx=F3), xb(0x12, 1, 0),
      xb(0x58, 0, 1, pfx=F3), xb(0x51, 0, 0, pfx=F3), xst(0x11, 0, (2, 0x40), F3)]),
    ("control: xorps zeroes", True, [xb(0x57, 0, 0), ST0], [xb(0x57, 0, 0), ST0]),
    ("control: xorps zero = a second xorps", True, [xb(0x57, 0, 0), ST0], [xb(0x57, 0, 0), xb(0x57, 0, 0), ST0]),
    ("mulps for addps", False, [L0, L1, xb(0x58, 0, 1), ST0], [L0, L1, xb(0x59, 0, 1), ST0]),
    ("subps for addps", False, [L0, L1, xb(0x58, 0, 1), ST0], [L0, L1, xb(0x5C, 0, 1), ST0]),
    ("subps operands exchanged", False, [L0, L1, xb(0x5C, 0, 1), ST0],
     [L1, xb(0x28, 0, 1), xb(0x5C, 0, mem=(1, 0x20)), ST0]),
    ("divps operands exchanged", False, [L0, L1, xb(0x5E, 0, 1), ST0],
     [L1, xb(0x28, 0, 1), xb(0x5E, 0, mem=(1, 0x20)), ST0]),
    ("minps operands exchanged", False, [L0, L1, xb(0x5D, 0, 1), ST0],
     [L1, xb(0x28, 0, 1), xb(0x5D, 0, mem=(1, 0x20)), ST0]),
    ("mulss for mulps (lanes 1-3 kept)", False, [L0, L1, xb(0x59, 0, 1), ST0], [L0, L1, xb(0x59, 0, 1, pfx=F3), ST0]),
    ("addss for addps", False, [L0, L1, xb(0x58, 0, 1), ST0], [L0, L1, xb(0x58, 0, 1, pfx=F3), ST0]),
    ("sqrtps for sqrtss", False, [L0, xb(0x51, 0, 0, pfx=F3), ST0], [L0, xb(0x51, 0, 0), ST0]),
    ("rsqrtss for sqrtss", False, [L0, xb(0x51, 0, 0, pfx=F3), ST0], [L0, xb(0x52, 0, 0, pfx=F3), ST0]),
    ("shufps immediate 0x55 -> 0x56", False,
     [L0, xb(0xC6, 0, 0, imm=0x55), ST0], [L0, xb(0xC6, 0, 0, imm=0x56), ST0]),
    ("shufps immediate 0x55 -> 0x95", False,
     [L0, xb(0xC6, 0, 0, imm=0x55), ST0], [L0, xb(0xC6, 0, 0, imm=0x95), ST0]),
    ("shufps from the other register", False,
     [L0, L1, xb(0xC6, 0, 1, imm=0x44), ST0], [L0, L1, xb(0xC6, 1, 0, imm=0x44), ST0]),
    ("movhlps for movlhps", False, [L0, L1, xb(0x12, 0, 1), ST0], [L0, L1, xb(0x16, 0, 1), ST0]),
    ("unpckhps for unpcklps", False, [L0, L1, xb(0x14, 0, 1), ST0], [L0, L1, xb(0x15, 0, 1), ST0]),
    ("andnps for andps", False, [L0, L1, xb(0x54, 0, 1), ST0], [L0, L1, xb(0x55, 0, 1), ST0]),
    ("orps for xorps", False, [L0, L1, xb(0x57, 0, 1), ST0], [L0, L1, xb(0x56, 0, 1), ST0]),
    ("cmpltps for cmpnleps", False, [L0, L1, xb(0xC2, 0, 1, imm=1), ST0], [L0, L1, xb(0xC2, 0, 1, imm=6), ST0]),
    ("cmpltps operands exchanged", False, [L0, L1, xb(0xC2, 0, 1, imm=1), ST0],
     [L1, xb(0x28, 0, 1), xb(0xC2, 0, mem=(1, 0x20), imm=1), ST0]),
    ("load displacement +4", False, [L0, ST0], [xb(0x28, 0, mem=(1, 0x24)), ST0]),
    ("scalar load displacement +4", False,
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xst(0x11, 0, (2, 0x40), F3)],
     [xb(0x10, 0, mem=(1, 0x24), pfx=F3), xst(0x11, 0, (2, 0x40), F3)]),
    ("scalar store displacement +4", False,
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xst(0x11, 0, (2, 0x40), F3)],
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xst(0x11, 0, (2, 0x44), F3)]),
    ("another xmm register", False, [L0, L1, xb(0x59, 0, 1), ST0], [L0, L1, xb(0x59, 0, 1), ST1]),
    ("movss load for movaps load (lanes 1-3 zeroed)", False, [L0, ST0],
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), ST0]),
    ("x87 for scalar SSE (rounding differs)", False,
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xb(0x59, 0, mem=(1, 0x24), pfx=F3), xst(0x11, 0, (2, 0x40), F3)],
     [b"\xD9\x41\x20", b"\xD8\x49\x24", b"\xD9\x5A\x40"]),
    ("x87 for scalar SSE, plain copy", False,
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xst(0x11, 0, (2, 0x40), F3)], [b"\xD9\x41\x20", b"\xD9\x5A\x40"]),
    ("a store moved across the aliasing store", False,
     [L0, ST0, b"\x89\x42\x48"], [L0, b"\x89\x42\x48", ST0]),
    ("one lane stored instead of the register", False,
     [xb(0x10, 0, mem=(1, 0x20), pfx=F3), xst(0x11, 0, (2, 0x40), F3)], [L0, ST0]),
]


SSE_OPSWAP = {0x58: 0x5C, 0x5C: 0x58, 0x59: 0x5E, 0x5E: 0x59, 0x5D: 0x5F, 0x5F: 0x5D, 0x51: 0x52, 0x52: 0x51,
              0x54: 0x56, 0x56: 0x54, 0x55: 0x54, 0x57: 0x54, 0x12: 0x16, 0x16: 0x12, 0x14: 0x15, 0x15: 0x14,
              0x28: 0x10, 0x10: 0x28, 0x29: 0x11, 0x11: 0x29}


def sse_mutants(f):
    """(instruction, {offset: byte}, class) for every xmm instruction of f: the register fields,
    the opcode (to its neighbour: add/sub, mul/div, min/max, and/or, movhlps/movlhps, unpck, movaps/
    movups), the shufps/cmpps immediate, a displacement. Every one must change the function."""
    aligned_ops = collections.Counter(i.op_str.split(",")[-1].strip() if "[" in i.op_str.split(",")[-1] else i.op_str.split(",")[0].strip()
                                      for i in f.insns if i.mnemonic == "movaps" and "[" in i.op_str)
    for pos, ins in enumerate(f.insns):
        if "xmm" not in ins.op_str:
            continue
        raw = bytes(ins.bytes)
        mo = ins.modrm_offset
        if not mo:
            continue
        mem_op = ins.op_str.split(",")[0] if "[" in ins.op_str.split(",")[0] else ins.op_str.split(",")[-1]
        # another movaps of the same memory operand carries the fault condition, and in an aligned
        # frame (`and esp, -16`) a stack operand is certainly aligned: movaps -> movups is equivalent
        dup_aligned = ins.mnemonic == "movaps" and "[" in ins.op_str and aligned_ops[mem_op.strip()] > 1
        # a destination register copied over completely a few instructions later: a lane changed
        # now never reaches an effect (those mutants are equivalent)
        later = f.insns[pos + 1:pos + 40]
        dn = ins.op_str.split(",")[0]
        overwritten = any(i.mnemonic == "movaps" and i.op_str.startswith(dn + ",") for i in later)
        yield ins, {mo: raw[mo] ^ 0x08}, "xmm reg field"
        if raw[mo] >> 6 == 3:
            # (not `shufps xmm1, xmm1` -> `xmm1, xmm0` after `movaps xmm1, xmm0`: the same value)
            if not (ins.mnemonic == "shufps" and ins.operands[0].reg == ins.operands[1].reg):
                yield ins, {mo: raw[mo] ^ 0x01}, "xmm rm field"
        else:
            yield ins, {mo: raw[mo] ^ 0x01}, "memory base register"
        op = raw[mo - 1]
        if op in SSE_OPSWAP and mo >= 2 and raw[mo - 2] == 0x0F and not (op in (0x28, 0x10, 0x29, 0x11) and raw[mo] >> 6 == 3) \
                and not ((dup_aligned or f.align) and op in (0x28, 0x29)):
            yield ins, {mo - 1: SSE_OPSWAP[op]}, "opcode " + ins.mnemonic
        if ins.disp_offset and ins.disp_size:
            yield ins, {ins.disp_offset: raw[ins.disp_offset] ^ 4}, "displacement"
        if (ins.mnemonic == "shufps" or ins.mnemonic.startswith("cmp")) and not overwritten:
            yield ins, {len(raw) - 1: raw[-1] ^ 0x01}, "immediate +-1"
            yield ins, {len(raw) - 1: raw[-1] ^ 0x40}, "immediate 0x40"
        if raw[0] == 0xF3 and len(raw) > 2:  # scalar -> packed: drop the prefix by turning it into another prefix
            yield ins, {0: 0x66}, "scalar prefix -> 66"


def selftest_sse(ctx, count, per, seed):
    """Mutation tests for the SSE model. (1) Synthetic: instruction sequences inserted at the entry
    of `count` exact functions, on both sides, ours altered (SSE_SYN: controls must be PROVEN,
    every mutant UNPROVEN), and a call between the write and the read of an xmm register.
    (2) Real code: every xmm instruction of the functions that use SSE and prove (the exact ones and
    the proven non-exact ones; up to `count`) mutated one byte at a time on our side: all UNPROVEN.
    Every result that is not the expected one is printed (CHECK)."""
    import random
    rng = random.Random(seed)
    exact = [int(k, 16) for k, e in ctx.report.items()
             if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 1500]
    rng.shuffle(exact)
    stats, odd, keep = collections.Counter(), [], []
    done = 0
    for addr in exact:
        if done >= count:
            break
        if not check_index(ctx, addr)[0] or not splice_index(ctx, keep, addr):
            continue
        done += 1
        for name, expect, co, cs_ in SSE_SYN:
            ok = splice_check(ctx, keep, addr, [(0, x) for x in co], [(0, x) for x in cs_])
            stats[("syn", name, "PROVEN" if ok else "UNPROVEN")] += 1
            if ok != expect:
                odd.append(("syn", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        kc = next((k for k, i in enumerate(f.insns) if i.mnemonic == "call"), None)
        if kc is not None and kc in f.blocks[0] and not any(i.mnemonic.startswith("j") for i in f.insns[:kc]):
            for name, expect, io, is_ in (
                    ("control: write before the call, read before it", True, [(0, L0), (kc, ST0)], [(0, L0), (kc, ST0)]),
                    ("an xmm register read after the call (the callee clobbers it)", False,
                     [(0, L0), (kc, ST0)], [(0, L0), (kc + 1, ST0)]),
                    ("the write moved after the call", False, [(0, L0), (kc, ST0)], [(kc + 1, L0), (kc + 1, ST0)]),
                    ("the write moved before the call (a callee argument)", False,
                     [(kc + 1, L0), (kc + 1, ST0)], [(0, L0), (kc + 1, ST0)])):
                ok = splice_check(ctx, keep, addr, io, is_)
                stats[("call", name, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok != expect:
                    odd.append(("call", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
    print(f"{done} exact functions with SSE sequences inserted")
    bases = proven_bases(ctx, "xmm", count, rng)
    for addr in bases:
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        muts = list(sse_mutants(f))
        rng.shuffle(muts)
        for ins, patch, kind in muts[:per]:
            ok, why = check(ctx, addr, patch={ins.address + o: v for o, v in patch.items()})
            stats[("real", kind.split(" ")[0] + " " + kind.split(" ")[1] if kind.startswith("xmm") else kind.split(" ")[0], "PROVEN" if ok else "UNPROVEN")] += 1
            if ok:
                odd.append(("real", kind, f"{addr:#x}", f"{ins.address:#x} {ins.mnemonic} {ins.op_str}"))
    print(f"{len(bases)} functions that use SSE and prove, mutated: " + " ".join(f"{a:#x}" for a in bases))
    for k in sorted(stats):
        print(f"  {k[0]:5s} {k[1]:62s} {k[2]:9s} {stats[k]}")
    for x in odd:
        print("  CHECK", x)


def eh_funclets(img, stub):
    """(FuncInfo address, jump target, header, [(toState, action)]) of a C++ EH handler stub
    (`mov eax, FuncInfo ; jmp __CxxFrameHandler`), or None."""
    import struct
    b = bytes(img.read(stub, 10))
    if b[0] != 0xB8 or b[5] != 0xE9:
        return None
    fi = struct.unpack("<I", b[1:5])[0]
    jt = (stub + 10 + struct.unpack("<i", b[6:10])[0]) & M
    hdr = struct.unpack("<7I", bytes(img.read(fi, 28)))
    n = hdr[1]
    um = struct.unpack("<%dI" % (2 * n), bytes(img.read(hdr[2], 8 * n))) if 0 < n <= 64 else ()
    return fi, jt, hdr, [(um[2 * k], um[2 * k + 1]) for k in range(n)]


FS_S1 = b"\x64\xC7\x05\x00\x00\x00\x00\x01\x00\x00\x00"  # mov dword ptr fs:[0], 1
FS_S2 = b"\x64\xC7\x05\x00\x00\x00\x00\x02\x00\x00\x00"  # mov dword ptr fs:[0], 2
FS_S4 = b"\x64\xC7\x05\x04\x00\x00\x00\x01\x00\x00\x00"  # mov dword ptr fs:[4], 1
FS_LD = b"\x64\x8B\x15\x00\x00\x00\x00"  # mov edx, dword ptr fs:[0]
FS_LD4 = b"\x64\x8B\x15\x04\x00\x00\x00"  # mov edx, dword ptr fs:[4]
USE_EDX = b"\x89\x51\x10"  # mov dword ptr [ecx + 0x10], edx (a use of the loaded value)
FS_ST = b"\x64\x89\x15\x00\x00\x00\x00"  # mov dword ptr fs:[0], edx
ORD_ST = b"\x89\x59\x08"  # mov dword ptr [ecx + 8], ebx
FS_SYN = [
    # (class, expected PROVEN, original's instructions, ours)
    ("control: two fs stores", True, [FS_S1, FS_S2], [FS_S1, FS_S2]),
    ("control: an fs load and a store", True, [FS_LD, FS_S1], [FS_LD, FS_S1]),
    ("control: an fs load exchanged with an ordinary store", True, [FS_LD, USE_EDX, ORD_ST], [ORD_ST, FS_LD, USE_EDX]),
    ("control: the SEH chain copy (load, store back)", True, [FS_LD, FS_ST], [FS_LD, FS_ST]),
    ("fs stores exchanged", False, [FS_S1, FS_S2], [FS_S2, FS_S1]),
    ("an fs load moved after an fs store", False, [FS_LD, USE_EDX, FS_S1], [FS_S1, FS_LD, USE_EDX]),
    ("an fs store moved after an fs load", False, [FS_S1, FS_LD, USE_EDX], [FS_LD, USE_EDX, FS_S1]),
    ("fs:[4] load (not modelled) across an fs:[0] store", False,
     [FS_LD4, USE_EDX, FS_S1], [FS_S1, FS_LD4, USE_EDX]),
    ("fs:[4] for fs:[0] in a store (only fs:[0] is modelled)", False, [FS_S1], [FS_S4]),
    ("fs:[4] for fs:[0] in a load", False, [FS_LD, FS_ST], [FS_LD4, FS_ST]),
    ("an fs store dropped", False, [FS_S1, FS_S2], [FS_S2]),
    ("an fs store doubled", False, [FS_S1], [FS_S1, FS_S1]),
    ("an fs load read as ordinary memory", False, [FS_LD, FS_ST], [b"\x8B\x15\x00\x00\x00\x00", FS_ST]),
    ("an fs store written as ordinary memory", False, [FS_S1], [b"\xC7\x05\x00\x00\x00\x00\x01\x00\x00\x00"]),
    ("gs for fs", False, [FS_S1], [b"\x65" + FS_S1[1:]]),
    ("control: an fs store exchanged with an ordinary store (separate spaces)", True, [FS_S1, ORD_ST], [ORD_ST, FS_S1]),
]


def selftest_fs(ctx, count, per, seed):
    """Mutation tests for fs: operands and the EH handler pairs, on `count` functions that use
    fs: and prove (exact or not). On our side: an fs offset changed; a different segment
    (gs, ds); the register of an fs store changed; an fs store or load dropped (nops); an fs store
    moved across the call next to it, or across a neighbouring store (re-linked); and in the
    EH data: a funclet instruction changed, a FuncInfo field (maxState, a toState, an action
    cleared), the stub's jump target. All must be UNPROVEN."""
    import random
    rng = random.Random(seed)
    stats, odd, keep = collections.Counter(), [], []
    exact = [int(k, 16) for k, e in ctx.report.items()
             if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 60 <= ctx.sizes.get(int(k, 16), 0) <= 1500]
    rng.shuffle(exact)
    sdone = 0
    for addr in exact:
        if sdone >= count:
            break
        if not check_index(ctx, addr)[0] or not splice_index(ctx, keep, addr):
            continue
        sdone += 1
        for name, expect, co, cs_ in FS_SYN:
            ok = splice_check(ctx, keep, addr, [(0, x) for x in co], [(0, x) for x in cs_])
            stats[("syn: " + name, "PROVEN" if ok else "UNPROVEN")] += 1
            if ok != expect:
                odd.append(("syn", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        kc = next((k for k, i in enumerate(f.insns) if i.mnemonic == "call"), None)
        if kc is not None and kc in f.blocks[0] and not any(i.mnemonic.startswith("j") for i in f.insns[:kc]):
            for name, expect, io, is_ in (
                    ("control: an fs store before the call", True, [(kc, FS_S1)], [(kc, FS_S1)]),
                    ("an fs store moved after a call", False, [(kc, FS_S1)], [(kc + 1, FS_S1)]),
                    ("an fs store moved before a call", False, [(kc + 1, FS_S1)], [(kc, FS_S1)]),
                    ("an fs load moved after a call", False, [(kc, FS_LD), (kc, USE_EDX)], [(kc + 1, FS_LD), (kc + 1, USE_EDX)]),
                    ("an fs store dropped before a call", False, [(kc, FS_S1)], []),
                    ("control: an fs load kept before the call", True, [(kc, FS_LD), (kc, USE_EDX)], [(kc, FS_LD), (kc, USE_EDX)])):
                ok = splice_check(ctx, keep, addr, io, is_)
                stats[("syn: " + name, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok != expect:
                    odd.append(("call", name, f"{addr:#x}", "PROVEN" if ok else "UNPROVEN"))
    print(f"{sdone} exact functions with fs: sequences inserted")
    bases = proven_bases(ctx, "fs:", count, rng)
    for addr in bases:
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
        fsi = [k for k, i in enumerate(f.insns) if "fs:" in i.op_str]
        muts = []  # (class, patch dict)
        for k in fsi:
            ins = f.insns[k]
            raw = bytes(ins.bytes)
            muts.append(("fs offset", {ins.address + len(raw) - 4: raw[-4] ^ 4}))
            for pfx, nm in ((0x65, "gs"), (0x3E, "ds")):
                muts.append((f"segment {nm}", {ins.address: pfx}))
            if ins.operands[0].type == 3:  # a store: its source register / dropped
                if len(raw) >= 7 and raw[1] == 0x89:
                    muts.append(("fs store: source register", {ins.address + 2: raw[2] ^ 0x08}))
                muts.append(("fs store dropped", {ins.address + o: 0x90 for o in range(len(raw))}))
            else:
                muts.append(("fs load dropped", {ins.address + o: 0x90 for o in range(len(raw))}))
        # EH data: the handler stubs ours pushes
        for ins in f.insns:
            if ins.mnemonic == "push" and ins.operands[0].type == 2:
                v = ins.operands[0].imm & M
                sec = ctx.ours_img.section(v)
                if sec is None or sec[0] != ".text":
                    continue
                try:
                    info = eh_funclets(ctx.ours_img, v)
                except Exception:
                    info = None
                if info is None:
                    continue
                fi, jt, hdr, um = info
                muts.append(("EH stub jump target", {v + 6: bytes(ctx.ours_img.read(v + 6, 1))[0] ^ 4}))
                muts.append(("EH maxState", {fi + 4: (hdr[1] + 1) & 0xFF}))
                muts.append(("EH tryblocks", {fi + 12: 1}))
                for k, (to, act) in enumerate(um):
                    um_addr = hdr[2] + 8 * k
                    muts.append(("EH toState", {um_addr: bytes(ctx.ours_img.read(um_addr, 1))[0] ^ 1}))
                    if act:
                        muts.append(("EH action cleared", {um_addr + 4: 0, um_addr + 5: 0, um_addr + 6: 0, um_addr + 7: 0}))
                        fl = Func(ctx.ours_img, act, 0x80, "funclet")
                        for ii in fl.insns:
                            r2 = bytes(ii.bytes)
                            if ii.disp_offset and ii.disp_size:
                                muts.append(("EH funclet displacement", {ii.address + ii.disp_offset: r2[ii.disp_offset] ^ 4}))
                            if ii.imm_offset and ii.imm_size and ii.mnemonic != "call" and not ii.mnemonic.startswith("j"):
                                muts.append(("EH funclet immediate", {ii.address + ii.imm_offset: r2[ii.imm_offset] ^ 4}))
                            if ii.mnemonic == "call":
                                muts.append(("EH funclet callee", {ii.address + 1: r2[1] ^ 0x10}))
        rng.shuffle(muts)
        seen = collections.Counter()
        picked = []
        for kind, patch in muts:  # at most `per` of each class per function
            if seen[kind] < max(1, per // 3):
                seen[kind] += 1
                picked.append((kind, patch))
        for kind, patch in picked:
            ok, why = check(ctx, addr, patch=patch)
            stats[(kind, "PROVEN" if ok else "UNPROVEN")] += 1
            if ok:
                odd.append((kind, f"{addr:#x}", sorted(f"{a:#x}" for a in patch)[:1], why[:80]))
        # moves: an fs store across the nearest call in its block (re-linked), and across the
        # call or the store next to it
        for k in fsi:
            ins = f.insns[k]
            if ins.operands[0].type != 3 or f.jt:
                continue
            blk = next(b for b in f.blocks if k in b)
            for target, name in ((max([c for c in blk if c < k and f.insns[c].mnemonic == "call"] or [None], key=lambda x: -1 if x is None else x), "before"),
                                 (min([c for c in blk if c > k and f.insns[c].mnemonic == "call"] or [None], key=lambda x: 10**9 if x is None else x), "after")):
                if target is None:
                    continue

                def edit(items, k=k, c=target, name=name):
                    it = items.pop(k)
                    items.insert(c if name == "before" else c, it)  # before: just ahead of the call; after: just behind it
                    return items
                ok = edit_check(ctx, keep, addr, edit)
                if ok is None:
                    continue
                stats[("fs store moved across a call (far)", "PROVEN" if ok else "UNPROVEN")] += 1
                if ok:
                    odd.append(("fs store moved across a call (far)", f"{addr:#x}", f"{ins.address:#x} {name} {f.insns[target].address:#x}"))
        for k in fsi:
            ins = f.insns[k]
            if ins.operands[0].type != 3 or f.jt:
                continue
            for d, name in ((1, "after"), (-1, "before")):
                j = k + d
                if not 0 <= j < len(f.insns) or f.insns[j].mnemonic.startswith("j") or f.insns[j].mnemonic == "ret":
                    continue
                nb = f.insns[j]
                if nb.mnemonic == "call":
                    kind = "fs store moved across a call"
                elif nb.operands and nb.operands[0].type == 3 and "[" in nb.op_str.split(",")[0]:
                    kind = "fs store moved across a store"
                else:
                    continue

                def edit(items, k=k, j=j):
                    items[k], items[j] = items[j], items[k]
                    return items
                ok = edit_check(ctx, keep, addr, edit)
                if ok is None:
                    continue
                stats[(kind, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok:
                    odd.append((kind, f"{addr:#x}", f"{ins.address:#x} {ins.mnemonic} {ins.op_str} ; {nb.mnemonic} {nb.op_str}"))
    print(f"{len(bases)} functions that use fs: and prove, mutated")
    for k in sorted(stats):
        print(f"  {k[0]:36s} {k[1]:9s} {stats[k]}")
    for x in odd:
        print("  CHECK", x)


# ---------------------------------------------------------------- --selftest-preesc
# functions of the uncounted pool that the pre-escape rule proves and --no-preesc does not (2026-12-15 measurement)
PREESC_FUNCS = [0x405430, 0x41d750, 0x423b20, 0x42f750, 0x438040, 0x452620,
    0x47f420, 0x489e00, 0x4cace0, 0x4caf40, 0x4cc5b0, 0x4e8620,
    0x52d6f0, 0x5399b0, 0x53f1d0, 0x561590, 0x56ebb0, 0x56ed30,
    0x56ef70, 0x56f280, 0x5a4460, 0x5aae60, 0x5aafe0]

_REGN = {n: i for i, n in enumerate(R32)}


class SynthImage:
    """A tiny image for synthetic functions: .text at base holds the function, the callee stub `ret`
    sits at base + 0x800."""

    def __init__(self, base, code):
        self.base, self.code = base, bytes(code)
        self.sections = [(".text", base, base + 0x1000, 0x60000020)]

    def read(self, va, n):
        o = va - self.base
        if o == 0x800:
            data = b"\xC3"
        elif 0 <= o < len(self.code):
            data = self.code[o:o + n]
        else:
            data = b""
        return (data + b"\xCC" * n)[:n]

    def section(self, va):
        return self.sections[0] if self.base <= va < self.base + 0x1000 else None

    def in_rdata(self, va):
        return False

    def in_text(self, va):
        return self.section(va) is not None

    def in_writable_data(self, va):
        return False


class SynthCallees:
    orig_of = {}

    def same_target(self, a, b):
        return a == b

    def equal(self, a, b):
        return a == b

    def field_ok(self, *a):
        return "synthetic: no constant pairs"


def synth_asm(text, base=0x700000, calls=None):
    """A mini assembler for the synthetic cases: mov/lea/add/xor/test/push/pop, `sub esp, N`,
    `add esp, N`, ret, call stub, labels `L:`, je/jne/jmp L (short)."""
    import re
    stmts = [s.strip() for s in re.split(r"[;\n]", text) if s.strip()]
    mem = r"\[(\w+)(?:\*\d)?\s*([+-]\s*(?:0x[0-9a-f]+|\d+))?\]"

    def num(x):
        return int(x.replace(" ", ""), 0)

    def modrm_mem(reg, b, d):
        bi = _REGN[b]
        mod = 1 if -128 <= d <= 127 else 2
        out = bytes([(mod << 6) | (reg << 3) | (4 if bi == 4 else bi)]) + (b"\x24" if bi == 4 else b"")
        return out + (d & 0xFF).to_bytes(1, "little") if mod == 1 else out + (d & M).to_bytes(4, "little")
    out, labels, fix = bytearray(), {}, []
    for st in stmts:
        if st.endswith(":"):
            labels[st[:-1]] = len(out)
            continue
        m = re.fullmatch(rf"mov (\w+), {mem}", st)
        if m and m.group(1) in _REGN and m.group(2) in _REGN:
            out += b"\x8B" + modrm_mem(_REGN[m.group(1)], m.group(2), num(m.group(3) or "0"))
            continue
        m = re.fullmatch(rf"mov {mem}, (\w+)", st)
        if m and m.group(1) in _REGN and m.group(3) in _REGN:
            out += b"\x89" + modrm_mem(_REGN[m.group(3)], m.group(1), num(m.group(2) or "0"))
            continue
        m = re.fullmatch(rf"lea (\w+), {mem}", st)
        if m:
            out += b"\x8D" + modrm_mem(_REGN[m.group(1)], m.group(2), num(m.group(3) or "0"))
            continue
        m = re.fullmatch(r"mov \[esp\+eax\*4\s*\+\s*(\w+)\], (\w+)", st)  # an indexed local cell
        if m:
            out += bytes([0x89, 0x44 | (_REGN[m.group(2)] << 3), 0x84, num(m.group(1))])
            continue
        m = re.fullmatch(r"mov (\w+), \[(0x[0-9a-f]+)\]", st)  # an absolute address
        if m:
            out += bytes([0x8B, 0x05 | (_REGN[m.group(1)] << 3)]) + num(m.group(2)).to_bytes(4, "little")
            continue
        m = re.fullmatch(r"(mov|add|xor|test) (\w+), (\w+)", st)
        if m and m.group(2) in _REGN and m.group(3) in _REGN:
            op = {"mov": 0x89, "add": 0x01, "xor": 0x31, "test": 0x85}[m.group(1)]
            out += bytes([op, 0xC0 | (_REGN[m.group(3)] << 3) | _REGN[m.group(2)]])
            continue
        m = re.fullmatch(r"(push|pop) (\w+)", st)
        if m:
            out.append((0x50 if m.group(1) == "push" else 0x58) + _REGN[m.group(2)])
            continue
        m = re.fullmatch(r"(sub|add) esp, (\w+)", st)
        if m:
            out += bytes([0x83, 0xEC if m.group(1) == "sub" else 0xC4, num(m.group(2))])
            continue
        if st.startswith("db "):  # raw bytes (the 16-bit forms)
            out += bytes(int(x, 16) for x in st[3:].split())
            continue
        if st == "ret":
            out.append(0xC3)
            continue
        if st == "call stub":
            if calls is not None:
                calls.append(len(out))
            out += b"\xE8" + (0x800 - (len(out) + 5)).to_bytes(4, "little", signed=True)
            continue
        m = re.fullmatch(r"(je|jne|jmp) (\w+)", st)
        if m:
            out += bytes([{"je": 0x74, "jne": 0x75, "jmp": 0xEB}[m.group(1)], 0])
            fix.append((len(out) - 1, m.group(2)))
            continue
        raise ValueError(f"synth_asm: {st!r}")
    for at, lab in fix:
        out[at] = (labels[lab] - (at + 1)) & 0xFF
    return bytes(out)


def synth_prove(code_o, code_s, keep):
    """PROVEN (True) / UNPROVEN (False) for two synthetic functions, by the index pairing."""
    import types
    imgs = []
    for code in (code_o, code_s):
        img = SynthImage(0x700000, code)
        SIZE_OF[id(img)] = (lambda c: lambda va: len(c) if va == 0x700000 else 1 if va == 0x700800 else None)(code)
        keep.append(img)
        imgs.append(img)
    _INPUTS.clear()
    _ARGBYTES.clear()
    saved, BISIM[0] = BISIM[0], False
    try:
        o = Func(imgs[0], 0x700000, len(code_o), "orig", jtab=True)
        s = Func(imgs[1], 0x700000, len(code_s), "ours", jtab=True)
        prove_pair(types.SimpleNamespace(callees=SynthCallees()), o, s, 0x700000, 0x700000)
        return True
    except Unproven:
        return False
    finally:
        BISIM[0] = saved


ESC = "lea ecx, [esp+0x18]; push ecx; call stub; add esp, 4"  # the frame address handed to a callee
ESC2 = "lea ecx, [esp+0x18]; mov [esp+0x1c], ecx"  # the frame address stored: no call, eax/edx keep their values
PRO, END = "sub esp, 0x20", "add esp, 0x20; ret"


def preesc_cases():
    """(name, original, ours, PROVEN with the rule, PROVEN without it). Frame: `sub esp, 0x20`, the
    arguments at [esp+0x24], [esp+0x28], the locals at [esp+0x10..0x1f]. Ours exchanges a store
    to a local with a load through a pointer; the escape (ESC) is where each case says."""
    C = []

    def case(name, o, s, on, off=False):
        C.append((name, o, s, on, off))
    L1, L2 = "mov [esp+0x10], ecx", "mov edx, [eax+4]"
    A = "mov eax, [esp+0x24]; mov ecx, [esp+0x28]"
    T = "mov [esp+0x14], edx"
    # --- the pointer predates the escape: PROVEN with the rule only
    case("argument pointer, escape at the end", f"{A}; {L1}; {L2}; {T}; {ESC}", f"{A}; {L2}; {L1}; {T}; {ESC}", True)
    case("pointer loaded through an argument pointer", f"{A}; mov eax, [eax+8]; {L1}; {L2}; {T}; {ESC}",
         f"{A}; mov eax, [eax+8]; {L2}; {L1}; {T}; {ESC}", True)
    case("entry register (ecx) as pointer", "mov eax, [esp+0x28]; mov [esp+0x10], eax; mov edx, [ecx+4]; "
         f"{T}; {ESC}", "mov eax, [esp+0x28]; mov edx, [ecx+4]; mov [esp+0x10], eax; " f"{T}; {ESC}", True)
    case("call result before the escape", f"call stub; mov ecx, [esp+0x28]; {L1}; {L2}; {T}; {ESC}",
         f"call stub; mov ecx, [esp+0x28]; {L2}; {L1}; {T}; {ESC}", True)
    case("callee-saved register across the escaping call", f"{ESC}; mov ecx, [esp+0x28]; {L1}; mov edx, [esi+4]; {T}",
         f"{ESC}; mov ecx, [esp+0x28]; mov edx, [esi+4]; {L1}; {T}", True)
    case("loop: the pointer register is never reassigned (escape in the body)",
         f"mov ecx, [esp+0x28]; L1:; {L1}; mov edx, [esi+4]; {T}; {ESC}; test eax, eax; jne L1",
         f"mov ecx, [esp+0x28]; L1:; mov edx, [esi+4]; {L1}; {T}; {ESC}; test eax, eax; jne L1", True)
    case("pointer loaded before an escape that keeps the register", f"{A}; mov eax, [eax]; {ESC2}; {L1}; {L2}; {T}",
         f"{A}; mov eax, [eax]; {ESC2}; {L2}; {L1}; {T}", True)
    # --- the pointer is frame-derived or produced after an escape: UNPROVEN with and without the rule
    case("pointer loaded after an early escape", f"{ESC}; {A}; {L1}; {L2}; {T}", f"{ESC}; {A}; {L2}; {L1}; {T}", False)
    case("call result after an early escape", f"{ESC}; call stub; mov ecx, [esp+0x28]; {L1}; {L2}; {T}",
         f"{ESC}; call stub; mov ecx, [esp+0x28]; {L2}; {L1}; {T}", False)
    case("caller-saved register after the escaping call", f"{ESC}; mov eax, [esp+0x28]; mov eax, ecx; {L1}; {L2}; {T}",
         f"{ESC}; mov eax, [esp+0x28]; mov eax, ecx; {L2}; {L1}; {T}", False)
    case("reload after the escape", f"{A}; mov edx, [eax+4]; {ESC}; mov eax, [esp+0x24]; {L1}; {L2}; {T}",
         f"{A}; mov edx, [eax+4]; {ESC}; mov eax, [esp+0x24]; {L2}; {L1}; {T}", False)
    case("pointer is the frame address plus an index", f"{A}; lea eax, [esp+0x10]; add eax, ecx; {L1}; {L2}; {T}; {ESC}",
         f"{A}; lea eax, [esp+0x10]; add eax, ecx; {L2}; {L1}; {T}; {ESC}", False)
    case("pre pointer plus a post-escape value", f"{A}; {ESC}; mov ecx, [esp+0x28]; add eax, ecx; {L1}; {L2}; {T}",
         f"{A}; {ESC}; mov ecx, [esp+0x28]; add eax, ecx; {L2}; {L1}; {T}", False)
    case("loop: the pointer is reloaded after the escape in the body",
         f"mov eax, [esp+0x24]; mov ecx, [esp+0x28]; L1:; {L1}; {L2}; {T}; {ESC}; mov eax, [esp+0x24]; test eax, eax; jne L1",
         f"mov eax, [esp+0x24]; mov ecx, [esp+0x28]; L1:; {L2}; {L1}; {T}; {ESC}; mov eax, [esp+0x24]; test eax, eax; jne L1", False)
    case("loop: the pointer is the call result of the body",
         f"mov eax, [esp+0x24]; mov ecx, [esp+0x28]; L1:; {L1}; {L2}; {T}; {ESC}; test eax, eax; jne L1",
         f"mov eax, [esp+0x24]; mov ecx, [esp+0x28]; L1:; {L2}; {L1}; {T}; {ESC}; test eax, eax; jne L1", False)
    case("a pointer loaded after the escape from a pre pointer",
         f"{A}; lea edx, [esp+0x10]; mov [eax], edx; mov eax, [eax]; {L1}; {L2}; {T}",
         f"{A}; lea edx, [esp+0x10]; mov [eax], edx; mov eax, [eax]; {L2}; {L1}; {T}", False)
    case("indexed local cell", f"{A}; mov [esp+eax*4+0x10], ecx; {L2}; {T}; {ESC}",
         f"{A}; {L2}; mov [esp+eax*4+0x10], ecx; {T}; {ESC}", False)
    case("absolute address", f"{A}; {L1}; mov edx, [0x700900]; {T}; {ESC}", f"{A}; mov edx, [0x700900]; {L1}; {T}; {ESC}", False)
    case("store through another pointer (both may alias)", f"{A}; mov [eax+8], ecx; mov edx, [esi+4]; {T}; {ESC}",
         f"{A}; mov edx, [esi+4]; mov [eax+8], ecx; {T}; {ESC}", False)
    # --- the 16-bit sp (esp read as a value through its sub-register): an escape, however it is laundered
    def sp(name, body, esc=ESC):
        case(name, f"{A}; {body}; {L1}; {L2}; {T}; {esc}", f"{A}; {body}; {L2}; {L1}; {T}; {esc}", False)
    sp("sp: mov [esi], sp ; mov ax, [esi]", "db 66 89 26; db 66 8b 06; db 83 c0 10")
    sp("sp: the same, no other escape", "db 66 89 26; db 66 8b 06; db 83 c0 10", "mov [esp+0x1c], edx")
    sp("sp: push sp ; pop ax", "db 66 54; db 66 58; db 83 c0 12")
    sp("sp: mov dx, sp ; mov [esi], dx ; mov ax, [esi]", "db 66 89 e2; db 66 89 16; db 66 8b 06; db 83 c0 10")
    sp("sp: movzx edx, sp ; via memory", "db 0f b7 d4; mov [esi], edx; mov edx, [esi]; db 25 00 00 ff ff; db 09 d0")
    sp("sp: add dx, sp ; mov [esi], dx ; mov ax, [esi]", "xor edx, edx; db 66 01 e2; db 66 89 16; db 66 8b 06; db 83 c0 10")
    sp("sp: mov dx, sp ; push dx ; pop ax", "db 66 89 e2; db 66 52; db 66 58; db 83 c0 10")
    # --- controls
    case("no escape anywhere (the old rule already proves it)", f"{A}; {L1}; {L2}; {T}", f"{A}; {L2}; {L1}; {T}", True, True)
    case("same code, escape", f"{A}; {L1}; {L2}; {T}; {ESC}", f"{A}; {L1}; {L2}; {T}; {ESC}", True, True)
    case("the stored value differs", f"{A}; {L1}; {L2}; {T}; {ESC}", f"{A}; mov [esp+0x10], eax; {L2}; {T}; {ESC}", False)
    return C


def selftest_preesc(ctx, count=12, seed=1, per=20):
    """The pre-escape alias rule (PREESC), three parts.
    (a) synthetic pairs (preesc_cases): each proven or not, with the rule and with --no-preesc, as expected.
    (b) mutants of real functions, ours side, by exchanging a store to a local cell with a load through a
        pointer register (a rotation of the bytes of the run, so the code keeps its size): the pointer's
        definition is classified syntactically and INDEPENDENTLY of the analysis (a lea of the frame; a load
        or call result after a lea of the frame that reaches it), and every mutant whose pointer is
        frame-derived or post-escape must be UNPROVEN (PROVEN is printed as CHECK). The other mutants
        (the pointer predates the escape, or it is unknown) are counted: PROVEN there is the rule.
        Functions: PREESC_FUNCS (proven by the rule only) and exact functions with a frame escape.
    (c) the PREESC_FUNCS with a frame escape (a `lea` of the frame into a dead register) inserted at the
        entry of BOTH sides. (c1) the escape alone: the pointers that are entry registers (the matrix
        functions take theirs in eax and ecx) stay pre-escape, the others are loaded after it; counted.
        (c2) the escape followed by `push q ; pop q` of every other register, so that no register holds a
        pre-escape value any more: the proof must be gone, UNPROVEN with and without the rule (printed as
        CHECK otherwise).
    Every unexpected result is printed (CHECK) and counted in the last line."""
    import random
    import types
    rng = random.Random(seed)
    keep, bad = [], []
    saved = PREESC[0]
    n = collections.Counter()
    try:
        # (a)
        for name, o, s, on, off in preesc_cases():
            co, cs_ = synth_asm(f"{PRO}; {o}; {END}"), synth_asm(f"{PRO}; {s}; {END}")
            for mode, want in ((True, on), (False, off)):
                PREESC[0] = mode
                got = synth_prove(co, cs_, keep)
                n["synthetic"] += 1
                if got != want:
                    bad.append(("synthetic", name, "rule on" if mode else "rule off", "PROVEN" if got else "UNPROVEN"))
        PREESC[0] = saved
        print(f"(a) {len(preesc_cases())} synthetic pairs, each with the rule and without it: {n['synthetic']} verdicts, "
              f"{sum(1 for b in bad if b[0] == 'synthetic')} unexpected")
        # (b), (c)
        funcs = list(PREESC_FUNCS)
        exact = [int(k, 16) for k, e in ctx.report.items()
                 if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and 40 <= ctx.sizes.get(int(k, 16), 0) <= 700]
        rng.shuffle(exact)
        stat = collections.Counter()
        picked = 0
        for addr in funcs + exact:
            if picked >= len(funcs) + count:
                break
            if f"{addr:#x}" not in ctx.report or not check(ctx, addr)[0]:
                continue
            ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
            f = Func(ctx.ours_img, ra, ctx.our_size(ra), "ours", jtab=True)
            if not f.escape and addr not in funcs:
                continue
            picked += 1
            # (b)
            muts = preesc_store_moves(f)
            rng.shuffle(muts)
            hard = [m for m in muts if m[0] != "pre-escape or unknown pointer"]
            for cls, where, patch in hard[:3 * per] + [m for m in muts if m[0] == "pre-escape or unknown pointer"][:per]:
                ok, why = check(ctx, addr, patch=patch)
                stat[("(b) " + cls, "PROVEN" if ok else "UNPROVEN")] += 1
                if ok and cls in ("frame-derived pointer", "post-escape pointer"):
                    bad.append(("(b)", f"{addr:#x}", cls, where))
            # (c)
            if addr in funcs:
                for launder in (False, True):
                    ins = preesc_entry_escape(ctx, f, addr, launder)
                    if ins is None:
                        continue
                    ok_on = splice_check(ctx, keep, addr, [(0, ins)], [(0, ins)])
                    PREESC[0] = False
                    ok_off = splice_check(ctx, keep, addr, [(0, ins)], [(0, ins)])
                    PREESC[0] = saved
                    kind = "(c2) entry escape and every register reloaded after it" if launder else "(c1) entry escape only (pointers in entry registers stay pre-escape)"
                    stat[(kind, f"rule {'PROVEN' if ok_on else 'UNPROVEN'}, off {'PROVEN' if ok_off else 'UNPROVEN'}")] += 1
                    if launder and (ok_on or ok_off):
                        bad.append(("(c2)", f"{addr:#x}", "PROVEN after an escape at the entry and every register laundered through memory", f"rule {ok_on}, off {ok_off}"))
        # (d)
        dstat = preesc_hosts(ctx, exact, keep, bad, max(count // 20, 2))
        for k in sorted(dstat):
            print(f"  (d) {k[0]:9s} {k[1]:50s} {k[2]}  {dstat[k]}")
        print(f"(b), (c) on {picked} functions ({len(funcs)} from PREESC_FUNCS)")
        for k in sorted(stat):
            print(f"  {k[0]:60s} {k[1]:28s} {stat[k]}")
    finally:
        PREESC[0] = saved
    for b in bad:
        print("  CHECK", b)
    print(f"{len(bad)} unexpected result(s)")
    return bad


def preesc_hosts(ctx, hosts, keep, bad, want):
    """(d) the synthetic pairs of (a) inserted at the entry of BOTH sides of exact functions (aligned
    frames included: their escape is found by the value-flow scan, Prover.frame_scan): `push eax ;
    push ecx ; push edx ; sub esp, 0x20 ; body ; add esp, 0x20 ; pop edx ; pop ecx ; pop eax`, the `call
    stub` going to the host's first direct callee. Hosts whose first callee is not a plain cdecl one, or whose inserted
    identical pair is not PROVEN (the control) are skipped. Verdicts with the rule and without it are
    compared with (a)'s expectations."""
    stat = collections.Counter()
    cases = [c for c in preesc_cases() if "0x700900" not in c[1]]
    used = collections.Counter()
    for addr in hosts:
        frame = "aligned" if has_and_esp(ctx.orig_img, addr, ctx.sizes[addr]) else "plain"
        if used[frame] >= want:
            continue
        if not check_index(ctx, addr)[0]:
            stat[(frame, "skipped: not PROVEN by the index pairing", "")] += 1
            continue
        ra = int(ctx.report[f"{addr:#x}"]["recomp"], 16)
        osz, ssz = max(ctx.sizes[addr], ctx.our_size(ra)) + 0x20, ctx.our_size(ra)
        o = Func(ctx.orig_img, addr, osz, "orig", jtab=True)
        f = Func(ctx.ours_img, ra, ssz, "ours", jtab=True)
        if o.jt or f.jt:
            stat[(frame, "skipped: a jump table", "")] += 1
            continue
        tg = []
        for g in (o, f):
            c = [i for i in g.insns if i.mnemonic == "call" and bytes(i.bytes)[0] == 0xE8]
            tg.append(g.target(c[0]) if c else None)
        if None in tg or om.callee_pop(ctx.orig_img, tg[0]) != 0 \
                or om.callee_pop(ctx.ours_img, tg[1]) != 0:
            stat[(frame, "skipped: no first direct callee, or not a plain cdecl one", "")] += 1
            continue

        def build(text, va, tgt):
            calls = []
            code = bytearray(synth_asm(f"push eax; push ecx; push edx; {PRO}; {text}; add esp, 0x20; pop edx; pop ecx; pop eax",
                                       calls=calls))
            for c in calls:
                code[c + 1:c + 5] = ((tgt - (va + c + 5)) & M).to_bytes(4, "little")
            return bytes(code)
        ctl = cases[-3]  # "same code, escape"
        co, cs_ = build(ctl[1], addr, tg[0]), build(ctl[2], ra, tg[1])
        if not splice_check(ctx, keep, addr, [(0, co)], [(0, cs_)]):
            stat[(frame, "(control: same code inserted, not PROVEN: host skipped)", "")] += 1
            continue
        used[frame] += 1
        stat[(frame, "hosts used", "")] += 1
        for name, bo, bs, on, off in cases:
            co, cs_ = build(bo, addr, tg[0]), build(bs, ra, tg[1])
            for mode, expect in ((True, on), (False, off)):
                PREESC[0] = mode
                try:
                    got = splice_check(ctx, keep, addr, [(0, co)], [(0, cs_)])
                finally:
                    PREESC[0] = True
                # (a)'s expectations are for a function with no escape of its own: the host has one, so
                # without the rule nothing but the identical pair is proven there
                if not mode and name.startswith("no escape") and (o.escape or f.escape):
                    expect = False
                stat[(frame, "verdicts as expected" if got == expect else "PROVEN, expected UNPROVEN" if got else
                      "UNPROVEN, expected PROVEN (incomplete, not unsound)", "")] += 1
                if got and not expect:
                    bad.append(("(d)", f"{addr:#x}", name, f"rule {'on' if mode else 'off'}: PROVEN"))
    return stat


def preesc_entry_escape(ctx, f, addr, launder=False):
    """Bytes of `lea r, [esp+8]` for a register r dead at the entry of both functions (None when
    none is): a frame address created before everything else. With `launder`, followed by
    `push q ; pop q` for every other register q but esp: each then holds a value loaded after the
    escape (the entry values, as far as the model tells, but no longer pre-escape)."""
    o = Func(ctx.orig_img, addr, max(ctx.sizes[addr], 0x40) + 0x20, "orig", jtab=True)
    try:
        lo, ls = o.liveness()[0], f.liveness()[0]
    except Exception:
        return None
    for r in ("edx", "ecx", "eax"):
        if r not in lo and r not in ls:
            code = bytes([0x8D, 0x44 | (_REGN[r] << 3), 0x24, 0x08])
            if launder:
                for q in R32:
                    if q not in (r, "esp"):
                        code += bytes([0x50 + _REGN[q], 0x58 + _REGN[q]])
            return code
    return None


def preesc_store_moves(f):
    """[(class, description, patch)]: ours with a store to a local [esp+d] moved after (forward) a
    load [r+n] through a pointer register r of the same block, by rotating the bytes of the run.
    Only runs without a call, jump, push, pop or `esp` change, whose other instructions are
    register-independent of the store and do not touch memory it may overlap."""
    X = f.cs.x86
    out = []
    block_of = {i: b for b, blk in enumerate(f.blocks) for i in blk}
    lea_at = [k for k, i in enumerate(f.insns) if i.mnemonic == "lea" and i.operands[1].mem.base in (X.X86_REG_ESP, X.X86_REG_EBP)
              and i.operands[0].reg != X.X86_REG_ESP]
    reach = {}

    def reaches(b0):  # blocks reachable from b0 by one or more edges
        if b0 not in reach:
            seen, todo = set(), list(f.succ[b0])
            while todo:
                b = todo.pop()
                if b not in seen:
                    seen.add(b)
                    todo.extend(f.succ[b])
            reach[b0] = seen
        return reach[b0]

    def after_lea(k):  # a lea of the frame is executed before instruction k on some path
        return any((block_of[e] == block_of[k] and e < k) or block_of[k] in reaches(block_of[e]) for e in lea_at)

    def is_local_store(i):
        return i.operands and i.operands[0].type == X.X86_OP_MEM and i.operands[0].mem.base == X.X86_REG_ESP \
            and not i.operands[0].mem.index and rw(f, i)[3] and i.mnemonic not in ("push", "call")

    def ptr_load(i):  # reads memory through a register other than esp, writes none
        r = rw(f, i)
        ms = [m for m in r[5] if m[0] not in (0, X.X86_REG_ESP) and not m[1]]
        return len(ms) == 1 and r[2] and not r[3] and i.mnemonic != "lea" and len(r[5]) == 1
    for blk in f.blocks:
        for a, x in enumerate(blk):
            S = f.insns[x]
            if not is_local_store(S):
                continue
            rs, ws, *_ = rw(f, S)
            for y in range(a + 1, min(a + 13, len(blk))):
                run = [f.insns[k] for k in blk[a + 1:y + 1]]
                if any(i.mnemonic in ("call", "ret", "push", "pop", "jmp") or i.mnemonic.startswith("j")
                       or any(o.type == X.X86_OP_REG and o.reg == X.X86_REG_ESP for o in i.operands) for i in run):
                    break
                L = run[-1]
                if not ptr_load(L):
                    continue
                ok = True
                for i in run:
                    ri, wi, mr, mw, xf, ms = rw(f, i)
                    if (ws & (ri | wi)) or (wi & rs):
                        ok = False
                    for m in ms:  # memory the others touch: only non-esp loads, or esp cells that do not overlap S
                        if m[0] == X.X86_REG_ESP and not m[1]:
                            c = S.operands[0].mem.disp
                            if m[3] < c + 4 and c < m[3] + m[4]:
                                ok = False
                        elif mw:
                            ok = False
                if not ok:
                    continue
                # classify the pointer register of L: its last definition in the block before L
                preg = L.reg_name(next(m[0] for m in rw(f, L)[5]))
                cls = "pre-escape or unknown pointer"
                for k in reversed(blk[:y]):
                    I = f.insns[k]
                    if SUB.get(preg, (preg,))[0] in {SUB.get(I.reg_name(r), (I.reg_name(r),))[0] for r in I.regs_access()[1]}:
                        if I.mnemonic == "lea" and I.operands[1].mem.base in (X.X86_REG_ESP, X.X86_REG_EBP):
                            cls = "frame-derived pointer"
                        elif (I.mnemonic == "mov" and I.operands[1].type == X.X86_OP_MEM) or I.mnemonic == "call":
                            if after_lea(k):
                                cls = "post-escape pointer"
                        break
                raw = b"".join(bytes(i.bytes) for i in [S] + run)
                new = b"".join(bytes(i.bytes) for i in run + [S])
                patch = {f.insns[blk[a]].address + t: v for t, v in enumerate(new)}
                out.append((cls, f"{S.address:#x} {S.mnemonic} {S.op_str} moved after {L.address:#x} {L.mnemonic} {L.op_str}", patch))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--scan", action="store_true")
    ap.add_argument("--list", default=str(AUDIT))
    ap.add_argument("--exact", type=int, default=0)
    ap.add_argument("--exact-aligned", action="store_true",
                    help="positive control: every 100%% function whose original has an `and esp` frame")
    ap.add_argument("--same-code", action="store_true", help="also print same_code for proven functions")
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--selftest", type=int, default=0, help="mutation tests on N exact functions")
    ap.add_argument("--selftest-aligned", type=int, default=0, help="mutation tests on N exact aligned-frame functions")
    ap.add_argument("--selftest-splice", type=int, default=0,
                    help="inserted-instruction mutants (esp moved around a call) on N aligned + N plain exact functions")
    ap.add_argument("--selftest-new", type=int, default=0,
                    help="mutants for the 2026-12-04 constructs (16-byte SSE moves, jump tables, argument windows)")
    ap.add_argument("--selftest-dforder", action="store_true",
                    help="r3-dforder: learnable() leaves no trace, synthetic versions / commutative nodes / sums, "
                         "mutants of the functions proven through it, forced id collisions")
    ap.add_argument("--selftest-commuted", action="store_true",
                    help="residue_same: the commuted x87 operand rule's synthetic cases and property test")
    ap.add_argument("--selftest-lincross", action="store_true",
                    help="LIN_CROSS: synthetic sums, and mutants of the five functions proven through the rule")
    ap.add_argument("--selftest-bisim", type=int, default=0,
                    help="layout mutants for the product-graph proof (tails duplicated, branches redirected)")
    ap.add_argument("--old-arg-windows", action="store_true",
                    help="audit comparisons: never shrink a call's argument window below 64 bytes")
    ap.add_argument("--no-bisim", action="store_true", help="index pairing only (the proof before the product graph)")
    ap.add_argument("--bisim-only", action="store_true", help="the product-graph proof only (tests)")
    ap.add_argument("--no-cookie", action="store_true",
                    help="audit comparisons: the /GS cookie's `xor r, esp` is an escape of the frame address")
    ap.add_argument("--no-pre-args", action="store_true",
                    help="audit comparisons: an lea of an incoming argument anywhere makes every block's argument cells reachable")
    ap.add_argument("--no-arg-stores", action="store_true",
                    help="audit comparisons: a store through a pointer may alias an argument cell no pointer reaches")
    ap.add_argument("--no-preesc", action="store_true",
                    help="audit comparisons: any frame escape in the function makes every pointer alias the locals "
                         "(the rule before 2026-12-15; see \"Pointers that predate the frame's escape\")")
    ap.add_argument("--no-comm-cross", action="store_true",
                    help="audit comparisons: no crosswise pairing of a commutative node's operands when learning a constant pair")
    ap.add_argument("--no-ver-cross", action="store_true",
                    help="VER_CROSS off: the unshared stores of two memory versions are compared by position")
    ap.add_argument("--no-probe", action="store_true",
                    help="PROBE off: the *_CROSS branches of diff() take their first proposal, learnable or not")
    ap.add_argument("--id-orders", type=int, default=1,
                    help="try this many id orders (salts 0..N-1), the first proof stands (default 1: salt 0 only)")
    ap.add_argument("--no-lin-cross", action="store_true",
                    help="audit comparisons: no pairing of a linear form's equal terms when learning a constant pair")
    ap.add_argument("--no-missed-sizes", action="store_true",
                    help="audit comparisons: no size for the functions Ghidra missed (they are 'no size for one side', "
                         "and as callees unanalysed)")
    ap.add_argument("--selftest-cookie", type=int, default=0,
                    help="mutants for the /GS cookie idiom (Func.cookie_xors) on N exact functions with a cookie")
    ap.add_argument("--selftest-sse", type=int, default=0,
                    help="mutants for the SSE model: synthetic sequences on N exact functions, one-byte mutants of N SSE functions")
    ap.add_argument("--selftest-fs", type=int, default=0,
                    help="mutants for fs: operands and EH handler pairs on N functions that use fs:")
    ap.add_argument("--selftest-preesc", type=int, default=0,
                    help="the pre-escape alias rule: synthetic pairs and mutants of real functions (N exact functions beside PREESC_FUNCS)")
    ap.add_argument("--per", type=int, default=6)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    ARGWIN[0] = not a.old_arg_windows
    COOKIE[0] = not a.no_cookie
    PRE_ARGS[0] = not a.no_pre_args
    PREESC[0] = not a.no_preesc
    ARG_STORES[0] = not a.no_arg_stores
    COMM_CROSS[0] = not a.no_comm_cross
    VER_CROSS[0] = not a.no_ver_cross
    PROBE[0] = not a.no_probe
    SALTS[:] = list(range(max(a.id_orders, 1)))
    LIN_CROSS[0] = not a.no_lin_cross
    MISSED_SIZES[0] = not a.no_missed_sizes
    BISIM[0] = False if a.no_bisim else "only" if a.bisim_only else True
    if a.selftest_commuted:
        sys.exit(0 if selftest_commuted() else 1)
    ctx = Ctx()
    if a.selftest:
        selftest(ctx, a.selftest, a.per, a.seed)
        return
    if a.selftest_aligned:
        selftest_aligned(ctx, a.selftest_aligned, a.per, a.seed)
        return
    if a.selftest_splice:
        selftest_splice(ctx, a.selftest_splice, a.seed)
        return
    if a.selftest_lincross:
        selftest_lincross(ctx)
        return
    if a.selftest_dforder:
        selftest_dforder(ctx, 120 if a.per == 6 else a.per, a.seed)  # (--per N: N mutants a function, 120 unless given)
        return
    if a.selftest_new:
        selftest_new(ctx, a.selftest_new, a.seed)
        return
    if a.selftest_sse:
        selftest_sse(ctx, a.selftest_sse, a.per, a.seed)
        return
    if a.selftest_fs:
        selftest_fs(ctx, a.selftest_fs, a.per, a.seed)
        return
    if a.selftest_preesc:
        selftest_preesc(ctx, a.selftest_preesc, a.seed, a.per if a.per != 6 else 20)
        return
    if a.selftest_cookie:
        selftest_cookie(ctx, a.selftest_cookie, a.seed)
        return
    if a.selftest_bisim:
        selftest_bisim(ctx, a.selftest_bisim, a.per, a.seed)
        return
    addrs = [int(x, 16) for x in a.addrs]
    if a.scan:
        addrs += [int(r["addr"], 16) for r in csv.DictReader(open(a.list), delimiter="\t")]
    if a.exact:
        addrs += [int(k, 16) for k, e in ctx.report.items()
                  if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub")
                  and 40 <= ctx.sizes.get(int(k, 16), 0) <= 600][:a.exact]
    if a.exact_aligned:
        for k, e in ctx.report.items():
            if e.get("matching") == 1.0 and e.get("recomp") and not e.get("stub") and ctx.sizes.get(int(k, 16)):
                if has_and_esp(ctx.orig_img, int(k, 16), ctx.sizes[int(k, 16)]):
                    addrs.append(int(k, 16))
    proven = 0
    for ad in addrs:
        ok, why = check(ctx, ad, a.v)
        name = ctx.report.get(f"{ad:#x}", {}).get("name", "?")
        proven += ok
        tag = ""
        if ok and a.same_code:
            tag = " [same_code]" if same_code(ctx, ad) else " [not same_code]"
            tag += " [same_code_paired]" if same_code_paired(ctx, ad) else " [not same_code_paired]"
            tag += " [same_code_layout]" if same_code_layout(ctx, ad) else ""
        print(f"{ad:#x} {name}: {'PROVEN' if ok else 'UNPROVEN'}{tag}: {why}", flush=True)
    if len(addrs) > 1:
        print(f"{proven} of {len(addrs)} proven")


# ---------------------------------------------------------------- counting: same code
# A PROVEN function counts as an effective match (tools/progress.py) only when, beyond being
# equivalent, it is the same code in the sense the progress page uses ("register/ordering
# differences, or addresses reccmp can't name"). Both whole functions are decoded (the
# original over its Ghidra extent, ours over our symbol's extent; reccmp's diff reads the
# original only over our length, so it can hide the original's tail) and their instructions
# normalised: registers, immediates, displacements, x87 stack positions and branch/call targets
# named generically (the proof has already paired them). The two multisets must be equal except
# for register copies and x87 stack copies (`mov R, R`, `fxch`, `fld st(N)`, `fstp st(N)`).
# Different instruction forms (a load folded into `test mem, imm`, `inc mem`, `lea` for
# `mov+add`, `pop ecx` for `add esp, 4`) are equivalent but not the same code: they stay in the
# separate "equivalent" line. The 2026-12-03 second audit classified the 44 PROVEN functions the
# same way (37 same code, 7 instruction selection); this rule is one stricter (RowMoveWander).
#
# Commuted x87 memory operands (Chris, 2026-12-16; strategy audit 3, section 2b): the same
# instructions with the two memory operands of a commutative float operation exchanged,
# `fld [R]; fmul [R+IMM]` against `fld [R+IMM]; fmul [R]`, are the same code. The source cannot set
# that order, fadd/fmul are commutative in IEEE (NaN included on the x87), and the proof already
# sorts their operands. Only shape_norm's `[R]` / `[R+IMM]` / `[IMM]` distinction shows it. Allowed:
# what is left once the copies above are set aside is only `fld`, `fadd` and `fmul` with a memory
# operand; per mnemonic and operand width the two sides have as many; the two sides have the same
# operand shapes, each with its width (the 2026-12-16 Fable audit: compared apart, `fld dword [R];
# fmul qword [R+IMM]` against `fld dword [R+IMM]; fmul qword [R]` passed, and that is no exchange);
# and each side has at least one fadd/fmul (an exchange, not a moved load). same_code also wants
# such a residue to balance within every block pair the proof compared (same_code_paired), so two
# halves of an "exchange" in different blocks do not count. --selftest-commuted runs the audit's
# cases.
COMMUTED_X87 = re.compile(r"^(fld|fadd|fmul) (dword|qword|tbyte) ptr (\[[^\]]*\])$")
SAME_CODE_EXTRA = re.compile(r"^(mov R, R|fxch( st\(N\))?|fld st\(N\)|fstp st\(N\))$")
_REGS = (r"\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?[sb]p|[sd]il|[sb]pl)\b")


def residue_same(bo, br):
    """True when the instruction-shape multisets bo (original) and br (ours) differ only in copies
    (SAME_CODE_EXTRA) and commuted x87 memory operands (COMMUTED_X87, see above)."""
    eo = [x for x in (bo - br).elements() if not SAME_CODE_EXTRA.match(x)]
    er = [x for x in (br - bo).elements() if not SAME_CODE_EXTRA.match(x)]
    if not eo and not er:
        return True
    mo, mr = [COMMUTED_X87.match(x) for x in eo], [COMMUTED_X87.match(x) for x in er]
    if not all(mo) or not all(mr):
        return False
    if collections.Counter(m.group(1, 2) for m in mo) != collections.Counter(m.group(1, 2) for m in mr):
        return False
    if collections.Counter(m.group(2, 3) for m in mo) != collections.Counter(m.group(2, 3) for m in mr):
        return False
    return any(m.group(1) != "fld" for m in mo) and any(m.group(1) != "fld" for m in mr)


def x87_residue(bo, br):
    """True when bo and br differ in more than copies (residue_same then accepted commuted operands)."""
    return any(not SAME_CODE_EXTRA.match(x) for x in ((bo - br) + (br - bo)).elements())


def selftest_commuted(seed=55, rounds=100000):
    """residue_same on the 2026-12-16 Fable audit's synthetic cases, both ways round, and a property
    test: with no fld/fadd/fmul memory shape in the residue it is the old copies-only rule, and
    whatever the old rule accepted it accepts."""
    import random
    C = collections.Counter
    D, Q = "dword ptr", "qword ptr"
    base = C({"push R": 2, "mov R, dword ptr [R + IMM]": 3, "ret": 1, "fstp dword ptr [R]": 1})
    ex = lambda o, r: ([f"fld {D} {o}", f"fmul {D} {r}"], [f"fld {D} {r}", f"fmul {D} {o}"])
    cases = [  # (label, expected, original's extra shapes, ours)
        ("fld [R]; fmul [R+IMM] exchanged", True, *ex("[R]", "[R + IMM]")),
        ("fld [IMM]; fadd [R+IMM] exchanged", True,
         [f"fld {D} [IMM]", f"fadd {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"fadd {D} [IMM]"]),
        ("exchange plus copies", True, ex("[R]", "[R + IMM]")[0] + ["mov R, R", "fxch st(N)"],
         ex("[R]", "[R + IMM]")[1] + ["fld st(N)"]),
        ("two exchanges whose loads cancel", True,
         [f"fadd {D} [R]", f"fmul {D} [R + IMM]"], [f"fadd {D} [R + IMM]", f"fmul {D} [R]"]),
        ("scaled index exchanged", True, *ex("[R + R*IMM + IMM]", "[R]")),
        ("3-cycle over fld/fmul/fadd (two exchanges)", True,
         [f"fld {D} [R]", f"fmul {D} [R + IMM]", f"fadd {D} [IMM]"], [f"fld {D} [R + IMM]", f"fmul {D} [IMM]", f"fadd {D} [R]"]),
        ("copies only", True, ["mov R, R"], ["fstp st(N)", "fxch"]),
        ("no residue", True, [], []),
        ("widths crossed (fld dword, fmul qword)", False,
         [f"fld {D} [R]", f"fmul {Q} [R + IMM]"], [f"fld {D} [R + IMM]", f"fmul {Q} [R]"]),
        ("moved load only", False, [f"fld {D} [R]"], [f"fld {D} [R + IMM]"]),
        ("fld only, widths crossed", False, [f"fld {D} [R]", f"fld {Q} [R + IMM]"], [f"fld {D} [R + IMM]", f"fld {Q} [R]"]),
        ("one side only", False, ex("[R]", "[R + IMM]")[0], []),
        ("extra fmul on one side", False, ex("[R]", "[R + IMM]")[0] + [f"fmul {D} [R]"], ex("[R]", "[R + IMM]")[1]),
        ("fmul against fadd", False, [f"fld {D} [R]", f"fmul {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"fadd {D} [R]"]),
        ("width changed on fmul", False, [f"fld {D} [R]", f"fmul {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"fmul {Q} [R]"]),
        ("word ptr", False, ["fld word ptr [R]", f"fmul {D} [R + IMM]"], ["fld word ptr [R + IMM]", f"fmul {D} [R]"]),
        ("segment override", False, [f"fld {D} fs:[R]", f"fmul {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"fmul {D} fs:[R]"]),
        ("shape lost: [R] becomes [IMM]", False, [f"fld {D} [R]", f"fmul {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"fmul {D} [IMM]"]),
        ("unrelated mov load beside", False, ex("[R]", "[R + IMM]")[0] + ["mov R, dword ptr [R]"], ex("[R]", "[R + IMM]")[1]),
        ("lea for mov+add beside", False, ex("[R]", "[R + IMM]")[0] + ["lea R, [R + IMM]"], ex("[R]", "[R + IMM]")[1] + ["add R, IMM"]),
        ("trailing operand after ]", False, [f"fld {D} [R], st(N)", f"fmul {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"fmul {D} [R]"]),
        ("fld1/fldz beside", False, ex("[R]", "[R + IMM]")[0] + ["fld1"], ex("[R]", "[R + IMM]")[1] + ["fldz"]),
        ("faddp", False, [f"fld {D} [R]", "faddp st(N)"], [f"fld {D} [R + IMM]", f"fadd {D} [R]"]),
        ("fmul st(N) register forms", False, [f"fld {D} [R]", "fmul st(N)"], [f"fld {D} [R + IMM]", "fmul st(N), st(N)"]),
    ]
    for m in ("fsub", "fsubr", "fdiv", "fdivr", "fcom", "fcomp", "fimul", "fiadd"):
        cases.append((m, False, [f"fld {D} [R]", f"{m} {D} [R + IMM]"], [f"fld {D} [R + IMM]", f"{m} {D} [R]"]))
    for m in ("fst", "fstp", "fild"):
        cases.append((m, False, [f"{m} {D} [R]", f"fmul {D} [R + IMM]"], [f"{m} {D} [R + IMM]", f"fmul {D} [R]"]))
    bad = 0
    for label, want, xo, xr in cases:
        got, sym = residue_same(base + C(xo), base + C(xr)), residue_same(base + C(xr), base + C(xo))
        ok = got == want and sym == want
        bad += not ok
        print(f"{'ok  ' if ok else 'FAIL'} {label}: {got}")
    pool = ["mov R, R", "fxch", "fxch st(N)", "fld st(N)", "fstp st(N)", "push R", "lea R, [R + IMM]",
            "add R, IMM", "fsub dword ptr [R]", "fstp dword ptr [R + IMM]", "fild dword ptr [R]", "fmul st(N)",
            "inc dword ptr [R]", "ret", f"fld {D} [R]", f"fld {D} [R + IMM]", f"fmul {D} [R]", f"fmul {D} [R + IMM]",
            f"fadd {D} [IMM]", f"fadd {Q} [R]", f"fld {Q} [R]", "fld tbyte ptr [R]"]
    old = lambda bo, br: all(SAME_CODE_EXTRA.match(x) for x in ((bo - br) + (br - bo)).elements())
    rnd, viol, plain = random.Random(seed), 0, 0
    for _ in range(rounds):
        bo = C(rnd.choices(pool, k=rnd.randint(0, 7)))
        br = (C(rnd.choices(pool, k=rnd.randint(0, 7))) if rnd.random() < .5
              else bo + C(rnd.choices(pool, k=rnd.randint(0, 3))) - C(rnd.choices(pool, k=1)))
        new, was = residue_same(bo, br), old(bo, br)
        if was and not new:
            viol += 1
        if not any(COMMUTED_X87.match(x) for x in ((bo - br) + (br - bo)).elements()):
            plain += 1
            viol += new != was
    print(f"{len(cases) - bad} of {len(cases)} cases; property: {plain} of {rounds} without an x87 residue, {viol} violations")
    return bad == 0 and viol == 0


def shape_norm(ins):
    m, ops = ins.mnemonic, ins.op_str
    if m == "call" or m.startswith("j") or m.startswith("loop"):
        return f"{m} T"
    ops = re.sub(r"st\(\d\)", "st(N)", ops)
    ops = re.sub(_REGS, "R", ops)
    ops = re.sub(r"-?\b(0x[0-9a-f]+|\d+)\b", "IMM", ops)
    return f"{m} {ops}".strip()


def same_code(ctx, addr):
    """True when addr's whole code differs from ours only in naming, order and copies."""
    e = ctx.report.get(f"{addr:#x}")
    if e is None or not e.get("recomp"):
        return False
    ra = int(e["recomp"], 16)
    osz, rsz = ctx.sizes.get(addr), ctx.our_size(ra)
    if not osz or not rsz:
        return False
    try:
        # The reachable code, as the proof decodes it (Ghidra's extent can stop short of a
        # shared epilogue).
        o = Func(ctx.orig_img, addr, max(osz, rsz) + 0x20, "orig", jtab=True)
        r = Func(ctx.ours_img, ra, rsz, "ours", jtab=True)
    except Exception:
        return False
    bo = collections.Counter(shape_norm(i) for i in o.insns)
    br = collections.Counter(shape_norm(i) for i in r.insns)
    if not residue_same(bo, br):
        return False
    # Commuted operands must balance within each block pair too (see COMMUTED_X87).
    return not x87_residue(bo, br) or same_code_paired(ctx, addr)


# same_code_paired: the same rule per PAIR of blocks the proof compared, for functions whose
# tails were merged or duplicated differently (a merged tail is one block of instructions on
# one side and two on the other, so the whole-function multisets differ). For every pair the
# successful proof ran (block i / block i of the index pairing; every state of the product
# graph, a block being counted once per state it is in), the two instruction multisets must
# be equal up to the same copies (and commuted x87 memory operands), where
#   * an unconditional direct `jmp` inside the function is not counted (it is layout: one side
#     jumps to the shared tail where the other falls into its copy);
#   * conditional jumps are named by their condition (`j<cc> T`), ours negated in a state
#     whose branch the product graph paired inverted.
# Not counted by itself: tools/progress.py counts same_code, or same_code_layout below (this
# rule plus the same whole-function code up to layout and branch sense).
def pair_shapes(f, n, flip):
    out = collections.Counter()
    for i in f.blocks[n]:
        ins = f.insns[i]
        m = ins.mnemonic
        if m == "jmp" and f.target(ins) in f.index:
            continue
        if m.startswith("j") and m != "jmp":
            cc = cc_of(m, "j")
            out[f"j{CC_NEG[cc] if flip and i == f.blocks[n][-1] else cc} T"] += 1
            continue
        out[shape_norm(ins)] += 1
    return out


def same_code_paired(ctx, addr):
    """True when every block pair of addr's proof has the same code up to naming, order and
    copies (see above). Runs the proof when it has not been run."""
    if addr not in ctx.pairing and not check(ctx, addr)[0]:
        return False
    o, s = ctx.pairing[addr]
    inv = getattr(s, "inverted", None)
    for n in range(len(o.blocks)):
        bo, br = pair_shapes(o, n, False), pair_shapes(s, n, bool(inv and inv[n]))
        if not residue_same(bo, br):
            return False
    return True


# same_code_layout: the counting rule decided after the 2026-12-04 Fable audit of the product
# graph. same_code_paired, and the whole functions have the same instructions once in-function
# `jmp`s are dropped and each conditional jump is named by its condition up to negation: so the
# two sides differ only in block layout and branch sense. A tail merged on one side and
# duplicated on the other leaves the copy's instructions extra on one side, and fails here (the
# audit's `AIScriptOpenFile`, `eduicbProcessGreyPick`, `AISysGetPathPos`): those code sizes
# differ from the original's, so they stay in the "equivalent" line.
def layout_shapes(f):
    out = collections.Counter()
    for ins in f.insns:
        m = ins.mnemonic
        if m == "jmp" and f.target(ins) in f.index:
            continue
        if m.startswith("j") and m != "jmp":
            cc = cc_of(m, "j")
            out["j" + "/".join(sorted((cc, CC_NEG[cc]))) + " T"] += 1
            continue
        out[shape_norm(ins)] += 1
    return out


def same_code_layout(ctx, addr):
    """True when addr is same_code_paired and its whole code is ours up to naming, order,
    copies, in-function jmps and branch sense (no merged or duplicated tails)."""
    if not same_code_paired(ctx, addr):
        return False
    e = ctx.report.get(f"{addr:#x}")
    if e is None or not e.get("recomp"):
        return False
    ra = int(e["recomp"], 16)
    osz, rsz = ctx.sizes.get(addr), ctx.our_size(ra)
    if not osz or not rsz:
        return False
    try:
        o = Func(ctx.orig_img, addr, max(osz, rsz) + 0x20, "orig", jtab=True)
        r = Func(ctx.ours_img, ra, rsz, "ours", jtab=True)
    except Exception:
        return False
    bo, br = layout_shapes(o), layout_shapes(r)
    return residue_same(bo, br)


if __name__ == "__main__":
    main()
