# Design decisions

The project's standing decisions, newest first within each part: what was decided, why, whether it still
holds, and where the details are. All were made by the maintainer. The long history of matching rounds
behind some of them is in [roadmap.md](roadmap.md) ("Decisions"); open questions are at the end.

A decision changes only by a new decision: add the new one here with its date, and mark the old one
**superseded** with a pointer, rather than editing it away.

## The matching build and the gate

- **2026-12-23: the MSVC gate stays.** Every change keeps the matching MSVC 7.1 build's output: no function
  may drop in reccmp's report at a merge, and portability goes behind `#if` seams that leave the MSVC
  output byte-identical. *Why:* the matching build is the reference the ports are checked against, and
  the game's behaviour is only known to be the original's where the bytes are. It relaxes when a real
  change needs it, and the maintainer is asked then. The state at the decision is tagged
  `matching-baseline-2026-12-23`. *Status:* in force.
  [CONTRIBUTING.md](../CONTRIBUTING.md#the-gate), [parallel.md](parallel.md).
- **2026-12-24: the 64-bit ratchet is part of the merge gate.** `tools/syntax64.py --check` runs after reccmp
  in `tools/workspace.py merge`: the count of 64-bit problems in code may fall, never rise without a recorded
  decision. *Why:* every new pointer-size assumption makes a later 64-bit build dearer.
  *Status:* in force. [64bit.md](64bit.md) section 5.
- **2026-12-22: the counting check must be sound.** A function counts as matched only if it is exact or proven
  the same code (register renamings proved consistent, reordered code proved equivalent by
  `tools/dfequiv.py`); whatever stays unproven stops counting, even at a cost to the total. Changes to the
  counting tools need an independent audit before they merge. *Status:* in force. [roadmap.md](roadmap.md)
  ("Decisions", 2026-12-22 and 2026-12-23), [progress.md](progress.md).
- **2027-01-02: the counting tools merge to main before a clean audit, and the audits go on there** (decision
  191). Both lines of the fix-and-audit loop (dfequiv's, units fx9 to fx19 and audits aud13a to aud19a; relocsafe's
  and offsetmatch's, units rs5 to rs15 and audits aud13b to aud21b) closed every hole their audits found but the
  last relocsafe audit's (aud21b's seven kinds, for unit rs16), while main still counted with the tools those audits
  broke. The maintainer decided to merge both lines to main now, through staging with the usual checks, and keep
  fixing and auditing there; the rule of 2026-12-22 (an independent audit before a change to the counting tools
  merges) and the entry below (iterate until an audit comes back clean) stand for the loop, whose units now merge
  as they finish. *Why:* every function still counted rests on the tighter checks, and main's count is honest
  sooner. *Status:* in force; [matching.md](matching.md) (round 12), [progress.md](progress.md).
- **2026-12-30: the frame-address rules are iterated on until an audit comes back clean.** Each audit of
  dfequiv's NOCAP and OWN_ESP rules has found holes its authors' tests missed (unit aud6a: twelve, on unit fx4's
  F1-F5); the maintainer decided to keep fixing and re-auditing them, each fix closing its hole's family and not
  only its case, until an independent audit finds none. *Why:* the standing rule (the check must be sound). *Status:*
  in force; unit fx5 closed aud6a's twelve and the neighbours it found ([matching.md](matching.md), round 12).
  The premise aud6a named (AUD6A_ASSUMED: the function proved may use the address of its callee's dead frame that
  the callee returns or leaves in its argument cell, taken as the object model's) is checked now instead: dfequiv's
  DEAD_FRAME, on by default as it was measured free (6517 of 6808 off and on, the lists identical, 2026-12-30;
  `--no-dead-frame` or `DFEQUIV_NO_DEAD_FRAME=1` for comparisons), as the orders gave it (on if free), so no
  decision was asked for. Unit fx7 (2026-12-31) closed unit aud9a's sixteen (and three more holes it found) and,
  as the round's main fix, put the instructions of a callee the value flow reads on one table, OE_TABLE: an
  instruction, form or prefix not on it is refused, so an effect the flow does not model is a refusal, not a hole.
  The two checks the orders left to measure, FAULT_ESP (a callee whose division or SSE arithmetic may fault is
  refused: the fault hands its esp to a handler) and COOKIE_EXACT (the /GS rule made monotone), cost nothing (6516
  of 6808, the lists identical) and are on, with OE_TABLE, so the assumption "a fault in a callee hands no frame
  address to code that uses it" was not asked for ([matching.md](matching.md), round 12). Unit aud10a's audit of that
  round found four holes from two root causes (the TIB's self pointer and a frame pointer across a call), a fault
  FAULT_ESP missed (an SSE operand that must be aligned) and that its argument needed one more premise, which the
  maintainer accepted (decision 160, below). Unit fx8 (2026-12-31) closed them as families: CALL_EBP, TIB_GIVEN,
  FAULT_ALIGN and END_ALIGN in dfequiv. Each was measured free (6516 of 6808 before and after, the lists identical),
  so all are on (`--no-call-ebp`, `--no-tib-given`, `--no-fault-align`, `--no-end-align` for comparisons) and no other
  decision was asked for ([matching.md](matching.md), round 12). Unit aud12a's audit of that round found eight holes
  from two root causes (the TIB's self pointer changed by a flat store; an address of the callers' frames left at
  fs:[0], a kind taken for one value) and three boundaries, which the maintainer accepted as an assumption (decision
  162, below). Unit fx9 (2026-12-31) closed both root causes as families: TIB_EXACT and TIB_SELF in dfequiv, with the
  TIB's cells a weak store or an fs: segment on an implicit operand reached unseen and the SSE faults oe_may_fault
  missed off the table. Every fix was measured free (6516 of 6808 before and after, the lists identical), so all are
  on (`--no-tib-exact`, `--no-tib-self` for comparisons) and no other decision was asked for
  ([matching.md](matching.md), round 12). Unit aud13a's audit of that round found three holes from one root (a rep
  string read through an address of the callers' frames gave no OE_UP: seen() decided what a read gives on its own)
  and a second root (capstone's decoding hides a LOCK or REP it drops, which the main proof read as the bare
  instruction). Unit fx10 (2026-12-31) closed both as families: one reader of cells in OWN_ESP's flow, the prefixes
  read from the bytes and an instruction with a prefix its decoding does not show refused (with the prefixes Exec
  read nowhere, 0x67 and a segment on a rep string instruction), and aud13a's other points (oe_may_fault off the
  table: VEX and EVEX instructions, fldcw, fldenv and frstor; STALE_ANY, so a stale read is no longer exact only
  through DEAD_STALE). Every fix was measured free (6516 of 6808 before and after, the lists identical), so all are
  on (`--no-stale-any` for comparisons) and no other decision was asked for ([matching.md](matching.md), round 12).
  Unit aud14a's audit of that round found two roots of the same family, an instruction read as capstone names it
  while its bytes say more (a near transfer with 0x66, 16-bit on the CPU; a branch a prefix renames, `bnd jmp`).
  Unit fx11 (2026-12-31) closed the family by construction: every place dfequiv decides whether an instruction is a
  branch, a call, a ret, a string instruction or a stack operation reads it from the opcode bytes (one classifier),
  and an instruction whose bytes and name disagree, or a transfer with 0x66 or 0x67, is refused. Measured free (6516
  of 6808 before and after, the lists identical), so on with no switch, and no decision was asked for
  ([matching.md](matching.md), round 12).
  Unit aud15a's audit of that round found one root (a kind a walk did not test for taken for an instruction of no
  kind: a far return fell through, xbegin was no branch) and an assumption no docstring stated, which the maintainer
  accepted (decision 168, below). Unit fx12 (2026-12-31) closed the root by construction: every walk dispatches on
  every kind, naming each (no default), and the transfers no walk follows (a far transfer, xbegin, a trap) are
  refused; with aud15a's other points (the pop walks follow esp's depth and refuse when cut short, a system call is
  refused, Exec refuses a segment register). Measured free (6516 of 6808 before and after, the lists identical), so on
  with no switch, and no other decision was asked for ([matching.md](matching.md), round 12).
  Unit aud16a's audit of that round found two roots: exception handlers (one the code installs may resume it where no
  walk read; one outside the code read is handed a CONTEXT the two sides need not agree on) and code outside a
  read-only executable section (a callee in .data). Unit fx13 (2026-12-31) closed them: SEH_HANDLER (the integrator's
  ruling: a store to fs:[0] must register a verified C++ EH stub with no try blocks or restore the chain, one predicate
  in every decoding and callee walk), FAULT_CTX (decision 172, below) and CODE_RO (every walk refuses code outside a
  section that is executable and not writable), with aud16a's point (a 16-bit push refused by Func.depths and
  oe_min_depth). All but FAULT_CTX measured free in the count, so on with no switch but the comparisons'; FAULT_CTX
  costs two. Outside the count SEH_HANDLER refuses the C runtime's own SEH frames (`_except_handler3`, through
  `__SEH_prolog`), so the selftests prove fewer exact functions ([matching.md](matching.md), round 12).
  Unit aud17a's audit of that round found fifteen holes in four families: the SEH value class not followed everywhere,
  capstone's access read as an instruction's effects, what a fault point reads, and the x87 status. Unit fx14
  (2027-01-01) closed them by construction (the integrator's two rulings below): one effects function (ins_eff), the
  value class followed everywhere (seh_why takes only the chain's load and store as fs: forms), FAULT_CTX's scan ending
  at any write, and FPSTAT; free but FPSTAT, which costs 44 and is on by default, the maintainer's choice below.
  Three holes close only behind switches that are off, each costing counted functions (below)
  ([matching.md](matching.md), round 12). The maintainer decided the four (decisions 176 to 179, below).
- **2027-01-01: "outside the code read" is code the check cannot read** (the integrator's ruling, for unit fx14).
  Decision 175's "outside the code read" means a call or a tail jump through a pointer, or an import; a direct callee's
  callee is readable, so unit aud17a's G_seh_callee_callee (a callee's callee leaves a registration installed) is a
  hole, not covered by decision 175. *Status:* in force. Closed by SEH_DEEP (dfequiv's `--seh-deep`, DFEQUIV_SEH_DEEP=1:
  every direct callee's refusal at any depth), off: it costs three counted functions (0x54a230, 0x54a400, 0x58e9f0, each
  reaching the C runtime's 0x5b8f6c through a callee, whose own SEH check refuses it). aud17a's G_tib_indirect (a TIB or
  chain address returned by code outside the code read, which decision 162 does not cover: that code makes it from fs:
  itself) is closed by SEH_OUTSIDE (`--seh-outside`, DFEQUIV_SEH_OUTSIDE=1), off: it costs fifteen (what a call through
  a pointer returns handed to a callee; a callee's tail jump through a pointer). G_de_flags_callee (a callee's fault
  hands its caller's flags to the handler) is closed by FAULT_DEEP (`--fault-deep`, DFEQUIV_FAULT_DEEP=1), off: it costs
  four (0x458a70, 0x4c3540, 0x54a230, 0x54a400: the flags, AF included, undefined at a call whose callee may fault
  before writing them). *Decided* (2027-01-01): SEH_DEEP on (decision 177), SEH_OUTSIDE off with its assumption
  accepted (decision 178), FAULT_DEEP on (decision 179), below.
- **2027-01-01: FPSTAT, the x87 status as state** (the integrator's ruling, for unit fx14: build the check; if it costs,
  behind a switch on by default, each loss listed). dfequiv's FPSTAT (`--no-fpstat`, DFEQUIV_NO_FPSTAT=1) keeps the x87
  status word, the FSAVE environment and MXCSR's flags as a history and compares it where code outside the function
  proved may read it: at a call whose callee may (fnstsw outside the compare idiom, fnstenv, fnsave, fxsave, stmxcsr, at
  any depth; a call through a pointer), at every fault point's marker, in fnstsw's result (`test ah, imm` with imm
  within 0x45 reads only the compare's C0, C2, C3) and, its ret half (`--no-fpstat-ret`), at the ret and every tail
  jump. *Status:* on; it costs 44 counted functions, 6517 -> 6473 (twelve at calls, edges and fault points, 6505 with
  `--no-fpstat-ret`; thirty-two by the ret half), each listed with its point in [matching.md](matching.md) (round 12).
  In the harness the ret half refuses aud17a's G0_de_fsw_control, which aud17a asked a fix to still prove
  (AUD17A_MUST_PROVE): one side's dead compare leaves another status at the ret, which a caller may read; with
  `--no-fpstat-ret` it is proved. *Decided* (2027-01-01): pay, with no assumption about the x87 status, then win back
  what a canonical status model soundly can (decision 176, below).
- **2027-01-01: FPSTAT on in full, no assumption about the x87 status; a canonical status model to win back what it
  soundly can** (decision 176). FPSTAT stays on in full (its ret half, calls, edges and fault points: 6517 -> 6473), and
  aud17a's G0_de_fsw_control stays in its cost set (FX14_FPSTAT_RET_COST). *Status:* in force. Unit fx15's model
  (dfequiv's "The x87 status") keeps the x87 state as the values of its fields, so two sides agree where the values
  agree whatever the order of their instructions: C0, C2, C3 a compare's result or, where an instruction leaves them
  undefined, a function of the instruction and the whole state before it; C1, FOP (the ModR/M byte included) and FIP
  the last instruction's; FDP its memory operand's address; the sticky exception flags a set of what each instruction
  may raise on its operands' values (x87 exceptions masked, as the runtime sets the control word); TOP; the popped
  registers' contents. It wins back one counted function (0x5b0360) and closed two holes of unit fx14's history: the
  status a callee reads was masked with the flags the callee does not read (compared only through the ret), and FOP
  was the mnemonic. The other 43 stay lost: 34 where an instruction leaves C0, C2, C3 undefined after states that
  differ, 9 for what a reader may see or other checks ([matching.md](matching.md), round 12). *Open:* the assumption
  "no code reads an x87 condition code (C0, C2, C3) an instruction left undefined" (dfequiv's FPSTAT_UNDEF,
  `--fpstat-undef`, off), which would win back those 34 (6460 -> 6494). *Decided* (2027-01-01): accepted (decision
  181, below).
- **2027-01-01: SEH_DEEP on** (decision 177): a direct callee's callee that leaves a registration installed is
  refused (dfequiv's SEH_DEEP, on; `--no-seh-deep` for the audit comparisons). *Status:* in force. It costs 0x54a230,
  0x54a400 and 0x58e9f0 as unit fx14 measured, and on its final code also 0x521d90, 0x521e70 and 0x522cf0 (six, one
  beyond FAULT_DEEP's; each reaches the C runtime's `__SEH_prolog`, 0x5b8f6c, through a callee). A later unit is to
  read `_except_handler3`'s scope tables, which would win them back (decision 183 and its outcome, below).
- **2027-01-01: accepted: "code outside the code read returns no address of the TIB or of the SEH chain"** (decision
  178). SEH_OUTSIDE stays off (it would cost fifteen); aud17a's G_tib_indirect, the case resting on the assumption, is
  reported ASSUMES in the harness (D178_CASES), as decisions 168's and 175's cases are. *Status:* in force.
- **2027-01-01: FAULT_DEEP on** (decision 179): a direct call whose callee may fault before it writes a flag reads the
  flags there (dfequiv's FAULT_DEEP, on; `--no-fault-deep` for the audit comparisons). *Status:* in force. It costs
  0x458a70, 0x4c3540, 0x54a230 and 0x54a400 as unit fx14 measured, and on its final code thirteen alone (eight beyond
  SEH_DEEP's six: 0x438040, 0x458a70, 0x48c8f0, 0x4bb890, 0x4c3540, 0x524990, 0x524b00, 0x524d90); with decision 177,
  6473 -> 6459 ([matching.md](matching.md), round 12).
- **2027-01-01: accepted (narrow): "no code reads an x87 condition code (C0, C2, C3) that an instruction left
  undefined"** (decision 181; the x87 twin of decision 151 on AF). dfequiv's FPSTAT_UNDEF is on by default
  (`--no-fpstat-undef`, DFEQUIV_NO_FPSTAT_UNDEF=1, for the audit comparisons); the harness reports the case resting on
  it as ASSUMES (D181_CASES: X_fs_cc), as decisions 168's, 175's and 178's cases are. *Status:* in force. Unit fx16
  measured it as unit fx15 did: the 34 of decision 176 won back, 6460 -> 6494, the same list
  ([matching.md](matching.md), round 12).
- **2027-01-01: FAULT_DEEP stays on at its real cost, thirteen** (decision 182; unit fx15's list, decision 179 above),
  as decisions 175 and 179 paid. *Status:* in force.
- **2027-01-01: SEH_DEEP stays on at its real cost, six** (decision 183: 0x521d90, 0x521e70, 0x522cf0, 0x54a230,
  0x54a400, 0x58e9f0, each reaching the C runtime's `__SEH_prolog`, 0x5b8f6c), to be won back by reading
  `_except_handler3`'s scope tables. *Status:* in force. Outcome (unit fx16): dfequiv's SEH_SCOPE (on then, off since
  the integrator's ruling for unit fx17, below; `--seh-scope`) accepts an `_except_handler3` frame where its scope
  table (in a section that is not written), its try levels, its filters (never EXCEPTION_CONTINUE_EXECUTION) and its
  handlers (walked as the frame's own code) are shown to resume only its own code at its own rets, the C runtime's
  routines pinned by their bytes' hashes; it wins none of the six back on its own: each frame they reach calls another
  frame's function, whose pop and saved registers no walk shows. With SEH_SCOPE_ABI (off, an assumption for the
  maintainer: such callees keep ebx, esi, edi and ebp and pop what their `ret N` says, as a call through a pointer is
  taken; ExitProcess does not return) it wins back 0x58e9f0 (6474 -> 6475); the other five stay refused by FAULT_DEEP
  (decision 182). *Open:* SEH_SCOPE_ABI, or teaching the stack walks the pinned frame ([matching.md](matching.md),
  round 12).
- **2027-01-01: FIP is compared by its place** (the integrator's ruling, for unit fx16), as decision 180 has relocsafe
  compare it (a ret, a callee that reads it, a fault's FloatSave): unit fx15's "FIP is not compared, as a call's
  return address isn't" held only for paired calls, while the last x87 instruction may be a different one on each side
  (reordered code). FIP is the place of the last non-control x87 instruction: its offset in the function proved, or,
  after a call, the paired callee's (a function of the call and the state before it), with FOP; where the places
  cannot be shown the same, refused; if it costs, behind a switch that is on, each loss listed. *Status:* in force as
  dfequiv's FPSTAT_FIP (unit fx16; `--no-fpstat-fip`, DFEQUIV_NO_FPSTAT_FIP=1): it costs twenty counted functions,
  6494 -> 6474, the last x87 instruction at another offset before a ret (four) or before an edge whose block reaches a
  call (the others), each listed in [matching.md](matching.md) (round 12). An edge liveness of FIP alone (dead after
  an x87 instruction with a memory operand) won none of them back and was not kept. In the harness X_fip_ret,
  X_fip_call and X_fip_fault are refused, their controls proved.
- **2027-01-01: FDP of an .rdata constant is compared by the constant's bytes** (the integrator's ruling, for unit
  fx16), as float constants loaded from .rdata are compared by value, every other address through the constant
  pairing: the existing relocation rule, not a new assumption. *Status:* in force (dfequiv's "The x87 status", FDP).
- **2027-01-01: a paired callee's FIP is a callee result** (decision 184): after a call to a paired callee the FIP it
  leaves is a callee result, the same on both sides as its return value is, so no place inside it is compared.
  *Status:* in force: dfequiv's FPSTAT_CALL (the state after a call a function of the call and the state before it)
  reads it so; unit fx17 wrote it into the docstring ("The x87 status", FIP).
- **2027-01-01: FIP by the proof's paired instruction** (decision 185): FIP by place stays on at its cost (twenty,
  the ruling above), and the place is the proof's paired instruction, as a paired call's return address is taken as
  the same place although its offset differs: the same x87 instruction of the two sides' paired code (in the product
  graph's paired blocks, the same operation, the same opcode bits, on operands the proof shows equal, and, where a
  block holds more than one such instruction, paired by their order) is the same place, whatever its offset; anything
  the pairing can't show refuses. *Status:* in force as dfequiv's FPSTAT_FIP_PAIR (unit fx17, on;
  `--no-fpstat-fip-pair`, DFEQUIV_NO_FPSTAT_FIP_PAIR=1, for the comparisons): it wins back all twenty, 6474 -> 6494,
  unit fx16's list exactly ([matching.md](matching.md), round 12). The harness reports the cases resting on it as
  ASSUMES (D185_CASES: unit fx16's X_fip_ret, X_fip_call and X_fip_fault, aud18a's X_fip_fault_only, fx17's
  X_fip_pair_moved); X_fip_pair_order, X_fip_fault_pair (the instruction the block's first such on one side, its
  second on the other) and X_fip_pair_block (in another block) are refused.
- **2027-01-01: C0 to C3 after a control instruction are what the rule for undefined results makes them** (the
  integrator's ruling, for unit fx17, on unit aud18a's point 1: the SDM leaves C0, C1, C2 and C3 undefined after
  fnstsw, fstcw, fldcw, fwait, fnclex and fstenv, where dfequiv kept C1; decision 181 covers C0, C2 and C3, not C1):
  each undefined code a symbol of the instruction and the state it reads, as an undefined result is; measured; if it
  costs, behind a switch, off, each listed. *Status:* in force as dfequiv's FPSTAT_CTL (unit fx17, on;
  `--no-fpstat-ctl`): free, 6474 with it and without it, the same list.
- **2027-01-01: SEH_SCOPE off by default** (the integrator's ruling, for unit fx17): unit aud18a found ten ways past
  the scope-table check of decision 183 (the harness's P_aud18a_scope_* pins: the registration's cells written
  through an index, a lea or a pop, by a callee through the caller's ebp, or by a filter through a copy of ebp or
  through esp, a `__finally` block's stores and its way out, a scope table pushed on another path to the prolog's
  call) and a latent gap (an `__except` handler's code is never compared between the sides). *Status:* in force:
  dfequiv's SEH_SCOPE is off; `--seh-scope` (DFEQUIV_SEH_SCOPE=1) turns it on for the comparisons, the pins expected
  failures only then. It won no counted function back (decision 183's outcome), so the count does not move. A later
  unit rebuilds it with the pinned-frame walk that would win 0x58e9f0 (SEH_SCOPE_ABI's one, below).
- **2027-01-01: unit aud18a's audit of units fx14 to fx16 and its outcome.** The audit found five holes: the x87
  instructions' effects (`fnstsw` to memory taken for `fnstsw ax`), the tag of a register a copy of itself writes
  back, where the x87 state may be read (a callee's fault point; a compare idiom's scan past a call), and the SEH
  chain's value used by control flow; the SEH_SCOPE pins (above) and the C1 point (above). Unit fx17 (2027-01-01)
  closed them by construction: one table of every x87 and MMX instruction's effects by operand form (X87_FORMS; a
  form not on it refused), a node of the value for a copy of a register that may be empty, one source for "where
  may the x87 state be read" for the function proved and a callee's code (fp_read_why: the table's readers, the fault
  points, the traps and, found by fx17, the kernel's entries, whose #GP at CPL 3 hands a handler FloatSave and the
  flags: also fault points now, dfequiv's FAULT_KERNEL), and the chain's value allowed only where moved whole. Free:
  6474 with every fix, the same list as on unit fx16's code ([matching.md](matching.md), round 12). *Open:*
  FPSTAT_PUSH, since decided (decision 186, below).
- **2027-01-01: at a function's entry the x87 stack holds only its own x87 arguments** (decision 186; the ABI's empty
  x87 stack, of a kind with decision 157, DF clear at a call): "empty for every ordinary function"; a function's own
  x87 arguments are the registers its code reads before it writes them (as `_ftol2`'s st0), everything else is empty
  at its entry. FPSTAT_PUSH goes on by default from that entry state; the model still tracks the function's own pushes
  and refuses an overflow it can make itself, and a callee's from the state it is handed. *Status:* in force (unit
  fx18): dfequiv's FPSTAT_PUSH is on, from FPSTAT_ENTRY's entry state (on; `--no-fpstat-entry` for FPSTAT_PUSH without
  the assumption, as unit fx17 measured it, `--no-fpstat-push` for neither): fp_tags walks each side's own code over
  the eight registers' tags, a callee's tags from fp_ret's summary of it (the tags it leaves, relative to the state it
  is handed), and a push onto a register empty on every path loads its value. All eighteen of unit fx17's cost come
  back: 6494, the base's list exactly ([matching.md](matching.md), round 12). The harness reports X_fs_push_full as
  ASSUMES (D186_CASES); X_fs_slot_wrap, X_fs_arg_full (the function's own argument), X_fs_callee_full and
  X_fs_handed_full (a callee's pushes), X_fs_tail_full and X_fs_unb_read are refused.
- **2027-01-01: the code proved reaches an SEH registration record it did not make only through fs:[0]** (decision
  187; the mirror of decision 178 for what comes in, of a kind with decision 162): "which the check follows: no
  argument or memory it reads holds a record's address, and it writes into no record through the caller's stack above
  its own arguments". *Status:* in force, read as written since decision 189 (below; unit fx19). Unit fx18 had read
  it wider (the record fs:[0] holds no cell a callee reads or writes through its esp, what a callee reads of the
  chain's class a frame address only, and below esp a callee leaving the chain's value only while a record of the
  frame may be registered), which kept 0x4238e0; that reading is gone. Its last clause covers the code proved only,
  not a callee the walk refuses (the integrator's ruling of 2027-01-02, below). The harness reports unit aud19a's
  Z_chain_arg and, unit aud18a's note, Z_rec_caller_esp (a write to the caller's record through esp above the
  arguments) as ASSUMES (D187_CASES); unit fx19's Z_rec_callee_above (a callee no walk follows writes its caller's
  registered record through an address it builds above its own arguments) is refused.
- **2027-01-01: cpuid and rdtsc count as fault points and x87 reads** (the integrator's ruling, for unit fx18, on unit
  aud19a's P_aud19a_fault_cpuid: they fault under CPUID faulting and CR4.TSD, and `ins_may_end` already took cpuid as
  possibly faulting): in FAULT_KERNEL's list; if it costs, behind a switch, off, each loss listed (the alternative the
  assumption "cpuid and rdtsc do not fault"). *Status:* in force as dfequiv's FAULT_CPUID (unit fx18, on;
  `--no-fault-cpuid`): free, the count the same with it and without it; the pin runs and passes.
- **2027-01-01: unit aud19a's audit of unit fx17 and its outcome.** The audit found two roots: seh_why's stack cells
  kept a value at its exact key only (the chain's value or a record's address reloaded through a copy of esp, in two
  unaligned halves or moved by `pop dword ptr [m]`, past the move-only rule and SEH_RESTORE: six cases), and unit
  fx17's move-only rule asked the chain's own class, not every value that may hold the chain's (a callee's return of
  fs:[0]: Z_chain_ret); Z_chain_arg for the maintainer (decision 187) and cpuid/rdtsc (the ruling above). Unit fx18
  closed both roots by construction: one memory model for the frame cells (every store, a mov, a push, a pop to
  memory, a string instruction, an x87 or SSE store or a callee's, updates every cell it may touch; a load that
  overlaps a cell otherwise, or goes through a pointer the walk can't place, takes the class of every cell it may
  read), and chain_read asking one class, that of every value that may hold the chain's (the chain's or the TIB's:
  fs:[0]'s own load, a load through the TIB's address, a callee's return, a value rebuilt under the model). It closed
  two more holes of the old model it found (Z_rec_x87: a record's address through the x87 registers; Z_chain_callee_arg:
  a callee's store of the chain's value into its argument cell) and unit fx17's open points (a case for fs_val in
  fxch; the harness's count of an expected-failure pin; the sets of the modes where unit fx17 saw an XPASS). Free:
  6494, the base's list ([matching.md](matching.md), round 12). *Open:* SEH_CALLEE_FRAME, since decided (decision
  189, below).
- **2027-01-01: pay SEH_CALLEE_FRAME's four, and read decision 187 as written** (decision 189). dfequiv's
  SEH_CALLEE_FRAME goes on by default (`--no-seh-callee-frame` for comparisons only): a callee OWN_ESP's walk refuses
  or does not follow is not taken to write only its argument cells and what its own esp or ebp reach, nor to leave no
  frame address elsewhere. It costs four counted functions, 6494 -> 6490: 0x4238e0 (DebugSupport::Process), 0x599620
  (DynoScene::DynoScene), 0x5acec0 and 0x5acf70 (the ConvexMesh constructors). Decision 187 is read as written: unit
  fx18's wider reading, that no callee reads or writes the record fs:[0] holds, goes (it was needed only for
  0x4238e0, which SEH_CALLEE_FRAME loses anyway); where it decided anything, the check refuses instead, or follows
  the callee's access through fs:[0] as 187 says. *Status:* in force (unit fx19, 2027-01-02). seh_why refuses a call
  where the callee may read or write a registered record's cell (among its argument cells, through a frame address
  it is handed, or through fs:[0] where its own check does not follow it) or may read the chain's value through a
  frame address it is handed, takes what a callee reads at its class, and takes what a callee leaves below esp
  through fs:[0] (its own record's next) as the chain's value whatever the frame's records; a callee whose walk
  leaves the chain's value below its esp now makes its callers' walks run (seh_rtib's "below"), as one returning it
  did. The count is the expected 6490, the four and nothing else ([matching.md](matching.md), round 12). The harness's
  new cases: Z_cframe_write and Z_cframe_leave (SEH_CALLEE_FRAME's two halves), five cases fx18's reading proved,
  refused now (Z_rec_callee_read, Z_rec_callee_arg, Z_chain_below, Z_chain_below_handed, Z_rec_callee_global), and
  Z_rec_callee_above (refused since the ruling below). Outside the count, with SEH_SCOPE (off) the SSE2 frame
  0x5ba0e9 is refused (__SEH_prolog leaves fs:[0]'s value below its entry esp, in cells the call does not place):
  accepted while SEH_SCOPE is off (the ruling below).
- **2027-01-02: decision 187's last clause covers the code proved only, not a callee the walk refuses** (the
  integrator's ruling, for unit fx19, on its two points; a narrowing, free). A callee OWN_ESP's walk refuses or does
  not follow, taken with SEH_CALLEE_FRAME as writing any cell of the frame, may write a registered record too: seh_why
  refuses such a call while a record of the frame may be registered (Z_rec_callee_above refused, no longer ASSUMES;
  its control the cost). And SEH_SCOPE refusing the SSE2 frame 0x5ba0e9 is accepted while SEH_SCOPE is off: the unit
  that rebuilds SEH_SCOPE places __SEH_prolog's frame. *Status:* in force (unit fx19, 2027-01-02): free, 6490, the
  same four ([matching.md](matching.md), round 12).
- **2026-12-31: at a point that may fault, the two sides agree on what a handler outside the code read is handed**
  (decision 172). At every point that may fault (#DE from div and idiv, the SSE exceptions, an alignment #GP, any
  other oe_may_fault's table marks) the two sides must agree on every register and the flags, and the frame counts as
  escaped; free, it goes in with no switch; costing, behind a switch on by default, each loss listed, and the
  maintainer then chooses between paying and the assumption "a fault handled outside the code read ends the program;
  what that handler sees is not behaviour". *Why:* unit aud16a's G_de_ctx_dead (a caller's handler reads a register
  dead in the function proved) and N_de_handler_esp (it keeps the frame's address). *Status:* in force as FAULT_CTX
  (unit fx13; `--no-fault-ctx`, DFEQUIV_NO_FAULT_CTX=1), on: it costs two, CreatureManager::ProcessNodeLOS (AF
  undefined after `test ah, 5` at an aligned SSE load that may #GP) and NuTexAnimEnvProc (an idiv whose divisor is in
  ebx on one side and ebp on the other), 6514 of 6808 with it and 6516 without; outside the count the selftests' exact
  functions lose three (a flag undefined at such a point), and no store moves past an aligned SSE access not shown
  aligned. *Open:* the maintainer's choice between paying and the assumption; and the check covers what the handler
  sees, not a handler that resumes the code read with a CONTEXT it changed (tools/dfequiv_nocap_test.py's
  G_de_resume_ctx, FX13_OPEN), which either the assumption above or one that no handler outside the code read resumes
  the code read would cover. dfequiv.py "Faults handled outside the code read"; [matching.md](matching.md) (round 12).
- **2026-12-31: pay for the fault check, and assume only that no outside handler resumes the code** (decision 175).
  FAULT_CTX stays on, costing CreatureManager::ProcessNodeLOS and NuTexAnimEnvProc (6516 -> 6514 on dfequiv's line),
  and the maintainer accepted only "no exception handler outside the code read (a caller's, the C runtime's, the
  system's) resumes the code read"; what such a handler is handed stays checked. *Why:* unit fx13's G_de_resume_ctx (a
  caller's handler resumes at the division with ebx changed: no check of what it is handed covers that), and the
  narrower assumption over "a fault handled outside the code read ends the program; what that handler sees is not
  behaviour". *Status:* in force; G_de_resume_ctx reported ASSUMES (tools/dfequiv_nocap_test.py's D175_CASES). The
  integrator's ruling with it: SEH_HANDLER keeps refusing the C runtime's own `_except_handler3` frames (free in the
  count; a later unit may check their scope tables to win the selftests' proofs back).
- **2026-12-31: no code is written while it runs** (decision 168). Accepted as an assumption of the counting check:
  every walk reads an instruction from the image's bytes, where the CPU decodes it from memory, so code that patched
  itself before it ran would be read as other than it runs. *Why:* unit aud15a's G_selfmod_pop, a callee that
  patches its `ret 4` into `ret 8`, read as a pop of 4; in both images .text is not writable, so such a store faults,
  and the no-fault assumption rules the fault out. *Status:* in force, backed by a check in tools/progress.py (unit
  rs8) that .text is not writable in either image; dfequiv.py "Proof discipline and assumptions" (unit fx12);
  tools/dfequiv_nocap_test.py reports G_selfmod_pop as ASSUMES. [matching.md](matching.md) (round 12).
- **2026-12-31: code reaches the TIB only through fs:** (decision 162). Accepted as an assumption of the counting
  check, extending dfequiv's "fs: operands" one: code reaches the thread information block only through fs: operands
  and the self pointer read from fs:[0x18]; a flat pointer not made from fs: (a constant, one loaded from a table or a
  global) reaches no TIB field. *Why:* unit aud12a found that the stack's base read through such a pointer
  (AUD12A_ASSUMED) is outside what the check follows, and closing it soundly would make every flat load give an
  address of the callers' frames; compiled code learns the TEB's address no other way (it differs per thread).
  *Status:* in force. dfequiv.py "Proof discipline and assumptions" (unit fx9); tools/dfequiv_nocap_test.py reports
  the cases resting on it as ASSUMES (AUD12A_ASSUMED and unit aud7a's N_teb_const_seh). Unit fx9's TIB_SELF does not
  rest on it (it refuses aud12a's five flat stores to the self pointer); TIB_STRICT's flat_tib, which it makes
  unneeded, is kept, as it costs nothing. [matching.md](matching.md) (round 12).
- **2026-12-31: the game runs normally: no #DB, no #AC** (decision 160). Accepted as an assumption of the counting
  check: the game is not single-stepped and runs under no hardware breakpoint (no #DB from EFLAGS.TF or the debug
  registers), and EFLAGS.AC is clear (no #AC on a misaligned access), so no debug or alignment-check handler is
  entered. *Why:* unit aud10a showed that FAULT_ESP's argument (a callee none of whose instructions may fault hands
  no frame address to a handler) reads "no handler is entered at a point other than a call" broadly, which needs it;
  nothing the check reads can set either flag (popfd, popf and iretd are refused, the debug registers are
  privileged). *Status:* in force. dfequiv.py "Proof discipline and assumptions" and FAULT_ESP's argument (unit
  fx8); [matching.md](matching.md) (round 12).
- **2026-12-30: the direction flag is clear at every call and every ret** (decision 157). The ABI's rule is accepted
  as an assumption of the counting check, both halves: a callee starts with DF clear, and after a call returns DF is
  clear, also when the callee is code the check cannot read (an import, a call through a pointer). *Why:* unit fx5
  had left it as the one premise of OWN_ESP's value flow and NOCAP's rep model it could not check; every compiler and
  the system keep it. Where a callee's code is read dfequiv follows DF and refuses a call, ret or tail jump while it is
  not known clear, so there the ret half is shown, not assumed. *Status:* in force. dfequiv.py "Proof discipline and
  assumptions" and "The direction flag" (unit fx6); [matching.md](matching.md) (round 12).
- **2026-12-30: aud6b's holes closed; frames follow C's object model; a function returns through its own return
  address** (decision 156). After unit aud6b's audit of round 9 the maintainer had its holes closed: H1, a frame
  address the walk stops following; H2, the direction flag at a call; NEVER_ENDS by mnemonic. They had relocsafe's
  flags across a call aligned with dfequiv's FLAGS_CALL (on if it costs nothing, else off with each loss) and
  CALLEE_SAVED's callee facts made independent of the order functions are checked in. They also had two premises
  written as the assumptions they are. The saved-slot cases (a pointer into a saved callee-saved register's slot)
  and relocsafe's rule O (no code reaches an argument from the aligned region by indexing across the unknown gap)
  rest on C's object model for frames. POP_INFERRED and the ret0 check rest on "a function returns through its own
  return address, with esp at its entry value", which excludes `push dword ptr [esp]; call ecx; ret` with a cdecl
  callee. Unit rs1 did it: H1, H2 and NEVER_ENDS cost nothing, and so do FLAGS_CALL in relocsafe (on) and the
  order-free callee facts (on). Found on the way: an escaped frame address reached only the frame at or above
  it (EB, closed at no cost), and FLAGS_AT_RET's hole in flags_dead_after_jcc (FR, a ret taken for a rewrite of
  the flags), whose fix costs MenuUpdateCardWarning (6517 to 6516). *Status:* in force;
  `RELOCSAFE_NO_FLAGS_CALL=1`, `RELOCSAFE_ORDER_DEPENDENT=1`, `RELOCSAFE_ESCAPE_ABOVE=1` and
  `RELOCSAFE_NO_FLAGS_RET=1` (FR with FLAGS_AT_RET) for comparisons. relocsafe.py "Round 10"; dfequiv.py "A pop read from a callee"; [matching.md](matching.md)
  (round 12).
- **2026-12-31: no code is written while it runs, backed by a check** (decision 168). Accepted as an assumption of the
  counting checks: every check reads the image's bytes, so a function that patched its own code (a callee rewriting
  its `ret 4` into `ret 8`) would make them wrong. Backed by a check: `tools/progress.py` refuses to count, and fails
  loudly, where any executable section of either image is writable (IMAGE_SCN_MEM_WRITE); a write to code then
  faults, and the no-fault assumption rules faults out. Unit rs8 added the check (both images' .text is read and
  execute only; their one VirtualProtect caller is the C runtime's `__resetstkoflw`, for stack guard pages); unit fx12
  writes the assumption into dfequiv.py. *Status:* in force; relocsafe.py "Assumptions" (WX);
  [matching.md](matching.md) ("Code is not written while it runs").
- **2026-12-31: a callee the check cannot read reads no status flag at its entry** (decision 169). Added to decision
  167's convention (CELL_CONVENTION): no flag is an argument of a virtual call or an import; a direct callee is still
  judged from its code. Unit rs8 did it: it wins CompoundGeom::UpdateMinMax back (6415 to 6416), and it was
  RS6_cells_convention's expected failure, which passes now. *Status:* in force (`RELOCSAFE_NO_CELL_CONVENTION=1`
  turns the whole convention off). relocsafe.py "Assumptions" (CF).
- **2026-12-31: the control words are cells, with a convention for callees the check cannot read** (decision 170).
  The x87 control word, MXCSR and DF (which decision 157 makes clear at every call and ret) are cells of the taint
  domain (TAINT_CONTROL, on), and a callee the check cannot read leaves no mark in them (CONTROL_CONVENTION); a direct
  callee is judged from its code. This replaces unit rs7's assumption that the control words hold no frame address's
  bits. Unit rs8 did it: free (unit rs7 measured 6412 without the convention). *Status:* in force;
  `RELOCSAFE_NO_TAINT_CONTROL=1` and `RELOCSAFE_NO_CONTROL_CONVENTION=1` for comparisons. relocsafe.py "Unit rs7's
  decisions" (CW).
- **2026-12-31: "reads no x87 register" is all of the x87 state** (decision 171). Decision 167's convention covers
  st0..st7, the status word, the control word, and the data and instruction pointers (unit rs7's reading, confirmed).
  *Status:* in force; relocsafe.py "Assumptions".
- **2026-12-31: transfers no walk modelled refused, every walk by one dispatch; offsetmatch's lines byte-checked**
  (unit rs8). After the audit aud15a's family in dfequiv (a far return, xbegin, a system call, a walk cut short by a
  cap that still answers, a callee that pushes its own return address again) the maintainer had relocsafe's and
  offsetmatch's walks checked for the same: each takes every instruction's kind from one place and refuses each kind
  it does not model; check() lets a line of unknown flow (xbegin's fallback) go to any line; jump_table's and
  code_calls' caps refuse; the call graph's sites include loop, jecxz, xbegin and the absolute far forms;
  offsetmatch's callee_pop gives no pop past its cap, and its R6 depth reads a callee's pop only where no ret of it
  runs below its entry esp. And unit rs7's open point 5: offsetmatch.find counts a function only where every pair of
  lines it compares is the same bytes up to relocations. *Status:* in force; each rule has a switch
  (`RELOCSAFE_NO_UNKNOWN_ANY=1`, `RELOCSAFE_NO_ODD_SITES=1`, `OFFSETMATCH_NO_BYTES=1`); relocsafe.py "Unit rs7's
  decisions and the audit aud15a's family"; [matching.md](matching.md) (round 12).
- **2026-12-31: the audit aud16b's families closed by one mechanism each; the own-return-address assumption's scope**
  (unit rs9, the integrator's ruling, an outcome, not a decision of the maintainer's). After the audit aud16b
  (relocsafe.py and offsetmatch.py after units rs7 and rs8) and aud16a's SEH case, each family has one mechanism: one
  well-formedness check of a listing for every byte check (listing_why); code read only from sections that execute
  and are not written (offsetmatch.in_code, in every walk and decoder of both); the x87 effects that depend on a
  value as the join of their alternatives (fptan, fsincos); every comparison of two orders over every cell
  insn_cells names; offsetmatch's esp steps from the bytes, refusing what they do not model; a store to fs:[0]
  refused in every walk. The integrator's ruling, by the standing rule that a check where the code can be read beats
  an assumption: "a function returns through its own return address, with esp at its entry value" stands only for
  code the check cannot read (past a call through a pointer, an import); where a walk loses esp in code it reads
  (a join of two depths that differ, an `and esp`, a 16-bit write of sp, a callee with no pop), it gives no pop, in
  frame_walk and in offsetmatch.callee_pop_balanced. Unit rs9 did it: 6416 to 6417 (instNuGCutCamSysUpdate won by
  dfequiv, its callees' facts now alike on both sides), none lost. Left off for the maintainer, each a cost of one:
  offsetmatch's callee whose walk meets a path it cannot follow (a switch table) giving no pop
  (`OFFSETMATCH_CALLEE_LOST=1`, Action_PlayCutscene), and a ret reading the freed x87 registers
  (`RELOCSAFE_RET_STFREE=1`, DynoTri::RayCast); both decided the same day (decisions 173 and 174, below). *Status:*
  in force; each rule has a switch; relocsafe.py "The audit aud16b's families and aud16a's SEH case";
  [matching.md](matching.md) (round 12).
- **2026-12-31: a callee whose code the check reads gives no pop where its pop walk cannot follow it** (decision
  173). On unit rs9's first question: a readable callee that offsetmatch's pop walk (callee_pop_balanced) cannot
  follow (a switch table, a trap, its cap, a call into its own cycle) counts as readable, and its callers get no pop
  (`OFFSETMATCH_CALLEE_LOST` on by default; `OFFSETMATCH_NO_CALLEE_LOST=1` for comparisons). It costs
  Action_PlayCutscene 0x440220 (6417 to 6416); the maintainer had it won back soundly by following switch tables,
  the bound from the guard that dominates the dispatch, as dfequiv's jt_single takes it, and anything less certain
  refused. Unit rs10 did both: the walk follows a dispatch under `cmp R, K; ja`, R unchanged between, and the
  two-level byte table, the tables read from sections not written, every entry in the function's own code and walked
  (`OFFSETMATCH_NO_TABLES=1` for comparisons). It follows the tables on Action_PlayCutscene's callees' paths
  (get_tok's 0x56ca30 among them) but does not win it back: the same callees reach `__security_check_cookie`
  0x5b4c97, whose failure path ends in a trap (`call [ExitProcess]; int3`), and the expression parser 0x56ce00 ->
  0x56cdb0 -> 0x56cd30, a cycle of calls, both no-pop cases of this decision. Open, for the maintainer: a trap as the
  end of its path (the no-fault assumption), and a cycle's pops proved by induction; measured in a scratch patch,
  the trap alone changes nothing, the two together (the cycle taken as the assumption's case, an upper bound) give
  Action_PlayCutscene back and nothing else (6417). *Status:* in force (6416); offsetmatch.py "Unit rs10";
  relocsafe.py "The maintainer's decisions 173 and 174" (CL); [matching.md](matching.md) (round 12).
- **2026-12-31: a function's caller reads no x87 register the function freed** (decision 174). On unit rs9's second
  question, the return side of decision 167's convention, for every function: at a ret its caller reads no x87
  register the function freed, only st0 if it returns a float, so a ret does not read the freed registers' contents
  (which a caller's fnsave would store). `RELOCSAFE_RET_STFREE` stays off; on, it costs DynoTri::RayCast 0x5a1fd0.
  *Status:* in force; relocsafe.py "Assumptions" (with the number) and BC.
- **2026-12-31: a tail jump through a pointer is code the check cannot read** (the integrator's reading of unit rs9's
  third point; an outcome, not a decision of the maintainer's). A tail jump through a pointer at the entry depth
  (`jmp dword ptr [eax + 0x28]`, a memory operand with no index register) is taken as a call through a pointer and
  its ret, inside the own-return-address assumption's scope (code the check cannot read). *Status:* in force
  (`OFFSETMATCH_TAIL_LOST=1` for comparisons), narrowed on 2027-01-01 to a pointer at an absolute address, and then
  in a section not written (below);
  relocsafe.py (ES, TJ).
- **2027-01-01: a ret reads the x87 instruction pointer** (decision 180). Unit rs11's open question: whether a caller
  may read, after a ret, the x87 instruction pointer, segment and opcode (FIP, FCS, FOP) the function leaves (a
  caller's fnstenv or fnsave stores them). The maintainer decided that it may: `RELOCSAFE_RET_FIP` on by default, and
  rs11's assumption that no caller reads them after a ret removed from relocsafe.py's Assumptions. It cost 17 counted
  functions (6416 to 6399), each a ret a callee's x87 code reaches. Then to win them back soundly: the FIP a ret
  exposes is a code address, equal on the two sides up to relocations where it is the same instruction of paired code,
  so the writer's place is compared (the function's own offset, or in a callee the offset in the function reccmp pairs
  with it by name, recursively through its callees, with the opcode bits); anything less certain refuses, and a callee
  whose writer may be at different places on different paths, or on a path with none, agrees only where its set of
  places is equal and single on the two sides. Unit rs12 did it (`RELOCSAFE_NO_FIP_PLACES=1` turns the place
  comparison off) and closed a hole rs11's rule left: a jump that leaves the function (a tail call) read no fip, so a
  tail callee's or its caller's read passed; now it is compared as a ret's, and a jump out through a pointer refuses
  (no counted function paid). 4 of the 17 came back (Creature::EvalAnimRoot, xCutscene, DynoTri::RayCast,
  GetManifoldEllipseEllipse): **6403 of 6808**, the fragment list unchanged. The other 13: a callee whose places join
  (`_ftol2`'s three exits, in the three Rahkshi AttackOpponents; HingeJoint::ConnectBodies's two), a path with no
  writer as well (GUIMaker::DrawBox, NuSpecialSetDrawMtx, RadarManager::AddBlipInternal), or a call through a pointer
  on the path to the ret (TerrainCharacter::SetRadius, GUIWindow::OnActivate and OnDeactivate, SphereGeom::SphereCast,
  CompoundGeom::UpdateMinMax). Decided (decision 184, below): whether a paired callee takes the same path on both sides
  (the FIP it leaves a callee result, given the same as its return value is): `RELOCSAFE_FIP_PATHS=1`, off, compares a
  callee's places as a set, equal on the two sides, and lets a path with no writer leave what reached the call; on, it
  counts 7 more (6410): Rahkshi_, Lerahk_ and Vorahk_AttackOpponent (through `_ftol2`, the same bytes on both sides, a
  library function reccmp does not count), the HingeJoint constructor, GUI_DrawMaskBar, GUI_DrawGoldCanChris and
  RadarManager::AddBlip (whose callees are exact). A narrower form, not built, would take it only through callees
  counted themselves, which the definition of the same code makes take the same branches given the same inputs: those
  four, not the three through `_ftol2`. *Why:* the standing rule (the check must be sound; no assumption the
  maintainer has not accepted). *Status:* in force; relocsafe.py "Unit rs12" and "Assumptions";
  [matching.md](matching.md) (round 12).
- **2027-01-01: a paired callee's x87 instruction pointer is a callee result** (decision 184). The FIP a paired callee
  leaves is given the same on both sides, as its return value is (the definition of the same code gives callee results
  the same): FIP_PATHS on by default (`RELOCSAFE_NO_FIP_PATHS=1` off), comparing a callee's set of places as a set,
  equal on the two sides, a path of it with no writer leaving what reached the call. *Why:* unit rs12's question; 7
  more counted (6403 -> 6410): Rahkshi_, Lerahk_ and Vorahk_AttackOpponent (through `_ftol2`), the HingeJoint
  constructor, GUI_DrawMaskBar, GUI_DrawGoldCanChris and RadarManager::AddBlip. *Status:* in force (relocsafe.py,
  "Unit rs12"; the RS12_paths_* cases pin it, the single-place RS12_fip_* cases run with it off).
- **2027-01-01: the audit aud17b's holes closed; a trap ends its path; a call cycle's pops by induction** (unit rs11,
  the integrator's rulings, outcomes, not decisions of the maintainer's). After the audit aud17b (relocsafe.py and
  offsetmatch.py after units rs9 and rs10), each family is closed by one mechanism. A: a listing may fall past its last
  byte only onto a trap both sides hold (int3, as after GameSystem::ExitGame's `call exit`), by one rule for where
  control may go from a line, shared by check(), listing_why and same_bytes. B: no padding exemption in a listing with a
  jump that follows no table. C: a tail jump through a pointer is the assumption's case only through an absolute `[X]`
  in the image (in a section not written since unit rs13, below); any other is a path not followed (`jmp dword ptr
  [esp]` returns to the caller). D: ebp's depth is forgotten after a direct call unless the callee's frame walk shows
  ebp preserved. E (aud17b's option (b)): a callee through a pointer pops no more than its caller pushed, in
  frame_walk's mark, its esp inference and offsetmatch's depths, so `push 0; call [eax]; push dword ptr [esp]; ret 4`
  gives no pop and MSVC's `push esi; call [p]; pop esi; ret N` keeps its pop. F: the x87 instruction pointer, segment
  and opcode are a cell, compared by place where a line or a callee reads them. The minor points: a registration through
  the TIB's own address refused, a table's bytes read only from a section not written and outside the import table, no
  range for an image with no section list. On unit rs10's point, resting on decisions 160 (no debug trap resumes the
  code) and 175 (no handler outside the code read resumes it): a trap ends its path, and a call cycle's pops are proved
  by induction (each member's hypothesis the pop its own rets say; every member walked under the hypotheses; an answer
  kept only where every member it rests on confirms its own; a whole component at a time since unit rs13, below). Unit
  rs11 did it, each rule with a switch; none cost a counted function: 6416 of 6808, the counted and fragment lists the
  same. Action_PlayCutscene 0x440220 is not won back: its callees' walks now meet C's, D's and E's refusals (a virtual
  tail call `jmp dword ptr [edx + 0x2c]`, `__security_check_cookie`, whose frame walk fails on its SEH failure path,
  before `leave` in /GS functions, and a loop of virtual calls whose depths grow past the walk's cap); with the three
  undone in a scratch probe it pops 0 on both sides. Open, for the maintainer: whether a ret reads the x87 instruction
  pointer (`RELOCSAFE_RET_FIP=1`, off, taken as an assumption; on, it costs 17 counted functions, 6416 to 6399, each a
  ret a callee's x87 code reaches; decided: it does, decision 180, above), and whether to relax C, D or E for
  Action_PlayCutscene. *Status:* in force; relocsafe.py "The audit aud17b's holes" and "Assumptions"; offsetmatch.py
  "Unit rs11"; [matching.md](matching.md) (round 12).
- **2027-01-01: the audit aud18b's holes closed; a call cycle a component at a time; a trap reads the whole context;
  `jmp [X]` a tail call only through memory not written** (unit rs13, the integrator's rulings, outcomes, not
  decisions of the maintainer's). The audit aud18b (relocsafe.py and offsetmatch.py after units rs11 and rs12) found
  four holes. The call cycles: a member's answer could rest on a hypothesis its owner's walk never checked, so the
  answer depended on which function was asked first, and a walk in progress left an opaque mark a caller took for
  code not read. Now a whole strongly connected component of the call graph is computed at once (Tarjan's algorithm
  over each function's direct callees): one hypothesis per member (the `ret N` its own rets say), every member walked
  under the hypotheses, at most four times; the answers are kept only where every member's walk confirms its own,
  else every member has no pop, and no answer or mark is visible before the component's, so none depends on the order
  asked. A trap (int3, hlt, ud2) reads the whole context a handler is handed: every register, flag and cell (the x87
  state with its instruction pointer and the registers it freed, the xmm registers, the control words), as decision
  172 has the handler's view checked; by construction, the trap's row reads every cell and each check of reads takes
  it from there. A tail jump through a pointer `jmp dword ptr [X]` is read as a tail call only where X..X+4 lies in a
  section not written (.rdata, the import table there): a writable static may hold a copy of the return address; a
  pointer in .data is a path not followed. None cost a counted function: **6410 of 6808** after each, the counted,
  fragment and relocsafe lists the same as before. *Why:* the standing rule (the check must be sound). *Status:* in
  force (`OFFSETMATCH_NO_CYCLE_INDUCTION=1` as before; the trap's read and the [X] rule have no switch);
  relocsafe.py "The audit aud18b's holes"; offsetmatch.py "Unit rs13"; [matching.md](matching.md) (round 12).
- **2027-01-01: the audit aud19b's holes closed; the return address a tracked value; a trap reads every register; the
  x87 status word one cell** (unit rs14, the integrator's rulings, outcomes, not decisions of the maintainer's). The
  audit aud19b (relocsafe.py and offsetmatch.py after unit rs13) found: a readable callee that writes its own return
  address's slot (`add dword ptr [esp], 3; ret`, through esp, ebp or a copy of esp) returned elsewhere than after its
  call while both pop walks gave its caller a pop, and a pair that only moved lines around such a call passed; a call
  through the return address's value (`call dword ptr [esp]`, `mov eax, [esp]; call eax`) taken for a call of a
  function inside E's bound; a callee's trap that read no register (callee_live_in, _live_graph); and the written
  assumption that the x87 condition codes do not live across a call or ret, which was never the maintainer's. Now both
  walks track the return address as a value in its slot, through esp and every copy: a ret where the slot may hold
  another value, a transfer through the value, or a store of it a walk does not follow makes the function's return not
  known (no pop), and a pair that calls a callee whose return is not known is refused; a read that only copies the
  value, and a write back of the value itself, stay allowed. A switch table the frame walk reads past its end is
  answered by offsetmatch's walk, which follows a table under its guard. A trap reads every register wherever it is
  (one source, is_trap). The x87 status word is a cell like the others: a trap and a ret read it, a direct callee
  reads it where its code does and passes it through where it does not write it, and after a callee the check cannot
  read it is that callee's result (decisions 167 and 171). The walks' caches are keyed by the image object. Measured:
  **6410 of 6808** on the base, after C and the status word, and on the final code, the counted and fragment lists the
  same as the base's; relocsafe refuses 14 more functions (163), every one counted by dfequiv (49): the audit's ten,
  whose ret reads the status word the two orders leave, GUI_GetNewAchievementAlpha, GUI_GetNewCanisterAlpha and
  GUI_GetNewGoldCanisterAlpha through the same read (the fld pattern's check), and NuLineLineIntersect through a
  direct callee that reads it. A direct callee that neither walk can follow is taken to return through its own return
  address, as code the check cannot read is, unless offsetmatch's walk finds its return address written or moved:
  refusing it (`RELOCSAFE_RET_UNREAD=1`, off) costs xCutscene 0x46db70 (6409), whose call of __security_check_cookie
  has a failure path that tail-jumps into a function calling __SEH_prolog. *Decided* (decision 188, below) *:* whether to turn
  `RELOCSAFE_RET_UNREAD=1` on (one function); whether to turn `RELOCSAFE_RET_ESP=1` on, which takes a ret at an esp
  the frame walk lost in code it reads (a direct callee whose pop it does not have: `call H; ret` with H `pushfd;
  popfd; ret 4` returns through its caller's argument) for home only where offsetmatch's walk, which has the pop, says
  so: it costs the same function (_exit's stub 0x5b57e4 rets at an esp lost past doexit, which calls __SEH_prolog),
  and off such a ret is taken home where the return address's slot holds it; and dfequiv compares no x87 status word
  at a ret (its ret compares the registers, the x87 stack, the flags and esp), so the 14 functions above count on its
  proof without it (dfequiv is another unit's line). The integrator's check: that holds of this line's older dfequiv
  only; dfequiv's line compares the x87 status at the ret since unit fx14 (decision 176), and unit fx17's dfequiv
  proves 12 of the 14 with it (VuVecDotXZNormFirst 0x4a3750 and VuVecSplinePoint 0x4a37f0 not, for other reasons:
  measured when the lines merge). *Why:* the standing rule (the check must be sound). *Status:* in
  force (`RELOCSAFE_NO_RA_HOME=1`, `OFFSETMATCH_NO_RA_HOME=1`, `RELOCSAFE_NO_RET_FSW=1` as before, for comparisons;
  RET_UNREAD and RET_ESP on since decision 188); relocsafe.py "Unit rs14" and "Assumptions"; offsetmatch.py
  callee_pop_balanced's scope notes; [matching.md](matching.md) (round 12).
- **2027-01-01: a direct callee no walk follows gives no known return, "Pay 1"** (decision 188). Unit rs14 left two
  rules off for their cost, one function, xCutscene 0x46db70 (6410 -> 6409): RET_UNREAD (a direct callee that neither
  walk can follow was taken to return through its own return address, though the assumption stands only for code the
  check cannot read) and RET_ESP (a ret at an esp the frame walk lost in code it reads was taken home where the return
  address's slot held it). The maintainer decided to pay: both on by default (`RELOCSAFE_NO_RET_UNREAD=1` and
  `RELOCSAFE_NO_RET_ESP=1` turn them off, for comparisons only), and a later unit models __SEH_prolog's frame, which
  both paths to xCutscene's loss reach (the /GS cookie's failure path; _exit's stub through doexit), for both tools.
  *Why:* the standing rule (the check must be sound; no assumption the maintainer has not accepted). *Status:* in
  force; relocsafe.py RET_UNREAD and RET_ESP.
- **2027-01-01: the audit aud20b's holes closed; one table of instruction effects and one placing for both walks**
  (unit rs15, the integrator's rulings, outcomes, not decisions of the maintainer's). The audit aud20b (relocsafe.py
  and offsetmatch.py after unit rs14 and decision 188) found 8 kinds of hole, most from the two walks (relocsafe's
  frame walk and offsetmatch's) each having its own partial idea of what an instruction reads and writes. The
  integrator ruled, by construction: one table of instruction effects that both walks read (every instruction the
  decoder accepts has one row, by the SDM, not by capstone's access marks; an instruction with no row refuses in
  both), and one function that places a memory access for both (base, index, displacement, segment, a register
  holding a copy of esp or a frame address, the string instructions through theirs, a part of a register no copy of
  the whole). The rulings, now in force: T, offsetmatch's verdict settles only an exit relocsafe's walk could not
  judge (esp lost, a table's extent), never what that walk found (ra_bad, an exit not home); E, an es:, ds:, ss: or
  cs: override is a flat access at its offset, gs: refuses, fs: as decision 162; S, the string instructions are
  placed by the placing function (DF clear by decision 157 where no std or popfd of the walked code may set it, the
  count in ecx where known, else the whole run from the start up); F, the return address is followed through the
  status flags, taint cells since decision 166, so a transfer through a value rebuilt from them refuses (no
  assumption; `_ra_step`'s text corrected); K, offsetmatch keeps a direct callee's callee-saved registers only where
  that callee's own walk shows them preserved (calls through a pointer and imports keep the convention, the accepted
  assumption); X, every "what may run next" question reads one successor function (a block ending in a jump: its
  target); and the switch matrix's two cases expect decision 188's defaults. Checking the table against the SDM for
  every instruction either image contains found leave's load of [ebp] missing from its row (now on it); offsetmatch's
  pop walk takes its esp and ebp steps from the row too. The outcome:
  **6409 of 6808**, the counted, fragment and relocsafe lists the same as the base's: no fix cost a counted function,
  so no switch is left off for the maintainer. *Why:* the standing rule (the check must be sound); the audits'
  counts were not converging while each walk kept its own facts. *Status:* in force (`RELOCSAFE_NO_STR_PLACE=1`,
  `RELOCSAFE_NO_OM_UNJUDGED=1`, `RELOCSAFE_NO_RA_FLAGS=1`, `OFFSETMATCH_NO_TABLE_ROWS=1`, `OFFSETMATCH_NO_CALLEE_KEPT=1`
  as before, for comparisons); relocsafe.py and offsetmatch.py "Unit rs15"; [matching.md](matching.md) (round 12).
- **2027-01-02: the audit aud21b's holes closed; one reading of a switch table; AF on its own; an aligned frame's esp an
  interval** (unit rs16, the integrator's rulings, outcomes, not decisions of the maintainer's). The audit aud21b
  (relocsafe.py and offsetmatch.py after unit rs15) found 7 kinds of hole, 13 expected failures in relocsafe_test.py.
  The integrator's rulings, now in force, each by construction: I, an index of scale 1 with no base is a base (`[ecx*1 +
  d]` is `[ecx + d]`, the access normalised where decode() makes it), every other indexed form through a frame address
  as the ruling of 2026-12-29 has it; PM, `pop dword ptr [esp]` writes at the esp after the increment (the SDM), through
  pop m32's row of the one table and place(); FA, option (b): AF is followed on its own, a mark that an instruction
  leaving AF undefined (test, and, or, xor, the shifts) does not clear (decision 151 speaks of a read across a call, not
  inside a callee); XD, FDP and FSW are cells like the others for the return address's mark (FIP, FOP and the x87
  registers as before); JT and DT, no 64 KB cut: every walk, df_may_set's too, follows a switch's dispatch by the
  entries its guard lets through (one table reader, offsetmatch.table_guards, rs11's table_ok), a dispatch with no guard
  refused, CallGraph.body's table read capped as RS8_jump_table_cap has it; AL, an access through esp at a LOST depth (a
  push's, and one through a copy of esp made there, too) is placed anywhere, a join of more than eight depths likewise.
  Their gaps: offsetmatch's seh_store and R6 (slot_bijection) read the table's rows, not capstone's access marks; the
  table check is a command, tools/insn_table_check.py. AL alone cost two counted functions (the CRT's _ftol2 aligns its
  frame with `and esp, -16`, so its pop became none, and GUI_GetLegoCount 0x45e680 and NuRndrSphereMtx 0x5436f0 rest on
  it through R6): unit rs16 modelled the aligned frame instead of leaving AL off (AD: `and esp, imm` makes each depth D
  the interval (D, D + ~imm), which no assumption takes for the entry esp; a copy of that esp keeps it), so _ftol2's
  stores stay below its return address. The integrator kept AD (the instruction's own arithmetic, no assumption; past
  ALIGN_CAP, 0x1000, or a call through a pointer the interval is LOST, placed anywhere, which errs strict) and read I as
  unit rs16 did (another indexed form through a frame address reaches frame objects only, the 2026-12-29 ruling).
  The outcome: **6409 of 6808**, the counted and fragment lists the base's, the
  relocsafe list the same but for one rejection's first reason: no fix costs a counted function, so no switch is left
  off for the maintainer. *Why:* the standing rule (the check must be sound). *Status:* in force
  (`RELOCSAFE_NO_INDEX_BASE=1`, `RELOCSAFE_NO_POP_SP_AFTER=1`, `RELOCSAFE_NO_RA_AF=1`, `RELOCSAFE_NO_RA_FDP_FSW=1`,
  `RELOCSAFE_NO_GUARDED_TABLES=1`, `OFFSETMATCH_NO_LOST_ANY=1`, `OFFSETMATCH_NO_ALIGNED=1`,
  `OFFSETMATCH_NO_ACCESS_ROWS=1`: as before, for comparisons); relocsafe.py and offsetmatch.py "Unit rs16";
  [matching.md](matching.md) (round 12).
- **2026-12-31: the flags are cells of the taint domain, "Pay 21"** (decision 166). Unit rs6 had left the status flags
  and the x87 status word out of DEAD_LEFT's taint domain for the maintainer's decision (`RELOCSAFE_TAINT_FLAGS=1`: 21
  counted functions; a value rebuilt from them was not followed, as one rebuilt from branches is not). The maintainer
  decided to have them on by default and pay the cost, a sound precise rule that wins some back welcome. Unit rs7 did
  it: TAINT_FLAGS is on (`RELOCSAFE_NO_TAINT_FLAGS=1` turns it off), and FLAGS_DEFINED clears a flags cell where an
  instruction defines all of its flags (the flags split in two cells, CF PF ZF SF OF and AF; before, a marked cell
  never cleared). The cost: 3 counted functions with FLAGS_DEFINED (6418 to 6415), 21 without (unit rs6's flags-on
  list, 6397): Sidorak_Hide and BoxGeom::UpdateMinMax (the x87 status word's sticky exception bits, which a callee may
  mark and nothing but fnclex or fninit clears) and CompoundGeom::UpdateMinMax (a virtual call reads the flags a
  virtual call before it may leave marked). *Why:* the standing rule (the check must be sound). *Status:* in force;
  relocsafe.py "Unit rs6's fixes' audit" (FD); [matching.md](matching.md) (round 12).
- **2026-12-31: a callee the check cannot read follows the calling convention for the xmm and x87 registers**
  (decision 167). Accepted as an assumption of the counting check, of a kind with decision 164's: a callee whose code
  the check cannot read (a virtual call, a call through a pointer, an import) reads no xmm or x87 register (the x87
  status, control and data-pointer state included; decision 171: all of the x87 state) and leaves the x87 stack empty
  except st0 (CELL_CONVENTION; it wins 4 counted functions; decision 169 adds the status flags). Its caller's half is checked, not assumed: an indirect call empties st1..st7 only where no
  position holds a mark at the call (unit rs7's CONVENTION_CALLER, free; the audit aud14b's
  AUD14B_cells_convention_below). *Status:* in force; `RELOCSAFE_NO_CELL_CONVENTION=1` and
  `RELOCSAFE_NO_CONVENTION_CALLER=1` for comparisons. relocsafe.py "Assumptions"; [matching.md](matching.md) (round
  12).
- **2026-12-31: aud14b's holes closed; every cell from one place** (unit rs7). After unit aud14b's audit of unit rs6's
  taint domain (three holes at the edges of its cells: the x87-state rows the scans did not read, the x87 data
  pointer, the convention's caller half; and two in the exact count's byte check: code after a table, reccmp's
  placeholders) the maintainer had them closed, the family by construction: every cell an instruction reads or writes,
  implicit ones included, comes from one place (insn_cells), used by the walk and every scan alike; FDP and the
  registers the x87 stack no longer holds are cells; same_bytes goes on after a table and checks each placeholder is
  one place. On the way: a far call capstone names `call` (relocsafe's table) and transfers whose bytes and capstone's
  name disagree in offsetmatch's walks (after unit fx11's finding) are refused. The fixes cost nothing (6418 with the
  flags off, the counted list identical to the base's); the count is 6415 with decision 166's flags. Two more rules
  are written and measured, off, for the maintainer: the x87 control word, MXCSR and DF as cells
  (`RELOCSAFE_TAINT_CONTROL=1`: 3 more lost, each after an indirect call that may leave a mark in the control word,
  which every later x87 instruction reads; assumed instead: they hold no frame address; replaced by decision 170). F3's exposure by a mark in
  the flags or the status word at a ret (EF; unit rs6's F3 took one for a mark no caller reads through, the assumption
  decision 166 gave up) is on, free (`RELOCSAFE_NO_EXPOSE_FLAGS=1`). *Status:* in force; each rule has a switch
  (relocsafe.py "Unit rs6's fixes' audit"); [matching.md](matching.md) (round 12).
- **2026-12-31: aud13b's holes closed by one taint domain; exact means the original's bytes.** After unit aud13b's
  audit of units rs4's and rs5's changes (nine counterexamples: a frame address loaded back from memory, one a callee
  makes from its own esp, a dead frame's saved contents read through a mark, a mark through xmm, a failed callee's
  argument cells, prefixes capstone's text hides) the maintainer had its holes closed and their families closed by
  construction, DEAD_LEFT's fixes on by default with their cost paid (decisions 161 and 163). Unit rs6 did it: one
  taint domain over every place a value lives (each register part, each tracked stack slot, a summary cell for all
  other memory once a frame address escaped, the xmm registers, the x87 stack by position), propagated by the
  instruction table's read and write sets (TD); a callee's sp value at or above its entry esp handed back (F2); a
  reader of marks reads eax, ecx and edx, and an exposed side's saves of them are reads (F3); a failed callee's
  argument cells checked (F5); every paired line's prefixes and table row compared (F6). `tools/progress.py` counts a
  reccmp-exact function as exact only where its bytes are the original's up to relocations (all 6298 are). *Why:* the
  standing rule (the check must be sound). Cost: 6433 to 6418, none won (x87's taint 6 alone, F5's argument cells
  5 alone, and 4 that x87's taint and the loads' each fail). Two parts are for the maintainer's decision: the flags
  and the x87 status word as cells are off (`RELOCSAFE_TAINT_FLAGS=1`: 21 counted functions; a value rebuilt from
  them is then not followed, as one rebuilt from branches is not), and a callee whose code is not known follows the
  calling convention for the xmm and x87 registers as for the general registers (CELL_CONVENTION, on: it wins 4;
  `RELOCSAFE_NO_CELL_CONVENTION=1`). *Status:* in force; each part has a switch (relocsafe.py "Unit rs4's and rs5's
  fixes' audit"); [matching.md](matching.md) (round 12).
- **2026-12-31: an import reads no register as an argument** (decision 164). For DEAD_LEFT's check of a mark at a
  call, the maintainer accepted the assumption that a function called through the import table reads no register as an
  argument: a Win32 import is stdcall or cdecl. It covers only a call (or a thunk's or tail call's jump) through a
  slot of the PE header's import address table with an absolute operand, never a C++ virtual call or any other call
  through a pointer (thiscall passes ecx), and only the check of a mark (mark_live_in, import_branch), not the frame
  walk's other uses of a callee's live-in. With it unit rs5 built the sound part of rule C too: the mark check's
  live-in without callee_live_in's three-level depth cut and with the call graph's cycles solved as a least fixpoint.
  *Why:* a later callee's live-in held ecx or edx only because of the import calls inside it, so a mark left there by
  an indirect call failed the walk. Measured: 6432, none won (the functions it frees meet another reader of the
  register first: a virtual call, a failed walk's saves). *Status:* in force; `RELOCSAFE_NO_IMPORT_ASSUME=1` and
  `RELOCSAFE_NO_PRECISE_LIVE=1` for comparisons. relocsafe.py "Assumptions" and "Unit rs5's precise rules" (LV);
  [matching.md](matching.md) (round 12).
- **2026-12-31: a callee's result derived from a frame address it was given** (decision 163). Unit rs5 found a hole in
  DF: the frame walk dropped every register a callee does not preserve, so a callee that hands back the frame address
  it was given (`mov eax, ecx; ret`) left an unmarked address of its caller's dead frame at the caller's ret. The
  maintainer ruled: build the sound fix, on by default, its cost paid as in decision 161. After a call given a frame
  address (in a register its callee may read, in a slot of its stack arguments, or through memory: any frame address
  escaped before, which the callee may load) every register the callee does not preserve is a frame address of unknown
  offset (FD); a failed callee keeps the registers its lenient walk shows preserved (CL). *Why:* the standing rule
  (the check must be sound). Cost: 6435 to 6432, the three functions unit rs5's LF had won (EdTerrShadow,
  SplineEditor::SmoothKnot, KdTerrain::SphereCast); unit rs5's PM, a mark per register part, won EdTerrShadow back
  (6433). *Status:* in force; `RELOCSAFE_NO_CALLEE_DERIVED=1` and `RELOCSAFE_NO_DERIVED_LENIENT=1` for comparisons.
  relocsafe.py "Unit rs5's precise rules" (CD); [matching.md](matching.md) (round 12).
- **2026-12-31: DEAD_LEFT's three parts on, their cost paid** (decision 161). The maintainer decided to "pay the cost
  now": the three parts of DF that unit rs4 built and left off (entry below) are on by default, with no new
  assumption: a direct callee whose own frame walk fails is taken to leave a mark in every register it may write where
  its code may make one (DEAD_FAILED), a mark or frame address in a register a callee neither preserves nor must write
  stays after the call (DEAD_KEPT), and an indirect callee's eax, ecx and edx and a cycle member's registers are marks
  after the call (DEAD_UNREAD). *Why:* the standing rule (the check must be sound; what it can't prove doesn't count).
  The count fell from 6516 to 6432 (84 functions, rs4's measurement, repeated by unit rs5); more precise rules that win
  some back soundly follow ([matching.md](matching.md), round 12). *Status:* in force; `RELOCSAFE_NO_DEAD_FAILED=1`,
  `RELOCSAFE_NO_DEAD_KEPT=1` and `RELOCSAFE_NO_DEAD_UNREAD=1` turn each off for comparisons. relocsafe.py "Unit rs3's
  fixes' audit" (DF).
- **2026-12-31: aud11b's holes closed; three DEAD_LEFT parts off for their cost.** After unit aud11b's audit of unit
  rs3's fixes the maintainer had its holes closed with their families: the function checked's escape analysis and
  every other reader of operand text moved to the instruction table (TE); DEAD_LEFT's wild threshold by the caller's
  esp after the call, a use of a mark refused only where it may reach memory, a derived or joined frame address kept
  as one of unknown offset, a side whose walk fails rejected only where a mark may be read (DF); the x87 condition
  codes read strictly, each instruction's effect on C0..C3 from the SDM in the table (XC). Unit rs4 did it; with
  them on the count is 6516, as before (the counted and fragment lists unchanged). Three parts of DF cost counted
  functions and are off, as the orders gave it, for the maintainer's decision (below, open questions): a direct
  callee whose own walk fails leaving a mark (`RELOCSAFE_DEAD_FAILED=1`, 58 counted functions), a mark kept across a
  callee that need not write its register (`RELOCSAFE_DEAD_KEPT=1`, 21), and an indirect or cycle callee's result
  (`RELOCSAFE_DEAD_UNREAD=1`, 23; all three on, 84). An address a callee stores in memory still rests on C's object
  model (decision 156). *Status:* in force, but for the three parts: **superseded** there by decision 161 (above: on).
  relocsafe.py "Unit rs3's fixes' audit"; [matching.md](matching.md) (round 12).
- **2026-12-31: aud9b's holes closed by one instruction table.** After unit aud9b's audit of unit rs2's fixes the
  maintainer had its holes closed and their family closed by construction: decode() accepts only instructions on one
  audited table, each with every register and memory operand it reads and writes, its flags and the prefixes it
  accepts, anything else a barrier (IT); a paired zero idiom's AF dead after it (ZI); the x87 operand swap's
  condition codes dead after it, which only an unenforced assumption covered (XS); an address of a callee's dead
  frame left in a register checked instead of resting on C's object model (DL, DEAD_LEFT); rs1's loop rule kept.
  Unit rs3 did it; none of the fixes costs a counted function (6516, the counted, relocsafe and fragment lists
  unchanged), so all are on; DEAD_LEFT costs dfequiv's `--exact-aligned` 11 of its 206 proofs, none counted
  (`__SEH_prolog`'s eax taken for dead); no new assumption (an address of a dead frame stored in memory still rests
  on C's object model, as before). *Status:* in force; `RELOCSAFE_NO_DEAD_LEFT=1` and `RELOCSAFE_FLAGS_LAX=1` for
  comparisons. relocsafe.py "Unit rs2's fixes' audit"; [matching.md](matching.md) (round 12).
- **2026-12-30: aud8b's holes closed, each with its family; the flags rules strict.** After unit aud8b's audit of
  round 10 the maintainer had its holes closed and each family with them: one escape rule for every place (EBM);
  every instruction that puts a frame address where the walk does not follow it, `xchg eax, esp` first, with the
  direct-store rule read narrowly (decision 156) (XE); a part of a framed register read as the address (SUB16); one
  definition of what reads and what kills the flags for every flags-dead check (FB); and strict flags, as dfequiv
  did after aud4b, as status_written's "a flag the manuals leave undefined counts as written" was an assumption
  never accepted: an instruction kills only the flags it defines, and a flag it leaves undefined is read nowhere
  unless both sides compute it the same way, behind a switch, on if it costs nothing (FA). Unit rs2 did it, and
  found two more members of XE's family on the way (cmpxchg8b's base read as a value; a frame address left in a
  register at a ret, a pointer into the caller's frame). None of the fixes costs anything (6516, the counted,
  relocsafe and fragment lists unchanged), so FLAGS_STRICT is on; no new assumption. *Status:* in force;
  `RELOCSAFE_FLAGS_LAX=1` for comparisons. relocsafe.py "Round 10's audit"; [matching.md](matching.md) (round 12).
- **2026-12-30: CALLEE_SAVED on, at its cost of five.** After unit cs1's more precise frame walk the maintainer
  turned dfequiv's CALLEE_SAVED on (a direct callee keeps ebx, esi, edi or ebp across a call only where its code
  shows it; one it may change is a result of the call), accepting the five it costs:
  `ToyResidentManager::RenderCharInst`, `Action_SpinAround`, `LevelManager::CollideWithContextCamera`,
  `FPSPlayer::Terrain` and `WaterArc::Process`. Symbolic pops, a fixpoint over recursive call cycles and a model of
  `__SEH_prolog4` and `__SEH_epilog4` are to win them back, with no new assumption. The callee-saved assumption is
  then needed only where the check cannot read the callee: a call through a pointer (an import's among them;
  `tools/relocsafe.py`'s convention), as dfequiv.py's "Assumptions kept" now states it. Supersedes "CALLEE_SAVED
  stays off until relocsafe's frame walk is sharpened" (below) and settles the choice left open in "callee-saved
  registers: the walk made more precise first". Measured on the merge of units fx4 and cs1 (unit mg1): 6522 with
  it off, 6517 on, the five and no other, the relocsafe and fragment lists identical. *Status:* in force;
  `--no-callee-saved` (or `DFEQUIV_NO_CALLEE_SAVED=1`) for comparisons. dfequiv.py, "Callee-saved registers and
  ecx after a call"; [matching.md](matching.md) (round 12).
- **2026-12-29: GUESS_RETURNS stays on at its cost of seven.** The maintainer confirmed the check of a call that
  may not return after a guessed pop at its real cost on the integrated base: `charbaseEvalInst`,
  `GenDebIndexBounceXZ`, `PlayMusic`, `RadarMap::BGLoadMapSegment`, `MainRender3d`,
  `CutSceneManager::LoadCharacters` and `FileLoadSingleEffectType`. The check relies on memory accesses not
  faulting between a guessed pop and its ret: that is written under the existing no-fault assumption (the effects
  before a faulting access are not ordered against it; no handler is entered at a point other than a call), not
  checked. *Status:* in force; `--no-guess-returns` (or `DFEQUIV_NO_GUESS_RETURNS=1`) for comparisons. dfequiv.py,
  "A call that may not return"; [matching.md](matching.md) (round 12).
- **2026-12-29: the AF assumption, restated: no code reads AF across a call, in either direction.** No callee
  reads the AF its caller gives it, and no caller reads the AF a callee leaves, callers that reccmp counts as
  exact or `tools/relocsafe.py` counts included (their code dfequiv does not check). *Why:* AF is undefined after
  and, or, xor and test, so comparing it would cost what the flags model gains; unit int1's scan of both images
  (every instruction that reads AF, on every path dfequiv decodes and in linear sweeps) found only four `pushfd`,
  in the CPU detection, whose results do not depend on it. *Status:* in force. dfequiv.py, "AF across a call".
- **2026-12-29: a function's flags at its ret are compared by tools/relocsafe.py too (a ret reads EFLAGS).**
  Unit aud5b's point: dfequiv's FLAGS_CALL takes a callee's flags as its result, but a callee counted only by
  relocsafe was never compared for its flags at a ret (relocsafe took them as dead there, so two flag writers
  before a ret could change order). The maintainer had both ways built and measured, the free one to be taken:
  relocsafe taking a ret as reading the flags cost nothing (6518 before and after, the three lists identical), so
  it is in force; dfequiv's FLAGS_LEFT (refuse a read of the flags a callee left unless the callee is exact, or
  proved by dfequiv on its own) cost one (`ConvexMesh::Render`: an indirect call's flags given to the next
  indirect call), so it is off. *Status:* in force; `RELOCSAFE_NO_FLAGS_RET=1` for comparisons; FLAGS_LEFT
  (`DFEQUIV_FLAGS_LEFT=1`, `--flags-left`) off. [matching.md](matching.md) (round 12).
- **2026-12-29: CALLEE_SAVED stays off until relocsafe's frame walk is sharpened.** The callee-saved assumption
  (ebx, esi, edi and ebp survive every call) stays written until another unit makes `tools/relocsafe.py`'s frame
  walk precise enough (aligned frames such as `_ftol2`'s) for CALLEE_SAVED to cost nothing; `__SEH_prolog`, which
  sets ebp, is named in it as an exception, which the check handles where it can read the callee. Supersedes the
  open choice in "callee-saved registers after a call" (below). *Status:* **superseded** by "CALLEE_SAVED on, at
  its cost of five" (2026-12-30, above), the walk having been sharpened. dfequiv.py, "Callee-saved registers and
  ecx after a call".
- **2026-12-29: a callee's pop counts only where its code shows it (pop_shown stays on).** dfequiv takes a
  callee's `ret N` as its pop only when the callee's code shows it (decoded whole up to the next known function
  start, its stack checks proved); otherwise the pop is guessed and checked at the ret. *Why:* the standing rule
  (a pop read wrongly made the check unsound: `__chkstk` lowers esp and returns by a plain `ret`); the maintainer
  accepted its three (`CutSceneController::Process`, `CutSceneManager::LoadLevelData`, `SetOverrides`).
  *Status:* in force; `tools/dfequiv.py --no-pop-shown` for comparisons. [matching.md](matching.md) (rounds 11
  and 12).
- **2026-12-29: a call that may not return is checked after a guessed pop (GUESS_RETURNS on).** Supersedes the
  status of "a call returns behind itself is read narrowly" (below): the reading stands, and its check is on by
  default. *Why:* the standing rule; the maintainer accepted the two it cost when measured before pop_shown
  (`charbaseEvalInst`, `GenDebIndexBounceXZ`). With pop_shown it costs seven (unit aud5b's measurement, and unit
  int1's on the integration): also `MainRender3d`, `PlayMusic`, `RadarMap::BGLoadMapSegment` (a pop pop_shown does
  not show, then a call to a callee not decoded), `CutSceneManager::LoadCharacters` and
  `FileLoadSingleEffectType` (which OWN_ESP loses too). *Status:* on, confirmed at seven (above).
  `--no-guess-returns` (or `DFEQUIV_NO_GUESS_RETURNS=1`) turns it off.
  [matching.md](matching.md) (round 12).
- **2026-12-29: flags are compared at a call, a tail jump and a ret, all but AF; no callee reads an AF it is
  given.** Supersedes "flags at a call, a tail jump and a ret: a finer model is measured" (below). Unit fx3's
  model (FLAGS_CALL, FLAGS_RET) is on for every flag but AF, and dfequiv states one narrow assumption: no callee
  reads the AF its caller gives it. *Why:* every one of the model's 24 losses at the calls was AF, which no code
  can show a callee through a pointer does not read; the readers of AF were looked for in both images: on the
  paths dfequiv decodes only four `pushfd`, in the CPU detection (`CpuDetectFeatures` and a CRT CPUID check),
  whose results do not depend on AF (dfequiv.py, "AF across a call"). The maintainer accepted the two at the rets
  (`GUI_DrawMaskBounce`, `WavReader::SeekTime`); `GUI_DrawMaskBounce` is won back with the original's callee's
  kept flags read from its own code (decoded up to the next known function start, as pop_shown decodes), not
  from ours. Lost besides SeekTime: `Action_MoveToLocator` (a division's undefined flags given to sprintf, which
  is not decoded). *Status:* in force; `--no-flags-call` and `--no-flags-ret` for comparisons.
  [matching.md](matching.md) (round 12).
- **2026-12-29: a callee builds no address of its caller's frame from its own esp, checked (OWN_ESP on).** dfequiv
  reads a callee given nothing frame-derived for an address of its caller's frame made from its own esp (unit
  nc2). Its remaining premise, that a cell a callee reads through esp is its argument, is
  `tools/relocsafe.py`'s written assumption that a callee reads and writes only its own stack arguments. *Why:*
  the standing rule; the maintainer accepted its six (`FrontEnd::ProcessZones`, already lost to the guessed-pop
  rule, `RefreshUI`, `rtlDynamicAlloc`, `CutSceneManager::LoadCharacters`, `FileLoadSingleEffectType`,
  `GUI_DrawGoldModeBar`). *Status:* in force; `--no-own-esp` (or `DFEQUIV_NO_OWN_ESP=1`) for comparisons.
  [matching.md](matching.md) (round 12).
- **2026-12-29: callee-saved registers after a call: measured from the callee's code, the assumption kept for
  now; ecx after a call from the callee's code.** The maintainer had unit fx3's G_callee_sets_ebp (dfequiv
  takes ebx, esi, edi and ebp as surviving every call, though `__SEH_prolog` sets ebp) closed behind a switch,
  on if it costs nothing, else off with each loss and why. Unit int1 built it: a register a callee may change is
  a call result, with the caller's values it may come from, and a direct callee keeps one only where
  `tools/relocsafe.py`'s frame walk shows it (through a pointer: all four, the stated convention, relocsafe's
  own). It costs 16 counted functions, every one to the walk's precision (`_ftol2`'s aligned frame, whose saved
  ebp it does not see restored, in fourteen of the chains), so CALLEE_SAVED is off and the assumption stays,
  for the maintainer: keep it, or have the walk made more precise first. Its ecx part closes a second hole at
  no cost (a callee that leaves ecx as it got it: PROVEN with ecx 1 and 2), so CALL_ECX is on. *Status:*
  CALL_ECX in force (`--no-call-ecx` for comparisons); CALLEE_SAVED on since 2026-12-30 ("CALLEE_SAVED on, at
  its cost of five", above; `--no-callee-saved` for comparisons). dfequiv.py, "Callee-saved registers and ecx after
  a call"; [matching.md](matching.md) (round 12).
- **2026-12-29: callee-saved registers: the walk made more precise first** (decision 153, on the entry above). The
  maintainer chose to have `tools/relocsafe.py`'s frame walk sharpened where it stops CALLEE_SAVED (aligned frames
  like `_ftol2`'s, the walks that fail), CALLEE_SAVED re-measured and turned on if it then costs nothing, else the
  remaining list reported for their decision. Unit cs1 sharpened the walk soundly and with no new assumption
  (relocsafe.py's "Round 9"; one of its rules closed a hole in the counting check itself, movsx read as a string
  instruction) and dfequiv's reading of a callee's pop (POP_INFERRED, on): three functions gained through
  relocsafe and PlayMusic through dfequiv (6521), and CALLEE_SAVED's cost fell from 16 to 5
  (ToyResidentManager::RenderCharInst, Action_SpinAround, LevelManager::CollideWithContextCamera,
  FPSPlayer::Terrain, WaterArc::Process), each to what the walk cannot show without a new assumption or more
  modelling: calls through a pointer whose pop is unknown in an aligned frame, a recursive cycle, `__SEH_prolog4`.
  So CALLEE_SAVED stayed off, the choice the maintainer's. *Status:* the sharpened walk and POP_INFERRED in force
  (`--no-pop-inferred` for comparisons); CALLEE_SAVED on since the maintainer's decision of 2026-12-30 ("CALLEE_SAVED
  on, at its cost of five", above). dfequiv.py, "Callee-saved registers and ecx after a call";
  [matching.md](matching.md) (round 12).
- **2026-12-29: a call through a pointer stays unproven** (round 8's question A). `tools/relocsafe.py` keeps round
  3's convention for an indirect call, and the pointer's declared type is not taken as an assumption about what
  the callee reads. The code cannot prove it (the address-taken functions together read every register, and
  which ones a table holds is set at run time), so it would have been a new assumption. *Status:* in force.
  [matching.md](matching.md) (round 8).
- **2026-12-29: frame aliasing through a callee is proved, not assumed** (round 8's question C). dfequiv gets a
  sound analysis that a callee keeps no copy of its caller's frame address; the assumption "a callee keeps no
  pointer into its caller's frame" is not taken. *Status:* being built (round 9). [matching.md](matching.md)
  (round 8).
- **2026-12-29: an access anywhere reaches frame objects only.** `tools/relocsafe.py`'s frame walk takes an
  access that `decode()` cannot place (`bt`, `bts`, `btr` or `btc` on memory with a register bit offset, a VSIB
  access) as it takes an indexed frame access: it may reach any frame object, not a saved register's slot nor
  the return address, and the function's argument size is not known. The existing premise about indexed frame
  accesses (C's object model; MSVC puts no C object in a saved register's slot) now names them. *Why:* placed
  at its operand, such an access gave a callee too few bytes of arguments (the second audit of round 8). In
  the images only the C runtime's `_strcspn` and `_strpbrk` have one; the count does not move. *Status:* in
  force; listed among relocsafe's assumptions. [matching.md](matching.md) (round 8).
- **2026-12-29: the x87 exceptions are masked, a stated premise of the counting check.** `tools/relocsafe.py`
  takes an x87 instruction as never raising a floating-point exception and an x87 store as always writing its
  operand whole, as the frame walk's exact clobber (round 5) and round 8's dead push rely on: with overflow or
  underflow unmasked, `fstp` to memory stores nothing and the fault comes later, and a double too small for a
  float is a defined C conversion, so the premise that a fault is undefined behaviour does not cover it. *Why:*
  it holds for this game: `src/` never changes the control word (only the plugin loader's `fp_restore`, which
  puts back the word a plugin call found), every instruction in either image that loads one is in the C runtime
  and keeps the exceptions masked, Windows starts a process with them masked, and the game creates its Direct3D 9
  device without `D3DCREATE_FPU_PRESERVE`, so Direct3D sets the control word and assumes them masked. *Status:*
  in force; listed among relocsafe's assumptions with where it was checked. [matching.md](matching.md) (round 8).
- **2026-12-29: the SSE exceptions are not assumed masked; SSE code is a barrier.** `tools/relocsafe.py` takes
  every SSE and AVX instruction (one naming an xmm register, `stmxcsr`, a scalar conversion to a general
  register, capstone's SSE and AVX groups) as a barrier: the same text on both sides, every register in place,
  nothing moved past it. With an SSE exception unmasked, an SSE instruction may trap, and two of them, or one and
  a store, in another order trap elsewhere or leave other sticky flags. The rule that let two SSE instructions
  exchange (their sticky-flag writes commuting) is gone. *Why:* the premise could not be checked far enough.
  Neither image loads MXCSR (`ldmxcsr`, `vldmxcsr`, `fxrstor`, `xrstor`, at any offset), and Windows starts a
  thread with every SSE exception masked. Of the DLLs the game ships (the DirectX 9.0c redistributable,
  `binkw32.dll`, `BH_GameExplorerHelper.dll`), only `d3d9.dll` 5.3.1.904 loads MXCSR: 59 sites, all in its
  software vertex pipeline, each loading 0x1f80, a flush-to-zero value (0x9fbf, 0x9fff) with every exception
  masked, or the caller's value saved on entry, so MXCSR on return is MXCSR on entry. `d3dx9_30`, `xinput1_1`,
  `dinput8`, `dsound` and the shipped DLLs load none. Microsoft documents `D3DCREATE_FPU_PRESERVE` for the x87
  control word only. Not checked, and not checkable from the repository: the `d3d9.dll` that Windows XP SP2 and
  later load in place of the redistributable's, the display driver's user-mode DLL (it runs on the game's thread
  inside Direct3D calls) and the system DLLs; Wine's d3d9 is not the original's. Nothing counted needs the
  premise: with every SSE instruction a barrier the count stays 6539, and `tools/dfequiv.py`, which does not
  order SSE instructions, keeps every proof when made to (measured, not changed). *Status:* in force.
  [matching.md](matching.md) (round 8).
- **2026-12-29: dfequiv orders the SSE instructions that may raise an exception.** As for relocsafe (the
  entry above), the SSE exceptions are not assumed masked in `tools/dfequiv.py` either: an SSE instruction
  that may raise a SIMD floating-point exception (add, sub, mul, div, sqrt, min, max, the compares, comiss,
  ucomiss and the conversions, by the exceptions Intel's SDM lists for each) moves past no store, call, load
  or other such instruction; the moves, shuffles, bit operations and rcp/rsqrt, which raise none, stay free.
  dfequiv modelled SSE arithmetic as pure values, so it would have accepted such a move within a block; no
  counted proof needed it (measured: [matching.md](matching.md), round 11). *Status:* in force, subject to
  the independent audit. [matching.md](matching.md) (round 11).
- **2026-12-29: what a callee does with its caller's frame address comes from its code.** dfequiv
  separates a frame slot from a pointer loaded after the frame's address went to a callee only when the
  callee, through its own callees, is proved from its code to keep no copy (case C of round 8, built in
  round 9), not by assuming that callees keep none or by the pointers' declared types. Unit aud3's audit found it unsound as first built (13 counterexamples, two of them unstated
  assumptions); the fixes are on worker/esc1. The last counterexample (a frame address rebuilt from
  branches on it, on main too): Chris's decision of the same day, measure the sound fix first, fix after.
  It was built behind a switch, off, and measured (round 9, Part 2); Chris then turned it on (next entry).
  *Status:* in force, subject to the independent audit; `tools/dfequiv.py --no-nocap` turns it off.
  [matching.md](matching.md) (round 9).
- **2026-12-29: control dependence is followed (IMPLICIT on).** In the function being proved, a value
  defined under a branch on a frame-derived value counts as frame-derived until the branches rejoin, in
  both of dfequiv's alias rules: a frame address rebuilt from branches on its bits, a constant stored or a
  callee called under such a branch, carry the address as a data flow does. *Why:* the standing rule (the
  check must be sound; what it cannot prove does not count): without it the rules proved aud3's
  B_branch_rebuild (on main since 2026-12-15) and four more counterexamples. It cost three functions
  (`LevelManager::FindFinalBossPositions`, `PCStencilBuild`, `BoxGeom::SqrDistance`); round 11 won
  SqrDistance back by an analysis (a callee's reads through its arguments, ARGREADS), so two. *Status:* in force,
  subject to the independent audit; `tools/dfequiv.py --no-implicit` (or `DFEQUIV_NO_IMPLICIT=1`) turns it
  off for comparisons. [matching.md](matching.md) (round 9, Part 2; round 11).
- **2026-12-29: a guessed pop in the function proved may have no loop after it.** dfequiv guesses that a call
  through a pointer, or to a callee whose `ret N` it cannot read, pops 0, and checks the guess at the ret (esp
  is the entry esp on both sides). An execution that loops after the call never gets there, and its calls and
  stores in the loop use misplaced cells. The rule the callees' analysis has had since unit fx2 (no cycle
  reachable from a guessed call) now holds in the function proved too. *Why:* the standing rule (the check
  must be sound); it costs seven counted functions (`FrontEnd::ProcessZones`, `AIScriptFindRefScripts`,
  `GenDebIndexImprovedRadial`, `GenDebIndexRadialStar`, `DebrisProcessGeneration`, `APIMenuDrawMemCardSlots`,
  `CompoundGeom::Clone`), a loss the maintainer accepted; a later unit is to win them back by modelling a
  guessed pop as a symbol. *Status:* in force, subject to the independent audit. [matching.md](matching.md)
  (round 11).
- **2026-12-29: "a call returns behind itself" is read narrowly.** dfequiv's written assumption means: if a
  call returns, it returns to the instruction after it; a call need not return (exit, abort, a throw, longjmp).
  Under that reading a call that never returns, between a guessed pop and the ret, gets around the check at
  the ret as a loop does. The maintainer had the check built and measured, on if it cost nothing, else behind
  a switch, off, for their decision with the numbers: a guess counts as checked only when nothing the model
  cannot see happens before the check (every call on the way shown from its code to return, no trap, no
  division, no SSE instruction that may raise). It costs two counted functions (`charbaseEvalInst`,
  `GenDebIndexBounceXZ`), so it is off. *Status:* the reading in force; the check's default **superseded** by
  "a call that may not return is checked after a guessed pop" (2026-12-29, above): on.
  [matching.md](matching.md) (round 11).
- **2026-12-29: flags at a call, a tail jump and a ret: a finer model is measured, no assumption stated.**
  dfequiv compared no flags at a call, a tail jump or a ret: it took it that no callee reads the flags it is
  given and no caller the ones a callee leaves, an assumption it never stated (relocsafe states its own). The
  maintainer decided not to state it but to have a finer model built and its checks measured, behind switches,
  off unless they cost nothing: the flags after a call are the callee's result, as eax is; the flags given to a
  callee are compared as far as the original's callee may read them, as registers are; `xor r, r` and
  `sub r, r` give the same flags but AF. Measured: 24 counted functions lost at the calls and tail jumps
  (`DFEQUIV_FLAGS_CALL=1`), every one on AF, which a callee through a pointer or one not decoded may read and
  which is undefined after a logical operation or a call; 26 with the rets too (`DFEQUIV_FLAGS_RET=1`).
  *Status:* **superseded** by "flags are compared at a call, a tail jump and a ret, all but AF" (2026-12-29,
  above). [matching.md](matching.md) (round 11).
- **2026-12-29: the two functions IMPLICIT cost are won back by analysis, soundly.** Chris decided to win back
  `LevelManager::FindFinalBossPositions` and `PCStencilBuild`, which IMPLICIT stopped counting and which unit
  aud4a checked by hand to be the same code, with new analysis in dfequiv and no new assumption (what a callee
  does comes from its code, never from a declared type or an object's declared size); each rule behind its own
  switch, with counterexamples a careless version would prove. Round 12 won back FindFinalBossPositions (a
  callee's argument values across its blocks and through reloads of its own argument cells, ARGVALS; a callee's
  null test of a plain frame address, NONNULL); PCStencilBuild needs more rules than one unit could build (round
  12 lists them). *Status:* in force for FindFinalBossPositions, subject to the independent audit before the count
  is published; `tools/dfequiv.py --no-argvals` and `--no-nonnull` turn the rules off. [matching.md](matching.md)
  (round 12).
- **2026-12-27: one stated premise for jump tables (P).** `tools/relocsafe.py` takes a switch's bounds check
  as letting through no more indices than its jump table has: MSVC emits the check against the case range and
  one table entry per value, and every bounded table in both images ends where the layout says it should (the
  audit's scan; the CRT's `_adj_fdiv`, not counted, is the one table in `.data`). Its call graph gives each
  table only the entries the guard bounds the index to. *Status:* in force; listed among relocsafe's
  assumptions, its test `AUD8_table_guard_past_end`. [matching.md](matching.md) (round 7).
- **2026-12-27: no new assumption for a single function.** `FPSPlayer::ResetToCheckpoint(char *)` would count
  only under an assumption made for it alone; it stays partial. *Why:* each assumption widens what the check
  takes on trust for every function. *Status:* in force.
- **2026-12-22: identical-function folding in both links,** with the counting tools fixed so that folding
  costs no counted function, and the hook table also hooking the original's folded targets. *Why:* the
  original's linker folded identical functions; a hook on one must see every caller. *Status:* in force.
- **2026-12-21: behaviour over the last bytes.** The functions that do not match need not match byte for byte,
  but the game must run equivalently, because the code will be modified (plugin hooks). A change that makes
  ours do what the original does is applied even when the function's score drops (the drop is named in
  `BH_ALLOW_DROP` and noted in the docs); a shape-only change that drops a score is held. *Why:* a port is
  only as faithful as its behaviour. *Status:* in force. [matching.md](matching.md) ("Behaviour
  equivalence").
- **2026-12-22: the equivalence phase's rules.** Loads moved around a call that writes no memory count as the
  same behaviour (recorded as places a hook could expose); value-neutral store-order fixes stay; the
  original's order of loads, stores and arguments is restored in counted functions too, since a plugin hook
  could observe it. *Status:* in force. [matching.md](matching.md) ("Behaviour equivalence").
- **2026-12-17 and 2026-12-18: accepted stand-in forms.** Where the original's binary leaves no trace of a
  source construct, a small set of stand-in forms is accepted (named value locals, a `char` loop variable, a
  dead initialiser, a never-read local where the original shows the load, and others), each with no change
  of behaviour and a comment at the source. Never a change of rounding; a new kind of form is asked about
  first. *Status:* in force. [roadmap.md](roadmap.md) ("Decisions"). Added 2026-12-26: a dead initialiser
  whose only effect is the operand order of a commutative operation the original shows (MSVC orders the
  operands by first definition; `NuHeapFree`'s `prev = NULL`). [matching.md](matching.md) (round 84).
- **2026-12-17: what counts.** The statically linked CRT, import thunks, standard-library and SDK-header code
  are library code and leave the totals; compiler-generated static initialisers are not counted; the engine
  code linked after the CRT is. *Status:* in force. [progress.md](progress.md).
- **2026-12-21: `/Ob2` for edui.c only.** The original is `/Ob1` everywhere else (it calls functions `/Ob2`
  would inline). *Status:* in force (tools/build.py's `FILE_FLAGS`).
- **2026-11-28: naming-only residue** is counted under three mechanical rules (private statics, vtables by
  contents, function-relative tables), never by name. *Status:* in force.
- **2026-09-30: names come from the PS2 prototype's debug information.** Functions, struct fields, parameters
  and locals follow it; other decompilations are sources of code, not of names. *Status:* in force.
  [ps2-prototype.md](ps2-prototype.md).
- **2026-09-30: test decompiled code in the original game through a hook DLL** before the decompilation was
  complete. *Status:* kept as a tool; the standalone exe (milestone M4) replaced it for running the game.
  [running.md](running.md) ("Hook DLL").

## The port

- **2026-12-29: the container's image builds on the engine's default network;** the host's network is opt-in:
  `tools/bh image --host-network` (also on setup, build and package) or BH_HOST_NETWORK=1, which port/deps/sysroot.sh's
  download container and port/package/distrotest.sh's image build take too. *Why:* `--network host` by default
  would impose one machine's workaround (a Docker bridge without DNS) on everyone. It is for a machine whose
  container network can't resolve deb.debian.org; the build itself always runs without network. *Status:* built
  (easy1); `tools/bh image --dry-run` shows the command line; tested both ways. [linux.md](linux.md) 4.6.
- **2026-12-29: Debian's clang 21.1.8 stays in the container build,** though it is not nixpkgs' build of the same
  release: 6 of the game's 592 i686 objects and 7 of the x86_64 ones differ in code from the Nix release builds',
  and the three reference replays play `IDENTICAL` on both container-built exes. *Status:* accepted.
  [linux.md](linux.md) 4.6.
- **2026-12-29: the container build is checked by hand before each release:** the image rebuilt without the cache,
  both packages from a fresh clone, hub1 on each package's exe; nothing scheduled and nothing in
  tools/verify_merge.py. The launcher's disc install needing python3 is fine (the package's README and the README
  say so). *Status:* the command list is in [linux.md](linux.md) 4.6.
- **2026-12-28: the player's package builds without Nix,** and has an x86_64 twin. One unit (easy1) makes: a
  pinned container build of the release package (port/container/Containerfile: Podman or Docker; its base images
  pinned by digest, its Debian packages by snapshot.debian.org's date, clang 21.1.8 from Debian's own archive, the
  libraries' sources checked by hash or commit); `tools/bh` (Python's standard library only: doctor, setup, build,
  package, image), which drives the existing scripts through Nix if it is installed, else the container, else the
  system's own tools (best effort); the launcher taking a disc image as well as a game folder (the game's data
  only: no program, nothing of the copy protection); and an x86_64 player package beside the i686 one, with
  64-bit libraries only, tested on clean Debian, Ubuntu and Fedora. *Why:* a player shouldn't need Nix (or 32-bit
  Vulkan) to build and play. Contributors stay on Nix: the gate, reccmp, syntax64 and the replays keep their pinned
  tools, and `BH_TRY_X86_64` stays opt-in for the dev build (the x86_64 release toolchain turns it on for itself).
  *Status:* built and tested (linux.md 4.5, 4.6); open: the x86_64 build draws Jaller dark grey (linux.md 4.5).
  [README](../README.md#without-nix).
- **2026-12-28: whose the VFX data mod's crash is** (step 14's lists that add Water1's level-loaded VFX cutscenes to
  bionicle.cfgc's), checked on both port builds and under Wine on the MSVC exe and the original, and fixed if it is
  ours. *Status:* the data's (s64q): the list is valid in form, but `MUZZ_BLUE_ELEC`'s scene, muzz_blue_elec.nup, is
  in an older layout (material records of 176 bytes where the PC reads 0x214), and every build, the original too,
  faults drawing the material read past its set. Recorded; no code change. [running.md](running.md) ("Data mods
  without plugins"), [64bit.md](64bit.md) step 13 (c), step 15.
- **2026-12-28: nulight.h's light slot is its type,** not a view at raw offsets: the PS2 prototype's `PLIGHT`
  (`NULIGHT`, `ix`, `assigned`), one word more and the PC's links; scan64's baseline lowered (rawview-port 1 to 0).
  *Status:* built (s64q): the MSVC exe and the i686, x86_64 and clang-cl objects are unchanged. [64bit.md](64bit.md)
  step 15.
- **2026-12-28: s64p's two side effects are accepted:** support.cpp reads guimaker.h with `#define CStack GuiCStack`
  around the include (the editor's headers have a `CStack` of their own), and the clang-cl exe keeps that renamed
  stack's constructor, unused (lld-link keeps unreferenced sections when it writes debug info). [64bit.md](64bit.md)
  step 14.
- **2026-12-28: the Dyno pool starts on 16 bytes in the clang builds,** as the exe's (0x670020): scenemgr.cpp's
  `physic_mem_buffer` is aligned on 16 under `__clang__` (MSVC unchanged), so i686, clang-cl and x86_64 all give the
  solver the exe's room (771 constraints in the hub, where i686 and clang-cl had 770). The i686 and clang-cl
  objects change by that alignment. *Status:* built (s64p): the room probe over pad1 and hub1 gives the exe's
  arithmetic in both Linux builds, and the reference replays stay identical. [linux.md](linux.md) 1.33,
  [64bit.md](64bit.md) step 14.
- **2026-12-28: the `--level Hub` crash is checked against the original** under Wine (and the MSVC exe), and fixed
  at its cause if it is ours, or recorded as the original's behaviour. *Status:* the original's (s64p): `Hub` is
  bionicle.cfg's test area, with no level manager, and the original faults on the same instruction.
  [running.md](running.md) ("Test aids", `--level`), [64bit.md](64bit.md) step 14.
- **2026-12-28: a VFX cutscene is measured in play** on i686 and x86_64, its instance against its 0x1000-byte block,
  and a block that is too small is fixed. *Status:* measured (s64p): with the shipped data none
  can fire (the cutscene list the game reads names none of the VFX keys' cutscenes, and no level's cutscene has a
  key's name), so the blocks are never carved; with a test data mod that lists the white Toa's `ICEHIT` pair, both
  fired in Water1, 288 bytes of the 4096 on i686 and 384 on x86_64: no block is too small, nothing to fix.
  [64bit.md](64bit.md) step 13 (c), step 14.
- **2026-12-28: support.cpp's `GUIWindow` is the real class** (guimaker.h's), not a view at raw offsets; scan64's
  baseline lowered. *Status:* built (s64p): guimaker.h's `CStack` is read there under another name (the editor's
  headers have their own); the MSVC exe and the i686 and x86_64 objects are unchanged. [64bit.md](64bit.md) step 14.
- **2026-12-28: the Dyno solver's room for constraints on x86_64 is i686's.** The Dyno pool stays twice cl's 0x2a800
  bytes there (its records hold pointers), but the room `Island::Evolve` gives the solver, which bounds the contacts
  `Agent::AddConstraints` keeps, is capped at the room i686 would leave: the pool also counts what it would hold
  where pointers are 4 bytes (each record's i686 size, `DYNO_SIZE32`, checked where pointers are 4 bytes, and the
  length of each of i686's free lists). *Why:* with the larger pool's room (930 constraints once Water1 is loaded,
  against i686's 390) physics would keep contacts that i686 drops. *Status:* built (s64n). [64bit.md](64bit.md) 5,
  step 12.
- **2026-12-28: the AI system's buffer is twice cl's 0x20000 bytes on x86_64** (gameai.cpp): Stronghold2's and
  Jungle3's AI took 137,232 and 136,656 bytes there (124,652 and 123,536 on i686), past 0x20000. *Status:* accepted
  (built by s64n). [64bit.md](64bit.md) 5, step 12.
- **2026-12-28: the heap's block header is 48 bytes on x86_64** (`MEMBLK_HEAD`, numem.h: 40 and 8 of padding), so a
  block's data stays on 16 bytes as with i686's 32-byte header; the hub's AI pak at the end of the big buffer needs
  it. *Status:* accepted (built by s64n). [64bit.md](64bit.md) 5, step 12.
- **2026-12-28: a reference segment's cutscene table is carved by its size in the port builds.**
  `LevelManager::FindPuzzleCutscenes` carves and clears `sizeof(PUZZLEREFCUTSCENES)`, not the original's 0x28 (the
  PS2's table; the PC's is 0x30 under cl and uses all six owners). It is an undefined-behaviour fix behind a seam,
  and the i686 objects may change. *Why:* on x86_64 the last two owners were the next cutscene instance's list
  links. *Status:* built (s64o): on i686 nothing carved after the table moves (the next carve's alignment), on
  x86_64 what follows moves 16 bytes per table; no replay or save holds an address. [linux.md](linux.md) 1.32,
  [64bit.md](64bit.md) step 13.
- **2026-12-28: a vertex or index buffer that failed to create is skipped in the port builds,** in the loader loops
  of s64m's lock checks (nugscn.c, nuhgobj.c) and port/loaders/ghg.c's (the integrator's reading: a failed create
  or lock is never used, and those are the loops the port builds run). A NULL buffer is never locked, drawn or
  released: the draws return before they bind a geometry whose buffer is NULL (nurndritem.cpp), and the releases
  are NULL-safe. *Status:* built (s64o). [linux.md](linux.md) 1.32.
- **2026-12-28: the sizes scan64 can't see are swept by hand:** a size computed into a variable of another name, a
  copy loop over ints across a record that holds pointers, and a buffer of a literal extent that holds records
  with pointers. Each one wrong on x86_64 is fixed (`sizeof(T)`, the same constant under cl, `BH_LAYOUT32`
  checks). Each one checked and right is listed with its reason, and scan64 gets a pattern for any form a pattern
  can find reliably. *Status:* built (s64o): the frustum stack and a preload folder's record fixed (the Dyno
  pool, the AI buffer and two sizes are s64n's), with two raw offsets found on the way. scan64 now finds a
  call's member chain, a back offset, a stand-in class's pad and the CFG pool's sizes. [64bit.md](64bit.md)
  step 13.
- **2026-12-28: sizes written for 4-byte pointers are swept as a class.** Every allocation, pool, clear, copy, carve,
  stride or file read whose size is a literal (a cl struct size, `n * 0x..`) or `sizeof(int)` and kin, where the
  record or array holds pointers, becomes `sizeof(T)` (or the member's offset), the same constant under cl, with a
  `BH_LAYOUT32` check where cl's literal stays meaningful; scan64's `size32` kind keeps them found and joins the
  ratchet (`size32-port`), and a literal right on both sizes (no pointers, bytes, file data) goes in its allow list
  with the reason. *Why:* two of step 10's crashes were such sizes, and more remained. *Status:* built (s64m): 21
  lines in 8 files fixed, 139 allowed, `size32-port` 0. [64bit.md](64bit.md) 5, step 11.
- **2026-12-28: the scenes' and the objects' load-time vertex and index buffer locks are checked in the port
  builds** (nugscn.c, nuhgobj.c), as `NuRndrFlushPrims` and `NuRndrQueueDrawList` do: the copy and the unlock only
  after a lock that succeeded. *Status:* built (s64m). [linux.md](linux.md) 1.31.
- **2026-12-27: the raw-offset kinds are a ratchet,** as syntax64's: `tools/scan64.py --check` against
  `tools/scan64-baseline.tsv` (rawoff, rawaddr, rawoff-macro, rawoff-macro-use, rawview, in the port builds) runs in
  `tools/workspace.py merge` and in `tools/verify_merge.py`; a count may fall, never rise without a decision. The
  last lines it reports (animation curves, the spline header, the renderer's addresses) become types too.
  *Why:* the typed work (below) stays done. *Status:* built (typed4); the last lines go with step 10.
  [64bit.md](64bit.md) 5, step 9f.
- **2026-12-27: `CUTSCENE` is a typedef of `instNUGCUTSCENE_s` in every build,** cl's included: the MSVC exe's code
  and data are byte-identical and the matching count unchanged; one mangled name in the objects changes
  (`CutSceneManager::Play`). *Why:* one type everywhere. *Status:* built (typed4).
- **2026-12-27: the material's description is 8-aligned in `NUMTL` on 8-byte pointers** (`NUMTL_DESC_ALIGN`;
  `NUMTL` 584 to 592 bytes on x86_64, cl's and i686's layouts unchanged), so code that treats the description as a
  whole `NUSHADERMTLDESC` is right on both pointer sizes; the alternative, field-by-field copies around one
  pointer, was not taken. The shader compiler's reads of the description's head go by member too (`DESC_BITS`
  where the shader key wants a float's bits). *Status:* built (typed3, typed4). [64bit.md](64bit.md) steps 9c, 9f.
- **2026-12-27: the Linux build precompiles each level's shaders, on by default.** The pipeline states a level
  draws are recorded per level (`<user folder>/shaders/LEVEL.txt`) and drawn off-screen at its next load, behind
  the loading screen (`BH_SHADER_PRECOMPILE=0` turns it off). The level-load screen stays black, as in the original
  (the hub-to-level load is black there too, about 5 s; a cold-cache precompile makes it about 11 s, warm caches add
  1 to 2 s). *Why:* lavapipe compiles shader variants at draw time; a level's first visit stalls. *Status:* built
  (precomp1). [linux.md](linux.md) 1.28.
- **2026-12-27: the DXVK patch that waits for its background compiles stays,** with its wait at the end of a level
  load, though on lavapipe it waits 0 ms (Mesa's own cache is what removes the stall there). *Why:* on a GPU driver
  that compiles in DXVK's workers it hides the stall. *Status:* built (dxvkpre). [linux.md](linux.md) 1.27.
- **2026-12-27: fields other files reach are read by member, not through offset maps.** The call sites that
  reached the camera, the game AI and the level editor at cl's offsets (s64i's `CAM_AT`, `GAI_AT`, `LEVED_AT`,
  which mapped an offset to the member on x86_64) take the members, so a wrong field is a compile error and the
  layout follows the struct on both pointer sizes; the maps are removed. Where a file can't see the owner's type,
  the owner's file gives the member's address (edcontrol.cpp for lev.cpp's `GS_LEVED_SCENE`, editor.cpp for
  levelmgr.cpp's `EDSHOOTABLE_POS`); where the typed form would change cl's code, cl keeps its own text behind
  `#ifdef __clang__`. *Why:* a map catches a wrong offset only at run time, and only on x86_64. *Status:* built
  (typed1); scan64's rawaddr-port 78 to 10 lines (the renderer's and loaders' left). [64bit.md](64bit.md) 5,
  step 8d.
- **2026-12-27: `Creature` holds the real `APIOBJECT` and `AIPACKET` in the port builds** (`__clang__` only), as
  the PS2 does (`apiobj` at 0x28, `ai` at 0xa8), with cl's flat names for their fields placed on the same fields
  (by `offsetof`); the MSVC build keeps its layout, and the checks of cl's offsets hold on i686. gameai.cpp,
  gameaiscript.cpp and creature.cpp take the members (`CREATURE_APIOBJ`, `CREATURE_AI`) instead of
  `(char *)creature + 0x28` / `+ 0xa8`; `GameAI`'s eight script processors and packets are the types themselves
  there too. *Why:* the two blocks grow on x86_64 (0x80 to 0xa0, 0x1f8 to 0x2a8), and the AI system writes them
  through its own types. *Status:* built (typed1). [64bit.md](64bit.md) 5, step 8d.
- **2026-12-27: the display scene gets a converting loader on every port target,** i686 included (`NUDISPLAYSCENE` and
  its record kinds, step 6c's table), checked there by `BH_DAT_CHECK` against the original's in-place fix-up of a copy,
  as the other scene loaders are; the port never writes the loaded file, and the original's order of steps is kept.
  *Why:* step 8b read the x86_64 boot's stop in `ButtonWall::Init` as a display scene read in place. *Status:* built
  (s64k), on the next decision: no file in bionicle.dat has a display scene (no DISP block in any scene, no object of
  the version that has one), and that stop was a raw offset (s64j). [64bit.md](64bit.md) 5, step 9.
- **2026-12-27: the display scene's converter is written anyway, for mods,** and tested against made-up blocks
  (the data has none to test it on), in place of the in-place case and the 8-byte stop. *Status:* built (s64k):
  port/loaders/scene.c's `bh_disp_convert`, for scenes and objects, with the original's `FixDisplayScene` run on the
  converted records; tools/dispscene.py checks it without game data, against the original's in-place fix-up on
  i686, and the x86_64 conversion against it. [64bit.md](64bit.md) 5, step 9d.
- **2026-12-27: the out-of-bounds reads AddressSanitizer finds in shared code are fixed in the port builds,** each at
  its cause, behind a seam (the MSVC build byte-identical), each documented as an undefined-behaviour fix: a bound
  to what the original effectively uses, or the value the original reads there. *Why:* in another layout the
  bytes past the end are other data (or unmapped), so the port's behaviour would depend on its layout. *Status:*
  built (s64k): the resolution list, the shader types' order, the creature sounds' copy, and Wine's d3dx box filter
  (bhdx9). [linux.md](linux.md) 1.29, [64bit.md](64bit.md) 5, step 9e.
- **2026-12-27: the ASan build's replay drift is traced to its cause and fixed there in the port builds, and
  `NuRndrFlushPrims` checks its vertex-buffer lock in the port builds** (skipping the copy when the lock fails),
  each behind a seam, documented in linux.md. *Why:* a drift that depends on the build could make real play
  differ; the unchecked lock writes through an uninitialised pointer when it fails. *Status:* built (drift1): the
  drift was no read but a square root the ASan build left to glibc's x87 code (`RayCastCapsule`), now the
  instruction in every port build; the lock's result checked (the ASan build's failure there was its address space
  running out below a lock that reports success). [linux.md](linux.md) 1.30, [64bit.md](64bit.md) step 9g.
- **2026-12-27: where `SimpleTerrCast` finds nothing, the port builds set the unset hit normal to up, (0,1,0),**
  at its cause (the cast's local starts as up, behind a seam), rather than leave it listed. *Why:* the AI's landing
  and bounce read it, and an uninitialised local's value depends on the build's stack. *Status:* built (drift2);
  no other cast's miss leaves an unset normal that is read (checked). [linux.md](linux.md) 1.31.
- **2026-12-27: `NuRndrQueueDrawList` checks its vertex-buffer lock in the port builds,** as `NuRndrFlushPrims` does:
  the copy and the unlock only after a lock that succeeded. *Status:* built (drift2). [linux.md](linux.md) 1.31.
- **2026-12-27: the i686 ASan recipe takes the largest quarantine that still runs the three reference replays to
  their ends,** measured with the fake stack on and off, rather than none. *Why:* the quarantine is what finds a
  use after free, and the fake stack a use after return; the 32-bit address space limits them. *Status:* built
  (drift2): `quarantine_size_mb=256:max_uar_stack_size_log=16`, ASan's whole quarantine with its fake stack made 16
  times smaller (710 KB a thread, about 500 MiB less): all three replays identical to their ends, no report. ASan's
  defaults are at the edge (one hub1 run of three stopped; the largest free range falls to a few MiB); with the full
  fake stack 192 MB was the largest quarantine that left room, with it off 256 MB. The smaller fake stack is a third
  choice besides on and off, to be confirmed. [64bit.md](64bit.md) section 7, step 9h.
- **2026-12-27: gdb is in the dev shell** (flake.nix, from the pinned nixpkgs): watchpoints and a heap walk at a
  crash found the x86_64 boot's overflows. *Status:* built (s64i). [64bit.md](64bit.md) 5, step 8.
- **2026-12-27: the pointer-to-int casts are changed as a class.** The 240 lines the compiler pass listed take
  `bh_intptr_t`/`bh_uintptr_t` (`int`/`unsigned int` under cl, so cl's output is unchanged), and the carves of
  `n * 4` bytes for arrays of pointers take the pointer's `sizeof`; checked with the gate file by file. *Status:*
  built (s64i; tools/syntax64.py 419 diagnostics to 39). [64bit.md](64bit.md) 5, step 8a.
- **2026-12-27: the shader compiler's arenas are sized by measurement on x86_64,** their peak plus a stated margin, or
  twice cl's size where the measurement needs it (s64h's doubling was an upper bound). *Status:* built (s64i):
  `arena_a` 0x4400, `arena_b` 0x3400 and the compiler's stack 0x34000, cl's sizes times the measured ratios (1.38,
  1.29, 1.38) rounded up to 1 KB, which keeps the original's headroom; the stack of a compiler that doesn't own its
  source, never built, stays doubled. [64bit.md](64bit.md) 5, step 8c.
- **2026-12-27: the scenes' materials that run past their MS00 block are converted from their own bytes** (61 test
  scenes, 373 materials): the port writes neither the original's fix-ups into the next block nor that block's into
  the materials. *Status:* accepted (as s64h built it). [64bit.md](64bit.md) 5, step 7c.
- **2026-12-27: the port builds cap the cutscenes' step at 0.5 s** (`__clang__` only, cutscn.cpp), where the
  original steps them by the raw frame time: one frame of more than about 2.2 s at Stronghold2's start drops the
  player out of the level. *Cost:* a frame longer than 0.5 s leaves the cutscenes behind their sound by the rest.
  *Status:* built (sh2fix). [linux.md](linux.md) 1.26.
- **2026-12-27: the x86_64 libraries are built from the pinned nixpkgs.** For the 64-bit build attempt,
  `BH_ARCH=x86_64 port/deps/build.sh` builds SDL3, DXVK native's d3d9, FFmpeg's Bink decoder and vkd3d-shader from the
  same sources as the i686 ones into a deps folder of their own (build/deps64; build/deps is never touched), against
  x86_64 Mesa (lavapipe only), the Vulkan loader and the X11 libraries of flake.lock's nixpkgs (60 MiB fetched).
  *Status:* built (s64h). [64bit.md](64bit.md) 5, step 7.
- **2026-12-27: `BH_TRY_X86_64` stays,** opt-in (off by default): it configures the x86_64 build attempt
  (cmake/clang-linux-x86_64.cmake) while the game doesn't run there yet. *Status:* in force. [64bit.md](64bit.md) 5,
  steps 6d and 7.
- **2026-12-27: s64f's objects accepted as built.** The `.hgp` models by a converting loader (port/loaders/ghg.c); the
  old 0xc0-byte material records get the file's own 0x214 bytes, without the original's overlap into the next
  record; NU21 display scenes (none shipped) are fixed up in place, with a line on stderr. *Status:* accepted.
  [64bit.md](64bit.md) 5, step 5.
- **2026-12-27: s64e accepted as built.** The converting loaders run on every port target, i686 included; the port
  never writes the loaded file; `ANI_FixUpAddrs`' rebased branch is kept; port/loaders/ and `BH_DAT_CHECK_LOAD` stay.
  *Status:* accepted. [64bit.md](64bit.md) 5, step 5.
- **2026-12-24: `Creature::TerrCharMem` is the `TerrainCharacter` itself in the port builds** (`__clang__` only);
  the MSVC build keeps the 0x210-byte char array, and the checks of cl's layout hold on i686. *Status:* built
  (s64d). [64bit.md](64bit.md) 3.2.
- **2026-12-24: four pieces of the 64-bit work are accepted as built and not to be redone:** the material's
  shader-description macros (`NUMTL.desc`, `MTL_F`/`MTL_I`) wait for step 5's material loader; the two clang-only
  workarounds for cl 7.1's load reordering (creature.h's check under `__clang__`, download.cpp's `CD_LOADTYPE`);
  the vertex-stride read of a `NUGEOM` waits for the loader step; aicreat.h's partial AI types. *Status:* in
  force. [64bit.md](64bit.md) 3.2.
- **2026-12-24: port objects may change when the code is provably equivalent ("equivalent code + runs").** From
  64-bit step 4 on, a change for the port builds may alter their objects (operand order, a merged pure call,
  register choice, a widened load whose extra bits are unused) when each difference is shown to be the same
  behaviour, listed with why, and the smoke route and the reference replays stay identical. The MSVC output
  stays byte-identical as always. *Status:* in force. [64bit.md](64bit.md) 3.2.
- **2026-12-24: the C versions of the inline asm may differ from the asm in NaN payloads** (the only difference
  `tools/asmeq.py` found on 1.8 million inputs). *Status:* accepted. [64bit.md](64bit.md).
- **2026-12-24: the four out-of-bounds reads give the original's values in the port builds,** each through an
  explicit lookup (a negative music volume, `MenuInfo[-1]`, the shader lexer's negative indices,
  `PCSetQualityLevel` past its tables). The music volume's lookup covers the range the game reaches; beyond it the
  port takes 0, which is also what the original reads there in most cases. Unreferenced exe data such a lookup
  needs comes from the player's exe at build time like the other blobs (`pc_quality_after`), not from the source.
  *Status:* in force. [linux.md](linux.md) 1.22.
- **2026-12-24: the port builds fix the game's own level-change race.** The original can store a stale
  background-job pointer and wait for it for ever at the next level change (a black screen). The port
  builds carry a fix behind a seam (the MSVC build keeps the original's code); tests of the original under
  Wine keep the original's workaround: check `BGProc` before the level change (`tools/portal.py`) and restart
  when it is stuck. The fix's evidence is accepted as it stands: wine2's portal runs, in which the clang-cl
  exe (6 of 6) and the Linux build (7 of 7) entered the level with `BGProc` never stuck, the original lost the
  race in 5 of 6, and a build without the fix went black when the race was forced (2 of 2). *Status:* in
  force. [running.md](running.md) ("Known: a black screen at a level change"), [linux.md](linux.md) 1.20.
- **2026-12-24: the Linux build uses MSVC 7.1's `rand()`.** The C library's generator is the one the original
  shipped with, so random sequences, and the debris that depends on `rand()`'s range, are the original's.
  *Status:* in force. [replay.md](replay.md), [linux.md](linux.md) 1.19.
- **2026-12-24: old distributions without a 32-bit Vulkan 1.3 driver are not supported;** the package's README
  and launcher say so. *Status:* in force. [linux.md](linux.md) 4.5.
- **2026-12-24: the mixer keeps its windowed-sinc resampler,** and the 3D distance law stays Wine's (the game's
  settings give the same result either way). *Status:* in force. [linux.md](linux.md) 1.18.
- **2026-12-23: the Linux platform layer.** Keep the Direct3D 9 renderer and run it on DXVK's native d3d9
  (Vulkan); replace D3DX9 with `bhdx9` (Wine's effect and texture code with vkd3d-shader); SDL3 under small
  shims of exactly the Win32, DirectSound, DirectInput, XInput and Bink calls the game makes; a mixer of our
  own; Bink 1 movies through FFmpeg; the music's `.ogg` decoded at run time; the user folder under XDG; the
  MSVC layout flags (`-malign-double -mms-bitfields`) on the decompiled code only. *Why:* the decompiled files
  keep one copy of their logic and the matching build never changes. *Status:* built.
  [linux.md](linux.md#decisions-for-chris).
- **2026-12-23: a first run on Linux seeds the video settings with shader version "auto"** (shader model 3),
  where the original's first run fell back to shader model 1 only because nothing set it. A user setting, not
  game logic. *Status:* in force. [linux.md](linux.md) 1.17.
- **2026-12-23: the second compiler is clang** (clang-cl for Windows, clang for Linux), built with CMake and
  Ninja; `tools/build.py` stays the MSVC build. *Why:* it accepts MSVC's `__asm` blocks, one compiler serves
  Windows and Linux, and LLVM is shared with the Rust plugin SDK. The clang builds keep cl 7.1's semantics
  where the code relies on them (`-fwrapv`, `-fno-delete-null-pointer-checks`) and use SSE2 floats (an x87
  option for comparisons is a follow-up). *Status:* in force. [clang.md](clang.md).
- **2026-12-23: the original's data blobs are not committed.** The shader bytecode, the built-in font and the
  shader builder's HLSL are extracted at build time from the user's own `orig/Bionicle.exe` (`tools/blobs.py`).
  *Status:* in force. [running.md](running.md) ("The standalone exe").
- **2026-12-23: third-party code.** Code under LGPL-2.1+, MIT, zlib, BSD or public domain may be ported or
  bundled, with its notices kept and its origin recorded in the docs; anything else is asked about first.
  *Status:* in force. [release.md](release.md).

## Plugins and the SDK

- **2026-12-28: the plugin ABI on x86_64** is among the next units ([64bit.md](64bit.md) section 5 item 8): the
  ABI's x86_64 layout table, sdk/check.sh for x86_64-unknown-linux-gnu, the x86_64 build with plugins and the
  editor's reachability. *Status:* built (plug64): the ABI unchanged (i686's plugins load as before); one library
  per architecture, a library built for the other refused with a message that says what to build; the interactive
  editor unreachable in the shipped game, so it waits. [64bit.md](64bit.md) step 16, [plugins.md](plugins.md)
  4.13, [sdk/README.md](../sdk/README.md).
- **2026-12-24: plugin API v1 (ABI 0.2) as built.** `damage_applied` fires for hits the game ignores too; a
  hit's aggressor is a creature handle, 0 if none; a player's settings for a plugin live in
  `plugin-config/<id>.toml` beside `plugins.log`. A test plugin for the API comes with the next stage (v2).
  *Status:* in force. [plugins.md](plugins.md) 4.11.
- **2026-12-23: the plugin design.** Hook points compiled into the game, and compiled out of the matching
  build; a core function table plus subsystem tables found by name and version; a hand-written C header as
  the ABI's source of truth, with Rust bindings generated by bindgen; no hot reload in v1; load order from
  the plugins' manifests; data mods as a file overlay on `bionicle.dat`. *Status:* v0 and v1 built.
  [plugins.md](plugins.md#decisions-for-chris).
- **2026-12-23: the Rust SDK** targets `i686-pc-windows-gnu` (the clang-cl exe) and `i686-unknown-linux-gnu`
  (the Linux build), with mingw-w64 in the dev shell; plugins in C work from the header alone.
  *Status:* built. [sdk/README.md](../sdk/README.md).

## Testing

- **2026-12-28: tools/smoke.py's flaky checkpoints are measured before smoke.py changes,** and the change is
  the maintainer's pick from the measured options; smoke.py stays as it is until then. *Why:* 05-shop-left
  (0.211 against 0.20) and 13-movements (0.055 against 0.05) each failed once on the clang-cl exe; a threshold
  raised without knowing the cause would hide a real difference. *Status:* measured (endings1: both timing, the
  day/night's phase and a key lost in a menu change, not the clang-cl build); changed as below.
  [clang.md](clang.md) ("The smoke route's two flaky checkpoints").
- **2026-12-28: 05-shop-left has its own colour maximum, 0.25** (`COLOUR_MAX_AT` in tools/smoke.py; every other
  scene checkpoint keeps 0.20), and the route pauses before and after its Down in the pause menu before
  13-movements (Escape, 2 s, Down, 1 s, Return, 2 s). *Why:* 05 is shot at the end of the hub's fade into dawn, and a
  game clock slowed by load puts it in the night (0.200-0.221); 0.25 still fails a frame with no 3D (0.43) and day
  against sunset (0.35). 13's one failure was the Actions page, a lost key; the pause menu stops the day/night clock,
  so the 2 s added move no scene shot. *Status:* built.
- **2026-12-28: the Intro, the Outro and the Credits are play-tested on the port builds,** against the MSVC exe under
  Wine, each the game's own way where a test can (the boot, Extras) and with `--level` where it can't (the Outro, which
  the shipped game plays only after Vezon at 100%). *Why:* they were the only levels of the list nothing had tried,
  and the availability table claimed nothing about them. *Status:* done (endings1): no difference from the MSVC exe on
  i686 or x86_64. [running.md](running.md) ("Test aids", the Intro, the Outro and the Credits).
- **2026-12-28: playgame refuses `--level Intro`** (`start` and `run`, Wine and Linux, every exe; any case) before it
  starts anything, with a message that slot 0 is no level and that the intro is the start-up movie (the boot, or the
  title's attract loop). *Why:* bionicle.cfg's `Intro` names no Level.cfg, and the original, the MSVC exe and both
  Linux builds all crash in `LoadLevel` on its NULL level; the name reads as a way to see the intro. *Status:* built
  (endings1). [running.md](running.md) ("Test aids", `--level`).
- **2026-12-28: playgame refuses `--level Hub`** (`start` and `run`, Wine and Linux, every exe) before it starts
  anything, with a message that it is the developers' test area, which crashes the original too, and that the hub
  is `frontend_hub`. *Why:* the name reads as the hub, and every build crashes in it (64bit.md step 14). *Status:*
  built (s64q). [running.md](running.md) ("Test aids", `--level`).
- **2026-12-28: a check that the x86_64 title is drawn and not black,** runnable alone (`tools/title_linux.py`: the
  boot to the title, screenshots, their brightness and the logo against the original's title) and a step of
  `tools/verify_merge.py` where build-linux64 is configured (`title64`: the build, then the check; skipped with a
  line saying so elsewhere). *Why:* the x86_64 title once drew black (64bit.md step 9b) and nothing would have
  noticed it coming back. *Status:* built (s64m). [running.md](running.md) ("The title check").
- **2026-12-27: the Linux test runs share one persistent DXVK and Mesa shader cache** (`run/shader-cache/`),
  in place of an empty one per run; `--cold-cache` gives a run empty ones for the cold case. *Why:* on lavapipe
  a level's first frame on a cold cache takes seconds, which changes what timed cutscenes do. *Status:* built
  (sh2fix). [running.md](running.md) ("Shader caches").
- **2026-12-25: test aids come from the game itself.** Play-testers stalled in the first level (its crab swarms
  kill a Toa in 8-10 s while Hewkii builds for 12-16 s), so the port builds have a switch for the original's own
  debug flags rather than a new code path: an environment variable, `BH_TEST_CHEATS`, off in normal play, read
  once at start, and never active in recordings or replays. Four aids (`invincible` = NoPlayerDeath, `hero` =
  PermGoldMode, `unlock`, `alltoa`), and a fifth since (below); an unknown word is left out with a line in the
  log. No saves are written while an aid is on, unless the list has the word `saves`, for a test of the saves
  themselves (the save at a level's end, then Load Game) in a private save folder. *Why:* the game's own logic and
  HUD then handle the aid, so a test with it still tests the game; and progress made with the aids stays out of
  saves unless a test needs it. *Status:* in force. [running.md](running.md) ("Test aids").
- **2026-12-25: a level is finished by the original's own way.** Nobody had seen a level's end (navigation
  stopped the testers), so the save a completed level writes and Load Game's view of it were never tested. The
  maintainer asked for the original's own way to finish a level as one more aid word, preferring the game's own
  end-of-level code over setting profile bits. The original has no key for it; its debug flag `AutoComplete` ends
  each level 2 s into it through the same path as the level's end trigger (the level-complete screen, the stats,
  the autosave), so the aid `finish` sets that flag, under the same rules as the other aids. The debug menu's
  "Level Completion" sliders and `Nearly Complete`, which set the profile directly, were not used. *Why:* the
  save and the reload then test the game's own completion. *Status:* in force. [running.md](running.md)
  ("Test aids").
- **2026-12-24: the original game is compared in the hub and the menus only.** Comparisons at a level's entry
  use our MSVC exe (`build/Bionicle.exe`, the original's code) instead, since the original loses the
  level-change race most of the time under Wine; a stuck verdict on the original (`BGProc` stuck,
  `tools/portal.py`) is the original's behaviour and is accepted, not a failure. *Status:* in force.
  [AGENTS.md](../AGENTS.md), [running.md](running.md) ("Known: a black screen at a level change").
- **2026-12-24: pads are in recordings.** The maintainer asked for them after the first reference recordings
  (which had none): since recording format version 2 the harness records what the game reads of its XInput pads
  and DirectInput joysticks (the enumeration, the capabilities, each frame's state, the device changes) and a
  replay gives the game those answers without asking the machine, so a session played with a pad replays on
  either port build with no pad attached. Version 1 recordings still replay, with no pads. *Why:* the game is
  played with a pad as much as with the keyboard, and its pad code (binding, the port mapping, hot plug) is
  part of what a replay checks. *Status:* in force. [replay.md](replay.md) ("Pads"),
  [tests/replays/README.md](../tests/replays/README.md).
- **2026-12-24: the reference replays are checked at every merge:** `tools/verify_merge.py` replays each of
  `tests/replays/` on the new Linux build, and each must be `IDENTICAL`. Since replay5 each replay is one
  `playgame run --linux` (`tools/replay.py play --run`), with no Linux lock, so the check doesn't queue behind a
  tester's session. *Status:* in force. [CONTRIBUTING.md](../CONTRIBUTING.md#parallel-work-and-merging).
- **2026-12-24: replays settle the music streams.** While recording or replaying, the sound queue waits for
  its stream thread to finish the commands sent to it (at most 5 s), so a level's intro no longer starts a
  frame early or late with the machine's load. *Why:* the replays split at the first frames of a level on
  that alone (wine2). *Status:* in force. [replay.md](replay.md).
- **2026-12-24: replays settle the sample voices too,** as a safety margin (the maintainer's choice, though
  replay3 found the game's logic never reads them): while recording or replaying, a voice's DirectSound status is
  the one a mixer in step with the fixed step would give, and the loops' hold time runs on the frames' clock.
  *Status:* in force. [replay.md](replay.md) ("Real time and threads").
- **2026-12-24: a recording notes the user folder's Mappings.dat, and a replay only warns** when the
  replaying machine's differs (custom controller bindings change what the recorded keys and pads do); no
  refusal. *Status:* in force. [replay.md](replay.md) ("Pads").
- **2026-12-24: the game's writes of Mappings.dat go to the null device while recording or replaying,** as the
  saves do (and the per-configuration .dat and .txt files, which the game never turns on); its reads stay, with
  replay4's note and warnings. *Why:* a recording that presses Accept on the controls screen wrote the file into
  the user folder (or the Wine prefix), where it changes every later session's bindings. *Status:* in force.
  [replay.md](replay.md) ("Pads").
- **2026-12-25: nuconfig.txt is treated as Mappings.dat is:** while recording or replaying the game's writes of it
  go to the null device (the controls screen's Accept rewrote it), and a recording's header notes its settings
  that change play (the mouse's sensitivity and Invert Y; replay6 added widescreen, which the game's logic reads too; texture
  quality is left out, as hub1 replays identical with it changed), and a replay only warns when the replaying machine's differ; no refusal. Recordings
  without the note replay as before, with one line saying so. *Status:* in force. [replay.md](replay.md)
  ("nuconfig.txt").
- **2026-12-24: a queued `playgame start --wait` lives as long as its command:** killed or interrupted while
  queued for the lock, it starts nothing later. *Why:* plugv2's killed start took the Linux lock later on its own
  and held it 80 minutes at the title. *Status:* in force. [running.md](running.md).
- **2026-12-24: `playgame start --detach` is the queued start that outlives its caller,** for scripts that queue a
  session and return: it goes on in the background and starts the session when its turn comes, and `kill PID`
  cancels it; the default stays the one above. *Status:* in force. [running.md](running.md).
- **2026-12-25: `playgame stop` also cancels your own queued `start --detach`** in that session folder (the same
  owner), never anyone else's, and says what it cancelled. *Status:* in force. [running.md](running.md).
- **2026-12-25: the port's diagnostic lines also go to a file the environment names** (`BH_LOG_FILE=PATH`,
  appended, flushed at each line, and to stderr as before), and playgame's Wine sessions set it to their folder's
  port.log, which `playgame log` shows. *Why:* under Wine the game runs under `explorer /desktop` without standard
  handles, so the clang-cl exe's level-change, replay and test-aid lines reached no log. *Status:* in force.
  [running.md](running.md) ("The port's log file").
- **2026-12-25: smoke references are updated from the main tree only:** `tools/smoke.py --update-ref` refuses
  where build/smoke-ref is a symlink (a workspace's link to the main tree's). *Status:* in force.
  [parallel.md](parallel.md).
- **2026-12-24: `tools/workspace.py merge` commits what its checks read:** it stages every change made in staging
  (and refuses a new file outside `src/`, `tools/`, `docs/` until it is added or removed). *Why:* a ratchet fix
  made in staging's `port/` passed `--continue` and was left out of the commit. *Status:* in force.
  [parallel.md](parallel.md).
- **2026-12-24: the playgame MCP server stays off for now.** Nothing in the repository turns it on; an agent
  that wants it adds it to its own client, e.g. `claude mcp add --env PLAYGAME_OWNER=NAME playgame -- python3
  tools/mcp/playgame_mcp.py` from the dev shell. *Status:* in force.
  [CONTRIBUTING.md](../CONTRIBUTING.md#running-the-game-in-tests).
- **2026-12-24: game runs are software-rendered only.** No test uses or probes a GPU: Mesa's llvmpipe for
  OpenGL (Wine), lavapipe for Vulkan (DXVK), and the reference screenshots are software-rendered too.
  *Why:* reproducible pictures, and test machines whose GPU must not be disturbed (a VM host crashed on a GPU
  fault while Wine probed its virtual GPU). The same holds for every tool that starts Wine, the build and
  reccmp included (`tools/softgpu.py`). *Status:* in force. [running.md](running.md).
- **2026-12-24: reference replay recordings live in the repo,** xz-compressed, in `tests/replays/`.
  *Status:* in force. [tests/replays/README.md](../tests/replays/README.md).
- **2026-12-24: the replay harness is on by default in both port builds** (CMake option `BH_REPLAY`); without
  its environment variables the game runs as before. Gamepads are not recorded yet. *Status:* in force, but for
  the gamepads: superseded by "pads are in recordings" (2026-12-24, above). [replay.md](replay.md).
- **2026-12-23: the headless harness shows the game as on period hardware:** 1024x768, shader model 3.0, high
  textures, the GPU reported as a GeForce 7800 GT, and Microsoft's own `d3dx9_30.dll` from the game's
  redistributable under Wine. *Why:* with the shipped settings neither the original nor ours drew the scene
  as real PC screenshots show it. *Status:* in force. [running.md](running.md) ("Video settings").
- **2026-12-23: the smoke route pins the hub's day/night phase by timing** (the boot anchors on the title
  music) and checks colours, rather than comparing phase-aware, which would hide wrong colours.
  *Status:* in force. [running.md](running.md) ("Scripted smoke route").
- **2026-12-23: no save games in the shared Wine prefix,** and the reference screenshots come from a fresh
  install's state; a test that must save uses a copy of the prefix or a scratch user folder.
  *Status:* in force. [running.md](running.md).
- **2026-12-15: the game runs headless,** on a private Xvfb, never on a desktop session. *Status:* in force.
  [AGENTS.md](../AGENTS.md).
- **2026-11-29: the smoke route's references come from the unhooked original** (`tools/smoke.py --original
  --update-ref`). *Status:* in force. [running.md](running.md).

## The repository

- **2026-12-28: a unit stops when the shared work disk has under 5 GB free** (10 GB earlier the same day), and keeps its
  runs small: one copy of the Wine prefix at a time, deleted once its runs are done, screenshots as JPEG, the exe
  copies removed after use, the free space checked before each run. *Why:* another project's growth took the disk
  under 10 GB and stopped a unit that wrote little. *Status:* in force.
- **2026-12-24: the repository is written for people first.** A README for players and modders, an
  availability table that claims only what was tested, CONTRIBUTING.md with the tenets and the planning,
  AGENTS.md for coding agents, this file, and nothing specific to one machine in any of them. Helpers that
  workers kept rewriting move into `tools/`. *Status:* in force.
- **2026-12-24: the seven screenshots in `docs/images/` stay.** They show the game's art; the licence review
  lists them. *Status:* in force. [release.md](release.md) section 6.
- **2026-12-24: the licence of `sdk/template/` and `sdk/examples/` is left to the licence review.** Plugins
  copy them, so a permissive licence (0BSD or MIT were the options) would let a plugin take any licence; they
  stay GPL-3.0 until then. *Status:* open. [release.md](release.md) section 6.
- **2026-12-23: the licence stays GPL-3.0 for now;** whether the SDK and plugins get an exception or another
  licence is settled before any SDK or plugin is published. *Status:* open. [plugins.md](plugins.md)
  decision 10, [release.md](release.md) section 6.
- **2026-11-29: `main` is pushed as work lands;** never force-pushed, never rewritten; worker branches are not
  pushed. Superseded the first rule (2026-09-30) that commits stay local. *Status:* in force.
- **2026-09-30: GPL-3.0,** so that code can be ported from opensagadev/saga, a GPL-3.0 decompilation of a game
  on the same engine. *Status:* in force (see the open questions below).
- **Standing: ask before** large downloads, deleting anything outside `build/`, licence changes, and
  publishing anything (a release, a package, a post to another project). *Status:* in force.
  [roadmap.md](roadmap.md) ("Working rules").

## Open

- **Publishing a binary release** of the port: the decompiled game under GPL-3.0, the original's bytes compiled
  into the exe, which notices to ship, and how the sources are offered. [release.md](release.md) section 6.
- **The plugin SDK's licence,** and the template's and the examples' (above).
- **When the MSVC gate relaxes** (above): asked when a change needs it.
- **dfequiv's stack and flags model** (units fx3, int1, fx4, cs1 and mg1, 2026-12-29 and 2026-12-30, the entries
  above): decided, CALLEE_SAVED on at five since 2026-12-30. Unit aud5a's findings (ARGVALS, NOCAP's return-address
  cell, OWN_ESP) and unit aud5b's FLAGS_CALL point are closed by unit fx4, and unit cs1's sharpened walk and
  POP_INFERRED are new, all for the independent audit (units aud6a and aud6b). Unit aud6b's holes are closed by unit
  rs1 (decision 156, above), unit aud8b's by unit rs2, unit aud9b's by unit rs3, unit aud11b's by unit rs4 and unit
  aud13b's by unit rs6 (above), for the next audit. Open: FR's cost of one (MenuUpdateCardWarning); DEAD_LEFT's three
  parts are on (decision 161) with decision 163's fix (CD) and decision 164's assumption, and unit rs5's precise rules
  (LF, PK, CL, LV, PM) win some of their cost back, for the next audit; unit rs6's taint domain (TD) is on, its flags
  cells off and its calling convention for the cells on, both for the maintainer's decision. A narrower form is open:
  CD takes a callee given any escaped frame address (one stored or passed before) for one that may hand it back in any
  register it does not preserve; a capture analysis could narrow that. (A failed callee's registers preserved by its
  lenient walk, used everywhere in the walk, changed nothing: unit rs5's experiment LP.) [matching.md](matching.md)
  (rounds 11 and 12).
- **dfequiv's SEH_SCOPE_ABI** (unit fx16, 2027-01-01, decision 183 above): the assumption that the callees of an
  `_except_handler3` frame keep ebx, esi, edi and ebp and pop what their `ret N` says where no walk shows it (one
  counted function, 0x58e9f0), or teaching the stack walks the pinned frame. FPSTAT_FIP's cost of twenty (decision
  180's rule in dfequiv; the list in [matching.md](matching.md), round 12) is paid, as the integrator ruled, and won
  back by decision 185's reading (unit fx17). Since unit fx17 SEH_SCOPE itself is off (the integrator's ruling
  above), so SEH_SCOPE_ABI waits for its rebuild.

