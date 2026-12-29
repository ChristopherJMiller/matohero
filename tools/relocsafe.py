#!/usr/bin/env python3
"""Is a reccmp-effective function the same code? Its moves and register renamings, checked.

  tools/relocsafe.py 0xADDR [0xADDR ...]   verdict, and the dependence behind each rejection
  tools/relocsafe.py --all [--out FILE]    every reccmp-effective function in build/report.json:
                                           the ones the check rejects, and a count
  (-v: every relocation and what it passes; tests: tools/relocsafe_test.py)

reccmp's find_effective_match (reccmp/compare/asm/fixes.py) excuses an instruction that the text
diff shows deleted at one place and inserted, with the same text, at another (relocate_instructions)
when none of the instructions it moves past has one of its general registers as the first operand
of adc/add/lea/mov/neg/sbb/sub/pop/xor (or is a call, for eax). That lets through any reorder of
x87 code (`faddp st(1)` names no register and st(N) is relative, so a moved faddp adds another
pair: NuMtxPreTranslate and six more functions counted with a float sum regrouped, worker v01,
build/scratch/equiv/effective-sweep.txt in the main tree), and loads and stores moved past stores,
calls, branches and pushes. Chris's decision (2026-12-22): tighten the counting rule so this
can't recur. tools/progress.py and offsetmatch's aligned rules (which call find_effective_match on
jump-normalised lines) use check().

The rule. check() proves our code the same as the original's under a pairing of the two
listings' lines (our line j is original line p[j], one to one), in four steps:
  1. The pairing: the diff's equal and replaced lines in place; reccmp's own relocations
     (recomputed by a copy of relocate_instructions that keeps the pairing, asserted to give
     reccmp's set; find_effective_match is rerun on the same lines for reccmp's flag); and the
     lines left over (inserted or deleted lines reccmp excuses positionally, through
     naive_register_replacement) each with the nearest left-over line of the other side whose
     text it is with registers renamed. When that pairing gives no proof and both listings have
     the same length, three more are tried: line j with line j; line j with line j where it is
     such a renaming and the rest by nearness; the diff's equal lines and the rest by nearness.
     The proof does not depend on how a pairing was found: any one that passes 2-4 will do.
  2. Control flow: a branch keeps its line, and paired jumps (and jump-table entries) land on
     paired lines. In a function with an indirect jump that is not a switch's dispatch through a
     listed jump table (a tail call through a pointer, `jmp eax`; round 6's F1) control may reach
     any line: no line may move, and step 4 takes every line as a possible target, with every
     register in place.
  3. Order: on each side, a line whose position differs must stay in its basic block (a jump
     target starts one; a jump, ret or int3 ends one; a jump-table entry is a barrier), and
     every two lines of a block whose order the other side exchanges must be independent:
  - registers: no write of one meets a read or write of the other. General registers by their
    32-bit name (al/ah/ax are eax); EFLAGS as one resource (capstone's, plus a table: capstone
    misses `test`'s write; two writes may pass each other when the flags are wholly rewritten
    before any read on every path after the block, in both orders); xmm registers by name
    and MXCSR (an SSE instruction reads and writes every xmm register it names; MMX code, emms,
    the fences and the string compares are barriers); the x87 register stack, status word and
    control word as three (every x87 instruction but fst/fist/fcom/fucom/ftst/fxam/fnstsw/fnstcw
    changes the stack and so what st(N) names; see the x87 rule below).
  - memory: an instruction stores to its first operand when capstone says so, and also when
    that operand is memory and its mnemonic is not one known to only read it (cmp, test, push,
    call, jmp, bt, mul, div, imul with one operand, the SSE compares; capstone 5.0.7 reports no
    write for setb, rol and others to memory). A load against a store, or two stores, are
    independent only when
      (a) both use the same base, index and scale registers and their byte ranges
          [disp, disp+size) are disjoint (the registers hold the same value at both: a write of
          them between the two would itself be a register dependence of the moved line), or the
          bases differ by a constant (`lea ecx, [esi + 0x150]` before both, with nothing writing
          either register in between and control entering that stretch only through the lea);
      (b) one is a frame slot (base or index esp, or ebp after `push ebp; mov ebp, esp`) and the
          other a static address (no register: the stack never overlaps the image);
      (c) one is a frame slot and the other goes through a pointer register (or is a string
          instruction's), and no instruction that takes the frame's address (`lea r, [esp/ebp
          ...]`, or esp or the frame ebp read as a value: SEH's `mov fs:[0], esp`, `mov ecx,
          esp`) can run before either of them in this call (neither is reachable from one along
          the control flow; unknown flow counts as reachable);
      (d) one is a push's (or a call's return address) store, a fresh slot below esp, and the
          other a pointer or static access;
      (e) one is a load from a read-only section of the image (a float constant): no store
          reaches it.
    Anything else may alias: a conflict.
  - calls: this exe passes arguments in any register (statics MSVC gave custom conventions:
    FindCutLocator's icut in ebx, PadRecordInit's pointer in edi, DisplayListBeforeFrame's ds
    in esi, eduiRenderGradBar's argument in eax), so a call reads and writes every general
    register, EFLAGS, the x87 state and the xmm registers, reads and writes all non-frame memory,
    the frame when (c) does not hold, and ebp-relative frame slots below ebp (they might be
    outgoing arguments). Where a compare's status word in ax reaches a direct call, the
    callee's code is read from the image: it must write eax before any read on every path
    (callee_live_in).
  - x87: where the only conflicts of a block are on the x87 stack or status word, the whole
    basic block is run symbolically in both orders (this side's, and the other side's order in
    this side's lines; X87, x87_block_same). Values are expressions over the block's inputs and
    loads (a load is the same value in both orders, as its register and memory dependences are
    checked; two loads of the same operand text and kind, integer or float, with no write of its
    registers, aliasing store or call between share one value); fadd/fmul sort their two
    operands (IEEE addition and multiplication are commutative, on the x87 also for NaNs and
    signed zeros); nothing is re-associated, fsub/fdiv keep their order. Both orders must store
    the same values, show every call the same stack, end with the same stack, and give every
    fnstsw the same status word as its reader sees it: `test ah, M` without C0 (0x01) does not
    see the order of a compare's operands (equality and unordered are symmetric), and then ax
    must be dead after the test (rewritten before any read; a call that may read eax or a ret
    reads it); TOP (0x38) counts if tested. Read any other way, the whole word must agree: the
    condition codes, the stack depth (TOP) and the x87 lines run before it (the sticky exception
    bits). A regrouped sum or a swapped fsub fails.
  4. Texts (Chris's decision, 2026-12-22, "Consistency check"; refined by his decision of the
     same day, "Refine, then re-audit", round 3 below): each paired line whose text differs is
     either one of the swaps reccmp's patch_cmp_swaps excuses, verified (`cmp a, b` for `cmp b,
     a` with the mirrored jump and EFLAGS dead after it on both sides; a mov before a compare or
     commutative add/and/or/xor/imul with the moved register dead after; fld/fmul or fadd of two
     memory operands exchanged), or the original line with its registers renamed, checked by a
     forward dataflow over the shared control flow (check_texts). The state is a relation over
     register parts (bits 0-7, 8-15 and 16-31 of each general register: al, ah and the upper
     half apart): for each part of the original, the parts of ours that hold the same value (the
     identity at the entry). A line's reads must find their values where the relation says (a
     part read must be related to the part ours reads in its place); its writes move them (a
     copy, mov/movzx/movsx/xchg of registers, relates the destination to whatever the source
     was; any other write relates the two destinations when both lines compute the same
     operation of related operands); and a part ours overwrites must be dead in the original
     (by a backward liveness of the original's lines, by part). At a join the relation is the
     intersection over the incoming paths. At a call or ret the registers in use must hold their
     own values (below). Inserted and deleted lines (reccmp's positional excuses) are moves that
     step 3 checks.
If every step passes under some pairing, the effective flag stands. Otherwise
tools/progress.py counts the function only if tools/dfequiv.py proves it the same code, and else
as partial. Why it is sound: the original's lines in our order compute what the original does,
since a reordering within basic blocks computes the same state when every pair whose relative
order differs is independent (the dependence graph's topological orders are equivalent), and
step 3 checks every such pair, on both sides; and our lines compute what those do, line by line,
since each reads the same values as its partner (step 4) and stores them to the same addresses,
and control leaves each block for the same block. The x87 block check replaces the pairwise test
only for the x87 stack and status, by evaluating both whole orders. The model only
over-approximates dependences. Step 4's relation is an invariant: if it holds before a line
(every related pair of parts holds equal values on every run reaching it), it holds after, as
a copy carries the value and two equal operations of equal operands give equal results; it holds
at the entry (the identity) and at a join (an intersection of facts true on each path). A read
that finds its value reads the same bits as its partner, so the two lines compute the same.

Round 3 (Chris's decision, 2026-12-22, "Refine, then re-audit"): what a ret and a call use,
modelled by convention rather than as every register, and a renaming checked by value.
  1. Ret live-out (ret_need, ret_live_out, CallGraph). At a ret the registers in use must hold
     their own values (the original's value of r in our r): esp, the function's live-out, and
     each callee-saved register (ebx, esi, edi, ebp) unless both sides prove it holds its entry
     value at that ret (frame_walk: restored from its own save slot, or never written). The
     callee-saved rule is a requirement on each side, not a value read: where both sides restore
     a register its value in the body is free (a renamed save, 2.); where either side may not,
     the two values must agree, which is what a caller could see. The live-out, for every
     function whatever its linkage and whether or not its address is taken (corrected after the
     re-audit of 2026-12-22: the original's callers rely on registers a global keeps or returns
     beyond its declaration, `call RigidMass::Initialise | mov eax, ecx | ret` at 0x5a18b0, and
     on a constructor's this in eax, 0x435a16): the registers our PDB's declaration returns in
     (void: none; float and double: none, st(0) is step 3's; an integer or pointer up to 4
     bytes: eax; 8 bytes, or a struct: edx and eax, covering the hidden return pointer), eax for
     a constructor, and what its callers read after it returns, in the original's image and in
     ours: CallGraph.live_out, the least fixpoint over the callers above it, a caller's own ret
     reading that caller's live-out and the callee-saved registers, a tail jump to it (`jmp` or
     `jcc`, rel32 or rel8, from another function) passing on the jumper's live-out, and a site
     in no known function's code, or a caller with no declaration, making every register live.
     Call sites are found at every byte offset of the executable sections (call_sites) and
     kept only where they start an instruction of the function containing them, decoded from
     its entry; a function called only through pointers is covered by its declaration (an
     indirect caller reads what the pointer's type returns), and since round 6 (H) by eax and
     edx whenever its address is taken. A function our PDB does not
     declare: every register. A tail call (a jmp out of the listing to a function) uses the
     callee's live-in (callee_live_in) plus the registers in use at a ret.
  2. Saved registers (frame_walk, FrameInfo.saves and restores). A push of a callee-saved
     register's entry value into a frame slot that nothing reads but the pops that restore it
     (no load of it, no callee's argument range covers it, no escaped frame pointer can reach it)
     is a save, not a use of the value; its pop, loading the saved value back, is a restore. A
     paired push or pop that both sides prove a save or restore is checked as one, without the
     register's value: each push saves its own register's entry value, read by nothing in the
     body, so the renaming need not relate the two registers there; each pop gives its register
     its entry value back, related to ours only where both pop the same register. The
     requirement in 1. (each side holds each callee-saved register's entry value at every ret,
     else the two must agree) then covers what a caller sees.
  3. Calls (call_effects). A direct call reads what the callee may read (its code:
     callee_live_in) and keeps what it preserves (its frame_walk). An indirect call reads ecx and
     edx (thiscall's this, fastcall's arguments), the stack and memory, writes eax, ecx, edx,
     EFLAGS and the x87 state, and keeps ebx, esi, edi and ebp: a function reached through a
     pointer must keep the standard convention, as its caller compiles the call from the
     pointer's type alone. A custom convention (register arguments, registers a function keeps
     or returns beyond its declaration) is possible only where every call is direct; the
     original relies on one for statics and globals alike, which the direct-call rule (the
     callee's own code) and rule 1 (its callers' code) cover. (Step 3's dependence check still
     treats every call as reading and writing every register.)
  4. Values, not names. A commutative operation's two register operands (add, adc, and, or,
     xor, imul, test; a scale-1 base and index of an address, lea included) are matched as an
     unordered pair: `add edi, esi` for `add esi, edi` and `[edx + ecx + 4]` for `[ecx + edx +
     4]` compute the same.
  5. Partial registers: the relation and the liveness are by part, so `movsx ecx, cx`, `movzx
     eax, al` and `mov dl` for `mov al` read and write only their bits; a byte write that would
     clobber a part still live in the original is rejected. A part is matched only to the same
     position (cl to dl, not to dh).
  6. Joins: the relation at a join is the intersection over the incoming paths, so a value must
     be in the same register of ours along every path to be read after it; a value whose
     registers disagree is no longer related, and a later read of it is rejected.
Round 5 (the fourth audit's named changes, 2026-12-23; Chris's standing rule of 2026-12-22: the
check is sound, and whatever stays unproven stops counting):
  A. A callee's must-write set (callee_must_write) is what it writes whole after its last pop of
     the register: a pop, leave, popal or xchg adds nothing and takes its registers out. A save
     push reads nothing (callee_live_in), so a restored register's value after the call is its
     entry value, not a function of what the callee reads; counting the pop as a write killed
     the register at the call (check_texts), related it to itself after the call, dropped it
     from a tail call's use and killed it at a nested call (callee_live_in).
  B. A conditional jump reads EFLAGS (jecxz and loop are counted as reading them; loop, which
     capstone 5 puts in no jump group, is a conditional jump that counts ecx down, jecxz reads
     ecx): the decoding returned for a jump before adding them, so flags_dead_seq walked past
     the jcc that ends a block. flags_dead_after follows every successor.
  C. cmovcc, bsf, bsr and cmpxchg read their register destination (it may keep its value;
     capstone reports it write-only); xlatb reads al and ebx, writes al and loads a byte of
     [ebx, ebx + 256) (capstone decodes no operand for it).
  D. frame_walk: a store that may reach a pushed slot without certainly rewriting its four bytes
     (a part of it, an indexed or escaped-pointer store) marks the slot's pushes used, as the
     pushed value may survive and be read without being seen.
  E. Flags across a call (below): enforced in the function checked.
Round 6 (the final audit's named changes, 2026-12-23; Chris's standing rule, and his decision of
2026-12-23 on address-taken functions):
  F1. Only a switch's dispatch, `jmp dword ptr [reg*4 + TABLE]` with TABLE the first entry of a
      jump table reccmp lists, goes to the tables' labels (Side.dispatches). Any other jump with
      no target (`jmp eax`, `jmp dword ptr [PTR]`, a dispatch through a table not listed) is an
      exit with unknown flow, as in a function with no table: before, every target-less jmp of a
      function with a table went to its labels, so an indirect tail jump checked nothing at its
      exit.
  F2. Lines the walk from line 0 cannot reach (an SEH filter or handler, a catch block, a
      continuation: the runtime enters them) are checked too: check_texts starts a walk at the
      first line of each such stretch and at each label in it, with every register in place,
      merged by intersection where it joins the body. Padding the same on both sides (int3, nop,
      `lea esp, [esp]`, `mov edi, edi`: is_padding) is not run: a runtime entry is a label after
      it. Since such code runs after the body has run, rule (c) takes it, and the body, as
      seeing an escaped frame whenever the body takes its frame's address (Side.runtime).
  G.  CallGraph.body stops at an address that is a call target, or whose value appears as 4 bytes
      anywhere in the image but the body's own jump tables (code_values: data, a pointer, an
      immediate), also on a fall-through: it is another function's entry, which a pointer may
      reach, not code of the function above it. Before, a function neither known nor called
      directly that a known one tail-jumped or fell into was taken as the known one's code, so
      its call sites gave their callees the known one's live-out (the audit's H1: G returns into
      U, which returns to a caller through a pointer that reads eax). Its call sites are now in
      no known function's code: every register is live after them.
  H.  An address-taken function's live-out has eax and edx (declared_live; Chris's decision,
      2026-12-23): its entry appears as a 4-byte value in either image (in data, a table or an
      immediate), so it may be called through a pointer whose type, through a cast, returns a
      value its declaration does not.
  I.  is_constructor splits the name on `::` outside template arguments and the parameter list
      (`std::basic_string<char,std::char_traits<char>,...>::basic_string<...>(char const *)`).
Round 7 (unit chk1, 2026-12-26: three extensions Chris approved after round 84; nothing they add
counts before a second, independent worker has audited them):
  C.  Call sites inside an instruction (CallGraph.body). call_sites finds `E8 rel32` at every byte
      offset, and body stopped at every target of one as at another function's entry, also when
      the site lay inside an instruction of the body itself: `mov dword ptr [ebp - 0x18], 0` is
      C7 45 E8 00 00 00 00, whose last five bytes read as `call $+5`, so NuInitHardware's body
      (0x57c8f0) ended after 20 instructions at 0x57c98b and its real call to NuMtlVariantsInit
      at 0x57d583 was in no known function's code (every register live after NuMtlVariantsInit
      and, through the fixpoint, its callees). Now a target stops the walk only when some site
      reaching it is not strictly inside an instruction or a jump table of the decoding (the
      sites caller() already calls FALSE); as the walk may meet the target before the
      instruction holding the site, it repeats with the inner sites found until none is new
      (they only add code; split grows as before, so it ends). Why it is sound: a real call
      instruction never starts strictly inside another real instruction (compiled code has no
      overlapping instructions), and the decoding follows the function's control flow from its
      entry, which is real code: the assumption caller() already rests on ("a function's code
      lies between its entry and the next known function's, reachable from its entry"). A target
      a real call reaches, from anywhere, still stops the walk; one a pointer may reach still
      splits it (G). The change only moves a real call from no known function's code into the
      function decoded, so a live-out that was every register becomes its callers' reads.
      The audit (unit aud1, 2026-12-27) found the "decoding is real code" half false for jump
      tables, here and since round 6: jump_table reads dwords while each is within 64 KB of the
      jump ("extra entries only add paths", true of a callee's frame walk, not here), so a table's
      span ran past its end into the code after it, whose real `call T` was then taken for table
      bytes: no site to caller() (FALSE, round 6: T's live-out lost that caller's reads), no call
      to C (T absorbed; AUD7_inner_site_table_overread, AUD7_table_overread_drops_site). The
      entries read past the end were followed too, as code of the function: a false path whose
      instructions' interiors are no more evidence than the span, whose sites were taken for the
      function's, and whose dwords G took for the function's own table entries. Neither fix the
      audit offered is sound alone: stopping at the first entry outside [entry, next entry) still
      reads the dword after a table when it happens to be an address in the function's range (U's
      `call T` is E8 10 40 00, 0x4010e8: C7_table_overread_in_range), and counting only
      instructions' interiors still follows the false entries, whose instructions' interiors
      cover real calls just as well (C7_table_false_entry_interior). So CallGraph.body now bounds each
      table by the code before its dispatch (table_bound): backwards over every edge of the
      decoding into the dispatch, each path must bound the index (`cmp IDX, N` and a `ja` not
      taken, a constant, an `and` mask, through copies, a frame slot and a byte index table)
      before f's entry, a call or any other write; the bound is the largest over the paths. A walk
      follows the bounds the walk before it proved, and the body is a walk whose own edges prove
      the same bounds: then, by induction over any run of f, every index its dispatch is reached
      with is below the bound (the backward paths cover every edge the run took, which the walk
      has as long as each earlier dispatch stayed below its bound), so the walk has all of f's code,
      and, by the assumption P (a check lets through no more indices than its table has), the
      spans only table bytes. The second audit (aud1) found two holes, both fixed: the bounds were
      iterated from above (the first walk followed every dword read, and a false entry's code, with
      a looser check jumping to the dispatch, kept its own bound: AUD8_table_false_fixpoint), now a
      least fixpoint from below (a dispatch not yet bounded follows no entry; the walks and the
      bounds only grow; every walk lies within f's code, so every check it sees is one P speaks
      of); and decode() gives a barrier no registers, so the walk back passed `rdtsc` as writing
      nothing (AUD8_table_bound_barrier), now any barrier that is no jump ends it with no bound
      (C7_table_bound_barriers: each kind). A byte index table must lie in a read-only section. A
      table with no proved bound leaves the function with no body
      (every site in its range UNKNOWN, as for a function the walk cannot decode): orig
      0x45a5d0, 0x4841e0 and 0x5b85fe, ours 0x4069b0, 0x419cc0 and 0x5bbc8d (an equality, a copy
      made before the compare, `push 7; pop ecx; cmp eax, ecx`). The assumptions: the decoding's
      own (a function is entered only at its entry, and its code is what its flow reaches), and P,
      which Chris accepted after the second audit (see Assumptions).
  B.  A load hoisted above a branch (hoist_variants). LevelManager::ProcessFaceOn3D's original
      runs `mov esi, [edx + 0xa4]; fld dword ptr [esp + 0x60]; test esi, esi; je 0x4728b4`, the je
      landing past the else arm's own `fld dword ptr [esp + 0x60]` at 0x4728b0; ours tests first,
      and its je goes to that arm's fld while its fall-through loads in the then arm. Step 2 saw a
      branch moved. When the proof fails (and the listings have the same length), each side is
      tried in the form with the load sunk: line h, a load (load_only: memory reads only, of a
      frame slot, a static, a constant or through a pointer, into registers or the x87 stack; no
      store, call, branch or barrier), followed in its basic block by lines h+1 .. b-1 and the
      conditional jump b to T, where line L = T - 1 has h's text and falls through to T; the
      variant is the side's lines with h moved to just after b and b going to L. It is taken only
      when no jump goes to h, every line between is independent of h (dependence: registers,
      EFLAGS, the x87 stack and status word, memory) and neither stores nor calls, b reads nothing
      h writes and writes nothing h reads, and L lies outside h .. b and is no branch, call or
      barrier. The usual proof (steps 1-4, the pairings line by line and renamed in place) then
      runs with the variant in that side's place. Why it is sound: the variant computes what the
      side does, so a proof of the other side against it is one against the side. On the
      fall-through h now runs after h+1 .. b, which it commutes with (the reordering argument of
      step 3). On the jump the variant runs L where the side ran h: the same text, so the same
      address expression, over registers nothing between writes (a write of one is a register
      dependence) and memory nothing between stores to (none stores), with the x87 stack as at h
      (nothing between touches it): the same value loaded and the same state at T. Every other
      path into L or T runs the same lines in both. The load runs once on every path in both, and
      as nothing between stores, a load that faults (a pointer's) faults on the same paths with
      the same memory; only the registers and flags the lines between write differ at the fault,
      which the existing assumption (a fault is undefined behaviour) covers. Refused: a store or a
      call between the load and the branch (also a store provably elsewhere), a line between that
      writes the load's address registers or touches the x87 stack, a load at a jump target, a
      jump whose target's preceding line is another instruction (the arm begins with another load,
      or none), and a store (`fst`, `mov [m], r`) in h's place. No new assumption.
  A.  Callee-saved registers renamed across a direct call (frame_walk). FPSPlayer::
      ResetToCheckpoint(char *, int) (esi and edi) and Action_VisorakAttackShort (ebx and edi)
      hold their locals in other callee-saved registers than the original, and so push them in
      another order. A call then needs the callee not to observe them: check_texts asks that
      every register the callee may read (callee_live_in of each image's callee, its callees'
      reads included) hold the original's value, and a callee's push of a register counts as no
      read only when frame_walk proves it a save (the slot holds the entry value and nothing but
      a restoring pop reads it). "Saves it before any read" alone is not enough: a push of the
      entry value is also how a function passes a register argument on (`push edi; call H` in a
      static that takes edi, as PadRecordInit does), and H then reads it; so the live-in keeps
      coming from the code, through the call graph, never from the convention. Where the walk
      lost the saves, three cases, each within the assumptions below:
        1. A join (_frame_merge). A slot one path holds and the other does not, or holds with
           another value, was dropped with its pushes marked used; a save popped before the
           join with an early-out path that never pushed it (0x4e27b0's shrink-wrapped `push ebx`
           at 0x4e27d3, called by AIMoveInstruction) was no save, so ebx was live-in. The slot is
           now kept with its value unknown (None) and the pushes that may have written it: a
           later read, pop or partial store of it marks them used (as before for a slot read),
           a pop from it gives an unknown value, saved() is false for it (no exemption). Sound:
           the abstract slot covers both paths (on the one that never pushed, no push of the
           set wrote there, so marking them used is only conservative).
        2. A callee that pops its arguments (`ret n`) but whose walk could not bound its reads
           above the return address (params None: an argument's address taken, a string
           instruction through a frame pointer, an aligned frame): the caller's walk took every
           slot above esp as its arguments, so the caller's own saves were used. It now takes
           [esp, esp + n): the assumption's "n from its code: the bytes it pops".
        3. Aligned frames (`push ebp; mov ebp, esp; and esp, -2^k`, FPSPlayer::ResetToMtx): esp
           was lost at the `and`, so no push after it was tracked. The walk now keeps going in a
           second region: esp is A = (esp0 + d) & mask, where d is esp at the `and` (ebp holds
           esp0 + d), at most esp0 + d and at an unknown distance below it. Offsets in it are
           kept from ALIGNED (-2^40), far below every entry offset, so the two regions' slots
           never compare as overlapping. That holds only for the slots at or above esp0 + d in
           the entry region: a slot [A + k, A + k + 4) with k <= -4 ends at or below A <= esp0 +
           d, but the bytes below esp0 + d belong to both regions (A may equal esp0 + d, or lie
           anywhere up to 2^k - 4 below it). The first version also said every entry slot lies
           at or above esp0 + d, which was false: a pop leaves its slot known below esp, so a
           slot popped before the `and` was later read back as its push through the entry
           region after the aligned one had rewritten it, and an aligned slot likewise after
           `mov esp, ebp` (the audit aud1's AUD7_aligned_stale_entry_slot and
           AUD7_aligned_stale_aligned_slot), and `add esp` could put esp between the regions,
           where a push writes [A, A + 4) (A7_aligned_between_push). So _frame_step keeps no
           slot known below esp0 + d in one region while esp is in the other: going into the
           aligned region (the `and`), the entry slots below d are forgotten with their pushes
           marked used (their bytes are the aligned frame's; a read of them through either
           region is not seen); going back (`mov esp, ebp`, `leave`), the aligned slots keep
           their pushes but lose their values (they are below esp; a later read or pop of one
           marks its pushes used, as for an entry slot below esp); esp between the regions (in
           (A, esp0 + d) in either coordinate) is lost, its slots forgotten and their pushes
           marked used. An access, a lea or an add whose place is between the regions (at or
           above A but below esp0 + d in either coordinate: ebp minus more than the and's
           depth, esp plus more than its depth below A) has no known place: an access there may
           touch any slot (and is no exemption: saved slots too), an address there escapes the
           whole frame (escape(None)). A call's argument range that would reach above A is every
           slot above esp. `mov esp, ebp` returns to the entry region (ebp keeps its
           entry-region value), so the epilogue's pops and ret are walked as before.
      With 1-3, AIMoveInstruction's live-in is edx alone and Action_VisorakAttackShort is proved;
      FPSPlayer::ResetToCheckpoint's own saves now hold, but ResetToMtx's callees save esi before
      an indirect call (0x4bd2a0's `call dword ptr [eax + 0xc]`) whose argument size nothing
      gives (no `ret n` known, no `add esp, n` after it), which may read every slot above esp,
      the saved esi included: proving it needs a new assumption (a callee never reads its
      caller's saved-register slots even where its arguments' extent is not known), which this
      round does not make (put to Chris).
Round 8 (unit chk2, 2026-12-28: the three questions round 85's workers raised; what it adds counts
only after a second, independent worker has audited it):
  B.  A push whose value nothing reads (dead_push). GetManifoldEllipseEllipse (0x5a4a60) holds its
      two materials in ecx and esi (orig) and in edx and ecx (ours) and pushes them in the same
      order. reccmp's relocation pairs the pushes by text (orig `push ecx` with our second push), a
      reorder; the line-by-line pairing proves them renamed, and esi's prologue push and its two
      pops a save and restores (so esi's value in the body is free). It stopped at the next push but
      one, 0x5a4bbf `push ecx; fstp dword ptr [esp]`, MSVC's way of making the slot of a float
      argument: the push stores material A in the original and B in ours, which the relation took
      for a use of ecx. A paired push now reads only esp (line_sem's mode "dead", as a save does)
      when on each side it is the one-byte `push r32` and the next instruction, at the next
      address and paired with the other side's next line, is a store in DEAD_PUSH_STORES (mov,
      movd and the x87 stores fst, fstp, fist, fistp, fisttp; no writemask, no `{` in its text)
      whose one memory access, by decode(), writes the four bytes at [esp] (its whole slot), and
      it reads no memory, does not write esp, and is no call, branch or barrier. Why it is sound:
      the push writes esp - 4 and the four bytes at it, and on the path through it the next
      instruction runs next (a push is no branch; another path entering there does not matter) and
      rewrites those four bytes without reading memory (what it writes and reads is decode()'s
      access list; that it writes them whole and on no condition is the mnemonic list, as decode()
      gives a store that writes on a condition the same single access: the audit aud2), so nothing
      reads the value pushed, on either side: each side computes what it would with any value
      pushed there, as `sub esp, 4` would with the bytes left unknown. The relation and the
      liveness take the push so (esp read and written, no other register read). The two sides'
      memory differs in that slot only while the next instruction runs, which reads no memory, and
      agrees after it, as that instruction is checked as usual (the other side's with registers
      renamed: the same value to the same address). An x87 store writes its slot whole only with
      the x87 exceptions masked: with overflow or underflow unmasked, fstp to memory stores nothing
      and the fault comes at the next waiting x87 instruction, which can be after the callee has
      read the slot (ContactPoint2 stores it to the object first), and a double too small for a
      float is a defined C conversion, so no existing assumption covers it; the assumption below
      that the x87 exceptions are masked does (round 5's exact clobber in frame_walk needs it too).
      Refused: a slot the next instruction rewrites in part (`mov word ptr [esp], ax`) or
      elsewhere ([esp + 4]), or reads first (`fld dword ptr [esp]`), or a store that is not the
      next instruction; a store that may write on a condition (an AVX-512 writemask, xsave, which
      writes what EDX:EAX selects, vmaskmov) or another store (movbe), and a read-modify-write; a
      memory or immediate push; pushes in another order (a dead push changes nothing about the
      others); a callee-saved register's save made dead by a store into its slot, whose pop then
      gives the register another value (each side's ret still needs the register's entry value,
      or the two to agree). No new assumption but the masked x87 exceptions, which round 5's exact
      clobber already relied on unstated. Tests: B8_* and AUDB8_* in tools/relocsafe_test.py.
      After the audit aud2 (2026-12-29), also in decode() (on main, not B's; neither image has
      any of these instructions, so no count moves): xsave, xsavec, xsaveopt, xsaves, xrstor and
      xrstors are barriers, as fxsave and fxrstor are (capstone gives them a four-byte extent and
      no read of EDX:EAX, so a load of [esp + 8] could move past xsave: AUDB8_xsave_extent); an
      instruction that names a ymm, zmm or k register is a barrier (AVX code: decode() models the
      xmm registers only, by name, and not the k masks); a masked store (`{k}`, vmaskmov,
      vpmaskmov) also reads its memory operand, which keeps the bytes the mask leaves out; a
      memory operand whose index (a gather's or scatter's VSIB) or base is no general register
      may access anything; and the VEX compares (vcomiss, vucomiss, vcomisd, vucomisd, vptest,
      vtestps, vtestpd) write EFLAGS. Found while making them, and also on main: bt, bts, btr and
      btc on memory with a register bit offset reach any byte (a bit string), not only their
      operand's four; and decode() listed a read-modify-write's write before its read, which
      frame_walk takes in that order, so `add dword ptr [esp], 1` on a saved register's slot
      forgot the slot (an exact clobber) before the read could mark its push used, and the push
      stayed a save whose value the function then returned (R8_rmw_saved_slot, called safe; the
      read now comes first). Tests: U_dead_push_stores, U_decode_avx, U_decode_bitstring,
      U_decode_read_first, R8_rmw_saved_slot, R8_masked_saved_slot. After the second audit (aud2,
      2026-12-29; on main too, nothing counted affected): frame_walk placed decode()'s "any"
      accesses at their operand when the base is esp, so a callee's `bt dword ptr [esp + 4], eax`,
      which with eax = 32 reads the second word of a struct argument, gave it four bytes of
      arguments, and its caller's renamed push was taken for a save (AUDB8F_bitstring_param,
      called safe). Such an access now goes the indexed way (Chris's choice): frame objects only,
      the arguments' size not known (the assumption below names it). In the images it reaches only
      the C runtime's _strcspn and _strpbrk (`bts` and `bt dword ptr [esp], eax` on their bitmap):
      their arguments' size is now unknown, their saves are kept, and the count does not move.
      MXCSR: vldmxcsr is a barrier, as ldmxcsr is (AUDB8F_vldmxcsr_moved), and every SSE
      instruction writes MXCSR's sticky exception flags, which stmxcsr reads, two such writes
      commuting (AUDB8F_stmxcsr_sticky; R8_sse_commute, safe). Through the frame walk, a callee
      with each kind decode() makes anywhere or a barrier (R8_vsib_param, R8_kmask_param,
      R8_xrstor_param, R8_vldmxcsr_param: each called safe on main).
      After the final check (aud2, 2026-12-29; on main too, nothing counted affected): decode()
      knew SSE only by an xmm operand, so a conversion from memory to a general register
      (`cvtss2si eax, dword ptr [esp + 8]`; cvttss2si, cvtsd2si, cvttsd2si, their VEX forms,
      EVEX vcvtss2usi) read no MXCSR and wrote no sticky flags, and stmxcsr moved past it
      (AUDB8G_cvt_stmxcsr, called safe). decode() now knows these by mnemonic (MX_CONVERT:
      capstone 5 puts most of them in no group) and the other SSE and AVX instructions by
      capstone's groups (U_decode_mx_convert); the conversions write no EFLAGS. The only one in
      either image is `cvtsd2si eax, xmm3`, in the C runtime, which names its xmm register: the
      count does not move.
      SSE code is a barrier (Chris's decision, 2026-12-29, after the DLLs were checked): the SSE
      exceptions are not assumed masked (Assumptions), so every instruction decode() knows as
      SSE or AVX (an xmm register, stmxcsr, MX_CONVERT, capstone's SSE and AVX groups) keeps its
      place: the same text on both sides, every register in place, nothing moving past it; the
      mxflags resource and its commute rule in dependence() are gone. R8_sse_commute is now
      rejected, as is R8_sse_past_store (an addss moved past a store: safe before);
      R8_stores_beside_sse (two stores exchanged next to SSE code, neither crossing it) stays
      safe. The count does not move: measured before the decision with every SSE instruction a
      barrier, callees included, and again after it.
  A.  (Not built.) DrawMenu (0x523060) holds the MenuInfo index in edx (orig) and ecx (ours) up to
      `call eax`. Three rules reject it, each on its own: (1) the function ends in `jmp eax`, a tail
      call through the pointer apisave_6c95f4, so round 6's F1 takes every line as a possible
      target with every register in place, and the renamed lines fail first; (2) the indirect
      `call eax` (MenuInfo[i].drawfn) reads ecx and edx (round 3's convention for a call through a
      pointer); (3) DrawMenu's live-out is every register, as three of its call sites (in
      LoadingScreenLoop_NewStatus 0x4841e0, a jump table with no proved bound, and in 0x47faa0 and
      0x484e60, sites their decoding does not reach) are in no known function's code. With all
      three lifted (an experiment) it is proved; with any one left, not. (1)
      can be proved from the code under the existing assumptions (an indirect jump reaches a line
      of its own function only where that line's address is held in the image as a value, which
      code_values shows; none of DrawMenu's is), but it proves none of the rejected functions
      alone, so it is not built; (2) cannot: the union of callee_live_in over the address-taken
      functions (2699 entries in the original) holds every register (ecx in 734: every virtual
      method reads this; edx in 400; the callee-saved ones where a function's own calls through
      pointers or unproved saves make its live-in everything), and which functions the MenuInfo
      table holds is set at run time (MenuInitialise copies a caller's table into it), so what the
      callee reads comes only from the pointer's declared type: a new assumption about the
      compiler and about the original's declaration. Measured with "a call through a pointer
      reads no register" over the 32 rejections: GUIText::Draw 0x4bbd80 (GUIQUERYFN, cdecl) and
      BinkTexturesDrawTiled 0x55d160 (IDirect3DDevice9::SetTexture, a COM method: stdcall, this on
      the stack) would be proved, as their declared types allow; DrawMenu (`void (*drawfn)(MENU *)`)
      needs (1) and (3) as well. Chris's decision (2026-12-29): not built; a call through a
      pointer keeps round 3's convention, and its declared type is not taken as an assumption.
Assumptions: C's object model (no code reaches a frame through a pointer it did not get from that
frame's own address: no dangling pointer into a dead or unallocated stack, rules c and d; a callee
reads and writes only its own stack arguments, [esp, esp + n) at the call, n from its code: the
bytes it pops, or for a caller-cleans call the `add esp, n` right after it, else every slot above
esp; in particular a callee does not read above the arguments pushed for it, where the caller's
saved registers are, which differ between two sides that save renamed registers: its live-in and
must-write sets describe its effect only then); the saved-slot exemption is keyed on the slot's
value: an indexed frame access (through an index register, or an access decode() makes
anywhere: bt, bts, btr or btc on memory with a register bit offset, a VSIB access; Chris's
decision, 2026-12-29, after the second audit of round 8), or a pointer into an escaped frame, is
taken to reach frame objects only, not the return address nor any slot holding a callee-saved
register's entry value (ebx, esi, edi, ebp; frame_walk's saved), as
no C object lives in one (MSVC allocates frame space by sub esp or by pushing eax, ecx or edx),
so such a slot is read only by the pops that restore it and the frame accesses frame_walk sees
(esp, or a register holding a frame address, plus a constant); the stack below esp is dead
(Windows x86 has no red zone: nothing reads below esp, which an exception's dispatch may
overwrite); EFLAGS are dead across a call: compiled code never reads flags set before a call
after it, so a call is taken to write them whole. That is enforced on both sides of the
function checked (flags_read_after_call: a line that may read the flags a call left, with no
whole write between, rejects), and assumed of its callees and tail jumps' targets (none reads
the flags at its entry) and of its callers (none reads the flags it leaves at its ret); a
function returns through its own return address, with esp at its entry value (frame_walk
infers esp after a call whose effect it cannot see, an indirect one, from the rets back; not
assumed of a function that loads esp from a value, as __chkstk does); an ebp frame keeps ebp as
its frame pointer throughout; x87 condition codes are read only through fnstsw after a compare
in the same function (they do not live across a call or ret); every direct call or jump to a
function is a `call`, `jmp` or `jcc` with a rel32 or rel8 displacement, and a function's code
lies between its entry and the next known function's, reachable from its entry (an exception
handler's funclet is not: its call sites count as in no known function), and is the extent
reccmp lists; a function called through a pointer has its address as a 4-byte value somewhere in
the image (compiled code does not compute code addresses: G, H); code the runtime enters (F2)
reads no register before writing it but ebp and esp, which the runtime sets from the frame the
same on both sides, so taking every register in place there is safe; a switch's dispatch reaches
only its table's entries, and (P, Chris's decision, 2026-12-27, after the second audit of round 7)
its bounds check lets through no more indices than its table has: table_bound proves an upper
bound on the indices a run reaches a dispatch with, and CallGraph.body takes that bound for the
table's extent (its span table bytes, no call site; its entries the function's code), so a check
looser than its table would put the code after the table inside the span (AUD8_table_guard_past_end,
which the tests report as showing this assumption). It holds for compiler output: MSVC lowers a
switch to `cmp IDX, max - min; ja default` and a table with one entry per value in that range (or
a byte index table of that size, whose values index the dword table), and the audit aud1 found
every table table_bound bounds in both images (169 orig, 166 ours) ending where the layout says
the table ends, at padding, an instruction or a function entry, its byte index table or the next
table; the one table whose end the layout does not show is ours 0x5c9ce7's, the CRT's _adj_fdiv,
in .data with data after it (`and eax, 0x3f`: 64 entries of 64 read), library code that is not
counted; a fault (a divide error, an access violation) is undefined behaviour in
C, so stores are not ordered against an instruction that may fault (an SEH handler that reads
what a block stored before a fault in it may see another order; the audit's S2, a store moved
past an idiv, passes; one moved past a load through a pointer in a frame that escapes does not);
the x87 exceptions are masked (Chris's decision, 2026-12-29, after the audit of round 8): an x87
instruction never raises a floating-point exception, and a store (fst, fstp, fist, fistp,
fisttp) always writes its operand whole (the indefinite, an infinity or a denormal where an
exception would be), as round 5's exact clobber in frame_walk and round 8's dead_push take it.
It holds for this game: src/ never changes the control word (grep for _controlfp, _control87,
fldcw: only src/plugin/loader.c's fp_restore, which restores the word a plugin call found); in
both images every fldcw, fldenv and frstor is in the statically linked C runtime (pow, the fmod
helpers, _control87 and _controlfp, _ctrlfp): they load the word they saved or that word with
exceptions masked (`or eax, 0x33f`), _controlfp is called once, by the startup's
_setdefaultprecision (`_controlfp(_PC_53, _MCW_PC)`: the precision only), _ctrlfp only by the
math error handlers (the word saved at their entry, or the runtime's constant: 0x1b3f at
0x6393a4 in the original, 0x173f at 0x63d244 in ours, each read once and never written; both
mask every exception, only the rounding field differs), none of the three is address-taken (ours
has the same 33 sites and an fninit, which masks every exception); Windows starts a process with
every exception masked; and PCDISPLAY::CreateOrResetDevice never passes D3DCREATE_FPU_PRESERVE,
so Direct3D 9 sets the control word itself, and it assumes the exceptions masked.
Not assumed: that the SSE exceptions are masked (Chris's decision, 2026-12-29). Neither image
loads MXCSR, and the DirectX 9.0c redistributable's d3d9.dll the game ships loads only masked
values and restores the caller's on return, but the d3d9.dll a later Windows loads, the display
driver and the system DLLs cannot be checked here; so SSE code is a barrier (round 8), and this
check moves no SSE instruction.
"""
import argparse
import json
import re
import sys
from pathlib import Path

sys.setrecursionlimit(max(sys.getrecursionlimit(), 20000))

ROOT = Path(__file__).resolve().parent.parent

GPR = {}
for full, subs in (("eax", ("ax", "al", "ah")), ("ebx", ("bx", "bl", "bh")), ("ecx", ("cx", "cl", "ch")),
                   ("edx", ("dx", "dl", "dh")), ("esi", ("si",)), ("edi", ("di",)), ("ebp", ("bp",)),
                   ("esp", ("sp",))):
    GPR[full] = full
    for s in subs:
        GPR[s] = full

# EFLAGS: capstone's regs_access misses some (`test` writes none in capstone 5.0), so these
# are added by mnemonic. Instructions not in NO_FLAGS and not x87 are taken to write the flags.
FLAG_READERS = re.compile(r"^(j(?!mp)\w+|set\w+|cmov\w+|fcmov\w+|adc|sbb|rcl|rcr|lahf|pushf\w*|cmc|into|salc|"
                          r"(rep\w* )?(movs|stos|lods|cmps|scas|ins|outs)\w*)$")
NO_FLAGS = {"mov", "movzx", "movsx", "lea", "push", "pop", "xchg", "nop", "not", "bswap", "cdq", "cwde", "cbw",
            "cwd", "jmp", "call", "ret", "leave", "lahf", "pushal", "pushfd", "int3"}
NO_FLAGS_RE = re.compile(r"^(j(?!mp)\w+|set\w+|cmov\w+|(rep\w* )?(movs|stos|lods)\w*)$")

# Instructions that write every status flag (CF, PF, AF, ZF, SF, OF) without reading them.
FULL_FLAG_WRITERS = {"add", "sub", "cmp", "test", "and", "or", "xor", "neg"}

# x87 (mnemonics start with "f", or wait/fwait).
X87_STACK_READ_ONLY = {"fst", "fist", "fcom", "fucom", "ftst", "fxam"}
X87_MEM_WRITES = re.compile(r"^(fst|fstp|fist|fistp|fisttp|fbstp|fnstsw|fstsw|fnstcw|fstcw)$")
X87_BARRIERS = {"wait", "fwait", "fnclex", "fclex", "fninit", "finit", "fnsave", "fsave", "frstor", "fnstenv",
                "fstenv", "fldenv", "fxsave", "fxrstor"}
# xsave, xsavec, xsaveopt, xsaves, xrstor, xrstors: like fxsave and fxrstor, barriers (the audit of
# round 8, aud2: capstone gives them a four-byte extent and no read of EDX:EAX, the mask of what
# they write or load)
XSAVE = re.compile(r"^x(save|rstor)\w*$")

STRING_OP = re.compile(r"^(rep\w* )?(movs|stos|lods|cmps|scas)\w*$")

# Instructions whose register destination may keep its value (capstone: write-only): cmovcc
# when the condition fails, bsf and bsr when the source is zero, cmpxchg when the compare fails.
KEEPS_DEST = re.compile(r"^(cmov\w+|bsf|bsr|cmpxchg)$")

# Instructions whose first operand, when it is memory, is only read. Any other non-x87
# instruction with a memory first operand is taken to write it (capstone 5.0.7 reports no write
# for setcc but sete/setne, rol/ror/rcl/rcr, cmpxchg and movups/movlps/movhps to memory).
FIRST_MEM_READ_ONLY = {"cmp", "test", "push", "call", "jmp", "bt", "mul", "div", "idiv", "imul", "lea", "bound",
                       "prefetch", "prefetchw", "prefetchnta", "prefetcht0", "prefetcht1", "prefetcht2",
                       "comiss", "ucomiss", "comisd", "ucomisd", "ptest"}
FIRST_MEM_READ_ONLY_RE = re.compile(r"^((rep\w* )?(cmps|scas)\w*|nop\w*)$")

# SSE/SSE2 (xmm registers): resources by name; no EFLAGS but the compares'. MMX shares the x87
# registers and these have implicit operands or ordering effects: barriers.
SSE_REG = re.compile(r"^xmm[0-7]$")
MMX_REG = re.compile(r"^mm[0-7]$")
SSE_FLAG_WRITERS = {"comiss", "ucomiss", "comisd", "ucomisd", "ptest"}
SSE_BARRIERS = {"emms", "femms", "maskmovq", "maskmovdqu", "sfence", "lfence", "mfence", "clflush",
                "pcmpestri", "pcmpestrm", "pcmpistri", "pcmpistrm", "ldmxcsr", "vldmxcsr", "fxrstor", "vmaskmovdqu"}
# AVX's registers, which decode() does not model (ymm and zmm hold the xmm registers; the k
# registers are AVX-512's masks): an instruction that names one is a barrier, as MMX code is; and
# the VEX forms of the SSE compares write EFLAGS (the audit of round 8)
AVX_REG = re.compile(r"^([yz]mm\d+|k[0-7])$")
SSE_FLAG_WRITERS |= {"vcomiss", "vucomiss", "vcomisd", "vucomisd", "vptest", "vtestps", "vtestpd"}
# A store that writes only the elements a mask selects (an AVX-512 writemask `{k}`, vmaskmov,
# vpmaskmov) leaves the others as they were: it also reads its memory operand (the audit of round 8)
MASKED_STORE = re.compile(r"^vp?maskmov\w*$")  # unreached while SSE and AVX code are barriers
# SSE and AVX by mnemonic where no xmm register is named: the scalar conversions to a general
# register (cvtss2si, cvttsd2si, vcvtss2usi...), which capstone 5 puts in no group or in SSE1
MX_CONVERT = re.compile(r"^v?cvtt?s[sdh]2u?si$")
SSE_GROUP_NAMES = ("X86_GRP_SSE1", "X86_GRP_SSE2", "X86_GRP_SSE3", "X86_GRP_SSSE3", "X86_GRP_SSE41",
                   "X86_GRP_SSE42", "X86_GRP_SSE4A", "X86_GRP_AVX", "X86_GRP_AVX2", "X86_GRP_AVX512",
                   "X86_GRP_FMA", "X86_GRP_FMA4", "X86_GRP_F16C")

# A call: the callee may take arguments in any register (this exe has statics that take them in
# ebx, esi, edi and eax: docs/matching.md) and is not trusted to preserve any.
CALL_REGS = ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp")

BARRIER_MNEMONICS = {"ret", "retf", "iret", "iretd", "int3", "int", "into", "hlt", "ud2", "leave", "enter",
                     "cpuid", "rdtsc", "lock", "pushal", "popal", "pushad", "popad", "popf", "popfd"}


class Acc:
    """One memory access. kind: 'frame' (esp, or the frame ebp), 'static' (no register),
    'const' (static, in a read-only section of the image), 'ptr' (through a register), 'str'
    (a string instruction through esi/edi), 'fresh' (a push's slot below esp), 'callee' (all a
    callee can reach), 'tib' (fs:/gs:), 'any' (another segment override: anywhere)."""
    __slots__ = ("kind", "write", "base", "index", "scale", "lo", "hi")

    def __init__(self, kind, write, base=None, index=None, scale=1, lo=0, hi=0):
        self.kind, self.write, self.base, self.index, self.scale, self.lo, self.hi = \
            kind, write, base, index, scale, lo, hi

    def __repr__(self):
        where = ""
        if self.kind in ("frame", "static", "const", "ptr"):
            parts = [p for p in (self.base, f"{self.index}*{self.scale}" if self.index else None) if p]
            where = f"[{' + '.join(parts + [hex(self.lo)])}:{self.hi - self.lo}]"
        return f"{'store' if self.write else 'load'} {self.kind}{where}"


class Insn:
    __slots__ = ("addr", "text", "mnemonic", "r", "w", "mem", "call", "barrier", "why_barrier", "targets", "flow",
                 "reg_ops", "pr", "pw", "dispatch")

    def __init__(self, addr, text):
        self.addr, self.text = addr, text
        self.mnemonic = text.split(" ", 1)[0] if text else ""
        self.r, self.w, self.mem = set(), set(), []
        self.pr, self.pw = set(), set()
        self.call = False
        self.barrier = False
        self.why_barrier = ""
        self.targets = []
        self.flow = None  # 'jmp', 'jcc', 'ret' (no successor), 'data' (a table entry), 'unknown'
        self.reg_ops = []  # per general-register operand, in order: (read, written)
        self.dispatch = None  # `jmp dword ptr [reg*4 + TABLE]` (a switch's dispatch): TABLE


_md = []


def disassembler():
    if not _md:
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        _md.append(md)
    return _md[0]


def decode(addr, text, read):
    """Insn for one listing line: its registers, memory accesses and kind. read(addr, n) -> bytes."""
    import capstone
    from capstone import x86
    ins = Insn(addr, text)
    if addr is None:
        ins.barrier, ins.why_barrier, ins.flow = True, "a table entry", "data"
        return ins
    md = disassembler()
    try:
        cs = next(md.disasm(read(addr, 16), addr))
    except StopIteration:
        cs = None
    if cs is None or cs.address != addr:
        ins.barrier, ins.why_barrier, ins.flow = True, "not decodable", "unknown"
        return ins
    m = cs.mnemonic
    ins.mnemonic = m
    groups = set(cs.groups)
    # capstone 5 puts loop, loope and loopne in no jump group: they are conditional jumps here
    jump = x86.X86_GRP_JUMP in groups or m.startswith("loop")
    for t in (x86.X86_GRP_JUMP, x86.X86_GRP_CALL):
        if (t in groups or (jump and t == x86.X86_GRP_JUMP)) and len(cs.operands) == 1 \
                and cs.operands[0].type == x86.X86_OP_IMM:
            ins.targets.append(cs.operands[0].imm & 0xFFFFFFFF)
    if jump:
        ins.flow = "jmp" if m == "jmp" else "jcc"
    elif x86.X86_GRP_RET in groups or x86.X86_GRP_IRET in groups or m in ("int3", "hlt", "ud2"):
        ins.flow = "ret"
    if jump:
        # A conditional jump reads the flags it tests (round 5, the fourth audit's B: the decoding
        # returned here before adding them, so flags_dead_seq walked past the jcc that ends a
        # block); jecxz and loop are counted as reading them too. jecxz reads ecx, loop counts it
        # down.
        if m != "jmp":
            ins.r.add("flags")
        if m in ("jecxz", "jcxz") or m.startswith("loop"):
            ins.r.add("ecx")
        if m.startswith("loop"):
            ins.w.add("ecx")
        ins.pr, ins.pw = part_access(cs, ins)
        if m == "jmp" and len(cs.operands) == 1 and cs.operands[0].type == x86.X86_OP_MEM:
            mo = cs.operands[0].mem
            if mo.base == 0 and mo.index != 0 and mo.scale == 4 and mo.segment == 0 and cs.operands[0].size == 4:
                ins.dispatch = mo.disp & 0xFFFFFFFF  # round 6, the final audit's F1
    if jump or x86.X86_GRP_RET in groups or x86.X86_GRP_INT in groups \
            or x86.X86_GRP_IRET in groups or m in BARRIER_MNEMONICS \
            or m in X87_BARRIERS or XSAVE.match(m) or (cs.prefix and cs.prefix[0] == 0xF0):
        ins.barrier, ins.why_barrier = True, f"a branch ({m})" if jump else m
        return ins
    rr, ww = cs.regs_access()
    op_regs = [cs.reg_name(op.reg) for op in cs.operands if op.type == x86.X86_OP_REG]
    all_regs = set(op_regs) | {cs.reg_name(r) for r in list(rr) + list(ww)}
    if m in SSE_BARRIERS or any(MMX_REG.match(n) for n in all_regs):
        ins.barrier, ins.why_barrier = True, f"MMX or ordering SSE code ({m})"
        return ins
    if any(AVX_REG.match(n) for n in all_regs):
        ins.barrier, ins.why_barrier = True, f"AVX code ({m})"
        return ins
    # SSE and AVX code is a barrier (Chris's decision, 2026-12-29): the SSE exceptions are not
    # assumed masked, and with one unmasked an SSE instruction may trap, and two of them, or one
    # and a store, in another order leave another state at the trap or other sticky flags in
    # MXCSR. SSE code is known by an xmm register among its operands, stmxcsr, a scalar conversion
    # to a general register (`cvtss2si eax, dword ptr [esp + 8]`, which names none; MX_CONVERT, as
    # capstone 5 puts most of them in no group: the final check of round 8, aud2) or capstone's
    # SSE and AVX groups (movnti, crc32, prefetchnta...). As every barrier: the same text on both
    # sides, every register in place, and nothing moves past it.
    sse_groups = {getattr(x86, g) for g in SSE_GROUP_NAMES if hasattr(x86, g)}
    if any(SSE_REG.match(n) for n in all_regs) or m in ("stmxcsr", "vstmxcsr") or MX_CONVERT.match(m) \
            or groups & sse_groups:
        ins.barrier, ins.why_barrier = True, f"SSE code ({m})"
        return ins
    x87 = m.startswith("f")
    for reg in rr:
        n = cs.reg_name(reg)
        if n in GPR:
            ins.r.add(GPR[n])
        elif n == "eflags":
            ins.r.add("flags")
    for reg in ww:
        n = cs.reg_name(reg)
        if n in GPR:
            ins.w.add(GPR[n])
        elif n == "eflags":
            ins.w.add("flags")
    for k, op in enumerate(cs.operands):
        if op.type == x86.X86_OP_REG:
            n = cs.reg_name(op.reg)
            if n in GPR:
                # capstone leaves some operand accesses 0 (`test`): count both. A destination
                # that may keep its value (cmovcc, bsf, bsr, cmpxchg: capstone's write-only) is
                # read (round 5, the fourth audit's C).
                rd = bool(op.access & capstone.CS_AC_READ or not op.access or (k == 0 and KEEPS_DEST.match(m)))
                wr = bool(op.access & capstone.CS_AC_WRITE
                          or (not op.access and k == 0 and m not in ("test", "cmp", "push")))
                if rd:
                    ins.r.add(GPR[n])
                if wr:
                    ins.w.add(GPR[n])
                ins.reg_ops.append((rd, wr))
    # flags
    if FLAG_READERS.match(m):
        ins.r.add("flags")
    if not x87 and m not in NO_FLAGS and not NO_FLAGS_RE.match(m):
        ins.w.add("flags")
    if m in ("fcomi", "fcomip", "fucomi", "fucomip"):
        ins.w.add("flags")
    if m.startswith("cmpxchg"):
        # capstone misses the implicit accumulator: eax (and edx, ecx:ebx for cmpxchg8b)
        ins.r.add("eax")
        ins.w.add("eax")
        if m == "cmpxchg8b":
            ins.r.update(("edx", "ecx", "ebx"))
            ins.w.add("edx")
    if x87:
        if m in ("fnstsw", "fstsw"):
            ins.r.add("fsw")
        elif m in ("fnstcw", "fstcw"):
            ins.r.add("fcw")
        elif m == "fldcw":
            ins.w.add("fcw")
        elif m == "fnop":
            pass
        elif m in X87_STACK_READ_ONLY:
            ins.r.update(("fpst", "fcw"))
            ins.w.add("fsw")
        else:
            ins.r.update(("fpst", "fcw"))
            ins.w.update(("fpst", "fsw"))
    # memory operands
    for n_op, op in enumerate(cs.operands):
        if op.type != x86.X86_OP_MEM or m == "lea" or m.startswith("nop"):
            continue
        if x87:
            write = bool(X87_MEM_WRITES.match(m))
            read = not write
        else:
            write = bool(op.access & capstone.CS_AC_WRITE) or \
                (n_op == 0 and m not in FIRST_MEM_READ_ONLY and not FIRST_MEM_READ_ONLY_RE.match(m))
            read = bool(op.access & capstone.CS_AC_READ) or not op.access
            if write and ("{k" in cs.op_str or MASKED_STORE.match(m)):
                read = True  # a masked store keeps the bytes its mask leaves out
        mm = op.mem
        seg = cs.reg_name(mm.segment) if mm.segment else None
        base = GPR.get(cs.reg_name(mm.base)) if mm.base else None
        index = GPR.get(cs.reg_name(mm.index)) if mm.index else None
        lo = mm.disp & 0xFFFFFFFF if not base and not index else mm.disp
        hi = lo + (op.size or 16)
        if STRING_OP.match(m):
            kind = "str"  # through esi/edi, over a length in ecx
        elif seg in ("fs", "gs"):
            kind = "tib"  # the thread information block (SEH chain)
        elif seg not in (None, "ds", "ss"):
            kind = "any"
        elif base is None and index is None:
            kind = "static"
        else:
            kind = "ptr"  # 'frame' is decided per side (Side), which knows the frame pointer
        if (mm.index and index is None) or (mm.base and base is None):
            kind = "any"  # a VSIB index (a gather's or scatter's vector of offsets): anywhere
        if m in ("bt", "bts", "btr", "btc") and n_op == 0 and len(cs.operands) == 2 \
                and cs.operands[1].type == x86.X86_OP_REG:
            kind = "any"  # a bit string: the register's bit offset reaches any byte (the audit of round 8)
        # the read before the write (a read-modify-write reads the old bytes first): frame_walk
        # takes the accesses in this order, and a write first would forget the slot's pushes
        # before the read could mark them used (the audit of round 8: `add dword ptr [esp], 1`
        # on a saved register's slot left the push a save)
        for w in ((False,) if read else ()) + ((True,) if write else ()):
            ins.mem.append(Acc(kind, w, base, index, mm.scale, lo, hi))
    if m in ("xlatb", "xlat"):
        # al = [ebx + al]: capstone decodes no register and no memory operand (the fourth
        # audit's C): it reads al and ebx, writes al, and loads a byte of [ebx, ebx + 256)
        ins.r.update(("eax", "ebx"))
        ins.w.add("eax")
        ins.mem.append(Acc("ptr", False, "ebx", None, 1, 0, 256))
    if m.startswith("push"):
        ins.mem.append(Acc("fresh", True))
        ins.r.add("esp")
        ins.w.add("esp")
    elif m.startswith("pop"):
        ins.mem.append(Acc("ptr", False, "esp", None, 1, 0, 4))
        ins.r.add("esp")
        ins.w.add("esp")
    if x86.X86_GRP_CALL in groups:
        ins.call = True
        ins.mem += [Acc("fresh", True), Acc("callee", False), Acc("callee", True)]
        ins.r.update(CALL_REGS + ("esp", "fpst", "fcw", "fsw"))
        ins.w.update(CALL_REGS + ("esp", "flags", "fpst", "fsw"))
        ins.w.update(f"xmm{n}" for n in range(8))
        ins.r.update(f"xmm{n}" for n in range(8))
    # The register parts (family, part: 0 bits 0-7, 1 bits 8-15, 2 bits 16-31) read and written,
    # for the renaming check (check_texts). A family the decoding writes that capstone names no
    # part of (cmpxchg's eax) is written whole.
    ins.pr, ins.pw = part_access(cs, ins)
    for fam in ins.w & GPRSET:
        if not any(f == fam for f, _ in ins.pw):
            ins.pw |= {(fam, q) for q in (0, 1, 2)}
    return ins


class Side:
    """One side's listing (reccmp's lines: (address or None, text)), decoded, with its labels,
    frame pointer and whether its frame's address is taken."""

    def __init__(self, lines, read, readonly=None, retarget=None):
        # retarget: {jump line: the line it goes to instead of its decoded target} (round 7's B,
        # hoist_variants: one side's lines with a load sunk below a branch)
        retarget = retarget or {}
        self.text = [t for _, t in lines]
        self.addrs = [a for a, _ in lines]
        self.read = read
        # reccmp lists the jump and data tables after the code (a marker line without an
        # address, then the entries, with their addresses): from the first, every line is data.
        tables = next((k for k, (a, t) in enumerate(lines)
                       if not a or re.match(r"^start \+ (0x[0-9a-f]+|\d+)$", t)), len(lines))
        self.insns = [decode(a if k < tables else None, t, read) for k, (a, t) in enumerate(lines)]
        index = {a: k for k, a in enumerate(self.addrs) if a is not None}
        start = next((a for a in self.addrs if a is not None), 0)
        self.labels = set()
        self.table_labels = set()
        self.jumps_to = {}  # label line -> the lines that jump or call there
        self.target_idx = [None] * len(self.insns)  # the line a jump, call or table entry targets
        for k, ins in enumerate(self.insns):
            for t in ins.targets if k not in retarget else ():
                if t in index:
                    self.labels.add(index[t])
                    self.jumps_to.setdefault(index[t], []).append(k)
                    self.target_idx[k] = index[t]
        for k, t in retarget.items():
            self.labels.add(t)
            self.jumps_to.setdefault(t, []).append(k)
            self.target_idx[k] = t
        for k, t in enumerate(self.text):
            mm = re.match(r"^start \+ (0x[0-9a-f]+|\d+)$", t)
            if mm and start + int(mm.group(1), 0) in index:
                self.labels.add(index[start + int(mm.group(1), 0)])
                self.table_labels.add(index[start + int(mm.group(1), 0)])
                self.target_idx[k] = index[start + int(mm.group(1), 0)]
        # An indirect jump's targets are known only for a switch's dispatch, `jmp dword ptr
        # [reg*4 + TABLE]` with TABLE a listed jump table (its first entry's address): it goes to
        # the listed tables' labels. Any other (`jmp eax`, `jmp dword ptr [PTR]`, a dispatch
        # through a table not listed) is an exit with unknown flow, also in a function that has
        # a table (round 6, the final audit's F1: every target-less jmp went to the table labels).
        table_addrs = {a for a, t in lines if a and re.match(r"^start \+ (0x[0-9a-f]+|\d+)$", t)}
        self.dispatches = {k for k, ins in enumerate(self.insns)
                           if ins.flow == "jmp" and not ins.targets and self.table_labels
                           and ins.dispatch is not None and ins.dispatch in table_addrs}
        self.unknown_labels = [k for k, ins in enumerate(self.insns)
                               if ins.flow == "jmp" and not ins.targets and k not in self.dispatches]
        # `push ebp; mov ebp, esp` at the start: ebp is the frame pointer.
        ms = [ins.text for ins in self.insns[:2]]
        self.ebp_frame = ms == ["push ebp", "mov ebp, esp"]
        frame_regs = {"esp", "ebp"} if self.ebp_frame else {"esp"}
        for ins in self.insns:
            for acc in ins.mem:
                if acc.kind == "ptr" and (acc.base in frame_regs or acc.index in frame_regs):
                    acc.kind = "frame"  # also [eax + ebp - 8]: an element of a frame array
                elif acc.kind == "static" and readonly and readonly(acc.lo, acc.hi):
                    acc.kind = "const"
        self.escapes = self._frame_escapes(frame_regs)
        self.escaped = bool(self.escapes)
        self.reach = self._reach(self.escapes, index)
        # Lines control cannot reach from the entry (round 6, the final audit's F2), alignment
        # padding and the tables aside: the runtime enters them (an SEH filter or handler, a catch
        # block, a continuation), after the body has run. A pointer into the frame may exist
        # there, and in the body after them, whenever the body takes the frame's address.
        self.runtime = self.runtime_entered()
        if self.runtime and self.escapes:
            self.reach = None

    def runtime_entered(self):
        """The lines not reachable from line 0 along the known flow (an exit, a jump out of the
        listing or an unknown flow ends a path), but table entries and padding (is_padding)."""
        seen, work = {0}, [0]
        while work:
            for t in successors(self, work.pop()) or ():
                if t not in seen:
                    seen.add(t)
                    work.append(t)
        return [k for k, ins in enumerate(self.insns)
                if k not in seen and ins.flow != "data" and not is_padding(ins)]

    def escaped_at(self, k):
        """Can a pointer into this frame exist when line k runs? Only after an instruction that
        takes the frame's address: k reachable from one of them (or the flow is not known)."""
        return self.reach is None or k in self.reach

    def _reach(self, starts, index):
        """Lines reachable from (after) the lines starts, along the control flow; None if some
        reachable line's successors are not known (an indirect jump without a table, a jump out
        of the function, an undecodable line)."""
        tables = sorted(self.table_labels)
        seen, work = set(), list(starts)
        while work:
            k = work.pop()
            ins = self.insns[k]
            if ins.flow == "unknown":
                return None
            if ins.flow in ("ret", "data"):
                succ = []
            elif ins.flow in ("jmp", "jcc"):
                if ins.targets:
                    if self.target_idx[k] is None:
                        return None
                    succ = [self.target_idx[k]]
                elif k in self.dispatches:
                    succ = tables
                else:
                    return None
                if ins.flow == "jcc":
                    succ = succ + [k + 1]
            else:
                succ = [k + 1]
            for n in succ:
                if n >= len(self.insns):
                    return None
                if n not in seen:
                    seen.add(n)
                    work.append(n)
        return seen

    def flags_dead_after(self, pos):
        """True when, on every path from after line pos, EFLAGS are wholly written (or a call or
        ret comes) before anything reads them. Follows every successor (round 5, the fourth
        audit's B; a conditional jump reads the flags, so a path through one ends there); any
        other barrier, a jump out of the listing and an unknown flow count as reads. A call
        writes them: flags_read_after_call checks that no line reads them after one."""
        def reads(ins):
            return "flags" in ins.r or ins.flow in ("unknown", "data") or (ins.barrier and ins.flow is None) \
                or (ins.flow == "ret" and not (ins.mnemonic or "").startswith("ret"))

        def kills(ins):
            return ins.call or ins.mnemonic in FULL_FLAG_WRITERS
        return self.dead_after(pos, reads, kills)

    def dead_after(self, pos, reads, kills):
        """True when on every path from after line pos a line that kills(ins) comes before one
        that reads(ins). Follows the control flow; False where it is not known."""
        seen, work = set(), [pos + 1]
        while work:
            k = work.pop()
            if k in seen:
                continue
            seen.add(k)
            if k >= len(self.insns):
                return False
            ins = self.insns[k]
            if reads(ins):
                return False
            if kills(ins):
                continue
            if ins.flow == "ret":
                continue
            if ins.flow in ("data", "unknown"):
                return False
            if ins.flow in ("jmp", "jcc"):
                if not ins.targets or self.target_idx[k] is None:
                    return False
                work.append(self.target_idx[k])
                if ins.flow == "jcc":
                    work.append(k + 1)
                continue
            work.append(k + 1)
        return True

    def derived(self, reg, lo, hi):
        """reg as (source register, offset) where one definition `lea reg, [src + c]` or
        `mov reg, src` before line lo holds for all of lines lo..hi: nothing in between writes
        reg or src, and control enters that stretch only through the definition (every jump
        target in it is jumped to from inside it, none from a jump table). Else None."""
        for d in range(lo - 1, -1, -1):
            if reg in self.insns[d].w:
                break
        else:
            return None
        t = self.text[d]
        m = re.match(rf"^lea {reg}, \[(e[a-d]x|e[sd]i|ebp|esp)(?: ([+-]) (0x[0-9a-f]+|\d+))?\]$", t)
        if m:
            src, off = m.group(1), int(m.group(3), 0) * (-1 if m.group(2) == "-" else 1) if m.group(3) else 0
        else:
            m = re.match(rf"^mov {reg}, (e[a-d]x|e[sd]i|ebp|esp)$", t)
            if not m:
                return None
            src, off = m.group(1), 0
        if src == reg or src == "esp":
            return None
        for k in range(d + 1, hi + 1):
            ins = self.insns[k]
            # Line hi reads its address before it writes anything.
            if k < hi and (reg in ins.w or src in ins.w) or ins.flow in ("data", "unknown"):
                return None
            if k in self.table_labels or any(not d <= j <= hi for j in self.jumps_to.get(k, ())):
                return None
        return src, off

    def dead_before(self, t, reg):
        """Is register reg (a 32-bit name) dead before line t: on every path from t written whole
        before any read? A ret reads every register (its caller may read any: a return value,
        a callee-saved register, or one a custom convention returns); a call reads all."""
        def reads(ins):
            if ins.flow == "ret":
                return True
            if ins.flow in ("unknown", "data"):
                return True
            return reg in ins.r and not zero_idiom(ins, reg)

        def kills(ins):
            return full_write(ins, reg)
        return self.dead_after(t - 1, reads, kills)

    def block(self, k):
        """The basic block holding line k: (first, last) line indices. A block starts at a jump
        target or after a branch, and ends before the next jump target or at a branch."""
        lo = k
        while lo > 0 and lo not in self.labels and not self.insns[lo - 1].flow:
            lo -= 1
        hi = k
        while hi + 1 < len(self.insns) and not self.insns[hi].flow and hi + 1 not in self.labels:
            hi += 1
        return lo, hi

    def _frame_escapes(self, frame_regs):
        """The lines that take the frame's address: a lea off esp/ebp into another register, or
        esp (or the frame ebp) read as a value anywhere but the prologue's `mov ebp, esp` and
        arithmetic on esp itself."""
        out = []
        for k, ins in enumerate(self.insns):
            if ins.addr is None or ins.why_barrier == "not decodable":
                continue
            t = ins.text
            if self.ebp_frame and k <= 1:
                continue  # push ebp; mov ebp, esp
            if t in ("mov esp, ebp", "pop ebp"):
                continue
            m = ins.mnemonic
            if m == "lea":
                dest = t.split(" ", 1)[1].split(",")[0].strip()
                src = t.split(",", 1)[1] if "," in t else ""
                if dest != "esp" and any(re.search(rf"\b{r}\b", src) for r in frame_regs):
                    out.append(k)
                continue
            ops = t.split(" ", 1)[1] if " " in t else ""
            # register operands outside a memory reference
            bare = re.sub(r"\[[^\]]*\]", "", ops)
            names = [p.strip() for p in bare.split(",")]
            for n, p in enumerate(names):
                for r in frame_regs:
                    if re.search(rf"\b{r}\b", p):
                        if n == 0 and m in ("add", "sub", "and") and r == "esp":
                            continue  # esp arithmetic
                        if m == "push" and r == "ebp" and not self.ebp_frame:
                            continue  # ebp as a general register, saved
                        if k not in out:
                            out.append(k)
        return out


PADDING = re.compile(r"^(int3|nop\b.*|lea (\w+), \[\2\]|mov (\w+), \3|xchg (\w+), \4)$")


def is_padding(ins):
    """An instruction that changes nothing (int3, nop, `lea esp, [esp]`, `mov edi, edi`): what MSVC
    pads with to align a label."""
    return ins.addr is not None and ins.why_barrier != "not decodable" and bool(PADDING.match(ins.text))


def may_alias(x, y, side, escaped):
    """Can accesses x and y (of one side) touch the same byte? escaped: a pointer into the
    frame may exist when they run (Side.escaped_at)."""
    kinds = {x.kind, y.kind}
    if "const" in kinds:
        return False  # read-only memory: no store reaches it
    if "any" in kinds:
        return kinds != {"any", "fresh"}
    if "fresh" in kinds:
        other = y if x.kind == "fresh" else x
        return other.kind not in ("static", "ptr", "str", "callee", "tib")
    if "tib" in kinds:
        return not kinds & {"frame"}
    if "callee" in kinds:
        other = y if x.kind == "callee" else x
        if other.kind == "frame":
            # A callee reaches the frame through a taken address, or as its stack arguments:
            # esp-relative (a register dependence on esp already), or an ebp slot below ebp.
            return escaped or (other.base == "ebp" and other.lo < 0)
        return True
    if x.base == y.base and x.index == y.index and (x.index is None or x.scale == y.scale) \
            and x.kind == y.kind and x.kind in ("frame", "static", "ptr"):
        return x.lo < y.hi and y.lo < x.hi
    if kinds == {"frame", "static"}:
        return False
    if kinds in ({"frame", "ptr"}, {"frame", "str"}):
        return escaped
    return True


def dependence(side, ka, kb, flags_dead=False, ignore_x87=False):
    """Why lines ka and kb of one side may not pass each other, or None. flags_dead: EFLAGS are
    overwritten before any read after the stretch, so two writes of them may change order.
    ignore_x87: leave out conflicts on the x87 register stack and status word (the caller then
    proves the block's x87 code the same in both orders, x87_block_same)."""
    a, b = side.insns[ka], side.insns[kb]
    escaped = side.escaped_at(ka) or side.escaped_at(kb)
    if a.barrier:
        return a.why_barrier
    if b.barrier:
        return b.why_barrier
    regs = (a.w & (b.r | b.w)) | (a.r & b.w)
    if flags_dead and "flags" in regs and "flags" not in a.r and "flags" not in b.r:
        regs.discard("flags")
    if ignore_x87:
        regs -= {"fpst", "fsw"}
    if regs:
        return "register " + "/".join(sorted(regs))
    for x in a.mem:
        for y in b.mem:
            if (x.write or y.write) and may_alias(x, y, side, escaped) \
                    and not disjoint_derived(side, x, y, min(ka, kb), max(ka, kb)):
                return f"memory: {x!r} against {y!r}"
    return None


def disjoint_derived(side, x, y, lo, hi):
    """Pointer accesses x and y (of lines lo and hi) whose bases differ but one is the other plus
    a constant (`lea ecx, [esi + 0x150]` before both, Side.derived): disjoint byte ranges."""
    if x.kind != "ptr" or y.kind != "ptr" or x.index or y.index or not x.base or not y.base or x.base == y.base:
        return False
    for p, q in ((x, y), (y, x)):
        dv = side.derived(p.base, lo, hi)
        if dv and dv[0] == q.base:
            return not (p.lo + dv[1] < q.hi and q.lo < p.hi + dv[1])
    dx, dy = side.derived(x.base, lo, hi), side.derived(y.base, lo, hi)
    if dx and dy and dx[0] == dy[0]:
        return not (x.lo + dx[1] < y.hi + dy[1] and y.lo + dy[1] < x.hi + dx[1])
    return False


X87_UNARY = {"fchs", "fabs", "fsqrt", "frndint", "fsin", "fcos", "f2xm1"}
X87_CONSTS = {"fldz", "fld1", "fldpi", "fldl2e", "fldl2t", "fldlg2", "fldln2"}
X87_ARITH = re.compile(r"^fi?(add|sub|subr|mul|div|divr)p?$")
X87_COMPARE = re.compile(r"^(fcom|fcomp|fcompp|fucom|fucomp|fucompp|ficom|ficomp|ftst|fxam)$")


class X87:
    """The x87 state of one order of a block, symbolically: stack entries are expressions over
    the block's inputs (("in", epoch, n): the n-th entry below the stack at the block's start
    or after a call) and its loads (("ld", line): what that instruction reads, the same value in
    both orders because the memory and register dependences are checked as usual). fadd/fmul
    sort their two operands (IEEE addition and multiplication are commutative, on the x87 also
    for NaN operands and signed zeros); nothing is re-associated."""

    def __init__(self, load_key=None):
        self.load_key = load_key or {}
        self.stack, self.n_in, self.epoch = [], 0, None
        self.cc, self.c1 = ("cc", None), ("c1", None)
        self.stores = []   # (line, value)
        self.seen = {}     # line -> what a call or fnstsw there observes
        self.done = set()  # the x87 lines and calls run so far (the sticky exception bits)

    def st(self, i):
        while len(self.stack) <= i:
            self.stack.append(("in", self.epoch, self.n_in))
            self.n_in += 1
        return self.stack[i]

    def put(self, i, v):
        self.st(i)
        self.stack[i] = v

    def pop(self):
        self.st(0)
        return self.stack.pop(0)

    def state(self, n_in):
        return tuple(self.stack + [("in", self.epoch, n) for n in range(self.n_in, n_in)])

    def step(self, side, k, rest):
        """Apply line k (rest: the lines after it in this order). False when not modelled."""
        ins, t = side.insns[k], side.text[k]
        m = ins.mnemonic
        if ins.call or (m or "").startswith("f"):
            self.done.add(k)
        if ins.call:
            self.seen[k] = ("call", self.state(self.n_in), self.n_in, self.epoch)
            self.stack, self.n_in, self.epoch = [], 0, k
            self.cc, self.c1 = ("cc", k), ("c1", k)
            return True
        if not m.startswith("f"):
            return not ins.barrier or ins.flow in ("jmp", "jcc", "ret")
        ops = t.split(" ", 1)[1] if " " in t else ""
        mem = "[" in ops
        regs = [int(x) for x in re.findall(r"st\((\d)\)", ops)]
        if m in ("fnstsw", "fstsw"):
            # the condition codes, TOP (the stack depth) and the exception bits (what has run)
            raw = (self.cc, self.c1, (self.epoch, len(self.stack) - self.n_in), frozenset(self.done - {k}))
            # Its reader: the first later line of this order that uses eax, if `test ah, M`.
            mask = nxt = None
            if ops == "ax":
                for n in rest:
                    if "eax" in side.insns[n].r | side.insns[n].w:
                        mm = re.match(r"^test ah, (0x[0-9a-f]+|\d+)$", side.text[n])
                        if mm:
                            mask, nxt = int(mm.group(1), 0), n
                        break
            self.seen[k] = ("sw", mask, self.consumed(raw, mask), raw, nxt)
            return True
        if m == "fnop":
            return True
        self.c1 = ("c1", k)
        ld = ("ld", self.load_key.get(k, k))
        if m == "fld":
            self.stack.insert(0, ld if mem else self.st(regs[0]))
        elif m == "fild":
            self.stack.insert(0, ld)
        elif m in X87_CONSTS:
            self.stack.insert(0, (m,))
        elif m in ("fst", "fstp", "fist", "fistp", "fisttp"):
            if mem:
                self.stores.append((k, self.st(0)))
            elif m in ("fst", "fstp") and regs:
                self.put(regs[0], self.st(0))
            else:
                return False
            if m.endswith("p"):
                self.pop()
        elif X87_ARITH.match(m):
            pop = m.endswith("p")
            op = X87_ARITH.match(m).group(1)
            if mem:
                dest, other = 0, ld
            elif len(regs) == 2 and regs[1] == 0:
                dest, other = regs[0], self.st(0)
            elif len(regs) == 1:
                dest, other = (regs[0], self.st(0)) if pop else (0, self.st(regs[0]))
            elif not regs and pop:
                dest, other = 1, self.st(0)
            else:
                return False
            a = self.st(dest)
            if op in ("add", "mul"):
                v = (op,) + tuple(sorted((a, other), key=repr))
            elif op in ("sub", "div"):
                v = (op, a, other)
            else:
                v = (op[:-1], other, a)
            self.put(dest, v)
            if pop:
                self.pop()
        elif X87_COMPARE.match(m):
            if m in ("ftst", "fxam"):
                self.cc = (m, self.st(0))
                return True
            if m in ("fcompp", "fucompp"):
                other, pops = self.st(1), 2
            else:
                other = ld if mem else self.st(regs[0] if regs else 1)
                pops = 1 if m.endswith("p") else 0
            self.cc, self.c1 = ("cmp", m.rstrip("p").replace("fi", "f"), self.st(0), other), 0
            for _ in range(pops):
                self.pop()
        elif m in X87_UNARY:
            self.put(0, (m, self.st(0)))
        elif m == "fscale":
            self.put(0, (m, self.st(0), self.st(1)))
        elif m == "fxch":
            i = regs[0] if regs else 1
            a, b = self.st(0), self.st(i)
            self.put(0, b)
            self.put(i, a)
        else:
            return False
        return True

    @staticmethod
    def consumed(raw, mask):
        """What `fnstsw ax; test ah, mask` reads of the status word: C0 (0x01) orders a compare's
        operands, C3 (0x40) and C2 (0x04) do not (equal, unordered); C1 (0x02) and TOP (0x38)
        only if tested; the exception bits (in al) not. Any other reader: all of it."""
        (cc, c1, top, _) = raw
        if mask is None:
            return raw
        if cc[0] == "cmp" and not mask & 0x01:
            cc = ("cmp", cc[1]) + tuple(sorted(cc[2:], key=repr))
        return (cc if mask & 0x45 else None, c1 if mask & 0x02 else None, top if mask & 0x38 else None)


def x87_block_same(side, lo, hi, order_key):
    """Lines lo..hi of one side, in its order and sorted by order_key (the other side's order):
    do both orders store the same values, show every call and fnstsw the same x87 state, and end
    with the same stack? Returns None, or why not."""
    a_order = list(range(lo, hi + 1))
    b_order = sorted(a_order, key=order_key)
    load_key = same_loads(side, a_order)
    runs = []
    for order in (a_order, b_order):
        x = X87(load_key)
        for n, k in enumerate(order):
            if not x.step(side, k, order[n + 1:]):
                return f"x87: `{side.text[k]}` is not modelled"
        runs.append(x)
    A, B = runs
    if sorted(A.stores, key=repr) != sorted(B.stores, key=repr):
        return "x87: the two orders store different values"
    if A.seen.keys() != B.seen.keys():
        return "x87: a call or fnstsw is seen in one order only"
    for k in A.seen:
        sa, sb = A.seen[k], B.seen[k]
        if sa[0] == "call":
            n = max(sa[2], sb[2])
            if sa[3] != sb[3] or A_state(sa, n) != A_state(sb, n):
                return f"x87: the x87 stack differs at the call {side.addrs[k]:#x}"
            continue
        if sa[1] != sb[1] or sa[2] != sb[2]:
            return (f"x87: the status word fnstsw reads at {side.addrs[k]:#x} differs (a compare's operands "
                    f"exchanged, the stack depth, or the x87 lines run before it)")
        if sa[3] != sb[3] and not side.dead_after(sa[4] if sa[4] is not None else k,
                                                     lambda ins: EAX_READS(ins, side), EAX_KILLS):
            return f"x87: the status word in ax after {side.addrs[k]:#x} differs and ax is read later"
    n = max(A.n_in, B.n_in)
    if A.epoch != B.epoch or A.state(n) != B.state(n):
        return "x87: the x87 stack differs at the end of the block"
    if (A.cc, A.c1) != (B.cc, B.c1) and not side.dead_after(hi, FSW_READS, FSW_KILLS):
        return "x87: the status word differs at the end of the block and is read later"
    return None


def same_loads(side, order):
    """{line: key} for the x87 loads of order (this side's own order): two loads with the same
    operand text get the same key when nothing between them can change what they read (no write
    of a register the operand uses, no store that may alias it, no call). reccmp pairs a moved
    line with any deleted line of the same text, so the other order may use one copy where this
    one uses the other. Every load reads the same value in both orders (the register and memory
    dependences of the exchanged lines are checked), so equal keys mean equal values in both."""
    key, current = {}, {}  # operand text -> (representative line, its memory accesses, registers)
    for k in order:
        ins = side.insns[k]
        if ins.call or ins.barrier and ins.flow not in ("jmp", "jcc", "ret"):
            current.clear()
        else:
            stores = [a for a in ins.mem if a.write]
            for tag, (rep_k, accs, regs) in list(current.items()):
                if regs & ins.w or any(may_alias(x, y, side, side.escaped_at(k) or side.escaped_at(rep_k))
                                       for x in stores for y in accs):
                    del current[tag]
        ops = side.text[k].split(" ", 1)[1] if " " in side.text[k] else ""
        if ins.mnemonic.startswith("f") and "[" in ops and not X87_MEM_WRITES.match(ins.mnemonic) \
                and ins.mnemonic not in ("fldcw", "fnstcw", "fstcw", "fnstsw", "fstsw"):
            loads = [a for a in ins.mem if not a.write]
            regs = set(re.findall(r"\b(e[a-ds][xip]|e[sd]i|ebp|esp)\b", ops.split("[", 1)[1]))
            # An integer load (fild, fiadd, ficom...) reads the same bytes as a float load of the
            # same operand text but means another value: keyed apart.
            tag = ("int" if ins.mnemonic.startswith("fi") else "float", ops)
            if tag in current:
                key[k] = current[tag][0]
            else:
                current[tag] = (k, loads, regs)
                key[k] = k
    return key


def A_state(seen, n):
    """The stack a call sees (from X87.seen), padded to n inputs."""
    _, stack, n_in, epoch = seen
    return tuple(stack) + tuple(("in", epoch, j) for j in range(n_in, n))


def EAX_READS(ins, side=None):
    if ins.call:
        # A callee may take an argument in eax (eduiRenderGradBar does). Not a direct call whose
        # callee, read from the image, writes eax before any read on every path (callee_live_in).
        # The call's own operand may use eax (`call dword ptr [eax + 8]`).
        if "eax" in ins.text.split(" ", 1)[-1]:
            return True
        return not (side is not None and ins.targets and "eax" not in callee_live_in(side.read, ins.targets[0]))
    return ins.flow == "ret" or ("eax" in ins.r and ins.text not in ("xor eax, eax", "sub eax, eax"))


def EAX_KILLS(ins):
    if ins.call:
        return True  # eax is the callee's to clobber
    if ins.text == "fnstsw ax":
        return True  # the status word only ever differs in ax, which this rewrites whole
    dest = ins.text.split(" ", 1)[1].split(",")[0].strip() if " " in ins.text else ""
    return dest == "eax" and ("eax" in ins.w) and (ins.mnemonic in ("mov", "movzx", "movsx", "lea", "pop")
                                                    or ins.text in ("xor eax, eax", "sub eax, eax"))


def FSW_READS(ins):
    return ins.mnemonic in ("fnstsw", "fstsw", "fnstenv", "fstenv", "fnsave", "fsave", "fwait", "wait")


def FSW_KILLS(ins):
    # A compare writes C0-C3 (C1 = 0); the condition codes don't live across a call or ret
    # (they are read only through fnstsw after a compare in the same function).
    return bool(X87_COMPARE.match(ins.mnemonic)) or ins.call or ins.flow == "ret"


def reccmp_relocations(codes, orig_asm, recomp_asm):
    """reccmp's relocate_instructions, keeping the pairing: [(i, orig_dest, j)]: original line i,
    inserted before original line orig_dest, is our line j. The same loop over the same set."""
    from reccmp.compare.asm import fixes as fx
    deletes = {i for code, i1, i2, _, __ in codes for i in range(i1, i2) if code == "delete"}
    inserts = [(i1, j) for code, i1, __, j1, j2 in codes for j in range(j1, j2) if code == "insert"]
    out = []
    for orig_dest, j in inserts:
        line = recomp_asm[j]
        if not fx._is_relocatable(line):
            continue
        regs = set(fx.find_regs_used(line))
        for i in deletes:
            if orig_asm[i] == line:
                lo, hi = min(i, orig_dest), max(i, orig_dest)
                if not any(fx.instruction_alters_regs(orig_asm[k], regs) for k in range(lo, hi)):
                    out.append((i, orig_dest, j))
                    deletes.remove(i)
                    break
    return out


class Verdict:
    def __init__(self):
        self.relocs = []     # (i, d, j, jdel)
        self.rejects = []    # strings: the hunk and the dependence
        self.passes = []     # per relocation: (orig lines passed, our lines passed)
        self.effective = None  # reccmp's flag recomputed from the inputs
        self.problems = []   # inconsistencies with reccmp (treated as a rejection)
        self.sides = None    # (orig Side, our Side) when decoded
        self.x87_proved = []  # (side, first, last address) of blocks x87_block_same proved
        self.ret_live = None  # the registers a caller may read after a ret (None: every one)
        self.hoisted = []  # round 7's B: the loads a proof sank below a branch (hoist_variants)

    @property
    def safe(self):
        return self.effective is True and not self.rejects and not self.problems


def check(codes, orig_lines, recomp_lines, read_orig, read_ours, readonly_orig=None, readonly_ours=None,
          ret_live=None):
    """Verdict on one function. codes: reccmp's diff opcodes; *_lines: [(address or None, text)]
    as reccmp compared them; read_*(addr, n): the image bytes; readonly_*(lo, hi): the range
    lies in a read-only section of that image; ret_live: the registers its callers may read
    after it returns (ret_live_out; None: every register)."""
    from reccmp.compare.asm import fixes as fx
    v = Verdict()
    v.ret_live = None if ret_live is None else frozenset(ret_live)
    o_txt = [t for _, t in orig_lines]
    r_txt = [t for _, t in recomp_lines]
    v.effective = bool(fx.find_effective_match(codes, o_txt, r_txt))
    if not v.effective:
        return v
    relocs = reccmp_relocations(codes, o_txt, r_txt)
    dels = {}
    for code, i1, i2, j1, _ in codes:
        if code == "delete":
            for i in range(i1, i2):
                dels[i] = j1
    if {j for _, _, j in relocs} != fx.relocate_instructions(codes, o_txt, r_txt):
        v.problems.append("the copy of relocate_instructions disagrees with reccmp's")
        return v
    O, R = Side(orig_lines, read_orig, readonly_orig), Side(recomp_lines, read_ours, readonly_ours)
    v.sides = (O, R)
    for i, d, j in relocs:
        jdel = dels[i]
        v.relocs.append((i, d, j, jdel))
        v.passes.append((list(range(i + 1, d) if i < d else range(d, i)),
                         list(range(j + 1, jdel) if j < jdel else range(jdel, j))))
    if relocs:
        for side, name in ((O, "orig"), (R, "ours")):
            if side.unknown_labels:
                v.rejects.append(unknown_jump(side, name))
    for side, name in ((O, "orig"), (R, "ours")):
        hit = flags_read_after_call(side)
        if hit:
            k, t = hit
            v.rejects.append(f"{name} {where(side, t)} `{side.text[t]}` may read EFLAGS left by the call at "
                             f"{where(side, k)} `{side.text[k]}` (the check takes a call as writing them)")
    if v.rejects:
        return v
    # 1. One pairing of the two listings (ours line j is orig line p[j]): the diff's equal and
    #    replaced lines in place, reccmp's relocations, and the lines left over (inserted or
    #    deleted, which reccmp excuses positionally) paired as moves of a renamed line. If that
    #    pairing gives no proof, line j with line j (reccmp's positional view): either proof will do.
    p, why = pair_lines(codes, relocs, o_txt, r_txt)
    first = [why] if why else prove(v, O, R, p)
    if first and len(o_txt) == len(r_txt):
        # Other pairings: line j with line j; line j with line j where it is a renaming and the
        # rest each with the nearest original line it is a renaming of; the diff's equal lines
        # and the rest by nearness (reccmp's relocations pair equal texts that, with registers
        # renamed, may hold other values).
        n = len(r_txt)
        pos = {j: j for j in range(n)}
        fit = {j: j for j in range(n) if reg_pairs(canon(o_txt[j]), canon(r_txt[j])) is not None}
        eq = {j1 + t: i1 + t for code, i1, i2, j1, j2 in codes if code == "equal" for t in range(j2 - j1)}
        for name, base in (("line by line", pos), ("renamed in place, the rest by nearness", fit),
                           ("the diff's equal lines, the rest by nearness", eq)):
            q = pos if base is pos else complete_by_nearness(base, o_txt, r_txt)
            if q is None:
                continue
            second = prove(v, O, R, q)
            if not second:
                v.x87_proved = []
                first = []
                break
            first = first + [f"{name}: {second[0]}"]
    if first and len(o_txt) == len(r_txt):
        # Round 7, B: a load one side hoists above a branch whose successors both begin with it on
        # the other side. That side with the load sunk below the branch computes what it does
        # (hoist_variants); the proof is then the usual one, with that side in its place.
        for S, lines, read, ro in ((O, orig_lines, read_orig, readonly_orig), (R, recomp_lines, read_ours, readonly_ours)):
            for what, S2 in hoist_variants(S, lines, read, ro):
                O2, R2 = (S2, R) if S is O else (O, S2)
                n = len(r_txt)
                fit = {j: j for j in range(n) if reg_pairs(canon(O2.text[j]), canon(R2.text[j])) is not None}
                why = None
                for q in ({j: j for j in range(n)}, complete_by_nearness(fit, O2.text, R2.text)):
                    if q is None:
                        continue
                    why = prove(v, O2, R2, q)
                    if not why:
                        break
                if not why:
                    v.hoisted.append(f"{'orig' if S is O else 'ours'} {what}")
                    return v
                first = first + [f"{'orig' if S is O else 'ours'} {what}: {why[0]}"]
    v.rejects += first
    return v


def unknown_jump(side, name):
    return (f"{name}: an indirect jump ({side.text[side.unknown_labels[0]]}) and no jump table listed for it: "
            f"its targets, and so the blocks, are not known")


def prove(v, O, R, p):
    """The rejections of the proof under pairing p (ours line j is orig line p[j])."""
    keep, v.rejects = v.rejects, []
    try:
        # A function with an indirect jump and no jump table: control may enter any line, so no
        # line may move (check_texts takes every line as a possible target).
        if any(p[j] != j for j in p):
            for side, name in ((O, "orig"), (R, "ours")):
                if side.unknown_labels:
                    v.rejects.append(unknown_jump(side, name))
                    return v.rejects
        # 2. The jumps of the two sides must land on paired lines.
        why = cfg_corresponds(O, R, p)
        if why:
            v.rejects.append(why)
            return v.rejects
        # 3. Every pair of lines whose order differs between the sides must be independent, on
        #    both sides (orig's lines in our order compute what orig does, and ours in orig's).
        check_moves(v, O, R, p)
        if v.rejects:
            return v.rejects
        # 4. Every paired line whose text differs: a compare or commutative swap reccmp's
        #    patterns excuse, verified, or registers consistently renamed (check_texts).
        check_texts(v, O, R, p)
        return v.rejects
    finally:
        v.rejects = keep


def load_only(ins):
    """Does ins only read memory into registers (a load: `fld dword ptr [esp + 0x60]`, `mov eax,
    dword ptr [ecx + 4]`), with no store, call, branch or other effect?"""
    return not ins.call and not ins.barrier and ins.flow is None and bool(ins.mem) \
        and all(not a.write and a.kind in ("frame", "static", "const", "ptr") for a in ins.mem)


def hoist_variants(side, lines, read, readonly):
    """Round 7, B: [(what, Side)], this side with a hoisted load sunk below the branch it precedes.
    The shape (LevelManager::ProcessFaceOn3D, 0x47285d): line h a load (load_only), then lines
    h+1 .. b-1 and a conditional jump b in one basic block, b going to T, where line L = T - 1 is
    the same instruction text as h and falls through to T (an else arm's own copy of the load,
    which the jump skips because h has run). The variant runs h+1 .. b, then h on the fall-through
    and, with b going to L instead, L on the jump: the other side's form, whose two successors
    begin with the load. It computes what the side does when
      - no jump goes to h, and h .. b-1 has no label (one entry, at h; block() gives the rest);
      - every line between (h+1 .. b-1) is independent of h (dependence: registers, EFLAGS, the
        x87 stack and status word, memory) and stores nothing and calls nothing, and b reads
        nothing h writes and writes nothing h reads;
      - L lies outside h .. b and is no branch, call or barrier.
    Then on the fall-through h runs once, after lines it commutes with (the usual reordering
    argument); on the jump L runs once, in the state h ran in with those lines run before it: the
    registers its address uses and memory are as at h (nothing between writes them), the x87 stack
    as at h (nothing between touches it), so it loads the same value and leaves the same state at
    T. A path reaching L or T another way runs the same lines as before. The load runs once on
    every path, as before, and nothing between stores, so a faulting load (a pointer's) faults on
    the same paths with the same memory, only the registers and flags of the lines between
    differing (a fault is undefined behaviour, the existing assumption)."""
    out, n = [], len(side.insns)
    for b in range(n):
        bi, t = side.insns[b], side.target_idx[b]
        if bi.flow != "jcc" or t is None or b + 1 >= n or side.insns[b + 1].flow == "data":
            continue
        lo, _ = side.block(b)
        L = t - 1
        if L < 0 or lo <= L <= b:
            continue
        li = side.insns[L]
        if li.flow is not None or li.barrier or li.call:
            continue
        for h in range(lo, b):
            hi = side.insns[h]
            if side.text[h] != side.text[L] or h in side.labels or not load_only(hi):
                continue
            if hi.w & (bi.r | bi.w) or hi.r & bi.w:
                continue
            if any(dependence(side, h, k) or side.insns[k].call or any(a.write for a in side.insns[k].mem)
                   for k in range(h + 1, b)):
                continue
            moved = list(lines[:h]) + list(lines[h + 1:b + 1]) + [lines[h]] + list(lines[b + 1:])
            out.append((f"{where(side, h)} `{side.text[h]}` sunk below {where(side, b)} `{side.text[b]}`, which "
                        f"then goes to its copy at {where(side, L)}", Side(moved, read, readonly, {b - 1: L})))
    return out


def where(side, k):
    a = side.addrs[k]
    return f"{a:#x}" if a is not None else f"line {k}"


REG_TOKEN = re.compile(r"\b(e[abcd]x|[abcd]x|[abcd][lh]|e[sd]i|[sd]i|ebp|bp|esp|sp)\b")
REG_PART = {}
for _fam, _parts in (("eax", ("eax", "ax", "al", "ah")), ("ebx", ("ebx", "bx", "bl", "bh")),
                     ("ecx", ("ecx", "cx", "cl", "ch")), ("edx", ("edx", "dx", "dl", "dh")),
                     ("esi", ("esi", "si", None, None)), ("edi", ("edi", "di", None, None)),
                     ("ebp", ("ebp", "bp", None, None)), ("esp", ("esp", "sp", None, None))):
    for _n, _t in enumerate(_parts):
        if _t:
            REG_PART[_t] = (_fam, _n)


def reg_pairs(a, b):
    """[(family in a, family in b)] for each register named in texts a and b, when b is a with
    only register names changed (the same part of each: al for cl, not al for cx). Else None."""
    x, y = REG_TOKEN.split(a), REG_TOKEN.split(b)
    if len(x) != len(y):
        return None
    out = []
    for n, (s, t) in enumerate(zip(x, y)):
        if n % 2 == 0:
            if s != t:
                return None
        else:
            (fs, ps), (ft, pt) = REG_PART[s], REG_PART[t]
            if ps != pt:
                return None
            out.append((fs, ft))
    return out


def zero_idiom(ins, reg):
    return ins.text in (f"xor {reg}, {reg}", f"sub {reg}, {reg}")


def full_write(ins, reg):
    """Does ins write all 32 bits of reg without reading it?"""
    if zero_idiom(ins, reg):
        return True
    if reg not in ins.w or reg in ins.r or ins.call:
        return False
    dest = ins.text.split(" ", 1)[1].split(",")[0].strip() if " " in ins.text else ""
    return dest == reg or (ins.mnemonic in ("cdq",) and reg == "edx")


def pair_lines(codes, relocs, o_txt, r_txt):
    """{our line: orig line}, a bijection, or (None, why)."""
    p, left_o, left_r = {}, [], []
    rel_o = {i for i, _, _ in relocs}
    rel_r = {j: i for i, _, j in relocs}
    for code, i1, i2, j1, j2 in codes:
        if code in ("equal", "replace"):
            m = min(i2 - i1, j2 - j1)
            for t in range(m):
                p[j1 + t] = i1 + t
            left_o += range(i1 + m, i2)
            left_r += range(j1 + m, j2)
        elif code == "delete":
            left_o += [i for i in range(i1, i2) if i not in rel_o]
        elif code == "insert":
            for j in range(j1, j2):
                if j in rel_r:
                    p[j] = rel_r[j]
                else:
                    left_r.append(j)
    if len(left_o) != len(left_r):
        return None, f"{len(left_r)} of our lines and {len(left_o)} of the original's are not paired"
    # Each left-over line of ours with the nearest left-over orig line it is a renaming of.
    free = sorted(left_o)
    for j in sorted(left_r):
        cands = [i for i in free if reg_pairs(o_txt[i], r_txt[j]) is not None]
        if not cands:
            return None, f"our line {j} `{r_txt[j]}` pairs with no original line (reccmp excused it positionally)"
        i = min(cands, key=lambda i: (abs(i - j), i))
        free.remove(i)
        p[j] = i
    if sorted(p.values()) != list(range(len(o_txt))) or sorted(p) != list(range(len(r_txt))):
        return None, "the pairing of the two listings is not one to one"
    return p, None


def complete_by_nearness(base, o_txt, r_txt):
    """base ({our line: orig line}) completed: each unpaired line of ours with the nearest
    unpaired orig line it is a renaming of. None when some line finds none."""
    p = dict(base)
    free = sorted(set(range(len(o_txt))) - set(p.values()))
    for j in range(len(r_txt)):
        if j in p:
            continue
        cands = [i for i in free if reg_pairs(canon(o_txt[i]), canon(r_txt[j])) is not None]
        if not cands:
            return None
        i = min(cands, key=lambda i: (abs(i - j), i))
        free.remove(i)
        p[j] = i
    return p


def cfg_corresponds(O, R, p):
    """Branches stay in place and the two sides' jumps (and jump-table entries) land on the same
    line: a jump's displacement text can be equal while the code between differs in size."""
    for j in range(len(R.text)):
        i = p[j]
        ro, oo = R.insns[j], O.insns[i]
        branch = ro.flow in ("jmp", "jcc") or oo.flow in ("jmp", "jcc")
        if branch and i != j:
            return f"a branch moved: orig {where(O, i)} `{O.text[i]}` is our line {where(R, j)}"
        if R.target_idx[j] != O.target_idx[i]:
            return (f"orig {where(O, i)} `{O.text[i]}` and ours {where(R, j)} `{R.text[j]}` jump to "
                    f"different lines ({O.target_idx[i]}, {R.target_idx[j]})")
    return None


def flags_dead_seq(side, seq, start, hi):
    """After position start of seq (one order of the block ending at line hi), and on along the
    flow after the block: are EFLAGS rewritten whole before any read?"""
    for k in seq[start + 1:]:
        ins = side.insns[k]
        if ins.flow == "ret":
            return True
        if "flags" in ins.r:
            return False
        if ins.call or ins.mnemonic in FULL_FLAG_WRITERS:
            return True
        if ins.barrier and ins.flow is None:
            return False
    return side.flags_dead_after(hi - 1 if side.insns[hi].flow == "jmp" else hi)


def check_moves(v, O, R, p):
    """The lines whose order differs: each side's lines must stay in their basic block, and every
    pair the other order exchanges must be independent (x87-only conflicts: x87_block_same)."""
    import collections
    o_pos = {i: j for j, i in p.items()}
    for side, name, pos in ((O, "orig", o_pos), (R, "ours", p)):
        other = R if side is O else O
        blocks = sorted({side.block(k) for k in range(len(side.text)) if pos[k] != k})
        x87_blocks = collections.OrderedDict()
        for lo, hi in blocks:
            out = [k for k in range(lo, hi + 1) if not lo <= pos[k] <= hi]
            if out:
                k = out[0]
                v.rejects.append(f"{name} {where(side, k)} `{side.text[k]}` moves out of its basic block "
                                 f"{where(side, lo)}-{where(side, hi)} (to {where(other, pos[k])})")
                continue
            a_seq = list(range(lo, hi + 1))
            b_seq = sorted(a_seq, key=pos.__getitem__)
            b_at = {k: n for n, k in enumerate(b_seq)}
            bad = None
            for a in a_seq:
                for b in a_seq[a - lo + 1:]:
                    if pos[a] < pos[b]:
                        continue  # same order on both sides
                    dead = all(flags_dead_seq(side, seq, max(at(a), at(b)), hi)
                               for seq, at in ((a_seq, lambda k: k - lo), (b_seq, b_at.__getitem__)))
                    why = dependence(side, a, b, dead)
                    if why and why.startswith("register f") and not dependence(side, a, b, dead, True):
                        x87_blocks.setdefault((lo, hi), (a, b))
                        continue
                    if why:
                        bad = (a, b, why)
                        break
                if bad:
                    break
            if bad:
                a, b, why = bad
                v.rejects.append(f"{name} {where(side, a)} `{side.text[a]}` and {where(side, b)} `{side.text[b]}` "
                                 f"change order (to {where(other, pos[a])}, {where(other, pos[b])}): {why}")
        for (lo, hi), (a, b) in x87_blocks.items():
            why = x87_block_same(side, lo, hi, pos.__getitem__)
            if why:
                v.rejects.append(f"{name} {where(side, a)} `{side.text[a]}` and {where(side, b)} `{side.text[b]}` "
                                 f"change order: x87 code moved past x87 code in the block "
                                 f"{where(side, lo)}-{where(side, hi)}: {why}")
            else:
                v.x87_proved.append((name, side.addrs[lo], side.addrs[hi]))


JCC_SWAPPED = {"ja": "jb", "jae": "jbe", "jb": "ja", "jbe": "jae", "jg": "jl", "jge": "jle", "jl": "jg",
               "jle": "jge", "je": "je", "jne": "jne"}


def ops2(text):
    """(mnemonic, [operands]) when text has exactly two operands split by ', '."""
    m, _, rest = text.partition(" ")
    parts = rest.split(", ")
    return (m, parts) if len(parts) == 2 else (m, None)


STATUS = frozenset(("CF", "PF", "AF", "ZF", "SF", "OF"))
CONDITION = {"o": {"OF"}, "no": {"OF"}, "b": {"CF"}, "c": {"CF"}, "nae": {"CF"}, "ae": {"CF"}, "nb": {"CF"},
             "nc": {"CF"}, "e": {"ZF"}, "z": {"ZF"}, "ne": {"ZF"}, "nz": {"ZF"}, "be": {"CF", "ZF"},
             "na": {"CF", "ZF"}, "a": {"CF", "ZF"}, "nbe": {"CF", "ZF"}, "s": {"SF"}, "ns": {"SF"},
             "p": {"PF"}, "pe": {"PF"}, "np": {"PF"}, "po": {"PF"}, "u": {"PF"}, "nu": {"PF"},
             "l": {"SF", "OF"}, "nge": {"SF", "OF"}, "ge": {"SF", "OF"}, "nl": {"SF", "OF"},
             "le": {"ZF", "SF", "OF"}, "ng": {"ZF", "SF", "OF"}, "g": {"ZF", "SF", "OF"},
             "nle": {"ZF", "SF", "OF"}}


def status_read(ins):
    """The status flags (CF, PF, AF, ZF, SF, OF) ins may read: a condition code's, CF for adc,
    sbb, rcl, rcr, cmc and salc, ZF for loope and loopne, none for loop, jecxz and the string
    instructions (they read only DF, which is clear at every call and ret), all of them for any
    other reader of EFLAGS."""
    m = ins.mnemonic or ""
    for pre in ("j", "set", "cmov", "fcmov"):
        if m.startswith(pre) and m[len(pre):] in CONDITION and m != "jmp":
            return set(CONDITION[m[len(pre):]])
    if m in ("adc", "sbb", "rcl", "rcr", "cmc", "salc"):
        return {"CF"}
    if m in ("loope", "loopz", "loopne", "loopnz"):
        return {"ZF"}
    if m in ("loop", "jecxz", "jcxz") or STRING_OP.match(m):
        return set()
    if m == "lahf":
        return STATUS - {"OF"}
    return set(STATUS) if "flags" in ins.r or ins.flow == "unknown" else set()


def status_written(ins):
    """The status flags ins certainly writes (a flag the manuals leave undefined counts as
    written: compiled code never reads one): every one for FULL_FLAG_WRITERS, adc, sbb, xadd,
    cmpxchg, the scalar compares that set EFLAGS and cmps/scas without a rep prefix; all but CF
    for inc and dec; CF, PF, AF, ZF and SF for sahf; CF, PF, ZF and SF for a shift by a nonzero
    constant; CF and OF for mul and imul; CF for bt*; ZF for bsf and bsr; none otherwise."""
    m = ins.mnemonic or ""
    if m in FULL_FLAG_WRITERS or m in ("adc", "sbb", "xadd", "cmpxchg", "fcomi", "fcomip", "fucomi", "fucomip") \
            or m in SSE_FLAG_WRITERS or re.match(r"^(cmps|scas)[bwd]?$", m):
        return set(STATUS)
    if m in ("inc", "dec"):
        return STATUS - {"CF"}
    if m == "sahf":
        return STATUS - {"OF"}
    if m in ("shl", "sal", "shr", "sar"):
        mm = re.match(rf"^\w+ [^,]+, {IMM}$", ins.text)
        return {"CF", "PF", "ZF", "SF"} if mm and int(mm.group(1), 0) & 31 else set()
    if m in ("mul", "imul"):
        return {"CF", "OF"}
    if m in ("bt", "bts", "btr", "btc"):
        return {"CF"}
    if m in ("bsf", "bsr"):
        return {"ZF"}
    return set()


def flags_read_after_call(side):
    """(call line, reading line) for the first line that may read a status flag a call left, on
    some path from the call with no line between that certainly writes that flag (status_read,
    status_written), or None: what lets the check take a call as writing EFLAGS whole
    (flags_dead_seq, flags_dead_after, flags_dead_after_jcc) is enforced here, on both sides (the
    fourth audit's E). A path ends where every flag is rewritten, at another call (checked in
    turn), a ret, a jump out of the listing (a tail call: no function reads the flags at its
    entry) and the listing's end; an unknown flow (an indirect jump with no table) counts as a
    read."""
    n = len(side.insns)
    for k, ins in enumerate(side.insns):
        if not ins.call:
            continue
        stale, work = {}, [(k + 1, frozenset(STATUS))]
        while work:
            t, left = work.pop()
            if t >= n or left <= stale.get(t, frozenset()):
                continue
            left = stale[t] = left | stale.get(t, frozenset())
            x = side.insns[t]
            if status_read(x) & left or x.flow == "unknown":
                return k, t
            left = left - status_written(x)
            if not left or x.call or x.flow in ("ret", "data"):
                continue
            nx = successors(side, t)
            if nx is None:
                if x.flow in ("jmp", "jcc") and x.targets and side.target_idx[t] is None:
                    continue  # a tail jump (a jcc out of the listing has read its flags above)
                if x.flow is None and t == n - 1:
                    continue
                return k, t
            work += [(u, left) for u in nx]
    return None


def flags_dead_after_jcc(side, k):
    reads = lambda ins: "flags" in ins.r or ins.flow in ("unknown", "data")
    kills = lambda ins: ins.call or ins.mnemonic in FULL_FLAG_WRITERS or ins.flow == "ret"
    t = side.target_idx[k]
    return t is not None and side.dead_after(k, reads, kills) and side.dead_after(t - 1, reads, kills)


def reg_dead_after_jcc(side, k, reg):
    t = side.target_idx[k]
    return t is not None and side.dead_before(k + 1, reg) and side.dead_before(t, reg)


def verify_pattern(O, R, p, j):
    """The positions a verified swap pattern at our line j explains, or None. reccmp's
    patch_cmp_swaps: `cmp a, b; jl` for `cmp b, a; jg` (test: the same jump), `mov r, x; cmp r, y;
    jl` for `mov r, y; cmp r, x; jg`, `fld a; fmul b` for `fld b; fmul a` (fadd too), `mov r, a;
    add r, b` for `mov r, b; add r, a` (and/or/xor/imul too). Verified here: the operands are
    exactly exchanged, the flags (and r) are dead after a swapped compare's jump on both sides,
    and the exchanged operands don't use r."""
    n = len(R.text)
    ot = lambda k: O.text[p[k]]
    rt = lambda k: R.text[k]
    om, oo = ops2(ot(j))
    rm, ro = ops2(rt(j))
    if om != rm or oo is None or ro is None:
        return None
    nxt = lambda k: (ot(k).partition(" ")[0], rt(k).partition(" ")[0]) if k < n else (None, None)
    fam = lambda op: REG_PART.get(op, (None,))[0]
    uses = lambda op, f: f is not None and any(REG_PART[t][0] == f for t in REG_TOKEN.findall(op))
    # cmp / test with swapped operands, then a jump
    if om in ("cmp", "test") and oo == ro[::-1] and oo[0] != oo[1] and j + 1 < n:
        jo, jr = nxt(j + 1)
        if (om == "cmp" and JCC_SWAPPED.get(jo) == jr) or (om == "test" and jo == jr and jo in JCC_SWAPPED):
            if all(flags_dead_after_jcc(side, k) for side, k in ((O, p[j + 1]), (R, j + 1))):
                return {j, j + 1}
        return None
    # mov r, x; cmp r, y; jcc  /  mov r, y; cmp r, x; jcc'
    if om == "mov" and j + 2 < n and oo[0] == ro[0] and fam(oo[0]) and REG_PART[oo[0]][1] == 0:
        r = oo[0]
        cm, co = ops2(ot(j + 1))
        cm2, cr = ops2(rt(j + 1))
        if cm in ("cmp", "test") and cm == cm2 and co and cr and co[0] == r == cr[0] \
                and co[1] == ro[1] and cr[1] == oo[1] and oo[1] != ro[1] \
                and not uses(oo[1], fam(r)) and not uses(ro[1], fam(r)):
            jo, jr = nxt(j + 2)
            if (cm == "cmp" and JCC_SWAPPED.get(jo) == jr) or (cm == "test" and jo == jr and jo in JCC_SWAPPED):
                if all(flags_dead_after_jcc(side, k) and reg_dead_after_jcc(side, k, fam(r))
                       for side, k in ((O, p[j + 2]), (R, j + 2))):
                    return {j, j + 1, j + 2}
            return None
    # mov r, a; op r, b  /  mov r, b; op r, a
    if om == "mov" and j + 1 < n and oo[0] == ro[0] and fam(oo[0]):
        r = oo[0]
        cm, co = ops2(ot(j + 1))
        cm2, cr = ops2(rt(j + 1))
        if cm in ("add", "and", "or", "xor", "imul") and cm == cm2 and co and cr and co[0] == r == cr[0] \
                and co[1] == ro[1] and cr[1] == oo[1] and not uses(oo[1], fam(r)) and not uses(ro[1], fam(r)):
            return {j, j + 1}
        return None
    return None


def verify_fld_pattern(O, R, p, j):
    """fld a; fmul b  /  fld b; fmul a (or fadd), a and b memory operands."""
    if j + 1 >= len(R.text):
        return None
    o1, o2, r1, r2 = O.text[p[j]], O.text[p[j + 1]], R.text[j], R.text[j + 1]
    m1, _, a = o1.partition(" ")
    m2, _, b = o2.partition(" ")
    n1, _, ra = r1.partition(" ")
    n2, _, rb = r2.partition(" ")
    if m1 == n1 == "fld" and m2 == n2 and m2 in ("fmul", "fadd") and a == rb and b == ra and a != b \
            and "[" in a and "[" in b and "st(" not in a + b:
        return {j, j + 1}
    return None


GPRS = ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp")
GPRSET = set(GPRS)
MEM_SWAP = re.compile(r"\[(e[a-d]x|e[sd]i|ebp|esp) \+ (e[a-d]x|e[sd]i|ebp)( [+-] [^\]]+)?\]")


def canon(text):
    """`[eax + esi + 1]` and `[esi + eax + 1]` address the same byte: sort a base and index of
    scale 1."""
    return MEM_SWAP.sub(lambda m: "[" + " + ".join(sorted((m.group(1), m.group(2)))) + (m.group(3) or "") + "]",
                        text)


_callee_live = {}


PARTS = {0: (0, 1, 2), 1: (0, 1), 2: (0,), 3: (1,)}  # eax, ax, al, ah: bits 0-7, 8-15, 16-31


def part_access(cs, ins):
    """(read, written) register parts of one instruction, {(family, part)}, for a liveness that
    sees `mov al, [esi]` write only al: capstone's register names, with every part of a register
    the decoding adds by family (an implicit read) read, and one it adds as written neither
    read nor written (it may keep its value)."""
    from capstone import x86
    rr, ww = cs.regs_access()
    names_r = {cs.reg_name(r) for r in rr}
    names_w = {cs.reg_name(r) for r in ww}
    for op in cs.operands:
        if op.type == x86.X86_OP_MEM:
            names_r |= {cs.reg_name(r) for r in (op.mem.base, op.mem.index) if r}

    def parts(names):
        out = set()
        for n in names:
            if n in REG_PART:
                fam, k = REG_PART[n]
                out |= {(fam, q) for q in PARTS[k]}
        return out
    rd, wr = parts(names_r), parts(names_w)
    if KEEPS_DEST.match(cs.mnemonic):
        rd |= wr  # a destination that may keep its value is read
    for fam in ins.r & GPRSET:
        if not any(f == fam for f, _ in rd):
            rd |= {(fam, q) for q in (0, 1, 2)}
    if any(zero_idiom(ins, fam) for fam in GPRSET):
        rd = set()
    return rd, wr


def call_operand_regs(ins):
    """The registers a call's operand names (`call dword ptr [eax + 0x1c]`, `call esi`)."""
    return {REG_PART[t][0] for t in REG_TOKEN.findall(ins.text.split(" ", 1)[1] if " " in ins.text else "")}


def callee_live_in(read, addr, depth=0, ret_use=frozenset()):
    """The registers the function at addr may read before writing them (its register arguments,
    and the callee-saved ones it pushes): a backward liveness over its code, decoded from the
    image, by register part (al, ah and the upper half apart). A call inside it reads what its
    callee may (three levels deep, else every register) and writes what it must
    (callee_must_write); an indirect call reads ecx, edx and the registers its operand names
    (round 3's rule 3) and writes none; a ret reads ret_use (nothing, for a callee: what its
    caller reads after it is the caller's own liveness; the caller's live-out, for CallGraph); a save
    push (frame_walk) reads nothing, and a restore pop's register counts as read when it is live
    after the pop; an unknown jump or anything not decodable: every register."""
    key = (read, addr, ret_use)
    if key in _callee_live:
        return _callee_live[key]
    allr = GPRSET - {"esp"}
    _callee_live[key] = allr  # recursion
    md = disassembler()
    every = {(f, q) for f in allr for q in (0, 1, 2)}

    def whole(fams):
        return {(f, q) for f in fams for q in (0, 1, 2)}
    # ret_use: what a ret reads (nothing for a callee: its outputs are the caller's business;
    # the caller's live-out after a call site, CallGraph)
    fi = finfo(read, addr, depth) if not ret_use else FrameInfo()
    saves = fi.saves
    graph, work, result = {}, [addr], None
    while work and result is None:
        a = work.pop()
        if a in graph:
            continue
        if len(graph) > 3000:
            result = allr
            break
        try:
            cs = next(md.disasm(read(a, 16), a), None)
        except (KeyError, IndexError, ValueError):
            cs = None
        if cs is None:
            result = allr
            break
        ins = decode(a, (cs.mnemonic + " " + cs.op_str).strip(), read)
        nxt = a + cs.size
        if ins.call:
            if ins.targets:
                use = callee_live_in(read, ins.targets[0], depth + 1) if depth < 3 else allr
                kill = callee_must_write(read, ins.targets[0]) if depth < 3 else set()
            else:
                # the standard convention (call_effects): ecx, edx and the operand's registers
                use, kill = {"ecx", "edx"} | call_operand_regs(ins), set()
            graph[a] = (whole(set(use) - {"esp"}), whole(set(kill) - set(use) - {"esp"}), [nxt])
            work.append(nxt)
            continue
        if ins.flow == "ret" or ins.mnemonic in ("int3", "hlt", "ud2"):
            graph[a] = (whole(ret_use) if ins.mnemonic.startswith("ret") else set(), set(), [])
            continue
        if ins.flow == "unknown" or (ins.flow in ("jmp", "jcc") and not ins.targets):
            result = allr
            break
        use, kill = part_access(cs, ins)
        if a in saves:
            use = set()  # a save: its value only returns to the register (frame_walk)
        succ = [ins.targets[0]] if ins.flow == "jmp" else [ins.targets[0], nxt] if ins.flow == "jcc" else [nxt]
        graph[a] = ({u for u in use if u[0] != "esp"}, kill - use, succ)
        work += succ
    if result is None:
        live = {a: set() for a in graph}
        changed = True
        while changed:
            changed = False
            for a, (use, kill, succ) in graph.items():
                out = set().union(*[live.get(t, every) for t in succ]) if succ else set()
                new = use | (out - kill)
                if new != live[a]:
                    live[a] = new
                    changed = True
        result = {f for f, _ in live[addr]}
        # A restored register read after its restore reads its entry value.
        for a in fi.restores:
            if a in graph:
                t = image_insn(read, a)[0].text
                fam = "ebp" if t.startswith("leave") else t.split(" ", 1)[1].strip()
                out = set().union(*[live.get(t, every) for t in graph[a][2]]) if graph[a][2] else set()
                if any(f == fam for f, _ in out):
                    result.add(fam)
        result = frozenset(result)
    _callee_live[key] = frozenset(result)
    return _callee_live[key]


_callee_writes = {}


def callee_must_write(read, addr, depth=0):
    """The registers the function at addr writes whole on every path to a ret, after its last
    pop of them (so their values after the call depend only on what it reads): a forward
    analysis over its code; a call inside it adds what its callee must write. A pop, leave
    (ebp), popal or xchg adds nothing and takes its registers out (round 5, the fourth audit's
    A): a pop may restore a saved register, whose push callee_live_in counts as reading nothing,
    so its value after the call is its entry value, not a function of what the callee reads.
    Empty when its code is not fully known."""
    key = (read, addr)
    if key in _callee_writes:
        return _callee_writes[key]
    _callee_writes[key] = frozenset()
    md = disassembler()
    state, work, at_ret = {addr: None}, [addr], []
    full = GPRSET - {"esp"}
    state[addr] = frozenset()
    steps = 0
    while work:
        a = work.pop()
        steps += 1
        if steps > 20000:
            return _callee_writes[key]
        try:
            cs = next(md.disasm(read(a, 16), a), None)
        except (KeyError, IndexError, ValueError):
            cs = None
        if cs is None:
            return _callee_writes[key]
        ins = decode(a, (cs.mnemonic + " " + cs.op_str).strip(), read)
        cur = state[a]
        nxt = a + cs.size
        if ins.call:
            add = callee_must_write(read, ins.targets[0], depth + 1) if ins.targets and depth < 3 else frozenset()
            out, succ = cur | add, [nxt]
        elif ins.flow == "ret":
            at_ret.append(cur)
            continue
        elif ins.mnemonic in ("int3", "hlt", "ud2"):
            continue
        elif ins.flow == "unknown" or (ins.flow in ("jmp", "jcc") and not ins.targets):
            return _callee_writes[key]
        else:
            m = ins.mnemonic
            if m in ("pop", "leave", "popal", "popad", "xchg"):
                # its value may be a restored entry value (the decoding gives leave no registers)
                out = cur - (full if m in ("popal", "popad") else {"ebp"} if m == "leave" else ins.w)
            else:
                out = cur | {x for x in ins.w & full if full_write(ins, x)}
            succ = [ins.targets[0]] if ins.flow == "jmp" else [ins.targets[0], nxt] if ins.flow == "jcc" else [nxt]
        for t in succ:
            if t not in state:
                state[t] = frozenset(out)
                work.append(t)
            elif not state[t] <= out:
                state[t] = state[t] & out
                work.append(t)
    result = frozenset.intersection(*at_ret) if at_ret else frozenset()
    _callee_writes[key] = result
    return result


CALLEE_SAVED = frozenset(("ebx", "esi", "edi", "ebp"))
INF = float("inf")
IMM = r"(0x[0-9a-f]+|\d+)"


class FrameInfo:
    """What frame_walk proves about one function's frame (all over-approximations):
      ret_n      bytes its ret pops past the return address, the same at every ret (None: not known)
      params     bytes above the return address it may read or write (its stack arguments; None: any)
      preserved  registers that hold their entry values at every exit (ret)
      exit_pres  {exit node: the registers holding their entry values there}
      saves      push nodes that only save a register: the pushed value is the register's entry
                 value and nothing but a pop into that register (a restore) reads the slot
      restores   pop nodes that restore a saved register (from a save of that register, always)"""
    __slots__ = ("ret_n", "params", "preserved", "exit_pres", "saves", "restores", "ok")

    def __init__(self):
        self.ret_n, self.params, self.preserved, self.exit_pres = None, None, frozenset(), {}
        self.saves, self.restores, self.ok = frozenset(), frozenset(), False


# Round 7, A: an aligned frame's region (`and esp, -16` after `push ebp; mov ebp, esp`): esp is
# A = (esp0 + d) & mask, at most esp0 + d but at an unknown distance below it, so its slots are kept
# at offsets from this origin, far below every entry offset; an access or an address between the two
# regions (at or above A, below the and's d) has no known place (_frame_insn: region_ok), esp there is
# lost, and no slot of one region below the and's d stays known while esp is in the other (_frame_step).
ALIGNED = -(1 << 40)


def _sp(v):
    return v is not None and v[0] == "sp"


def frame_walk(entry, insn_at, succ_of, read, depth=0):
    """FrameInfo of the function entered at node entry: insn_at(node) -> Insn (None: not
    decodable), succ_of(node, ins) -> its successor nodes ([] at a ret; None: not known). A
    forward abstract interpretation: esp as an offset from its entry value (d), each register's
    value (its entry value ("in", r), a frame address ("sp", offset), or not known), and the
    4-byte stack slots pushes wrote (value, the push nodes) by offset. A store to a slot it may
    reach clobbers the slot; a read of it other than a pop that restores the pushed register
    marks the pushes used. What may reach a slot:
      - a frame access (esp, or a register holding a frame address, plus a constant): its bytes;
        with an index register (an element of a frame array), or decode()'s access anywhere (a
        bit string with a register offset, a VSIB access), every slot but a saved callee-saved
        register's (a compiler's slot, no C object: C's object model), its arguments' size not
        known; with esp not
        known, every slot;
      - a pointer that is not a frame address, and a callee: the slots at or above the lowest
        frame address that escaped (a frame address pushed, stored, passed in a register the
        callee reads, or read by any instruction but a copy, a lea or a memory operand's base),
        again but the saved registers' slots;
      - a callee: its stack arguments ([esp, esp + params) at the call; an indirect call, or a
        callee whose params are not known: every slot at or above esp) and its own frame below.
    A call's callee keeps the registers it preserves (its FrameInfo; an indirect call: ebx, esi,
    edi and ebp, the standard convention, as MSVC gives a custom convention only to a static
    whose address is never taken, which is never called indirectly) and moves esp by its ret_n.
    An indirect call's ret_n is inferred from the code after it: esp at a ret is its entry value
    (a function returns through its own return address), so a backward pass from the rets gives
    esp after the call where the instructions between have known effects."""
    fi = FrameInfo()
    esp_after = {}
    for _ in range(5):
        res = _frame_pass(entry, insn_at, succ_of, read, esp_after, depth)
        if res is None:
            return fi
        states, ctx = res
        new = _infer_esp(states, ctx, insn_at, succ_of, read, depth)
        if new == esp_after:
            break
        esp_after = new
    exits = ctx["exits"]
    if not exits:
        return fi
    rets = set()
    for n, (d, regs, imm) in exits.items():
        fi.exit_pres[n] = frozenset(f for f in GPRS if f != "esp" and regs.get(f) == ("in", f))
        # esp at a ret is its entry value (a function returns through its own return address),
        # so where the walk lost esp the ret still pops its immediate; not where esp was loaded
        # from a value (__chkstk returns with esp lowered)
        rets.add(imm if d == 0 or (d is None and not ctx.get("wild")) else None)
    fi.preserved = frozenset.intersection(*fi.exit_pres.values())
    fi.ret_n = rets.pop() if len(rets) == 1 else None
    fi.params = ctx["params"]
    used = ctx["used"]
    fi.saves = frozenset(n for n, ok in ctx["push_ok"].items() if ok and n not in used)
    fi.restores = frozenset(n for n, src in ctx["pop_src"].items()
                            if n not in ctx["pop_bad"] and src and src <= fi.saves)
    fi.ok = True
    return fi


def _frame_pass(entry, insn_at, succ_of, read, esp_after, depth):
    """One forward pass of frame_walk: ({node: in-state}, the context), or None when the flow or
    an instruction is not known."""
    ctx = {"used": set(), "push_ok": {}, "pop_src": {}, "pop_bad": set(), "params": 0, "exits": {},
           "unknown": {}, "cleanup": {}}
    init = (0, {f: ("in", f) for f in GPRS if f != "esp"}, {}, INF)
    states, work, steps = {entry: init}, [entry], 0
    while work:
        n = work.pop()
        steps += 1
        if steps > 40000:
            return None
        ins = insn_at(n)
        if ins is None:
            return None
        succ = succ_of(n, ins)
        if succ is None:
            return None
        if ins.call and not ins.targets and len(succ) == 1:
            nxt = insn_at(succ[0])
            mm = re.match(rf"^add esp, {IMM}$", nxt.text) if nxt else None
            if mm:
                ctx["cleanup"][n] = int(mm.group(1), 0)
        out = _frame_step(ins, n, states[n], ctx, read, esp_after, depth)
        if out is None:
            return None
        for s in succ:
            if s not in states:
                states[s] = out
                work.append(s)
            else:
                m = _frame_merge(states[s], out, ctx)
                if m != states[s]:
                    states[s] = m
                    work.append(s)
    return states, ctx


def _frame_merge(a, b, ctx):
    d = a[0] if a[0] == b[0] else None
    regs = {k: v for k, v in a[1].items() if b[1].get(k) == v}
    slots = {}
    for off in set(a[2]) | set(b[2]):
        x, y = a[2].get(off), b[2].get(off)
        if d is not None and x and y and x[0] == y[0]:
            slots[off] = (x[0], x[1] | y[1])
        elif d is not None:
            # Round 7, A: one path's value there, or two different ones: the slot is kept with
            # its value unknown (None) and every push that may have written it, so a later read,
            # pop or partial store of it marks them used (pop, mark, clobber; saved() is false).
            # Before, the slot was dropped and its pushes marked used at once: a callee's save
            # popped before a join with a path that never pushed it (a shrink-wrapped `push ebx`
            # after an early-out branch, 0x4e27d3) was no save, so its register was live-in.
            slots[off] = (None, (x[1] if x else frozenset()) | (y[1] if y else frozenset()))
        else:
            for z in (x, y):
                if z:
                    ctx["used"].update(z[1])  # dropped: a later read of it is not seen
    return (d, regs, slots, min(a[3], b[3]))


def _unknown(ctx, n, d):
    """Note node n, where esp is d before it, as one whose effect on esp is not known. A d known
    on any visit is kept (a later visit may arrive with esp lost through n's own back edge)."""
    if d is not None or n not in ctx["unknown"]:
        ctx["unknown"][n] = d


def _frame_step(ins, n, st, ctx, read, esp_after, depth):
    """The state after ins (node n), or None when ins is not modelled; in a function with an
    aligned frame, with its two regions kept apart (round 7, after the audit aud1). The regions
    may share bytes only below the entry region's d at the `and` (ctx["aligned"]: A <= esp0 + d,
    the aligned slots end at or below A), so no slot of one region may be known there while esp
    is in the other: esp between the regions (above A in the aligned one, below d in the entry
    one) is lost, as a `lea esp` there was; going into the aligned region, the entry slots below
    d are forgotten and their pushes marked used (bytes the aligned frame may reuse; a read of
    them is not seen); going back, the aligned slots keep their pushes but lose their values (a
    later read or pop of one marks its pushes used, as for a slot of the entry region below
    esp). Before, a popped slot stayed known below d into the aligned region, and an aligned
    slot into the entry region, either rewritten through the other (aud1's
    AUD7_aligned_stale_entry_slot, AUD7_aligned_stale_aligned_slot), and an `add esp` could move
    esp between the regions (A7_aligned_between_push)."""
    out = _frame_insn(ins, n, st, ctx, read, esp_after, depth)
    a = ctx.get("aligned")
    if out is None or a is None or out[0] is None:
        return out
    d, regs, slots, esc = out

    def region(x):
        return None if x is None else "A" if x <= ALIGNED else "E" if x >= a else "between"
    r0, r1 = region(st[0]), region(d)
    if r1 == "between":
        for _, src in slots.values():
            ctx["used"].update(src)
        return (None, regs, {}, esc)
    if r1 != r0 and (r1 == "A" or r0 == "A"):
        slots = dict(slots)
        for off in [o for o in slots if o < a]:
            if r1 == "A" or off > ALIGNED:
                ctx["used"].update(slots[off][1])
                del slots[off]
            else:
                slots[off] = (None, slots[off][1])
    return (d, regs, slots, esc)


def _frame_insn(ins, n, st, ctx, read, esp_after, depth):
    """The state after ins (node n), or None when ins is not modelled."""
    d, regs, slots, esc = st[0], dict(st[1]), dict(st[2]), st[3]
    m, t = ins.mnemonic, ins.text
    if ins.flow in ("unknown", "data"):
        return None
    ops = t.split(" ", 1)[1].split(", ") if " " in t else []
    used = ctx["used"]

    def saved(off):
        v = slots[off][0]
        return v is not None and v[0] == "in" and v[1] in CALLEE_SAVED

    def mark(lo, hi, objects_only=False):
        for off, (_, src) in slots.items():
            if off < hi and off + 4 > lo and not (objects_only and saved(off)):
                used.update(src)

    def clobber(lo, hi, objects_only=False, exact=False):
        """A store that may reach [lo, hi): the slots it overlaps are forgotten. Unless it
        certainly rewrites a slot's four bytes (exact: a store to [lo, hi) itself, and the slot
        within it), the pushed value may survive in part or whole and be read later without
        being seen: the slot's pushes are marked used (round 5, the fourth audit's D: a byte
        store into a saved slot, then a dword load of it)."""
        for off in [o for o in slots if o < hi and o + 4 > lo and not (objects_only and saved(o))]:
            if not (exact and lo <= off and off + 4 <= hi):
                used.update(slots[off][1])
            del slots[off]

    def param(hi):
        if ctx["params"] is not None:
            ctx["params"] = None if hi == INF else max(ctx["params"], hi - 4)

    def escape(off):
        nonlocal esc
        esc = -INF if off is None else min(esc, off)
        if off is None or off >= 0:
            param(INF)  # an argument's address: anything above it may be reached

    def region_ok(x):
        """Does the offset x lie in a known region: the entry frame (at or above the and's d)
        or the aligned one (at or below its origin)? Always, in a frame with no `and esp`."""
        return ctx.get("aligned") is None or x is None or x <= ALIGNED or x >= ctx["aligned"]

    def frame_of(reg):
        if reg == "esp":
            return d
        v = regs.get(reg)
        return v[1] if _sp(v) else None

    def access(acc):
        """A memory access: the frame bytes it may touch, marked or clobbered."""
        if acc.kind in ("fresh", "callee", "static", "const", "tib"):
            return
        if acc.kind == "str":
            framed = [r for r in ("esi", "edi") if _sp(regs.get(r))]
        else:
            framed = [r for r in (acc.base, acc.index) if r and (r == "esp" or _sp(regs.get(r)))]
        objects = exact = False
        if framed:
            # an access anywhere (a bit string with a register offset, a VSIB index: decode()'s
            # "any") is taken like an indexed one, not at its operand (the second audit of round 8)
            base = frame_of(acc.base) if acc.base and not acc.index and acc.kind not in ("str", "any") else None
            if base is not None:
                lo, hi, exact = base + acc.lo, base + acc.hi, True
                if not (region_ok(lo) and region_ok(hi - 1) and (hi <= ALIGNED + 0 or lo > ALIGNED)):
                    lo, hi, exact = -INF, INF, False  # between the regions: anywhere
            else:
                # indexed (an element of a frame array), or not known: a frame object, which a
                # saved callee-saved register's slot is not (C's object model; MSVC allocates
                # frame space by sub esp or by pushing eax, ecx or edx)
                lo, hi, objects = -INF, INF, frame_of(acc.base or acc.index) is not None
            if hi > 0:
                param(hi)
        elif esc < INF:
            lo, hi, objects = esc, INF, True  # a pointer may reach the escaped frame's objects
        else:
            return
        if acc.write:
            clobber(lo, hi, objects, exact)
        else:
            mark(lo, hi, objects)

    # registers read as values (not as an address, a copy or a lea): a frame address escapes
    def framed_reg(p):
        return p in GPRS and (p == "esp" or _sp(regs.get(p)))
    simple = m in ("lea", "push") or (m in ("mov", "xchg") and not any("[" in o for o in ops)) \
        or (m in ("add", "sub") and len(ops) == 2 and re.fullmatch(IMM, ops[1]) is not None)
    if m in ("mov", "xchg") and any("[" in o for o in ops):
        for o in ops:
            if framed_reg(o):
                escape(frame_of(o))  # a frame address stored
    elif not simple:
        bare = [p.strip() for p in re.sub(r"\[[^\]]*\]", "", ",".join(ops)).split(",")] if ops else []
        for k, p in enumerate(bare):
            if framed_reg(p) and not (k == 0 and p == "esp" and m == "and"):
                escape(frame_of(p))
    if ins.barrier and ins.flow is None:
        if m == "leave":
            pass
        elif m in ("wait", "fwait", "fnclex", "fclex", "emms", "femms", "sfence", "lfence", "mfence"):
            return (d, regs, slots, esc)
        elif m in ("rdtsc", "cpuid"):
            for f in (("eax", "edx") if m == "rdtsc" else ("eax", "ebx", "ecx", "edx")):
                regs.pop(f, None)
            return (d, regs, slots, esc)
        else:
            return None  # its effects are not decoded

    if m == "push":
        for acc in ins.mem:
            access(acc)
        op = ops[0] if ops else ""
        v = None
        if op in GPRS:
            v = ("sp", d) if op == "esp" and d is not None else regs.get(op)
            if _sp(v):
                escape(v[1])
            ctx["push_ok"][n] = ctx["push_ok"].get(n, True) and v == ("in", op)
        elif "word ptr" in op and "dword" not in op or op in REG_PART and REG_PART[op][1] != 0:
            return None
        if d is not None:
            d -= 4
            clobber(d, d + 4, exact=True)
            if v is not None:
                slots[d] = (v, frozenset((n,)))
        else:
            used.add(n)  # its slot is not tracked
        return (d, regs, slots, esc)
    if m == "pop":
        op = ops[0] if ops else ""
        if op not in GPRS or op == "esp":
            return None
        ctx["pop_src"].setdefault(n, set())
        if d is None:
            regs.pop(op, None)
            ctx["pop_bad"].add(n)
            return (d, regs, slots, esc)
        s = slots.get(d)
        for off, (_, src) in slots.items():
            if off != d and off < d + 4 and off + 4 > d:
                used.update(src)
        if s:
            v, src = s
            ctx["pop_src"][n] |= src
            if v == ("in", op):
                regs[op] = v
            else:
                used.update(src)
                ctx["pop_bad"].add(n)
                if v is None:
                    regs.pop(op, None)
                else:
                    regs[op] = v
        else:
            regs.pop(op, None)
            ctx["pop_bad"].add(n)
        if d + 4 > 0:
            param(d + 4)
        return (d + 4, regs, slots, esc)
    if ins.call:
        for acc in ins.mem:
            access(acc)
        if ins.targets:
            ci = finfo(read, ins.targets[0], depth + 1)
            reads = callee_live_in(read, ins.targets[0])
            pres, params, pop = ci.preserved, ci.params, ci.ret_n
            if params is None and pop:
                # Round 7, A: a callee that pops n bytes reads and writes only those arguments
                # (the assumption's "n from its code: the bytes it pops"), also where its own
                # walk lost track of its frame (an aligned one, `and esp, -16`)
                params = pop
        else:
            # an indirect callee: its stack arguments are the n bytes it pops (a callee-cleans
            # convention has a fixed argument list), or for a caller-cleans call those the
            # `add esp, k` after it removes (the last pushed go first); else any slot above esp
            reads, pres, pop = {"ecx", "edx"}, CALLEE_SAVED, None
        if pop is None:
            # how far it moves esp: from the code after it (_infer_esp)
            _unknown(ctx, n, d)
            if d is not None and n in esp_after:
                pop = esp_after[n] - d
        if not ins.targets:
            params = pop if pop else ctx["cleanup"].get(n)
        for f in reads:
            if _sp(regs.get(f)):
                escape(regs[f][1])
        if d is None:
            for _, src in slots.values():
                used.update(src)
            slots.clear()
        else:
            top = INF if params is None or not region_ok(d + params - 1) else d + params
            mark(d, top)
            clobber(d, top)
            # the callee's frame and the return address: below esp, dead (Windows x86 has no red
            # zone: nothing reads below esp, which an exception's dispatch may overwrite)
            clobber(-INF, d, exact=True)
        if esc < INF:
            mark(esc, INF, True)
            clobber(esc, INF, True)
        for f in list(regs):
            if f not in pres:
                del regs[f]
        if d is None or pop is None:
            for _, src in slots.values():
                used.update(src)
            return (None, regs, {}, esc)
        return (d + pop, regs, slots, esc)
    if ins.flow == "ret":
        if not m.startswith("ret"):
            return (d, regs, slots, esc)  # int3, hlt, ud2: no successor
        mm = re.match(rf"^ret {IMM}$", t)
        imm = int(mm.group(1), 0) if mm else (0 if t.strip() in ("ret", "retn") else None)
        ctx["exits"][n] = (d, regs, imm)
        return (d, regs, slots, esc)
    for acc in ins.mem:
        access(acc)
    if ins.flow in ("jmp", "jcc"):
        for f in (ins.w & GPRSET) - {"esp"}:
            regs.pop(f, None)  # loop counts ecx down
        return (d, regs, slots, esc)
    mm = re.match(r"^lea (e[a-d]x|e[sd]i|e[sb]p), \[(e[a-d]x|e[sd]i|e[sb]p)\]$", t)
    if mm and mm.group(1) == mm.group(2):
        return (d, regs, slots, esc)  # `lea esi, [esi]`: padding, no effect
    # esp
    if "esp" in ins.w or m == "leave":
        mm = re.match(rf"^(add|sub) esp, {IMM}$", t)
        if mm and d is not None:
            d = d + int(mm.group(2), 0) * (1 if mm.group(1) == "add" else -1)
        elif t == "mov esp, ebp" and _sp(regs.get("ebp")):
            d = regs["ebp"][1]
        elif re.match(r"^and esp, 0xf+[0-9a-f]0$", t) and d is not None and d > ALIGNED // 2 \
                and ctx.get("aligned") is None and regs.get("ebp") == ("sp", d) \
                and ((1 << 32) - int(t.split(", ")[1], 16)) & ((1 << 32) - int(t.split(", ")[1], 16) - 1) == 0:
            # Round 7, A: the aligned frame (ALIGNED); ebp keeps the entry frame's address
            ctx["aligned"] = d
            d = ALIGNED
        elif m == "leave" and _sp(regs.get("ebp")):
            d = regs["ebp"][1]
            v = slots.get(d)
            if v and v[0] == ("in", "ebp"):
                regs["ebp"] = v[0]
                ctx["pop_src"].setdefault(n, set()).update(v[1])
            else:
                if v:
                    used.update(v[1])
                regs.pop("ebp", None)
                ctx["pop_bad"].add(n)
            d += 4
        else:
            mm = re.match(rf"^lea esp, \[(ebp|e[a-d]x|e[sd]i)(?: ([+-]) {IMM})?\]$", t)
            if mm and _sp(regs.get(mm.group(1))):
                d = regs[mm.group(1)][1] + (int(mm.group(3), 0) * (-1 if mm.group(2) == "-" else 1)
                                            if mm.group(3) else 0)
                if not region_ok(d):  # between an aligned frame's regions: esp not known
                    d = None
                    for _, src in slots.values():
                        used.update(src)
                    slots = {}
            elif d is not None and n in esp_after and esp_after[n] is not None:
                _unknown(ctx, n, d)
                d = esp_after[n]  # from the code after it (_infer_esp)
                if m == "leave":
                    v = slots.get(d - 4)
                    if v and v[0] == ("in", "ebp"):
                        regs["ebp"] = v[0]
                        ctx["pop_src"].setdefault(n, set()).update(v[1])
                    else:
                        if v:
                            used.update(v[1])
                        regs.pop("ebp", None)
                        ctx["pop_bad"].add(n)
            else:
                if re.match(r"^(xchg|mov|pop|add|sub) esp, |^xchg \w+, esp$", t) and t != "mov esp, ebp" \
                        and not re.match(rf"^(add|sub) esp, {IMM}$", t):
                    # esp loaded from a value (`xchg eax, esp` in __chkstk, `mov esp, eax`, `sub esp,
                    # eax`): the function need not return with esp at its entry value
                    ctx["wild"] = True
                elif not re.match(rf"^(add|sub) esp, {IMM}$", t):
                    _unknown(ctx, n, d)
                d = None
                for _, src in slots.values():
                    used.update(src)
                slots = {}
    # general registers
    w = (ins.w & GPRSET) - {"esp"}
    if m == "mov" and len(ops) == 2 and ops[0] in GPRS and ops[1] in GPRS and ops[0] != "esp":
        v = ("sp", d) if ops[1] == "esp" and d is not None else regs.get(ops[1])
        if v is None:
            regs.pop(ops[0], None)
        else:
            regs[ops[0]] = v
        return (d, regs, slots, esc)
    if m == "xchg" and len(ops) == 2 and ops[0] in GPRS and ops[1] in GPRS and "esp" not in ops:
        a, b = regs.get(ops[0]), regs.get(ops[1])
        for r, v in ((ops[0], b), (ops[1], a)):
            if v is None:
                regs.pop(r, None)
            else:
                regs[r] = v
        return (d, regs, slots, esc)
    if m == "lea" and ops and ops[0] in GPRS and ops[0] != "esp":
        mm = re.match(rf"^\[(esp|ebp|e[a-d]x|e[sd]i)(?: ([+-]) {IMM})?\]$", ops[1])
        f = frame_of(mm.group(1)) if mm else None
        if f is not None:
            off = f + (int(mm.group(3), 0) * (-1 if mm.group(2) == "-" else 1) if mm.group(3) else 0)
            if not region_ok(off):
                escape(None)  # between the regions: an address of anything
                regs.pop(ops[0], None)
                return (d, regs, slots, esc)
            regs[ops[0]] = ("sp", off)
            escape(off)
            return (d, regs, slots, esc)
        if any(r in ops[1] for r in GPRS if r == "esp" or _sp(regs.get(r))):
            escape(None)
    if m in ("add", "sub") and len(ops) == 2 and ops[0] in GPRS and ops[0] != "esp" \
            and _sp(regs.get(ops[0])) and re.fullmatch(IMM, ops[1]):
        off = regs[ops[0]][1] + int(ops[1], 0) * (1 if m == "add" else -1)
        if not region_ok(off):
            escape(None)
            regs.pop(ops[0], None)
            return (d, regs, slots, esc)
        regs[ops[0]] = ("sp", off)
        escape(off)
        return (d, regs, slots, esc)
    for f in w:
        regs.pop(f, None)
    return (d, regs, slots, esc)


def _infer_esp(states, ctx, insn_at, succ_of, read, depth):
    """{node: esp after it}, for the instructions whose effect on esp is not known (an indirect
    call, a call whose callee's ret_n is not known, `mov esp, ebp` with ebp not tracked): from a
    backward pass from the rets (esp 0 at each: a function returns through its own return
    address) over instructions whose effect on esp is known. A call must not lower esp."""
    if not ctx["unknown"]:
        return {}
    delta, succs = {}, {}
    for n in states:
        ins = insn_at(n)
        succs[n] = succ_of(n, ins) or []
        t, m = ins.text, ins.mnemonic
        if ins.flow == "ret":
            delta[n] = "ret" if m.startswith("ret") else None
        elif ins.call:
            delta[n] = finfo(read, ins.targets[0], depth + 1).ret_n if ins.targets else None
            delta[n] = None if n in ctx["unknown"] else delta[n]
        elif m == "push":
            delta[n] = -4
        elif m == "pop":
            delta[n] = 4
        elif ins.barrier and ins.flow is None:
            delta[n] = None
        elif "esp" in ins.w:
            mm = re.match(rf"^(add|sub) esp, {IMM}$", t)
            delta[n] = int(mm.group(2), 0) * (1 if mm.group(1) == "add" else -1) if mm else None
        else:
            delta[n] = 0
    back = {n: 0 for n, x in delta.items() if x == "ret"}
    changed = True
    while changed:
        changed = False
        for n, x in delta.items():
            if n in back or x is None or x == "ret":
                continue
            vals = {back[s] - x for s in succs[n] if s in back}
            if len(vals) == 1:
                back[n] = vals.pop()
                changed = True
    out = {}
    for n, d in ctx["unknown"].items():
        after = {back[x] for x in succs.get(n) or [] if x in back}
        if d is not None and len(after) == 1:
            k = after.pop()
            if not insn_at(n).call or (k - d >= 0 and (k - d) % 4 == 0):
                out[n] = k
    return out


_finfo = {}
_decoded = {}


def image_insn(read, a):
    key = (read, a)
    if key not in _decoded:
        md = disassembler()
        try:
            cs = next(md.disasm(read(a, 16), a), None)
        except (KeyError, IndexError, ValueError):
            cs = None
        _decoded[key] = (decode(a, (cs.mnemonic + " " + cs.op_str).strip(), read), cs.size) if cs else (None, 0)
    return _decoded[key]


def jump_table(read, a, text):
    """The targets of `jmp dword ptr [reg*4 + TABLE]` at a: the dwords from TABLE on while each
    is an address within 64 KB of the jump (every entry of a table is a label of its function,
    so this stops only past its end: extra entries only add paths, which is all a frame walk
    needs; CallGraph.body, which also takes a table's bytes for no code, bounds them by the code
    before the jump, table_bound). None for any other jump."""
    import struct
    mm = re.match(r"^jmp dword ptr \[(e[a-d]x|e[sd]i|ebp)\*4 \+ (0x[0-9a-f]+)\]$", text)
    if not mm:
        return None
    table, out = int(mm.group(2), 16), []
    while len(out) < 4096:
        try:
            raw = read(table + 4 * len(out), 4)
        except (KeyError, IndexError, ValueError):
            break
        if len(raw) < 4:
            break
        t = struct.unpack("<I", raw)[0]
        if not a - 0x10000 <= t < a + 0x10000:
            break
        out.append(t)
    return out or None


def table_bound(read, f, a, text, n, preds, readonly=None):
    """Round 7 (unit chk1, after the audit aud1): how many entries of the table of the dispatch
    `jmp dword ptr [REG*4 + TABLE]` at a (in function f, jump_table read n dwords) the code can
    reach, from the code before it; None when nothing proves a bound. preds: {address: [(p,
    'fall' | 'jump' | 'table')]}, every edge into each address of f's decoding. Backwards from a,
    every path must bound the index before anything writes it or f's entry or a call comes: a
    `cmp IDX, N` whose flags reach a `ja` not taken or a `jbe` taken (IDX <= N: N + 1 values; `jae`
    not taken, `jb` taken: N), with no other flags write between; or a write that bounds it
    (`xor IDX, IDX`, `mov IDX, imm`, `and IDX, imm`). The index may move: `mov REG, REG2`, `mov REG,
    dword ptr [ebp +- k]` (a frame slot, compared as such, with no store and no ebp write between)
    and once `movzx REG, byte ptr [REG2 + BYTES]` (the table index is a byte of BYTES at an index
    so bounded: the largest such byte + 1; BYTES must lie in a read-only section, readonly(lo, hi),
    or nothing could say the bytes the run reads are those in the image). The bound is the
    largest over the paths; more than n is no bound (the dwords past n are not labels). A barrier
    that is no jump (rdtsc, cpuid, popad, popfd, leave, enter, int, a lock prefix, an x87 control
    or MMX instruction: decode gives it no registers) ends the walk with no bound, as a call
    does (the second audit's AUD8_table_bound_barrier: rdtsc writes eax)."""
    mm = re.match(r"^jmp dword ptr \[(e[a-d]x|e[sd]i|ebp)\*4 \+ (0x[0-9a-f]+)\]$", text)
    if not mm:
        return None
    reg32 = r"(e[a-d]x|e[sd]i|ebp)"

    def writes(ins, idx):
        if idx.startswith("["):
            return "ebp" in ins.w or any(acc.write for acc in ins.mem)
        return idx in ins.w
    best, seen, work = 0, set(), [(a, mm.group(1), "idx", 0, None)]
    while work:
        st = work.pop()
        if st in seen:
            continue
        seen.add(st)
        cur, idx, phase, off, btab = st
        if len(seen) > 4000 or cur == f or not preds.get(cur):
            return None  # f's entry: the index is its caller's
        for p, kind in preds[cur]:
            ins = image_insn(read, p)[0]
            if ins is None or ins.call or (ins.barrier and ins.flow is None):
                return None  # a barrier's registers are not decoded
            nxt, count = (p, idx, phase, off, btab), None
            if kind != "fall" or ins.flow == "jcc":
                # a jump's edge, or a conditional jump not taken: it writes no register but
                # loop's ecx, and no flags
                if writes(ins, idx):
                    return None
                if phase == "idx" and ins.flow == "jcc":
                    taken = kind == "jump"
                    if (ins.mnemonic, taken) in (("ja", False), ("jbe", True)):
                        nxt = (p, idx, "cmp", 1, btab)
                    elif (ins.mnemonic, taken) in (("jae", False), ("jb", True)):
                        nxt = (p, idx, "cmp", 0, btab)
                work.append(nxt)
                continue
            if ins.flow is not None:
                return None
            t = ins.text
            if phase == "cmp":
                if "flags" in ins.w:
                    m2 = re.match(r"^cmp (.+), (0x[0-9a-f]+|\d+)$", t)
                    if not m2 or m2.group(1) != (f"dword ptr {idx}" if idx.startswith("[") else idx):
                        return None
                    count = int(m2.group(2), 0) + off
                elif writes(ins, idx):
                    return None
            elif writes(ins, idx):
                if idx.startswith("["):
                    m2 = re.match(rf"^mov dword ptr {re.escape(idx)}, {reg32}$", t)
                    if not m2:
                        return None
                    nxt = (p, m2.group(1), phase, off, btab)
                elif re.match(rf"^movzx {idx}, byte ptr \[{reg32} \+ (0x[0-9a-f]+)\]$", t) and btab is None:
                    m2 = re.match(rf"^movzx {idx}, byte ptr \[{reg32} \+ (0x[0-9a-f]+)\]$", t)
                    nxt = (p, m2.group(1), phase, off, int(m2.group(2), 16))
                elif re.match(rf"^mov {idx}, {reg32}$", t):
                    nxt = (p, t.split(", ")[1], phase, off, btab)
                elif re.match(rf"^mov {idx}, dword ptr (\[ebp [+-] (0x[0-9a-f]+|\d+)\])$", t):
                    nxt = (p, t.split("dword ptr ")[1], phase, off, btab)
                elif t in (f"xor {idx}, {idx}", f"sub {idx}, {idx}"):
                    count = 1
                elif re.match(rf"^(mov|and) {idx}, (0x[0-9a-f]+|\d+)$", t):
                    count = int(t.split(", ")[1], 0) + 1
                else:
                    return None
            if count is None:
                work.append(nxt)
                continue
            if count > 4096:
                return None
            if btab is not None and count:
                if readonly is None or not readonly(btab, btab + count):
                    return None  # bytes the program may rewrite
                try:
                    raw = read(btab, count)
                except (KeyError, IndexError, ValueError):
                    return None
                if len(raw) < count:
                    return None
                count = max(raw) + 1
            best = max(best, count)
    return best if 0 < best <= n else None


def image_succ(read):
    def succ(a, ins):
        size = image_insn(read, a)[1]
        if ins.flow == "ret" or ins.mnemonic in ("int3", "hlt", "ud2"):
            return []
        if ins.flow in ("jmp", "jcc"):
            if not ins.targets:
                return jump_table(read, a, ins.text) if ins.flow == "jmp" else None
            return [ins.targets[0]] + ([a + size] if ins.flow == "jcc" else [])
        if ins.flow in ("unknown", "data"):
            return None
        return [a + size]
    return succ


def finfo(read, addr, depth=0):
    """FrameInfo of the function at addr in an image, from its code (frame_walk; a call inside
    it uses its callee's, recursively; a cycle or more than 40 levels: nothing known)."""
    key = (read, addr)
    if key in _finfo:
        return _finfo[key]
    _finfo[key] = FrameInfo()  # recursion
    if depth > 40:
        return _finfo[key]
    fi = frame_walk(addr, lambda a: image_insn(read, a)[0], image_succ(read), read, depth)
    _finfo[key] = fi
    return fi


def side_frame(side):
    """FrameInfo of one side's listing (by line), computed once."""
    if getattr(side, "_frame", None) is None:
        def insn_at(k):
            ins = side.insns[k]
            return None if ins.why_barrier == "not decodable" else ins
        side._frame = frame_walk(0, insn_at, lambda k, ins: successors(side, k), side.read)
    return side._frame


def call_effects(side, ins):
    """(reads, must-write, preserves) of a call's callee: the registers it may read, those it
    writes whole on every path, and those holding their entry values at its every ret. From its
    code for a direct call (callee_live_in, callee_must_write, finfo); an indirect call reads ecx
    and edx (thiscall, fastcall), writes eax, ecx and edx and preserves ebx, esi, edi and ebp
    (the standard convention: MSVC gives a custom convention only to a static whose address is
    never taken, which is never called indirectly)."""
    if ins.targets:
        t = ins.targets[0]
        return set(callee_live_in(side.read, t)), set(callee_must_write(side.read, t)), \
            set(finfo(side.read, t).preserved)
    return {"ecx", "edx"}, set(), set(CALLEE_SAVED)


def successors(side, k):
    """The lines control can go to after line k: a list, or None when not known."""
    ins = side.insns[k]
    n = len(side.insns)
    if ins.flow == "unknown":
        return None
    if ins.flow in ("ret", "data"):
        return []
    if ins.flow in ("jmp", "jcc"):
        t = side.target_idx[k]
        if t is None:
            if k in side.dispatches:
                return sorted(side.table_labels)
            return None
        return [t] + ([k + 1] if ins.flow == "jcc" and k + 1 < n else [])
    return [k + 1] if k + 1 < n else None


COMMUTATIVE = {"add", "adc", "and", "or", "xor", "imul", "test"}


def whole(fams):
    """Every part of each register family."""
    return {(f, q) for f in fams for q in (0, 1, 2)}


def tok_parts(tok):
    """(family, the parts it names) for a register token: eax (0, 1, 2), ax (0, 1), al (0,), ah (1,)."""
    fam, k = REG_PART[tok]
    return fam, PARTS[k]


def line_sem(oi, ri, ot, rt, j, mode=None):
    """One pair of lines as one operation on both sides: (groups, writes_o, writes_r), or None
    when our line is not the orig line with registers renamed. groups: the reads, a list of
    (pairs, commutative); a pair (orig family, our family, parts) says our register part must
    hold orig's value; a commutative group of two may match either way round (`add esi, edi`
    for `add edi, esi`: the sum is the same; `[ecx + edx + 4]` for `[edx + ecx + 4]`: the same
    address). writes_*: {register part: ("copy", the part of that side it copies) or ("res",
    key)}: two parts that receive results with the same key hold the same value, as both
    sides compute the same operation of the same values. mode: "identity" (a swap pattern
    verify_pattern proved, given every register in place), "save" (both lines push a
    register's entry value into a slot only its restore reads: no read), "restore" (both pop
    it back: the register's entry value, the same only if it is the same register), "dead"
    (round 8, B: both push a value the next line overwrites unread, dead_push: no read)."""
    if mode == "identity":
        if oi.w & GPRSET != ri.w & GPRSET or oi.pw != ri.pw:
            return None
        groups = [([(f, f, (q,))], False) for f, q in sorted(oi.pr | ri.pr)]
        wo = {x: ("res", (j, "id", x)) for x in oi.pw}
        return groups, wo, dict(wo)
    if oi.barrier != ri.barrier or oi.call != ri.call or oi.flow != ri.flow:
        return None
    if oi.r - GPRSET != ri.r - GPRSET or oi.w - GPRSET != ri.w - GPRSET:
        return None
    if mode in ("save", "restore", "dead"):
        mo, ro = ot.split(" ", 1)[1].strip(), rt.split(" ", 1)[1].strip()
        esp = [([("esp", "esp", (0, 1, 2))], False)]
        imp = {x: ("res", (j, "imp", x)) for x in whole(("esp",))}
        if mode in ("save", "dead"):
            return esp, dict(imp), dict(imp)
        return (esp, {**imp, **{(mo, q): ("res", ("restore", mo, q)) for q in (0, 1, 2)}},
                {**imp, **{(ro, q): ("res", ("restore", ro, q)) for q in (0, 1, 2)}})
    pairs = reg_pairs(ot, rt)
    if pairs is None:
        return None
    if oi.flow in ("jmp", "jcc", "ret", "data"):
        # a branch reads the registers it names (`jmp eax`, `jmp [ecx*4 + table]`), writes none
        # (jecxz reads ecx, loop also counts it down)
        groups = [([(f, g, (0, 1, 2))], False) for f, g in pairs]
        if oi.mnemonic in ("jecxz", "jcxz") or (oi.mnemonic or "").startswith("loop"):
            groups.append(([("ecx", "ecx", (0, 1, 2))], False))
            if oi.mnemonic.startswith("loop"):
                w = {x: ("res", (j, "imp", x)) for x in whole(("ecx",))}
                return groups, w, dict(w)
        return groups, {}, {}
    if oi.barrier:
        # Any other barrier (leave, a lock-prefixed or x87 control instruction...): its register
        # effects are not decoded: the same text and every register in place (check_texts).
        return ([], {}, {}) if ot == rt else None
    toks_o, toks_r = REG_TOKEN.findall(ot), REG_TOKEN.findall(rt)
    pieces = REG_TOKEN.split(ot)
    m = oi.mnemonic
    ops_text = ot.split(" ", 1)[1] if " " in ot else ""
    operands = ops_text.split(", ") if ops_text else []
    # each token: ("addr", bracket number) or ("op", explicit operand number)
    roles, depth, bracket, outside = [], 0, -1, 0
    for n, piece in enumerate(pieces):
        if n % 2 == 0:
            for ch in piece:
                if ch == "[":
                    depth += 1
                    bracket += 1
                elif ch == "]":
                    depth -= 1
            continue
        if depth > 0:
            roles.append(("addr", bracket))
            continue
        if outside >= len(oi.reg_ops) or outside >= len(ri.reg_ops) or oi.reg_ops[outside] != ri.reg_ops[outside]:
            return None
        roles.append(("op", outside))
        outside += 1
    if outside != len(oi.reg_ops) or outside != len(ri.reg_ops):
        return None
    groups, wo, wr = [], {}, {}
    expl_o, expl_r = set(), set()
    brackets = {}
    for k, (role, b) in enumerate(roles):
        fo, po = tok_parts(toks_o[k])
        fr, pr_ = tok_parts(toks_r[k])
        expl_o |= {(fo, q) for q in po}
        expl_r |= {(fr, q) for q in pr_}
        if role == "addr":
            brackets.setdefault(b, []).append(k)
    for b, ks in brackets.items():
        text_b = re.findall(r"\[[^\]]*\]", ot)[b] if b < len(re.findall(r"\[[^\]]*\]", ot)) else ""
        prs = [(REG_PART[toks_o[k]][0], REG_PART[toks_r[k]][0], (0, 1, 2)) for k in ks]
        if len(prs) == 2 and "*" not in text_b:
            groups.append((prs, True))  # base + index, scale 1: the same address either way
        else:
            groups += [([x], False) for x in prs]
    op_ks = [k for k, (role, _) in enumerate(roles) if role == "op"]
    zero = m in ("xor", "sub") and len(op_ks) == 2 and toks_o[op_ks[0]] == toks_o[op_ks[1]] \
        and toks_r[op_ks[0]] == toks_r[op_ks[1]] and len(operands) == 2
    reads = []
    for k in op_ks:
        rd, wrt = oi.reg_ops[roles[k][1]]
        if rd and not zero:
            fo, po = tok_parts(toks_o[k])
            reads.append((fo, REG_PART[toks_r[k]][0], po))
    if m in COMMUTATIVE and len(op_ks) == 2 and len(reads) == 2 and len(operands) == 2 \
            and all(o in REG_PART for o in operands):
        groups.append((reads, True))
    else:
        groups += [([x], False) for x in reads]
    # writes
    copy_src = {}  # dest token -> [(dest part, source token, source part)]
    if m in ("mov", "movzx", "movsx") and len(operands) == 2 and len(op_ks) == 2 and operands[1] in REG_PART:
        (_, pd), (_, ps) = tok_parts(toks_o[op_ks[0]]), tok_parts(toks_o[op_ks[1]])
        dest_parts = pd if m == "mov" else (0, 1, 2)
        copy_src[op_ks[0]] = [(dp, op_ks[1], sp) for dp, sp in zip(dest_parts, ps)]
    if m == "xchg" and len(operands) == 2 and len(op_ks) == 2 and all(o in REG_PART for o in operands):
        (_, pa), (_, pb) = tok_parts(toks_o[op_ks[0]]), tok_parts(toks_o[op_ks[1]])
        copy_src[op_ks[0]] = [(x, op_ks[1], y) for x, y in zip(pa, pb)]
        copy_src[op_ks[1]] = [(y, op_ks[0], x) for x, y in zip(pa, pb)]
    for k in op_ks:
        _, wrt = oi.reg_ops[roles[k][1]]
        if not wrt:
            continue
        fo, po = tok_parts(toks_o[k])
        fr, pr_ = tok_parts(toks_r[k])
        copies = {dp: (src, sp) for dp, src, sp in copy_src.get(k, [])}
        for qo, qr in zip(po, pr_):
            if qo in copies:
                src, sp = copies[qo]
                wo[(fo, qo)] = ("copy", (REG_PART[toks_o[src]][0], sp))
                wr[(fr, qr)] = ("copy", (REG_PART[toks_r[src]][0], sp))
            else:
                wo[(fo, qo)] = wr[(fr, qr)] = ("res", (j, k, qo))
        if m in ("movzx", "movsx") and k == op_ks[0]:
            for q in (0, 1, 2):
                if (fo, q) not in wo:
                    wo[(fo, q)] = wr[(fr, q)] = ("res", (j, k, q))
    if oi.call:
        return groups, {}, {}  # the callee's reads and writes: check_texts
    # implicit registers (not named in the text) keep their names
    imp_ro, imp_rr = oi.pr - expl_o, ri.pr - expl_r
    imp_wo, imp_wr = oi.pw - set(wo), ri.pw - set(wr)  # an address register may be written (movsd)
    if imp_ro != imp_rr or imp_wo != imp_wr:
        return None
    groups += [([(f, f, (q,))], False) for f, q in sorted(imp_ro)]
    for x in imp_wo:
        wo[x] = wr[x] = ("res", (j, "imp", x))
    # every part written per the decoding is accounted for
    if not set(wo) >= oi.pw or not set(wr) >= ri.pw:
        return None
    if {f for f, _ in wo} != oi.w & GPRSET or {f for f, _ in wr} != ri.w & GPRSET:
        return None
    return groups, wo, wr


PUSH_R32 = re.compile(r"^push (eax|ebx|ecx|edx|esi|edi|ebp)$")
# The stores dead_push takes for a certain, whole write of their memory operand: a plain move and
# the x87 stores (with the x87 exceptions masked, an assumption below: masked, an invalid
# operation, an overflow or an underflow still stores a result, the indefinite, an infinity or a
# denormal). Not a store that writes on a condition (an AVX-512 writemask, `{k}`; xsave's
# EDX:EAX mask; vmaskmov) nor a read-modify-write (the audit of round 8, aud2). movd names an xmm or
# mm register, SSE or MMX code, so decode() makes it a barrier and dead_push never takes it.
DEAD_PUSH_STORES = {"mov", "fst", "fstp", "fist", "fistp", "fisttp", "movd"}


def dead_push(side, k):
    """Round 8, B: is line k a `push r32` whose value nothing can read? The next instruction
    (line k + 1, at the next byte: the one-byte push falls through to it) is a store in
    DEAD_PUSH_STORES (no writemask) whose one access, by decode(), writes the four bytes at
    [esp], the slot the push wrote, and reads no memory: MSVC's `push ecx; fstp dword ptr
    [esp]`, which makes the slot of a float argument. The push then has the effect of `sub esp,
    4`; the value it stored is overwritten, unread, by the next instruction."""
    if k + 1 >= len(side.insns) or not PUSH_R32.match(side.text[k] or ""):
        return False
    ins, nxt = side.insns[k], side.insns[k + 1]
    if ins.addr is None or nxt.addr != ins.addr + 1 or ins.why_barrier or ins.flow or ins.call:
        return False
    if nxt.call or nxt.barrier or nxt.flow is not None or "esp" in nxt.w:
        return False
    if nxt.mnemonic not in DEAD_PUSH_STORES or "{" in (side.text[k + 1] or ""):
        return False
    return len(nxt.mem) == 1 and all(a.write and a.kind == "frame" and a.base == "esp" and a.index is None
                                     and a.lo == 0 and a.hi == 4 for a in nxt.mem)


def ret_need(j, O, R, p, ret_live):
    """The registers that must be in place (orig's value in the same register of ours) at the
    exit our line j: the registers the caller may read after it (ret_live: the return value's,
    or a static's callers' reads) and the callee-saved ones, except those both sides prove to
    hold their entry values there (frame_walk: then they are equal, whatever the renaming), and
    esp."""
    fo, fr = side_frame(O), side_frame(R)
    exempt = set()
    if fo.ok and fr.ok:
        exempt = set(fo.exit_pres.get(p[j], ())) & set(fr.exit_pres.get(j, ()))
    return ((set(ret_live) | CALLEE_SAVED) - exempt) | {"esp"}


def check_texts(v, O, R, p):
    """Every line pair whose text differs: a verified swap pattern, or registers renamed. A
    forward dataflow over our control flow (the same as orig's, cfg_corresponds) proves that at
    every point each live register part of orig's lines in our order (which compute what orig
    does, check_moves) is held in some register part of ours: rel, {orig part: our parts}, the
    identity at the entry. A read must find its value where rel says (either way round for a
    commutative pair), a write moves it (a copy keeps the source's partners), and a value our
    line overwrites must be held elsewhere or dead in orig. At a call every register the callee
    may read must be in place, a register the callees of both sides preserve keeps its
    partners, and any other live after it must be in place before it (the callee's effects are
    then the same); at a ret the registers ret_need gives, and where the flow is not known, every
    register."""
    n = len(R.text)
    diff = [j for j in range(n) if O.text[p[j]] != R.text[j]]
    if not diff:
        return
    ret_live = v.ret_live if v.ret_live is not None else GPRSET
    proven = set()
    for j in diff:
        if j not in proven:
            proven |= verify_pattern(O, R, p, j) or verify_fld_pattern(O, R, p, j) or set()
    oi = [O.insns[p[j]] for j in range(n)]
    fo, fr = side_frame(O), side_frame(R)
    sems, callee = [], {}
    for j in range(n):
        ins, rins = oi[j], R.insns[j]
        mode = "identity" if j in proven else None
        if mode is None and fo.ok and fr.ok:
            if p[j] in fo.saves and j in fr.saves and ins.mnemonic == rins.mnemonic == "push":
                mode = "save"
            elif p[j] in fo.restores and j in fr.restores and ins.mnemonic == rins.mnemonic == "pop":
                mode = "restore"
        if mode is None and j + 1 < n and p[j + 1] == p[j] + 1 and dead_push(O, p[j]) and dead_push(R, j):
            mode = "dead"  # round 8, B: a push whose slot the next line overwrites (MSVC's slot for an argument)
        sem = line_sem(ins, rins, O.text[p[j]], R.text[j], j, mode)
        if sem is None:
            v.rejects.append(f"orig {where(O, p[j])} `{O.text[p[j]]}` and ours {where(R, j)} `{R.text[j]}`: "
                             f"not a renaming of registers")
            return
        sems.append(sem)
        if ins.call:
            (ro, wo, po), (rr, wr_, pr_) = call_effects(O, ins), call_effects(R, rins)
            callee[j] = ((ro | rr) - {"esp"}, (wo & wr_) - {"esp"}, po - {"esp"}, pr_ - {"esp"})
    succ = [successors(R, j) for j in range(n)]
    tail = {}
    for j in range(n):
        ins = oi[j]
        if ins.flow == "jmp" and ins.targets and succ[j] is None and R.insns[j].targets \
                and O.target_idx[p[j]] is None and R.target_idx[j] is None:
            # a tail call: the callee's reads, and what the caller may read after its ret
            (ro, wo, _), (rr, wr_, _) = call_effects(O, ins), call_effects(R, R.insns[j])
            tail[j] = whole(((ro | rr) | ((set(ret_live) | CALLEE_SAVED) - (wo & wr_))) | {"esp"})
            succ[j] = []
    use, kill = [], []
    for j in range(n):
        ins = oi[j]
        groups, wo, _ = sems[j]
        reads = {(f, q) for prs, _ in groups for f, _, qs in prs for q in qs}
        if j in tail:
            use.append(tail[j] | reads)
            kill.append(set())
        elif ins.flow == "ret" and (ins.mnemonic or "").startswith("ret"):
            use.append(whole(ret_need(j, O, R, p, ret_live)) | reads)
            kill.append(set())
        elif ins.flow == "unknown" or (ins.barrier and ins.flow is None) or succ[j] is None:
            use.append(whole(GPRSET))
            kill.append(set())
        elif ins.call:
            use.append(whole(callee[j][0] | {"esp"}) | reads)
            kill.append(whole(callee[j][1]))
        else:
            use.append(reads)
            kill.append(set(wo))

    def outset(j, live_in):
        if succ[j] is None:
            return whole(GPRSET)
        return set().union(*[live_in[t] for t in succ[j]]) if succ[j] else set()
    live_in = [set() for _ in range(n)]
    changed = True
    while changed:
        changed = False
        for j in range(n - 1, -1, -1):
            new = use[j] | (outset(j, live_in) - kill[j])
            if new != live_in[j]:
                live_in[j] = new
                changed = True
    live_out = [outset(j, live_in) for j in range(n)]
    rel = {0: {x: {x} for x in live_in[0]}}
    work = [0]
    if O.unknown_labels or R.unknown_labels:
        # an indirect jump with no table may reach any line, with every register in place
        rel = {t: {x: {x} for x in live_in[t]} for t in range(n)}
        work = list(range(n))
    else:
        # Round 6, the final audit's F2: the lines the walk from line 0 cannot reach (an SEH
        # filter or handler, a catch block, a continuation: the runtime enters them) are checked
        # too, each stretch from its first line (and each label in it) with every register in
        # place. Padding (is_padding on both sides, never entered: a runtime entry is a label
        # after it) and the tables are not run.
        seen, todo = {0}, [0]
        while todo:
            for t in succ[todo.pop()] or ():
                if t not in seen:
                    seen.add(t)
                    todo.append(t)
        pad = {j for j in range(n) if j not in seen and is_padding(R.insns[j]) and is_padding(oi[j])}
        for j in range(n):
            if j in seen or j in pad or R.insns[j].flow == "data" or oi[j].flow == "data":
                continue
            prev = j - 1
            if prev < 0 or prev in pad or succ[prev] is None or j not in succ[prev] or j in R.labels \
                    or p[j] in O.labels:
                rel[j] = {x: {x} for x in live_in[j]}
                work.append(j)

    def name(x):
        f, q = x
        return f"{f}[{('0-7', '8-15', '16-31')[q]}]"

    def say(j, what):
        v.rejects.append(f"at ours {where(R, j)} `{R.text[j]}` (orig {where(O, p[j])} `{O.text[p[j]]}`): {what}")

    def holds(f, x, y):
        return y in f.get(x, ())

    while work:
        j = work.pop()
        f = rel[j]
        groups, wo, wr = sems[j]
        for prs, comm in groups:
            ok = all(holds(f, (a, q), (b, q)) for a, b, qs in prs for q in qs)
            if not ok and comm and len(prs) == 2:
                (a1, b1, q1), (a2, b2, q2) = prs
                ok = q1 == q2 and all(holds(f, (a1, q), (b2, q)) and holds(f, (a2, q), (b1, q)) for q in q1)
            if not ok:
                a, b, qs = next((a, b, qs) for a, b, qs in prs if not all(holds(f, (a, q), (b, q)) for q in qs))
                bad = next((a, q) for q in qs if not holds(f, (a, q), (b, q)))
                held = '/'.join(sorted({y[0] if len(qs) == 3 else name(y) for y in f.get(bad, ())})) or 'no register'
                what = (a, b) if len(qs) == 3 else (name(bad), name((b, bad[1])))
                say(j, f"orig's {what[0]} is not in our {what[1]} (ours holds it in {held})")
                return
        ins = oi[j]
        exit_ = j in tail or (ins.flow == "ret" and (ins.mnemonic or "").startswith("ret"))
        other_barrier = ins.barrier and ins.flow is None
        if exit_ or other_barrier or ins.flow == "unknown" or succ[j] is None:
            need = tail[j] if j in tail else use[j] if exit_ else whole(GPRSET) & set(f) \
                if other_barrier else set(f)
            bad = sorted(x for x in need if not holds(f, x, x))
            if bad:
                what = 'tail call' if j in tail else 'ret' if exit_ else 'barrier' if other_barrier else 'unknown flow'
                say(j, f"a {what} sees orig's {'/'.join(name(x) for x in bad)} in other registers of ours")
                return
            if succ[j] is None or not succ[j]:
                continue
            out = {x: {x} for x in live_out[j]}
        elif ins.call:
            reads_c, mw, po, pr_ = callee[j]
            bad = sorted(x for x in whole(reads_c) if x in live_in[j] and not holds(f, x, x))
            if bad:
                say(j, f"a call sees orig's {'/'.join(name(x) for x in bad)} in other registers of ours "
                       f"(the callee may read them)")
                return
            out = {}
            for x in sorted(live_out[j]):
                h = {y for y in f.get(x, ()) if x[0] in po and y[0] in pr_}
                if x[0] in mw or holds(f, x, x):
                    h.add(x)
                if not h:
                    say(j, f"orig's {name(x)}, live after the call, is in other registers of ours and the "
                           f"callees do not both preserve them")
                    return
                out[x] = h
        else:
            out = {}
            for x in sorted(live_out[j]):
                if x in wo:
                    d = wo[x]
                    h = {y for y, e in wr.items() if e == d and d[0] == "res"}
                    if d[0] == "copy":
                        src = f.get(d[1], set())
                        h |= {y for y in src if y not in wr}
                        h |= {y for y, e in wr.items() if e[0] == "copy" and e[1] in src}
                else:
                    src = f.get(x, set())
                    h = {y for y in src if y not in wr}
                    h |= {y for y, e in wr.items() if e[0] == "copy" and e[1] in src}
                if not h:
                    say(j, f"orig's {name(x)}, live, is overwritten in ours")
                    return
                out[x] = h
        for t in succ[j]:
            cand = {x: out[x] for x in live_in[t]}
            if t not in rel:
                rel[t] = cand
                work.append(t)
                continue
            merged = {x: rel[t][x] & cand[x] for x in live_in[t]}
            empty = sorted(x for x, h in merged.items() if not h)
            if empty:
                v.rejects.append(f"at ours {where(R, t)} `{R.text[t]}`: orig's {name(empty[0])} arrives in "
                                 f"different registers of ours along different paths")
                return
            if merged != rel[t]:
                rel[t] = merged
                work.append(t)


def clean(text):
    """Our listing line without the source reference reccmp appends for printing
    (`{instruction} \\t(file.c:12)`, functions.py _print_recomp_instruction)."""
    k = text.find(" \t(")
    return text[:k] if k >= 0 else text


def lines_of(inst, ours=False):
    return [(int(a, 16) if a else None, clean(t) if ours else t) for a, t in inst]


def readonly(img):
    """readonly(lo, hi) for an offsetmatch.Image: [lo, hi) lies in one section that is not writable."""
    def test(lo, hi):
        sec = img.section(lo)
        return bool(sec) and hi <= sec[2] and not sec[3] & 0x80000000
    return test


_sigs = {}
_sites = {}


def pdb_functions(compare):
    """{our address: (S_GPROC32 or S_LPROC32, the registers its return value takes or None)}
    from our PDB (reccmp's cvdump analysis)."""
    key = id(compare)
    if key in _sigs:
        return _sigs[key]
    T = compare.types

    def tinfo(k):
        if k.is_scalar():
            if k == 3:
                return "void", 0
            if k in (0x40, 0x41, 0x42, 0x43):
                return "float", 0
            if k >= 0x400:
                return "ptr", 4
            try:
                return "int", T.get(k).size or 4
            except Exception:  # noqa: BLE001
                return "int", 4
        o = T.from_key(k)
        t = o.get("type")
        if t == "LF_POINTER":
            return "ptr", 4
        if t == "LF_MODIFIER":
            return tinfo(o["modifies"])
        if t == "LF_ENUM":
            return tinfo(o["underlying_type"])
        return "struct", 0
    out = {}
    for node in compare.cvdump_analysis.nodes:
        se = node.symbol_entry
        if se is None or node.addr is None:
            continue
        regs = None
        try:
            kind, size = tinfo(T.from_key(se.func_type)["return_type"])
            regs = {"void": set(), "float": set(), "ptr": {"eax"}, "int": {"eax"} if size <= 4 else {"eax", "edx"},
                    "struct": {"eax", "edx"}}[kind]
        except Exception:  # noqa: BLE001
            regs = None
        out[node.addr] = (se.type, None if regs is None else frozenset(regs))
    _sigs[key] = out
    return out


def call_sites(img):
    """({target: [the addresses of `call rel32` to it]}, {target: [`jmp` or `jcc`, rel32 or rel8,
    to it]}) over an image's executable sections, at every byte offset (a false site, bytes inside
    another instruction, is told apart by CallGraph.caller)."""
    key = img
    if key in _sites:
        return _sites[key]
    import struct
    calls, jumps = {}, {}
    for name, lo, hi, ch in img.sections:
        if not ch & 0x20000020:
            continue
        data = img.read(lo, hi - lo)
        for op, dest in ((0xE8, calls), (0xE9, jumps)):
            k = data.find(bytes((op,)))
            while 0 <= k <= len(data) - 5:
                t = (lo + k + 5 + struct.unpack_from("<i", data, k + 1)[0]) & 0xFFFFFFFF
                dest.setdefault(t, []).append(lo + k)
                k = data.find(bytes((op,)), k + 1)
        for k in range(len(data) - 1):  # jmp rel8 and jcc rel8: a short tail jump
            if data[k] == 0xEB or 0x70 <= data[k] <= 0x7F:
                t = (lo + k + 2 + struct.unpack_from("<b", data, k + 1)[0]) & 0xFFFFFFFF
                jumps.setdefault(t, []).append(lo + k)
        k = data.find(b"\x0f")
        while 0 <= k <= len(data) - 6:  # jcc rel32: a conditional tail jump
            if 0x80 <= data[k + 1] <= 0x8F:
                t = (lo + k + 6 + struct.unpack_from("<i", data, k + 2)[0]) & 0xFFFFFFFF
                jumps.setdefault(t, []).append(lo + k)
            k = data.find(b"\x0f", k + 1)
    _sites[key] = (calls, jumps)
    return _sites[key]


_values = {}


def code_values(img):
    """{address in an executable section: [where its 4-byte value appears in the image]}, at every
    byte offset of every section (data, a table, an immediate, or bytes that only look like one:
    a false hit only adds)."""
    if img in _values:
        return _values[img]
    code = [(lo, hi) for _, lo, hi, ch in img.sections if ch & 0x20000020]
    out = {}
    if not code:
        _values[img] = out
        return out
    c_lo, c_hi = min(a for a, _ in code), max(b for _, b in code)
    for _, lo, hi, _ in img.sections:
        data = bytes(img.read(lo, hi - lo))
        for off in range(4):
            n = (len(data) - off) // 4
            if n <= 0:
                continue
            vals = memoryview(data[off:off + 4 * n]).cast("I")
            for k in [k for k, v in enumerate(vals) if c_lo <= v < c_hi]:
                v = vals[k]
                if any(a <= v < b for a, b in code):
                    out.setdefault(v, []).append(lo + off + 4 * k)
    _values[img] = out
    return out


def address_taken(img, addr):
    """Does addr's value appear anywhere in the image as 4 bytes (data, a relocation, an
    immediate, a table)?"""
    return addr in code_values(img)


def is_constructor(name):
    """Is name (`A::A`, `ns::A<T>::A(int)`, `std::basic_string<char,std::char_traits<char>,...>::
    basic_string<...>(char const *)`) a constructor's? MSVC returns `this` in eax. The name is
    split on `::` outside template arguments and the parameter list (round 6, the final audit's I)."""
    if not name:
        return False
    parts, depth, cur = [], 0, ""
    text = name.strip()
    k = 0
    while k < len(text):
        c = text[k]
        if c in "<(":
            depth += 1
        elif c in ">)":
            depth -= 1
        if depth == 0 and text.startswith("::", k):
            parts.append(cur)
            cur, k = "", k + 2
            continue
        cur += c
        k += 1
    parts.append(cur)

    def bare(part):
        """The identifier without its template arguments and parameter list."""
        out, d = "", 0
        for c in part:
            if c in "<(":
                d += 1
            elif c in ">)":
                d -= 1
            elif d == 0:
                out += c
        return out.strip()
    return len(parts) >= 2 and bare(parts[-1]) != "" and bare(parts[-1]) == bare(parts[-2])


UNKNOWN, FALSE = "unknown", "false"
ALLREGS = frozenset(GPRSET - {"esp"})


class CallGraph:
    """The registers a function's callers may read after it returns, in one image (round 3's rule
    1 as the re-audit corrected it). funcs: {entry: the registers its declaration returns in
    (None: every register)}. live_out(f) is the least fixpoint, over the callers above f, of
      LO(f) = base(f) | for each `call f` site s in caller g: what g reads after s before writing
              it, g's ret reading LO(g) and the callee-saved registers (callee_live_in from s+5)
                     | for each jump to f (a tail jump) from g: LO(g) and the callee-saved,
    starting from the bases and only growing (liveness is a may-property of finite paths, so the
    least fixpoint holds every register some caller can read); a site in no known function's
    code (caller: UNKNOWN) makes every register live. A site's caller is the nearest function
    entry at or below it whose code, decoded from its entry (jump tables followed, each to the
    entries the code before its dispatch bounds, table_bound, round 7; a jump to, or a fall
    into, a call target or an address whose value the image holds outside the body's own jump
    tables (round 6's G: another function's entry), or a jump out of [entry, next entry), is a
    tail jump and not followed), has an instruction starting at the site; a site strictly inside
    one of its instructions or its jump tables is no site (FALSE); anything else, or a function
    whose code can't be decoded (an indirect jump with no table, a table with no proved bound),
    is UNKNOWN."""

    def __init__(self, img, funcs):
        import bisect
        self.img, self.read, self.base = img, img.read, funcs
        self.starts = sorted(funcs)
        self._bisect = bisect
        self.bodies, self.lo = {}, {}

        def readonly(lo, hi):
            return any(a <= lo and hi <= b and not ch & 0x80000000 for _, a, b, ch in img.sections)
        self.readonly = readonly

    def body(self, f):
        if f in self.bodies:
            return self.bodies[f]
        i = self._bisect.bisect_right(self.starts, f)
        hi = self.starts[i] if i < len(self.starts) else f + 0x100000
        calls, _ = call_sites(self.img)
        values = code_values(self.img)
        succ = image_succ(self.read)
        split = set()
        # Sites strictly inside an instruction (or a jump table) of this decoding: bytes that only
        # read as a call (`mov dword ptr [ebp - 0x18], 0` is C7 45 E8 00 00 00 00, its last five
        # bytes `call $+5`), no call. A target only such sites reach is no function entry.
        inner = set()
        # Round 7 (after the audit aud1): each dispatch's table, {dispatch: (TABLE, entries)}, its
        # entries bounded by the code before it (table_bound), not by how far jump_table could
        # read: the dwords past a table are the code or data after it, so read as entries they
        # would add false paths, and as table bytes a span holding real code (sites taken for no
        # call, values taken for table entries). The bounds are the least fixpoint, from below
        # (the second audit's AUD8_table_false_fixpoint: from above, the first walk followed every
        # dword read, and a false entry's code could support its own bound): a dispatch not yet
        # bounded follows no entry, each walk follows the bounds the walk before it proved, and
        # they only grow (each walk holds the one before it, so each proof holds the one before
        # it), until a walk's own edges prove the bounds it used; then, by induction over a run,
        # every index a dispatch is reached with is below its bound, and by P (the assumptions)
        # the bound is within its table. A dispatch with no proved bound leaves the function with
        # no body (every site in its range: UNKNOWN); a change of split or inner starts the
        # bounds from below again.
        bound, result = {}, None

        def inside(s, starts, tables):
            return any(starts.get(s - k, 0) > k for k in range(1, 16)) or any(lo <= s < h for lo, h in tables)
        for _ in range(1000):
            starts, work, ok = {}, [f], True
            preds, dispatch = {}, {}
            spans_t = [(lo, lo + 4 * m) for lo, m in bound.values() if m]
            held = set()  # targets not followed because a site that may be a call reaches them
            while work and ok:
                a = work.pop()
                if a in starts or not f <= a < hi:
                    continue
                ins, size = image_insn(self.read, a)
                nx = succ(a, ins) if ins is not None else None
                if nx is None:
                    ok = False
                    break
                starts[a] = size
                mm = re.match(r"^jmp dword ptr \[\w+\*4 \+ (0x[0-9a-f]+)\]$", ins.text) if not ins.targets else None
                if mm and ins.flow == "jmp":
                    dispatch[a] = (int(mm.group(1), 16), len(nx))
                    nx = nx[:bound.get(a, (0, 0))[1]]
                for t in nx:
                    if ins.flow == "jmp" and not ins.targets:
                        preds.setdefault(t, []).append((a, "table"))
                    else:
                        if ins.flow in ("jmp", "jcc") and t == ins.targets[0]:
                            preds.setdefault(t, []).append((a, "jump"))
                        if ins.flow != "jmp" and t == a + size:
                            preds.setdefault(t, []).append((a, "fall"))
                    if t != f and t in split:
                        continue  # a tail jump to, or a fall into, another function
                    if t != f and t in calls and any(s not in inner and not inside(s, starts, spans_t)
                                                     for s in calls[t]):
                        held.add(t)
                        continue  # the same: a call target (round 7, C: a real call's)
                    work.append(t)
            if not ok:
                break
            nb = {a: (lo, table_bound(self.read, f, a, image_insn(self.read, a)[0].text, n, preds, self.readonly))
                  for a, (lo, n) in dispatch.items()}
            if any(m is None or m < bound.get(a, (0, 0))[1] for a, (_, m) in nb.items()):
                # a table with no bound (none comes from a larger walk: it has these paths), or a
                # bound below the one this walk followed (the walks only grow: not expected): none
                break
            if nb != bound:
                bound = nb  # decode again with these bounds
                continue
            tables = spans_t
            # Round 7, C: a held target whose every site lies strictly inside an instruction or a
            # table of this decoding (found later in the walk than the target) is no call target:
            # decode again with those sites known (they only add code, so this ends).
            more = {s for t in held for s in calls[t] if s not in inner and inside(s, starts, tables)}
            # Round 6, the final audit's G: an address in the body that is a call target, or
            # whose value appears in the image anywhere but this body's own jump tables (data, a
            # pointer, an immediate: it may be reached through a pointer), is another function's
            # entry, not code of f: the body stops there, so its call sites are no known
            # function's (UNKNOWN) unless it is a known function itself.
            new = {a for a in starts if a != f and a in values
                   and any(not any(lo <= w < h for lo, h in tables) for w in values[a])}
            if new <= split and not more:
                result = (starts, sorted([(a + 1, a + size) for a, size in starts.items()] + tables))
                break
            split |= new
            inner |= more
            bound = {}  # another decoding: its bounds from below again
        self.bodies[f] = result
        return self.bodies[f]

    def caller(self, s):
        i = self._bisect.bisect_right(self.starts, s) - 1
        if i < 0:
            return UNKNOWN
        f = self.starts[i]
        b = self.body(f)
        if b is None:
            return UNKNOWN
        if s in b[0]:
            return f
        spans = b[1]
        k = self._bisect.bisect_right(spans, (s, 1 << 40)) - 1
        while k >= 0 and spans[k][0] > s - 0x1000:
            if spans[k][0] <= s < spans[k][1]:
                return FALSE
            k -= 1
        return UNKNOWN

    def live_out(self, f):
        if f in self.lo:
            return self.lo[f]
        calls, jumps = call_sites(self.img)
        graph, todo = {}, [f]
        while todo:
            g = todo.pop()
            if g in graph or g in self.lo:
                continue
            edges = []
            for kind, sites in (("call", calls.get(g, ())), ("jmp", jumps.get(g, ()))):
                for site in sites:
                    c = self.caller(site)
                    if c == FALSE or (c == g and kind == "jmp"):
                        continue  # no site; a jump to its own entry is a loop
                    edges.append((kind, site, c))
                    if c != UNKNOWN and c not in self.lo:
                        todo.append(c)
            graph[g] = edges
        val = {g: ALLREGS if self.base.get(g) is None else frozenset(self.base[g]) for g in graph}
        changed = True
        while changed:
            changed = False
            for g, edges in graph.items():
                if val[g] == ALLREGS:
                    continue
                new = set(val[g])
                for kind, site, c in edges:
                    use = ALLREGS if c == UNKNOWN else (self.lo[c] if c in self.lo else val[c])
                    use = frozenset(use | CALLEE_SAVED)
                    new |= callee_live_in(self.read, site + 5, 0, use) if kind == "call" else use
                new = frozenset(new & ALLREGS)
                if new != val[g]:
                    val[g], changed = new, True
        self.lo.update(val)
        return self.lo[f]


_graphs = {}


def declared_live(regs, name, taken):
    """A function's own live-out at its ret, before its callers' reads: regs, the registers its
    declaration returns in (None: not declared, every register), eax for a constructor (`this`),
    and eax and edx when its address is taken (Chris's decision, 2026-12-23: a pointer to it may
    be called as returning a value, through a cast)."""
    if regs is None:
        return None
    return frozenset(set(regs) | ({"eax"} if is_constructor(name) else set())
                     | ({"eax", "edx"} if taken else set()))


def call_graphs(compare, orig_img, ours_img):
    """(the original's CallGraph, ours) for this tree: every function reccmp knows (the report)
    and every function of our PDB, with its declared return registers plus eax for a
    constructor; a function with no declaration: every register."""
    key = (id(compare), orig_img, ours_img)
    if key in _graphs:
        return _graphs[key]
    sig = pdb_functions(compare)
    names = {}
    try:
        for e in json.load(open(ROOT / "build" / "report.json"))["data"]:
            names[int(e["address"], 16)] = (int(e["recomp"], 16) if e.get("recomp") else None, e.get("name"))
    except (OSError, ValueError, KeyError):
        pass

    oaddr = {r: a for a, (r, n) in names.items() if r is not None}

    def base(recomp, name, orig):
        taken = (orig is not None and address_taken(orig_img, orig)) or \
            (recomp is not None and address_taken(ours_img, recomp))
        return declared_live((sig.get(recomp) or (None, None))[1], name, taken)
    orig_funcs = {a: base(r, n, a) for a, (r, n) in names.items()}
    rname = {r: n for r, n in names.values() if r is not None}
    ours_funcs = {r: base(r, rname.get(r), oaddr.get(r)) for r in sig}
    _graphs[key] = (CallGraph(orig_img, orig_funcs), CallGraph(ours_img, ours_funcs))
    return _graphs[key]


def ret_live_out(compare, orig_img, ours_img, orig_addr, recomp_addr):
    """The registers a caller may read after the function returns (Chris's decision,
    2026-12-22, "Refine, then re-audit", as its re-audit corrected it): for every function,
    whatever its linkage and whether or not its address is taken, the registers its declaration
    returns in (void and float none, eax for an integer or pointer, edx:eax for 8 bytes, both
    for a struct), eax for a constructor (`this`), and what the original's callers, and ours',
    read after it returns (CallGraph.live_out), and eax and edx for a function whose address is
    taken in either image (declared_live; Chris's decision, 2026-12-23). A function our PDB does
    not declare: every register. The callee-saved registers are added by ret_need."""
    og, rg = call_graphs(compare, orig_img, ours_img)
    if og.base.get(orig_addr) is None or rg.base.get(recomp_addr) is None:
        return None
    out = og.live_out(orig_addr) | rg.live_out(recomp_addr)
    return None if out >= ALLREGS else frozenset(out)


class Checker:
    """relocsafe for this tree: reccmp's Compare (tools/offsetmatch.reccmp_compare) and both images."""

    def __init__(self):
        sys.path.insert(0, str(ROOT / "tools"))
        import offsetmatch
        self.compare = offsetmatch.reccmp_compare()
        self.orig = offsetmatch.Image(offsetmatch.ORIG)
        self.ours = offsetmatch.Image(offsetmatch.RECOMP)

    def verdict(self, addr, report_effective=None):
        res = self.compare.compare_address(addr)
        if res is None or res.rdiff is None:
            v = Verdict()
            v.problems.append("reccmp gives no comparison")
            return v
        live = ret_live_out(self.compare, self.orig, self.ours, res.orig_addr, res.recomp_addr)
        v = check(res.rdiff.codes, lines_of(res.rdiff.orig_inst), lines_of(res.rdiff.recomp_inst, True),
                  self.orig.read, self.ours.read, readonly(self.orig), readonly(self.ours), live)
        if v.effective != bool(res.is_effective_match) or \
                (report_effective is not None and v.effective != bool(report_effective)):
            v.problems.append(f"recomputed effective flag {v.effective} differs from reccmp's "
                              f"{res.is_effective_match} / the report's {report_effective}")
        return v


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("addrs", nargs="*")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--report", default=str(ROOT / "build" / "report.json"))
    ap.add_argument("--out")
    ap.add_argument("-v", action="store_true", help="list every relocation and what it passes")
    args = ap.parse_args()
    ch = Checker()
    entries = {int(e["address"], 16): e for e in json.load(open(args.report))["data"]}
    if args.all:
        addrs = sorted(a for a, e in entries.items() if e.get("effective") and e["matching"] != 1.0)
    else:
        addrs = [int(a, 16) for a in args.addrs]
    out = open(args.out, "w") if args.out else sys.stdout
    n_safe = n_moves = 0
    for a in addrs:
        e = entries.get(a, {})
        v = ch.verdict(a, e.get("effective"))
        n_moves += bool(v.relocs)
        if v.safe:
            n_safe += 1
        if args.v or not args.all or not v.safe:
            state = "safe" if v.safe else ("not effective" if not v.effective and not v.problems else "REJECTED")
            print(f"{a:#x} {e.get('name', '?')} {state}: {len(v.relocs)} relocations", file=out)
            for p in v.problems:
                print(f"    problem: {p}", file=out)
            for r in v.rejects:
                print(f"    {r}", file=out)
            if args.v or not v.safe:
                print(f"    frame: orig {'ebp' if v.sides[0].ebp_frame else 'esp'}"
                      f"{', address taken' if v.sides[0].escaped else ''}; ours "
                      f"{'ebp' if v.sides[1].ebp_frame else 'esp'}{', address taken' if v.sides[1].escaped else ''}"
                      if v.sides else "    (not decoded)", file=out)
            if args.v:
                for (i, d, j, jdel), (op, rp) in zip(v.relocs, v.passes):
                    print(f"    reloc orig line {i} -> before {d}, ours line {j} (diff place {jdel}); "
                          f"passes {len(op)} / {len(rp)}", file=out)
    if args.all:
        print(f"{len(addrs)} reccmp-effective functions, {n_moves} with relocations, {n_safe} safe, "
              f"{len(addrs) - n_safe} rejected", file=out)


if __name__ == "__main__":
    sys.exit(main())
