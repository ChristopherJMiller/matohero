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
Round 9 (unit cs1, 2026-12-29: frame_walk sharpened for tools/dfequiv.py's CALLEE_SAVED, which takes
a direct callee's kept registers from FrameInfo.preserved, the maintainer's decision 153; and a hole
of decode() found on the way):
  M.  movsx is no string instruction. STRING_OP and FLAG_READERS ended a string instruction's
      mnemonic in `\\w*`, so movsx matched: its memory operand was a "str" access through esi and
      edi, never a frame access, and may_alias let a store to [esp + 4] move past `movsx edx, word
      ptr [esp + 4]` while the frame had not escaped (CS_movsx_slot_swap: safe before, rejected now;
      CS_movsx_slot_control, a store to another slot, stays safe); frame_walk did not see such a
      load read a slot either. Both now end in the element size ([bwdq]?), and an instruction with
      an xmm operand (SSE's movsd and cmpsd) is none.
  S.  frame_walk decodes SSE code. An SSE instruction is a barrier to the reordering check (round
      8, Chris's decision), which decode() gives no registers and no memory operands, and the walk
      gave up at any barrier it does not model: a function with one SSE instruction (`movaps xmm0,
      xmmword ptr [eax]` in 0x4074b0, 0x425f80, 0x4a4510, 0x4aaea0, 0x4ae5a0 and 0x401000) had no
      FrameInfo, so it kept no register and its arguments were unknown. The walk now takes such an
      instruction as decode(sse=True) gives it (_walk_insn), the decoding of SSE code before the
      decision: its general registers (cvttss2si, movd, pextrw, movmskps write one) and memory
      operands (an xmm store into a saved slot clobbers it); MMX, AVX and the ordering SSE
      instructions stay barriers, the walk still gives up there. Nothing moves: the walk only follows
      the registers and the frame's slots. An SSE exception (not assumed masked) traps like any
      fault, which the walk already takes for every load and division; the instruction's register
      and memory effects are the same whatever its floating-point result. CS_sse_callee (rejected
      before; safe) and its controls CS_sse_writes_reg, CS_sse_store_saved_slot and
      CS_sse_movsd_saved_slot (SSE's movsd is no string instruction: an 8-byte store over the
      saved esi; rejected).
  F.  An aligned frame that allocates before it aligns. Round 7's A knew `and esp, -2^k` only
      with ebp at esp (`push ebp; mov ebp, esp; and esp`); _ftol2 (0x5b4d0c, called by eleven of
      CALLEE_SAVED's chains) does `push ebp; mov ebp, esp; sub esp, 0x20; and esp, -16`, so the walk
      lost esp at the and, and with it the saved ebp that `leave` restores. Now ebp may hold any
      entry-frame address at or above the and's d (a); and an access at or above the aligned origin
      A, which round 7 took for an access anywhere, is placed: A is (esp0 + a) & -2^k, at most
      mask = 2^k - 1 bytes below esp0 + a, so the byte A + c is one of the entry frame's esp0 + a -
      mask + c .. esp0 + a + c, and the access [A + lo, A + hi) marks or clobbers (not exactly) the
      entry slots in [a - mask + lo, a + hi), and exactly the aligned slots below A it covers. (The
      entry slots below a are already forgotten while esp is in the aligned region.) _ftol2's
      accesses, [esp] .. [esp + 0x1b] with a = -0x24, end at or below esp0 - 8: below its saved ebp.
      CS_aligned_after_sub (rejected before; safe) and CS_aligned_after_sub_reaches_save (a store at
      A + 0x24, esi's slot when esp0 - 0x28 is 16-aligned: rejected). The and's mask may be any
      power of two: the pattern wanted its last hex digit 0, so `and esp, -8` (35 functions in each
      image, 0x553070 among CALLEE_SAVED's) lost esp (CS_aligned8_callee: rejected before; safe).
  R.  A string instruction's access is placed through its own register: decode() gives `rep
      movsd`'s read of [esi] the base esi and its write of [edi] the base edi, and frame_walk took
      both for accesses of no known place when either register held a frame address. Copying a
      frame buffer out through a pointer (0x497520, 0x5aafe0) clobbered every slot, the saved
      registers' too; the write through edi is now one through a pointer that is no frame address
      (the escaped frame's objects). CS_string_copy_out (rejected before; safe).
  C.  A caller-cleans direct callee whose walk cannot bound its arguments (params None: an indexed
      frame access, a string copy of a frame buffer; 0x53b090, 0x4c8650, called by 0x46faa0 and
      0x4975c0) was taken to read and write every slot above esp at the call, the caller's saved
      registers too. The assumption already names its bound: for a caller-cleans call (one that
      pops nothing) the `add esp, n` right after it, which frame_walk took for indirect calls only;
      it now takes it for a direct one too. CS_callee_args_by_cleanup (rejected before; safe) and
      CS_callee_args_no_cleanup (the add after another line: rejected).
  O.  In an aligned frame, an indexed or string access, or an indexed lea, through a frame address
      whose access at index 0 lies below the aligned origin A, is in an object of the aligned region:
      every object at or above A is the entry frame's (the arguments, the return address, the
      saves, what was allocated before the and), so by C's object model the access stays below A
      and reaches no argument (the lea's pointer escapes the frame's objects, not an argument's
      address). Round 7 took it for an access anywhere, so the function's arguments were not known
      and its callers forgot every slot above esp at the call: 0x5aafe0's `rep movsd` from [esp +
      0x10] (called by 0x5a1200, under RigidMass::ApplyContactImpulse), 0x4a3ca0's `lea esi, [esp +
      edx*4 + 0x40]` (under FPSPlayer::Terrain). CS_aligned_indexed, CS_aligned_lea_indexed and
      CS_aligned_string_read (rejected before; safe), CS_aligned_indexed_above_origin and
      CS_aligned_lea_indexed_above_origin (at index 0 at or above A: rejected). O rests on C's
      object model for frames (the maintainer's decision of 2026-12-30, 156): no code reaches an
      argument from the aligned region by indexing across the unknown gap between A and the entry
      frame (`index = ebp - esp` would; the gap is not known when the code is compiled).
Round 10 (unit rs1, 2026-12-30: the holes the audit aud6b found in round 9 and before, on main too):
  H1. A frame address the walk stops following escapes. frame_walk escapes a frame address when
      it is pushed, stored, read as a value or passed to a callee that reads its register, but not
      while a register merely holds a copy of one (`mov eax, esp`), which it follows. Where it lost
      such a register without its value being replaced, a store through it went through a register
      of no known value, which reaches only the escaped frame's objects: none, so the store was seen
      nowhere. aud6b's case is a join (_frame_merge keeps a register only where the paths agree):
      G clobbers the ecx it pushed through `mov eax, esp` on one arm and was taken to keep ecx
      (AUD6_merge_lost_frame_ptr; through tools/dfequiv.py's CALLEE_SAVED, its
      CS_aud6_merge_lost_ptr). The others, found while closing it: a call whose callee neither
      reads the register (else it escaped) nor is shown to keep it, which may leave the address
      there (CS_rs1_lost_at_call; CS_rs1_lost_at_call_control: a store to a static after it stays
      safe); a part of it overwritten (`mov al, 0`: CS_rs1_partial_write), a value computed from it
      by an instruction whose text does not name it (`mul edx`'s eax: CS_rs1_derived_write), `loop`
      counting it down (CS_rs1_loop_counted), and esp copied (`mov eax, esp`, `push esp`) where the
      walk had lost esp, which `mov esp, ebp` may make known again (CS_rs1_esp_copied_while_lost);
      completed by unit rs2 (below: XE, SUB16): an xchg with esp, a register read unnamed, a part of one, an
      address left in a register at a ret.
      Each now escapes the address as frame_walk escapes any other: at its offset (the frame's
      objects at or above it, and every argument when it is one), and the whole frame where its
      offset is not known (esp copied while lost; a partial write, `loop`: the bytes below it too).
      The escape fix of aud6b's two (giving up the walk at such a join cost one counted function
      with CALLEE_SAVED off and nine with it on; escaping cost none); with every place above it
      costs none (6517, the counted, relocsafe and fragment lists unchanged). An escape at an offset
      let a pointer reach the slots at or above it, as for any escaped frame address, which EB
      below closes. A store through the lost
      address into a saved callee-saved register's slot stays unseen (AUD6_merge_lost_frame_ptr_saved
      and CS_aud6_merge_lost_ptr, reported as ASSUMES): such a pointer is to no C object, which C's
      object model for frames excludes (the maintainer's decision of 2026-12-30, 156), the assumption the
      saved-slot exemption already rests on for an indexed access or a pointer into an escaped frame.
  EB. An escaped frame address reaches the whole frame (found while closing H1). frame_walk let a
      pointer from an escaped frame address reach only the slots at or above the lowest one that
      escaped, which holds for a pointer to an object's first byte. A pointer into the middle of
      an object may be indexed back (legal C: `int a[2]`, f(&a[1]), and f writes p[-1]): G
      allocates a[2] by `push eax; push ecx` (MSVC's idiom, `pop ecx` frees it), takes &a[1] on
      one arm, and stores through it at [-1] after the join, into the slot `pop ecx` reads back,
      and was taken to keep ecx (RS1_escape_below: safe before). Now every escape reaches the whole
      frame, the merge's too since unit rs2's EBM (below), but the saved callee-saved registers'
      slots, as before (C's object model); the
      arguments, as before, only when an argument's address escapes (C's object model too: a
      local's address does not reach them, nor, as aud6b's t10 noted, a copy of the frame pointer
      indexed up to them). RS1_escape_below_control, a store to the static after the same join,
      stays safe. It costs nothing (6516, the three lists
      unchanged). RELOCSAFE_ESCAPE_ABOVE=1 gives the rule before.
  H2. The direction flag at a call. EFLAGS were one resource that a call writes and does not read
      (the assumption that no callee reads the flags at its entry), so a `cld` could move past a
      call, or a `std` before one, as two writes of EFLAGS before a whole rewrite
      (AUD6_cld_past_call, AUD6_std_before_call: the callee's `rep movsd` then copies the other way;
      safe before). The assumption is false for DF, which every string instruction reads: DF is now
      a resource of its own (decode()), written by cld and std, read by the string instructions and
      pushf, and read and written by every call, so neither moves past a call nor past the other
      (RS1_std_cld_swapped; RS1_cld_past_load, a cld moved past a load, stays safe). The status
      flags keep the rule below. No function relocsafe counts has a cld or std (aud6b: std and cld
      only in the C runtime's 0x5b4e8f and 0x5b5d10, ours 0x5b85e2 and 0x5bac24): it costs none
      (6517, the three lists unchanged).
  FR. A swapped compare's flags at a ret (unit fx4's FLAGS_AT_RET, which a ret reads). The check
      lets a verified swap (`cmp a, b; jl` for `cmp b, a; jg`) stand only where the flags are dead
      after the jump on both sides (flags_dead_after_jcc), and took a ret for a rewrite of them, so
      the swapped compare's flags reached the caller, which FLAGS_AT_RET lets read them
      (RS1_swapped_cmp_to_ret: safe before; RS1_swapped_cmp_control, a rewrite before each ret:
      safe). With FLAGS_AT_RET a ret now reads them there too. It costs one counted function,
      MenuUpdateCardWarning (0x524ea0: `cmp ecx, [eax + 0x3c]; je; mov [eax + 4], edx; ret`
      against `cmp [eax + 0x3c], ecx`; dfequiv does not prove it either, as it compares the flags
      left at a ret): 6516, put to the maintainer (round 12). RELOCSAFE_NO_FLAGS_RET=1 turns it off
      with FLAGS_AT_RET.
  FL. Flags across a call, aligned with tools/dfequiv.py (aud6b's point 3; the maintainer's
      decisions 148 and 151 there). A call was taken to write EFLAGS whole and no callee to read
      the flags it is given, for every flag, while dfequiv since FLAGS_CALL assumes it for AF only,
      taking the flags a callee may read and keep from its code. So unit fx4's FLAGS_AT_RET (the
      flags at every ret the same computation) did not hold through `xor; cmp; call G; ret` with G
      keeping the flags (AUD6_ret_flags_through_call: safe before), and a flag writer could pass a
      call whose callee reads the flags (RS1_fl_callee_reads_cf). With FLAGS_CALL a call reads
      EFLAGS when its callee may read a status flag but AF as given, and writes them whole only when
      it keeps none but AF (callee_flags: a forward walk of the callee's code, each instruction by
      dfequiv's table, ins_flags, nested calls by their callees'; a call through a pointer, `call
      eax` (RS1_fl_indirect), a callee not decoded or on a cycle of the call graph: every flag but
      AF, read and kept). dependence(), flags_dead_seq, flags_dead_after and flags_dead_after_jcc
      take a call so. It costs nothing (on top of FR: 6516, the three lists FR's).
      RELOCSAFE_NO_FLAGS_CALL=1 gives the rule before.
  CY. The callee facts the same in any order (unit mg1's point 1). finfo put an empty FrameInfo
      on the member of a cycle of the call graph a walk entered first, and cut at 41 levels, and
      kept what it found, so a function's preserved set (call_effects, and tools/dfequiv.py's
      CALLEE_SAVED, which reads it) depended on which function had been asked first: walking every
      function of the report in ascending against descending order gave another set for five of
      the original's functions and two of ours (mg1). callee_live_in and callee_must_write did the
      same with their placeholders and their cut at three levels. Now scc (Tarjan's algorithm over
      code_calls, the direct calls in the code image_succ reaches from a function, a tail jump's
      target's too: every call a walk may follow) gives each function its cycle, and finfo walks
      a function on one with every call into that cycle taken as unknown (cycle_callee: an empty
      FrameInfo, every register read), so no walk meets a function it is walking (a function
      outside the cycle cannot reach it) and no depth cut is needed; callee_flags (FL) does the
      same. callee_live_in and callee_must_write are memoised by their depth (0 to 3), each answer
      then a function of the image alone (RS1_cycle_order). The facts are sound as before: an unknown callee is
      what the placeholder stood for. It costs nothing (6516, the three lists FL's; after it no
      function's facts differ by order in either exe). RELOCSAFE_ORDER_DEPENDENT=1 gives the rule before.
Round 10's audit (unit rs2, 2026-12-30: the holes the audit aud8b found in round 10 and in the flags rules before it):
  EBM. One escape rule. EB made an escape reach the whole frame in the instruction walk, but _frame_merge, where a
      join drops a frame address one path holds (H1), kept its own escape at the offset, so a pointer from there
      indexed back went unseen (A8B_merge_escape_below: safe before). Every escape now goes through _escaped (the
      merge, the instruction walk, each of H1's places): the whole frame under ESCAPE_WHOLE, every argument where
      the address is an argument's or not known. It costs nothing (6516, the three lists unchanged).
  XE. Registers read without the walk following them. `xchg eax, esp` was a copy (the walk follows an xchg of two
      registers), so the old esp in eax escaped nowhere (A8B_xchg_esp, A8B_xchg_esp_nested; RS2_xe_xchg_order, the
      other operand order): an xchg naming esp is no copy now, and esp escapes as a value read. The family: a frame
      address in a register an instruction reads without naming it (cdq's eax, xlatb's al, sahf's ah, cmpxchg's
      accumulator, a rep prefix's and jecxz's ecx, cpuid's eax and ecx, cmpxchg8b's four, its base among them)
      escapes (RS2_xe_cmpxchg8b, CS_rs2_cmpxchg8b_base: safe before), and so does one left in a register at a ret,
      at or above the entry esp, which hands the caller a pointer into its own frame (`mov eax, esp; ret`:
      RS2_xe_ret_frame, safe before). xadd, cmpxchg with esp, bswap and xchg with memory were caught by the rules
      before (RS2_xe_xadd, RS2_xe_cmpxchg, RS2_xe_bswap, RS2_xe_xchg_mem: pins). The direct-store rule is unchanged
      (decision 156, read narrowly). It costs nothing (6516, the three lists unchanged; neither exe has a cmpxchg8b).
  SUB16. A part of a framed register is a read of the frame address: `mov dx, sp` (A8B_sub16_sp), a lea through a
      16-bit or 8-bit part, a store of one (RS2_sub16_lea, RS2_sub16_mov_mem, RS2_sub16_byte: safe before) read bits
      of a frame address that the walk took for nothing. framed_reg now takes a register by any of its names, and a
      part read escapes the whole frame. It costs nothing (6516, the three lists unchanged). SUB16 and XE now catch
      rs1's cases for H1's partial and derived writes and `loop` first; CS_rs2_partial_write_lahf,
      CS_rs2_derived_write_mul_mem and CS_rs2_string_lods pin the rules where nothing else does.
  FB. One definition of what reads and what kills the flags. flags_dead_after_jcc counted no barrier as a read (`lock
      adc` reads CF: A8B_flags_lock_adc), flags_dead_after took every barrier for a whole write, `into` (it reads OF
      and hands its handler every flag) went for nothing (A8B_flags_into), and FLAGS_AT_RET's, callee_flags' and
      flags_read_after_call's checks each had a table of their own. insn_status is now the one definition, flag by
      flag: tools/dfequiv.py's ins_flags for an instruction, callee_flags for a call, FLAGS_AT_RET for a ret, every
      flag read by a trap (into, int3, hlt, ud2), an unknown flow or a table entry; and flags_dead_from the one walk (a
      partial writer kills only the flags it defines; a jump's target followed). dependence(), flags_dead_seq,
      flags_dead_after, flags_dead_after_jcc, flags_read_after_call and callee_flags use them (RS2_fb_daa_reorder,
      RS2_fb_call_lock_adc, RS2_fl_callee_int3, RS2_fb_into_trap, RS2_fb_seq_jcc_target: rejected;
      RS2_fb_partial_kill_control: safe). It costs nothing (6516, the three lists unchanged).
  FA. Strict flags (FLAGS_STRICT). status_written took a flag the manuals leave undefined for written ("compiled code
      never reads one"), an assumption the maintainer never accepted: after a verified swap of a test's or an and's
      operands, or two flag writers exchanged, lahf or pushfd read an AF that differs (A8B_flags_af_test_lahf,
      A8B_flags_af_and_pushfd, A8B_flags_af_reorder). Now an instruction defines only the flags ins_flags says it
      does (AF tracked apart), and where a check lets the sides compute a flag otherwise, that flag must be dead: the
      flags a commutative operation leaves undefined (dfequiv's FL_UNDEF: AF after and, or, xor and test; SF, ZF, AF
      and PF after imul) after its operands exchanged (verify_pattern's mov-op swap, line_sem's commutative pair
      taken the other way round), and AF after the `test ah, M` that hides a compare's order (x87_block_same)
      (RS2_fa_comm_and_lahf, RS2_fa_comm_test_lahf, RS2_fa_comm_imul_ret, RS2_fa_x87_test_ah_pushfd,
      RS2_fa_call_test_lahf: safe before; RS2_fa_comm_add_lahf, RS2_fa_x87_test_ah_jp_control: safe). It costs
      nothing (6516, the three lists unchanged), so it is on. RELOCSAFE_FLAGS_LAX=1 gives the rule before.
Unit rs2's fixes' audit (unit rs3, 2026-12-31: the holes the audit aud9b found, and their families closed by
construction):
  IT. One instruction table. decode() took each instruction's registers, memory operands and flags from capstone's
      access lists, patched by lists of exceptions (FLAG_READERS, NO_FLAGS, KEEPS_DEST, FIRST_MEM_READ_ONLY, the
      mnemonic tests in decode()), so every instruction the lists missed was decoded by what capstone 5.0.7 says,
      which is wrong for many: daa, das, aaa, aas, aam and aad read and wrote no register, so a reorder past a write
      of al, a renamed BCD operand, a frame address kept across aam and an al live into a callee went unseen
      (AUD9B_bcd_daa_reorder, AUD9B_bcd_daa_renamed, AUD9B_bcd_aam_walk, AUD9B_bcd_aam_live_in; through
      tools/dfequiv.py's CALLEE_SAVED, its CS_rs3_aam_walk); bound wrote its register (AUD9B_bound_kept); arpl, lar,
      lsl and lzcnt (bsr on a CPU without it) keep their destination on a condition, adox reads it, rdpmc writes
      eax and edx, lfs a segment register (RS3_arpl_kept, RS3_lar_kept, RS3_lsl_kept, RS3_lzcnt_kept,
      RS3_adox_reads, RS3_rdpmc_writes, RS3_lfs_segment); `[si]` was taken for [esi] (RS3_si_alias); popcnt had a
      pop's stack access by `startswith("pop")`. Each was safe before. Now decode() accepts only an instruction
      on TABLE_ROWS, a table written from the SDM for every instruction either image uses (a linear sweep of both
      .text sections with llvm-objdump, and every instruction the checks and the frame walks decode): each row gives,
      for its mnemonics and the operand forms it accepts (sizes; 16-bit forms need the 0x66 prefix), each explicit
      operand's access (read, written, kept on a condition: read too), the implicit registers by part it reads and
      writes (by the first operand's size where they differ), its implicit memory (push, pop, ret, xlatb, a string
      instruction), its status flags (written, read: dfequiv's ins_flags says which), DF, its x87 resources, its
      control flow, and the prefixes it accepts (a segment override with a memory operand, lock on a memory
      destination, rep on a string instruction, 0x66 where it sizes the operands, each at most once; never 0x67, a
      16-bit address). Any other instruction, operand form or prefix is not on the table, a barrier of unknown flow
      (in every check: no line moves past it, every register is in place there, a callee with one has no facts, a
      frame walk through one fails). Every disagreement with capstone a sweep found is a case (U_table_capstone:
      the x87 and SSE stores capstone takes for reads, lea's access, test, the string instructions' flags, cdq,
      xlatb, rotates of memory, rcl/rcr/cmc/fcmovcc's flags, cld/std, fnsave/frstor's 108 bytes, bound, cmpxchg,
      the BCD instructions), the instructions off the table another (U_table_off: arpl, lar, lsl, lds to lgs,
      in/out/ins/outs, int, into, iretd, retf, enter, cli, sti, salc, rdpmc, popcnt, lzcnt, tzcnt, adox, adcx,
      movbe, pause, `rep ret`, a 0x66 call, jmp or ret, a 0x67 address, jcxz, a 16-bit lea or push, segment
      registers, MMX, AVX, ldmxcsr), and the flags column agrees with ins_flags over the opcode maps
      (U_table_flags). In the images only data decodes off the table (in, out, arpl, lds, salc, retf, iretd and
      prefixed junk in the bytes between functions); the table's truthful differences from capstone's lists
      (a string instruction reads DF, not the status flags; cdq writes edx only; `test eax, imm` writes no eax; the
      SSE stores are writes) gain nothing but the saves of two library functions (0x5bc659 and ours 0x5c1fa9: a
      `movlpd [esp + 4], xmm0` store, not a read of the popped slots). One consumer needed a change: frame_walk's
      leave restores ebp itself, and the ebp write the table gives leave no longer forgets it (before the fix five
      functions were lost, _ftol2's callers among them). With the fixes below it costs nothing (6516, the three lists
      unchanged; progress.py on 2028f003's build).
  ZI. The zero idiom's AF (AUD9B_zero_xor_af). line_sem takes `xor r, r` (and `sub r, r`) as reading nothing, but
      xor leaves AF undefined, a function of its operands: two zero idioms paired on registers that may hold
      different values may leave different AFs, read by a later lahf or pushfd (RS3_zero_same_text: the same text
      over renamed values; RS3_zero_byte: `xor al, al` for `xor cl, cl`). check_texts does not follow the values
      an idiom overwrites (dead there), so it now needs the flags FL_UNDEF gives the idiom ("zero": AF) dead after
      it on both sides (FLAGS_STRICT; RS3_zero_af_defined_control: an add defines AF before pushfd: safe); aud9b's
      shape also let it pass where the two registers hold the same value, which the check never shows there. `sub
      r, r` defines every flag. The family, the other places the two sides compute an instruction from operands
      not proved equal: a compare swap needs every flag dead after its jump, verify_pattern's mov-op swap and a
      commutative pair exchanged need FL_UNDEF's flags dead (FA), `test ah, M` after an x87 compare AF dead (FA),
      the x87 swap below. It costs nothing (6516, the three lists unchanged).
  XS. The x87 operand swap's condition codes. verify_fld_pattern's `fld a; fmul b` for `fld b; fmul a` (or fadd)
      computes the same value, but fld and fmul leave C0, C2 and C3 undefined, from operands in exchanged roles:
      only the written assumption "the condition codes are read only through fnstsw after a compare" covered it.
      Now they must be dead after the pair on both sides (a compare rewrites them before fnstsw, fnstenv or fnsave
      reads them; a call or ret ends them, as at the end of an x87 block): RS3_fld_swap_fnstsw (safe before),
      RS3_fld_swap_compare_control (safe). It costs nothing (6516, the three lists unchanged).
  DL. XE's ret rule and a callee's dead frame (DEAD_LEFT). XE escapes a frame address at or above the entry esp
      left in a register at a ret (the caller's own frame); one below esp after the ret (the callee's own frame,
      its return address, the arguments a `ret N` pops) is dangling then, and before only C's object model
      excluded its use: passed to the caller's next callee, whose frame takes the same stack, a store through it
      lands on that callee's save of a register, which its walk takes for kept (RS3_dead_left_passed: G returns
      `lea eax, [esp - 8]`, F passes it to H, which stores through its argument onto its own saved esi;
      RS3_dead_left_callee_reads: H takes it in eax; RS3_dead_left_join: it reaches the push through a join;
      RS3_dead_left_ret_push: G returns `lea eax, [esp]`, its return address's slot, which F's push right after
      the call reuses, and F stores through it onto its own save; RS3_dead_left_wild: G loads esp from a value:
      each safe before). frame_walk now records where a function may leave an address of its dead frame
      (FrameInfo.dead_left: a register at a ret, or an argument cell holding a pushed value, with one below d + 4 +
      N at a `ret N` where esp is d; where esp was loaded from a value, as in __SEH_prolog, esp after the ret is
      not known, and one below the entry esp counts; one a `mov` stores in an argument cell is an address stored
      in memory, below: RS3_dead_left_arg_cell, ASSUMES); a caller's walk marks the
      register DEAD after a direct call to it, keeps the mark through a join, and fails (FrameInfo.dead_read)
      where any instruction reads the register or a part of it, writes a part, or calls a callee that may read
      it; it propagates a mark left at its own ret; a callee leaving one in its argument cells fails its
      caller's walk. A side of the function checked whose walk fails so, or fails at all while it calls such a
      callee, is rejected (dead_left_reject). As dfequiv's DEAD_FRAME: an indirect callee's or a cycle member's
      result, and an address stored in memory, rest on C's object model as before. In the images 225 of the
      14361 FrameInfos from the report's entries (112 in orig, 113 in ours) may leave such an address (in eax,
      ecx or edx: a void function's leftover loop pointer, as FaceResidentManager::LookAt's edx), none in its
      argument cells; 29 of the walks now fail on such a read (an `or edx, -1`, a `mov dl, ...`, a callee whose
      live-in set holds the register), and 1234 FrameInfos lose facts through them, but no counted function: it
      costs nothing counted (6516, the three lists unchanged), so it is on. It costs dfequiv's selftests proofs:
      --exact-aligned proves 195 of its 315 functions, 206 before (xShootableCollRadiusVec, GUI_AddGenericQueries,
      edrtlDrawFogInfo, cbRenderVectorControl, cbRenderMatrixControl, SpecialObjectManager::Initialise, NuShadow,
      DynoScene::RenderGeoms, KdTerrain::SqrDistanceFromPoint, GetManifoldTerrainEllipse,
      GetManifoldTerrainSphere, none counted), and --selftest-dforder's collision probe walks more nodes, as each
      calls __security_check_cookie (0x5b4c97), whose FrameInfo dfequiv's CALLEE_SAVED uses: its failure path
      calls __SEH_prolog, which returns with esp lowered and eax at the registration record it built in its
      caller's live frame, below its entry esp, so dead_left by the rule above; the next call there is on the
      cookie check's cycle of the call graph (__security_error_handler checks its own cookie), so it reads every
      register, and the walk fails. A more precise rule for such a callee (its caller's esp after the call, where
      the caller's walk infers it) would win them back. RELOCSAFE_NO_DEAD_LEFT=1 gives the rule before (the five
      cases then expected failures; unit rs2's
      RS2_xe_ret_frame is rejected by this rule first, RS3_xe_ret_frame_live pins rs2's).
  LR. rs1's loop rule (a jump writing a register that holds a frame address: `loop`'s ecx) is kept: its pop is
      needed (without it the walk keeps the frame address in ecx after loop counts it down: AUD9B_loop_pop_pin),
      its escape is redundant (the implicit-read rule escaped loop's ecx already, the whole frame under
      ESCAPE_WHOLE: aud9b), and kept as the rule for any jump that writes a register.
Unit rs3's fixes' audit (unit rs4, 2026-12-31: the holes the audit aud11b found, and their families):
  TE. The text readers on the table. Side._frame_escapes, the escape analysis of the function checked, read the
      instruction text: pushal stores esp without naming it (AUD11B_pushal_escape), `mov ax, sp` names a part of it
      (AUD11B_sp_part_escape; SUB16 was in frame_walk only). It reads decode()'s operands now: Insn.xops (each explicit
      operand: a register with its access, r, w, rw or k, or a memory operand's base and index with its access, a for
      lea), Insn.ximp (the implicit registers) and Insn.spval (the row's spval: pushal reads esp as a value). A
      frame register, by any of its names, read as a value (an operand read, an lea's address, an implicit read: esp
      only as a value, ebp but at leave) escapes, but for the frame's own arithmetic (add, sub and and of esp, `mov
      esp, ebp`); an instruction off the table or not decodable escapes (RS4_enter_escape: enter). Every other place
      that read capstone's operands or the operand text for what an instruction reads or writes reads the table now:
      EAX_READS (a call's operand registers), EAX_KILLS and full_write (dest_reg), same_loads (an x87 load's address
      registers), callee_live_in's restoring pop (dest_reg) and frame_walk's implicit registers (operand_regs). What
      stays on the text matches one exact form, and a line that does not match takes the conservative path: frame_walk's
      esp arithmetic (push, pop, mov, xchg, lea, add, sub and and of esp; another form of them is a write the walk does
      not follow), a cleanup `add esp, n`, a ret's count, Side.derived's `lea r, [s + c]` and `mov r, s`, table_bound
      and jump_table, dead_push, zero_idiom, PADDING, and the pairing of the two sides' texts (verify_pattern, line_sem,
      check_texts), which compares texts, not what they read. Cost: none (6516, the three lists unchanged). (Unit rs6,
      after the audit aud13b's note) Also on the text: frame_walk's own escape analysis (_frame_insn's framed_reg over
      the operand text: a frame register named as a value in an operand that is no exact form the walk follows
      escapes; its implicit reads, operand_regs, are the table's); the forms it follows are matched exactly, and any
      other text takes the escape. check_texts compares each paired line's prefix bytes and table row since F6
      (Insn.enc), so two lines whose texts are equal are the same instruction to the table.
  DF. DEAD_LEFT's family. (1) The wild threshold. Where a callee loads esp from a value, its exits' esp is not
      known, and DL took addresses below its entry esp for dead, which missed its return address's slot, where the
      caller's next push goes (AUD11B_dead_left_wild_ret_slot). FrameInfo.dead_wild now gives such a register's
      lowest offset, and the caller takes it for dead below its own esp after the call: under 4 + the bytes the
      call pops, from the callee's pop or the caller's inferred esp; where neither is known, the walk's last pass,
      a strict one, takes it for dead (RS4_dead_left_pending_strict). (2) A use. A mark fails the walk only where
      its use may reach memory: an access through it (any offset reaches the live frame too: RS2_xe_ret_frame), a
      store or push of it, esp loaded from it, a barrier, a call whose callee may read it (its callee_live_in, a
      cycle member every register, an indirect callee ecx and edx, and the call's operands); a value read (test,
      cmp, a copy) does not, as the address itself is the same on both sides (each call runs at the same esp
      there: paired lines are one instruction up to register names, and whatever moves esp depends on whatever
      reads it, so neither moves past the other) and only what the dead region holds differs, so a callee that
      tests its own callee's mark walks on and leaves it to its caller (AUD11B_dead_left_two_levels; before, its
      walk failed and its FrameInfo had no dead_left), and a mark copied, or carried through arithmetic, stays one
      (_frame_marks; RS4_dead_left_stored). (3) A derived address. The walk dropped a frame address it could not
      follow (`inc eax`), so a ret marked nothing (AUD11B_dead_left_derived): such a value, and one that disagrees
      between the paths into a join (_frame_merge), is FD now, a frame address of unknown offset, which a ret
      marks at any exit (RS4_dead_left_join_fd); a slot that may hold one too. (4) A side of the function checked
      whose walk fails. dead_left_reject took any call whose callee may leave a mark as a use of it; now only
      where the register may be read on a path after the call before a whole write of it (mark_used_after: what
      the walk takes for a read, one register at a time; RS4_dead_left_failed_side_used;
      RS4_dead_left_failed_side_unused safe, rejected before, as Creature::ProcessBegin and GameSystem::Reset were
      once FD marked a callee's eax). Three parts cost counted functions; rs4 built them off, for the maintainer's
      decision, and they are on since decision 161 (2026-12-31, "pay the cost now"; unit rs5), each with a switch
      that turns it off for comparisons (RELOCSAFE_NO_DEAD_FAILED=1, RELOCSAFE_NO_DEAD_KEPT=1,
      RELOCSAFE_NO_DEAD_UNREAD=1; the old RELOCSAFE_DEAD_FAILED=1 and the others change nothing now). DEAD_FAILED:
      a direct callee whose own walk fails leaves a mark in
      every register callee_dead_regs gives: those it may write (by a scan of the code it reaches: an unknown or
      off-table line, a jump not followed or a call into the walk's cycle, every register; a direct call, what its
      FrameInfo does not preserve and what its callee may leave), where a line of it reads esp as a value or a
      callee of it may leave a mark; else none (AUD11B_dead_left_failed_walk; aud11b's F3 took every register of
      every failed walk, which broke nine cases whose callees have no code, now stubbed;
      RS4_dead_left_failed_noaddr: a failed walk that reads no esp value leaves none). Off, such a callee leaves
      no mark, as before. Cost (rs4's measurement, this part alone): 58 counted functions (6458), all through a
      cascade: each failed callee met fails
      on DEAD_LEFT's own read of a mark, its scan takes every register it writes for marked, its restored esi,
      edi, ebx and ebp too (a failed walk shows none kept), and its caller's next use of one fails that caller's
      walk in turn. DEAD_KEPT: a mark or a frame address in a register the callee
      neither preserves nor must write (callee_must_write) stays after the call, a mark or FD
      (RS4_dead_left_call_fd: G passes its own frame address in eax to K, which keeps eax on one path, and
      returns). Off, dropped, as before. Cost (alone): 21 counted functions (6495): callee_must_write knows only what a
      callee writes whole after its last pop, so a mark stays in ecx or edx across most calls, and a later callee
      whose live-in holds the register fails the walk, whose callers then lose its kept registers
      (MapRoomStuff::Initialise through sprintf, whose _output fails so). DEAD_UNREAD:
      after an indirect call eax, ecx and edx hold a mark, after a call into the walk's cycle callee_dead_regs's.
      Off, the assumption before (RS4_dead_unread_indirect, an expected failure off). Cost (alone): 23 counted
      functions (6493): after an
      indirect call ecx and edx are marked, and a later direct callee whose live-in holds one (callee_live_in
      counts a push that saves it, and an indirect call inside, for reads) fails the walk. All three on: 84 counted
      functions (6516 to 6432, the union of the three). An address a callee
      stores in memory, its argument cells by a `mov` too, rests on C's object model (decision 156):
      RS3_dead_left_arg_cell, ASSUMES.
  XC. The x87 condition codes, strictly. x87_block_same kept C0, C2 and C3 through fld and fstp, which the SDM leaves
      undefined (AUD11B_x87_undef_cc), and X87.step ignored fsin's C2 (AUD11B_x87_fsin_c2). Each x87 row of the table
      now has its cc code from the SDM's "FPU Flags Affected": cmp (fcom, fucom, ficom and their pops, ftst, fxam: the
      compare of its operands, C1 0, fxam's C1 its operand's sign), keep (fcomi, fucomi and their pops write EFLAGS
      and leave C0, C2 and C3), or u (every other: C0..C3 a function of the instruction, its operands and the word
      before, which covers both what the SDM leaves undefined and what it defines from the operands, fsin's C2,
      fprem's quotient bits). A u or cmp row writes the status word (Insn.w's fsw), fnstsw, fnstcw, fldcw and fnop too
      (the SDM leaves C0..C3 undefined after each: RS4_x87_fnstcw_undef), so the order check refuses to move one past
      a reader. T_fnstsw_cc is rejected now (an fld moved past fnstsw); MSVC's `fcomp; fld; fnstsw ax; test ah, 1`
      (55 such fnstsw in each image) shows fnstsw the same function of the same operands in both orders
      (RS4_x87_msvc_idiom, safe). x87_block_same's end-of-block check followed the code after a block ending in the
      function's last ret, found none and took the condition codes for read, which cost MeshGeom::RayCast: a block
      that ends in a ret or a call needs no such check (FSW_KILLS: they do not live past either; RS4_x87_block_ret).
      Cost: none (6516). The rest of the written assumption stays: the condition codes do not live across a call or
      ret (unit rs14: gone, after the audit aud19b, SW below).
Unit rs5's precise rules (2026-12-31, after decision 161 turned DF's three parts on: 6432), and decision 163's fix (CD),
each with a switch that turns it off for comparisons; each sound with no new assumption, but for decision 164's
assumption in LV's import rule:
  LF. A failed callee's marks by a lenient walk (DEAD_FAILED's precise form; RELOCSAFE_NO_LENIENT_FAILED=1: rs4's
      scan alone). rs4's scan (callee_dead_regs) takes every register a failed callee writes for one that may hold a
      dead-frame address, its saved and restored esi, edi, ebx and ebp too, as a failed walk shows no restore, so a
      caller's next use of one failed in turn: a cascade. Where the callee's own walk failed on a use of a mark
      (FrameInfo.dead_read), lenient_dead_regs walks it again with frame_walk's lenient: past a load through a mark
      (an instruction of LENIENT_LOADS that only reads memory through it and writes a general register or, push, its
      own slot), taking what it loads for a mark (the dead region may hold anything, frame addresses too); any other
      use of a mark (a store through it or of it, a push of it, a call that may read it, esp loaded from it, a
      barrier) ends the lenient walk with no answer, unless no ret is reachable from it (_ret_reaching: int3, hlt
      and ud2 end a path), where the path ends: what a path that never returns does leaves nothing at a ret. The
      answer is the registers that may hold a mark, FD or an address of its own dead frame at a ret (its dead_left
      and dead_wild registers; none where one is left in its argument cells: no answer); its restores are the walk's,
      which a load cannot change. failed_dead_regs gives the scan's registers and, where the lenient walk answers,
      only those both give. The lenient walk serves only this: the callee's FrameInfo stays the failed one (no
      preserved register, no saves), as the use it went past is not taken for safe. Won: __security_check_cookie
      (orig 0x5b4c97), whose failure path (report_failure: __SEH_prolog's wild ebp taken for dead, then `and [ebp -
      4], 0`) ends at `call [ExitProcess]; int3`, leaves nothing now (rs4's scan: every register, at every /GS
      function's call of it), and three counted functions with it (6435): EdTerrShadow, SplineEditor::SmoothKnot and
      KdTerrain::SphereCast (tests RS5_lenient_restored, RS5_lenient_noret; controls RS5_lenient_load,
      RS5_lenient_store).
  PK. What a callee overwrites, from its own walk (DEAD_KEPT's precise form; RELOCSAFE_NO_PRECISE_KEPT=1:
      callee_must_write, as before). DEAD_KEPT keeps a mark or a frame address in a register across a call unless the
      callee must write it and does not read it; callee_must_write takes a register out at any pop (it may restore a
      saved one), so a cleanup `pop ecx` after a call (MSVC's for a caller-cleans call of one argument) left ecx unknown
      and the mark stayed, failing the walk at the next callee that reads ecx. callee_overwrites takes the callee's
      own walk where it succeeds: a pop takes its register out only where the walk shows it a restore (from a save of
      that register on every path), and puts it in otherwise, as any other pop's value is a slot another push wrote,
      one a push of the register that is no save (callee_live_in counts that push as a read), or an argument, never the
      register's entry value unread. Used by DEAD_KEPT and mark_used_after's kills (tests RS5_kept_cleanup_pop, safe;
      control RS5_kept_restore_pop). Won: none (6435: no verdict and no reason changes; the functions it frees fail
      for other reasons first).
  CD. A callee's result derived from a frame address it was given (decision 163, 2026-12-31: "build the sound fix";
      RELOCSAFE_NO_CALLEE_DERIVED=1: as before, for comparisons). The walk dropped every register a callee does not
      preserve, so a callee that hands back the frame address it was given (`mov eax, ecx; ret`, a vector routine's
      `return out`), or a pointer it loads from the frame object it was given, left a register its caller's ret marked
      nothing for (RS5_dead_left_callee_result: G hands K its frame address in ecx, K returns it in eax, G returns it,
      and F's H stores through it onto its own saved register). Now a call given a frame address, in a register its
      callee may read (callee_live_in), in a slot of its stack arguments (any slot where esp is lost), or through
      memory (any frame address escaped before: the callee may load it), leaves FD in every register its callee does
      not preserve (a mark stays a mark), and FD at a ret is a dead-frame address (DL). Its precise form, CL
      (RELOCSAFE_NO_DERIVED_LENIENT=1: off): a direct callee whose own walk fails on a use of a mark, but whose lenient
      walk (LF) succeeds, keeps the registers that walk shows preserved at every ret it reaches (lenient_preserved),
      which hold their values from before the call (no FD there; RS5_derived_lenient_pres): __security_check_cookie,
      given ecx (the cookie xor ebp, a frame-derived value) at every /GS function's exit, preserves every register on
      its returning path, where its failed walk preserves none. Cost: 3 counted functions (6435 to 6432), the three LF
      won: EdTerrShadow, SplineEditor::SmoothKnot and KdTerrain::SphereCast, each through the vector routines below
      it: 0x59b8e0 hands a cross product (0x5705f0) its out vector on its frame, which returns that address in eax
      (a real one), and its later normalize (0x570740), given no frame address but after the escape, leaves FD too;
      the mark in eax's upper half reaches 0x59c900, which stores ax after `mov ax, ...` (a mark is per register,
      not per part), and fails, and its callers in turn. CL wins none back (6432; the first reason of 21 rejected
      functions changes back), as no other register of the chain needs it.
  LV. A mark's check at a call by mark_live_in (rule C, DEAD_UNREAD's caller side; RELOCSAFE_NO_PRECISE_LIVE=1:
      callee_live_in, as before). The check refuses a call whose callee may read a register holding a mark; it took
      callee_live_in, which reads every register past three levels of calls and at a call back into a function it is
      computing (its recursion placeholder), so a mark in edx failed the walk at any callee with a deep or recursive
      call tree. mark_live_in has neither cut: a nested callee at any depth reads its own answer, and the call graph's
      cycle (scc) is solved whole, the least fixpoint over its members from none (sound: a register read on a path is
      read after finitely many calls); a call into the cycle writes what callee_overwrites gives (PK), as any nested
      call does; the answer is a property of the image, not of the order asked. With decision 164's assumption
      (IMPORT_NO_REGS; RELOCSAFE_NO_IMPORT_ASSUME=1: off), a call through the import table reads no register and a
      jump through it ends the path, as a ret, both in mark_live_in and at the walk's own call of an import
      (import_branch: an absolute operand in the IAT; `call esi` with esi loaded from it is a call through a pointer,
      which reads ecx and edx). mark_live_in is a subset of callee_live_in for each of the 6435 counted functions
      (smaller for 251, edx for 176). Tests RS5_live_depth, RS5_live_cycle, RS5_live_import, RS5_live_import_call,
      RS5_live_import_thunk (safe); controls RS5_live_pointer_call, RS5_live_pointer_nested, RS5_live_cycle_read,
      RS5_live_restore (rejected). Won: none (6432; one rejected function's first reason changes, a call of
      GUI_SetShader no longer reading edx): the functions DEAD_UNREAD costs still meet a callee that reads the register
      for another reason (a virtual call inside, which reads ecx and edx by the convention; a failed walk's push of a
      saved register).
  PM. A mark per register part (RELOCSAFE_NO_PART_MARKS=1: a mark per register, as before). A register holding a
      callee's mark was marked whole, so after `mov ax, word ptr [esp + 0x14]` eax's upper half still held the mark
      and `mov word ptr [esi + 0x1c], ax` stored it: a store of a mark, which failed the walk (0x59c900, below
      KdTerrain::SphereCast). Now a mark is DEAD (every part) or ("dead", parts), the parts of REG_PART (the low
      byte, the second byte, the upper half): a partial write of a marked register, of a value that holds no mark,
      clears the parts it writes (_frame_marks); a store or push reads a mark only where it reads a marked part
      (_parts_read: the table's parts; every part where it names none); a value read of a marked part, a partial write
      that keeps a frame address in the other parts, an address through any marked part, a callee's read of the
      register and a ret take the whole register, as before; at a join the parts marked on either path, the whole
      register where the other path holds a frame address (a part read there may be one of this frame's). Tests
      RS5_part_store (safe; rejected with the switch); controls RS5_part_store_dead (ah, marked, stored) and
      RS5_part_join_framed (rejected). Won: EdTerrShadow (6433, +1), whose chain (0x59c900, 0x59c9e0, 0x521b50,
      0x521c90, NewShadow 0x521d70) now walks; SmoothKnot and SphereCast meet a frame address of unknown offset from a
      callee given the frame first (NewShadow, which preserves no register in the walk: below it 0x521b50 aligns its
      frame, `and esp, -0x10` and a 0x1914-byte __alloca_probe, and the walk proves none of its registers restored).
Unit rs4's and rs5's fixes' audit (unit rs6, 2026-12-31: the holes the audit aud13b found, and their families closed
by construction; each part has a switch that turns it off for comparisons; the cost of each, alone, in docs/matching.md,
round 12):
  TD. One taint domain (DEAD_LEFT's marks): every place a value can live is a cell of the walk's state, and what an
      instruction writes takes the join of what it reads (DEAD, a callee's mark, over FD, a frame address of unknown
      offset or a known one, over nothing), by the table's read and write sets (_frame_marks). The cells: each general
      register's parts (PM's), each tracked stack slot (its value), one summary cell for all other memory, FD once a
      frame address has escaped (esc < INF: any pointer may then hold one, and any load may load it), and, beyond the
      general registers, the xmm registers (each written whole or in part: XMM_WHOLE), the x87 stack by position from
      its top (_x87_effect: each instruction's reads, pops, pushes and writes; fxch, ffree, a rotation), and (TAINT_FLAGS
      below: off until decision 166, on since unit rs7) the status flags and the x87 status word. F1: a load takes the taint of what it
      may read (_mem_taint: the slots it overlaps, the summary cell where it reaches no slot, its address registers'
      own taint), so a frame address stored and loaded back is FD (AUD13B_dead_left_self_loaded, through a global;
      AUD13B_dead_left_slot_reload, through its own pushed slot). F4: a copy through xmm0 carries the mark
      (AUD13B_dead_left_sse_mark); the same through the x87 stack (RS6_td_x87_carry). A value that may hold a mark,
      stored anywhere, fails the walk, as a store of a marked register did; one that may be a frame address goes to
      its slot (a push) or the summary cell. At a call: the cells its callee may read (callee_cell_reads: an xmm
      register read before it is written whole, an x87 position below what it pushed itself) are a read of a mark
      there, as its general registers are (mark_live_in); a callee given a frame address leaves FD in the cells it
      may write (callee_cell_writes), as CD does in its general registers; an indirect callee may leave a mark in
      every xmm register and st0 (DEAD_UNREAD's); the x87 stack after a call: each position may hold any value one
      held before it, or one the callee left. A callee whose code is not known (a call through a pointer, an import)
      follows the calling convention for the cells as for its general registers (CELL_CONVENTION): it reads no xmm
      register and no x87 position (no convention MSVC 7.1 knows passes an argument in one, and the x87 stack is
      empty at a call) and leaves the x87 stack empty but for st0 (a float result): RS6_cells_convention,
      RS6_cells_convention_st. callee_cell_reads follows the x87 depth across a direct call by the callee's own net
      depth at its rets (a float result pushes one: RS6_cells_net_depth). So each over-approximation holds by
      construction: a missed path through memory, a cell or a register is a join the walk takes. Switches:
      RELOCSAFE_NO_TAINT_LOADS (F1), RELOCSAFE_NO_TAINT_SSE (F4), RELOCSAFE_NO_TAINT_X87, RELOCSAFE_NO_CELL_READS (a
      callee reads every cell), RELOCSAFE_NO_CELL_CONVENTION (an indirect callee reads every cell and may leave a mark
      in each), RELOCSAFE_TAINT_FLAGS=1 (the flags and the status word: on). The flags and the status word were off:
      they hold a comparison's outcome, as a branch
      does, and the walk follows no value rebuilt from branches (two paths that set a register to two constants join
      to nothing); with them on, `add esp, 4` (the frame's own arithmetic) marks the flags FD, every function's ret
      marks them, and each later reader of the flags (an indirect call, which may read them; adc) fails: 21 counted
      functions (22 lost, 1 won). The maintainer's decision 166 (2026-12-31, "Pay 21"): on (unit rs7; the switch is
      RELOCSAFE_NO_TAINT_FLAGS=1 now, and FLAGS_DEFINED below wins some back). AUD9B_loop_pop_pin's G (`pop`
      with esp lost) loads FD from the summary cell now, so DEAD_LEFT rejects it first.
  F2. A frame address its caller's, handed back (ESP_GIVEN; RELOCSAFE_NO_ESP_GIVEN=1: dropped, as before). At a ret, a
      register holding an sp value at or above its entry esp (`lea eax, [esp + 4]; ret`) holds an address of its
      caller's frame, made from its own esp, with no frame address given (CD's "given" missed esp:
      AUD13B_dead_left_esp_given). FrameInfo.live_left records it, with its offset where every exit agrees, and the
      caller takes it for its own sp value (esp at the call - 4 + the offset), or FD (an escape) where not known; a
      wild exit's register above its caller's esp after the call: FD too (RS6_td_wild_above). The lenient walk's
      answer and rs4's scan count live_left registers as ones it may leave (AUD13B_dead_left_esp_given_lenient).
  F3. A dead frame's contents (MARK_READ_LIVE; RELOCSAFE_NO_MARK_READ_LIVE=1: off). A save push (MSVC's `push ecx` for
      a local) was a read of nothing; but a load through a callee's mark reads what the dead frames below hold, which
      their pushes saved there: the values of its caller's registers at its call (AUD13B_dead_content_renamed: K `push
      ecx; lea eax, [esp]; pop ecx; ret`, G loads through K's mark, F renamed ecx before calling G). Two rules: a
      function that may read through a mark (reads_marks: its walk failed on one, or failed while a call may leave one)
      reads eax, ecx and edx at its entry (callee_live_in, mark_live_in: RS6_mark_reader_branch); and where the side
      checked may leave a mark at a ret its callers can read through (_exposes: a register of ret_live, an xmm or x87
      cell, an argument cell, a wild exit's), its save pushes of eax, ecx and edx and its callees' are pushes of their
      values (check_texts' save mode; callee_live_in's exposed: RS6_exposed_own_save, RS6_exposed_callee_save). A
      callee-saved register's save (ebx, esi, edi, ebp) stays no read: the saved-slot exemption (C's object model, as
      before: RS6_exposed_saved_reg_control, an ASSUMES case).
  F5. A failed callee's argument cells (FAILED_CELLS; RELOCSAFE_NO_FAILED_CELLS=1: off). A callee whose walk fails and
      that may push an address of a dead frame into its argument cells is refused as a walked one is (decision 161's
      cells; AUD13B_dead_left_failed_arg_cell): failed_arg_cells, by its lenient walk where that walk succeeds, else
      yes where rs4's scan says it may leave one at all, code not known included (RS6_cells_unknown_code; seven older
      cases whose callee's code is not known test their own rule with it off: CASE_SWITCHES in the tests). The lenient
      walk goes on past such a call (taking what it loads from that callee's argument cells, [esp, esp + n) at the
      call with n its pop or its caller's cleanup, everything at or above esp where n is not known, for a mark: ctx
      argdead), and past a store or a push of a mark (taking every later load from memory but a tracked slot for a
      mark: ctx mem_dead; the pushed slot holds the mark), so a function that only calls one, or stores the mark,
      does not pass the question up to every caller (before, sprintf's helpers failed every caller of sprintf up the
      call graph: RS6_cells_lenient_on, RS6_cells_lenient_load, RS6_cells_lenient_store). The two flags are the
      whole walk's, not a node's state: a lenient pass that set them runs again with them set from its start until
      they no longer grow (_frame_pass), so a load met before them (on a path the worklist took first, which a later
      path joins with the same state) takes them too (RS6_cells_lenient_join; RS6_cells_lenient_loop, a loop); a
      mark a lenient walk pushes into its argument cells is one there at its ret (exit_cells;
      RS6_cells_lenient_push). A walk's own failure on
      such a store is unchanged (RS6_part_store_fails); PM's controls RS5_part_store_dead and RS5_part_join_framed
      are safe now (G's lenient walk shows esi restored, so F's load through esi reads no mark), and PM's own case
      is pinned on G's walk (RS6_part_store_walks).
      callee_dead_regs's docstring and the Assumptions now agree: decision 161 checks a push into the argument cells;
      decision 156 covers only an address a callee stores in memory other than by such a push.
  F6. Equal texts, other bytes (HIDDEN_PREFIX; RELOCSAFE_NO_HIDDEN_PREFIX=1: off). capstone's text hides some
      prefixes (`f3 f2 a5` and `f0 f2 a5` print as `a5`'s movsd), and check_texts compared only lines whose texts
      differ, so a pair of moves only was never compared (AUD13B_hidden_rep_moved, AUD13B_hidden_lock_moved). Each
      paired line's prefix bytes and table row (Insn.enc) are compared now (RS6_hidden_prefix_bytes); progress.py
      counts a reccmp-exact function only where same_bytes finds its bytes the original's up to relocations (each
      paired line's bytes outside its displacement and immediate fields; a jump table's entries are data:
      RS6_exact_*). Cost: none (6433, the lists unchanged; every one of the 6298 exact functions has the original's
      bytes).
  Notes. LENIENT_LOADS no longer lists push (_lenient_use refuses a memory write, a push's slot among them). TE's list
  names frame_walk's own escape analysis (framed_reg, on the operand text). An indirect callee's reads of a dead
  frame, and its argument cells, are not checked: they rest on C's object model (the Assumptions).
Unit rs6's fixes' audit (unit rs7, 2026-12-31: the holes the audit aud14b found, at the edges of TD's cells, closed by
construction; and the maintainer's decisions 166 and 167; each rule has a switch that turns it off for comparisons; the
counts in docs/matching.md, round 12):
  IC. Cells by instruction, from one place (insn_cells): what an instruction reads and writes among the cells, implicit
      ones included, comes from its table row (its x87 code, its access codes, its flags masks), and the walk
      (_frame_marks, _cell_reads), every scan (callee_cell_reads, callee_cell_writes, callee_dead_regs, mark_used_after,
      failed_arg_cells) and the convention take it from there. Before, the x87-state rows (fnsave, frstor, fnstenv,
      fldenv, fninit) had no cell effect in the scans though frame_walk refused them (AUD14B_cells_fnsave_read): each
      reads and writes the x87 state as a block now (x87=save: every position, the freed registers, the status and
      control words and the data pointer, read, then emptied; rstor and ldenv: loaded from memory; stenv: read; init:
      emptied), and the walk models them (it no longer refuses them as barriers). The x87 registers the stack no longer
      holds keep their contents (stfree: a pop and ffree move a position's taint there; fnsave stores it, frstor and
      fldenv load it back; a callee's read of a freed register reads every position its caller's stack held).
  FP. The x87 data pointer is a cell (fdp): every x87 instruction with a memory operand writes its address there (the
      address registers' taint: esp's FD), fnstenv and fnsave store it, frstor and fldenv load it, fninit clears it
      (AUD14B_dead_left_fdp: a frame address left in FDP at a ret, a caller's fnstenv storing it). A callee that may
      read it (fnstenv, fnsave: callee_cell_reads) is given what it holds: a frame address there escapes at the call;
      rs4's scan takes it where the function both leaves one there and may store it. (Unit rs11, after the audit
      aud17b: this note said FIP, FCS and FOP, the instruction pointer and opcode fnstenv and fnsave store with it,
      were "the same on both sides up to relocations", which a reorder breaks: AUD17B_fip_order. They are the cell
      fip now, written by every non-control x87 instruction, and compared by place where read: fip_why.)
  CC. The convention's caller half (CONVENTION_CALLER; RELOCSAFE_NO_CONVENTION_CALLER=1: off): decision 167 covers the
      callee; the caller's code is readable, so an indirect call empties st1..st7 only where the walk knows no position
      holds a mark at the call; otherwise the marks stay (AUD14B_cells_convention_below). Cost: none.
  FD. The flags cells cleared where an instruction defines them (FLAGS_DEFINED; RELOCSAFE_NO_FLAGS_DEFINED=1: off). The
      status flags are two cells, flags (CF, PF, ZF, SF, OF) and af (AF), read and defined as _insn_status says (the
      SDM's; a flag left undefined is not defined): an instruction that defines every flag of a cell writes it from
      what it reads alone; one that leaves one of them keeps the old taint joined (before, every write joined it, and
      the cell never cleared once marked). af is read by no callee (the stated assumption of 2026-12-29 the flags cell
      already used: FL_CALL has no AF).
  EF. F3's exposure by the flags cells and the status word (EXPOSE_FLAGS; RELOCSAFE_NO_EXPOSE_FLAGS=1: off): unit
      rs6's _exposes took a mark there at a ret for one no caller reads through, a value rebuilt from their bits not
      followed, the assumption decision 166 gave up; now they expose as any cell. A frame's own `add esp, n` leaves
      the flags FD at its ret, so a renaming of eax, ecx or edx there is refused more often; free in the count (the
      same 6415). EF only adds reads, so it can only refuse more: in relocsafe_test.py a case expected refused, and
      seven controls of older rules, run with it off for their own run, each showing its own rule; EF's pins are the
      controls' copies RS7_ef_*, refused with it.
  ZI. A zero idiom (`xor r, r`, `sub r, r`) writes 0 whatever its register held (ZERO_CLEARS; RELOCSAFE_NO_ZERO_CLEARS=1:
      off): a mark or a frame address there is cleared, not carried, and not escaped.
  CW. The control words (fcw, mxcsr) and DF are cells (TAINT_CONTROL; off in unit rs7, on since the maintainer's
      decision 170, unit rs8; RELOCSAFE_NO_TAINT_CONTROL=1: off): the x87 arithmetic reads fcw, every SSE instruction
      mxcsr, every call and string instruction DF. An indirect callee leaves no mark in them (decision 170's
      convention, CONTROL_CONVENTION; RELOCSAFE_NO_CONTROL_CONVENTION=1: DEAD_UNREAD marks them too, as rs7 had it).
  EB. The exact count's byte check (same_bytes) goes on after a jump or data table (AUD14B_exact_code_after_table),
      and checks reccmp's placeholders: reccmp names an address it has no name for `<OFFSETn>`, numbered by first use
      on each side, so two unnamed addresses print alike; each must be one place (AUD14B_exact_placeholder): every use
      of a placeholder one address per side, the two the same value, or in .text the same offset from the functions'
      starts and a line of each listing, or in .rdata a memory operand with the same bytes there. "Up to
      relocations": neither image has a .reloc section; an address is relocated where reccmp's text shows a name (the
      annotations' and the PDB's: the names rest on the annotations) or a placeholder.
  KN. Bytes against capstone's names (after unit fx11's finding in tools/dfequiv.py): table_row takes a row by
      capstone's name, and capstone names a far call through memory (`ff /3`) `call` with a 4-byte operand: refused
      (transfer_why). offsetmatch's walks (callee_pop, Aligned: R4-R6, which tools/progress.py counts) read capstone's
      names: offsetmatch.kind_why refuses a transfer whose bytes and name disagree (`bnd jmp`, `repz ret`, the 16-bit
      and far forms).
  Pins: aud14b's two gaps no case pinned (a frame address as an index, RS7_td_index_frame; a string instruction
  through a frame address, RS7_td_string_frame), neither accepted by the code.
Unit rs7's decisions and the audit aud15a's family (unit rs8, 2026-12-31: the maintainer's decisions 168-171 and the
transfers no walk followed, found in tools/dfequiv.py by the audit aud15a):
  WX. Code is not written while it runs (decision 168): every check reads the image's bytes, so a callee that patched
      its own `ret 4` into `ret 8` would make them wrong. Backed by a check: tools/progress.py refuses to count, and
      fails, where any section of code or execute of either image is writable (writable_code: IMAGE_SCN_MEM_WRITE);
      a write to code then faults, and the Assumptions rule faults out. Both images' .text is read and execute only
      (RS8_writable_code_images); their only VirtualProtect caller is the C runtime's __resetstkoflw (stack guard
      pages).
  CF. An indirect callee reads no status flag at its entry (decision 169, CELL_CONVENTION's: no flag is an
      argument); a direct callee still reads what its code reads (RS8_flags_direct_read). RS6_cells_convention's
      expected failure was this (its second virtual call read the flags the first left marked): it passes now.
  CW above (decision 170). And decision 167's "reads no x87 register" is all of the x87 state: st0..st7, the status
      word, the control word, the data and instruction pointers (decision 171, unit rs7's reading).
  UF. One dispatch per walk over the table's kinds of flow (None, jmp, jcc, ret: near ret, and int3, hlt and ud2 as
      traps with no successor; unknown: off the table or not decodable). retf, iretd, xbegin and xabort and xend,
      sysenter, syscall, sysexit, sysret, int n, int1, into, a far jump or call with an absolute address have no row:
      unknown, a barrier. Each walk's answer for unknown, checked (RS8_kinds_*): frame_walk and the lenient walk not
      ok; callee_dead_regs's scan, callee_live_in and callee_cell_reads every register and cell; callee_must_write
      and callee_overwrites none; CallGraph.body no body (its sites' caller UNKNOWN); the flags walks a read. Holes
      closed: check() of the function itself took a line of unknown flow for one with no successor and no label, so
      a line moved across xbegin's fallback label passed (RS8_check_xbegin_move, _rename): it may now go to any line,
      as an indirect jump with no table (UNKNOWN_ANY; RELOCSAFE_NO_UNKNOWN_ANY=1: off); a cap that answered:
      jump_table's 4096 entries (now None, RS8_jump_table_cap), code_calls' 40000 instructions (the function now
      recorded, and finfo refuses it, RS8_code_calls_cap; every other walk reading scc meets a cap of its own at or
      below 40000 first); call_sites listed no `loop`, `loope`, `loopne`, `jecxz`, xbegin or absolute far transfer
      as a jump site (ODD_SITES; RELOCSAFE_NO_ODD_SITES=1: off; RS8_call_sites_odd). A callee that pushes its own
      return address again (`push dword ptr [esp]; ret 4`, which pops nothing) gives no pop: esp is 4 below its entry
      at the ret (RS8_pushed_ret). offsetmatch's walks take every kind from offsetmatch.om_kind (one dispatch over
      capstone's names and groups: fall, call, jump, jcc, ret, trap; every other instruction of a transfer group
      refused), callee_pop gives no pop where its cap cut a path, and Aligned.depths takes a callee's pop only where
      no ret of it runs at a known depth other than 0 (callee_pop_balanced).
  BY. offsetmatch.find counts a function only where every pair of lines it compares is the same bytes up to
      relocations (rs7's open point 5: check() read the bytes of differing lines only, aligned_rules texts only;
      listing_bytes_why: same_bytes, with rs7's placeholder rule over the whole listing, for equal texts, the same
      prefixes for differing ones; OFFSETMATCH_NO_BYTES=1: off). All 104 functions it found pass.
  Pins: aud14b's mutant #14 (a string load through a frame address takes no slot's taint), which unit rs7 took for
  equivalent: the instruction reads its pointer as a value, so what it loads is FD at least, and only a slot's DEAD
  tells them apart: RS8_string_mark_lenient (a lenient walk's lodsd loading a mark its callee pushed into its
  argument cell, then a store through it).
The audit aud16b's families and aud16a's SEH case (unit rs9, 2026-12-31: each closed by one mechanism):
  LW. One well-formedness check of a listing (listing_why), used by same_bytes and offsetmatch.listing_bytes_why, and
      by check() on both sides of an effective function (LISTING_CHECK; RELOCSAFE_NO_LISTING_CHECK=1: off): every
      line decodes from read-only code, of a kind om_kind takes; no line's bytes overlap another's or a table entry's
      (a jump table's 4, a data table's 1); every direct target inside the listing and every jump table entry's
      target is the start of a code line; no code line falls (fall, call, jcc) into a table or into bytes no line
      shows before the listing's end, except padding no flow enters (Side.runtime_entered's convention: `nop`, `mov
      edi, edi`, `lea ecx, [ecx]` before a table, which no entry, target or fall from an entered line reaches; 108
      such refusals at first, 54 counted). AUD16B_exact_jump_mid (a jump into a relocated instruction) and
      AUD16B_exact_table_run (code that falls onto a table's entries) pass; RS9_listing_* pin each rule.
  SX. Code only from sections that execute and are not written (decision 168's backing: neither image is NX_COMPAT,
      so .data could run): offsetmatch.in_code; decode() of both modules gives nothing (relocsafe: unknown flow, a
      barrier) for bytes elsewhere, so every walk and decoder of both, and tools/progress.py's callers of them,
      refuse them; offsetmatch's R7 and folded copies read code only (RS9_code_data_callee, RS9_om_code_data,
      RS9_code_shared_exec, RS9_listing_in_data).
  ES. The own-return-address assumption's scope (the integrator's ruling): it stands only past code the check cannot
      read. frame_walk keeps the depths esp may have where it lost it past a call through a pointer (ESP_OPAQUE: its
      inference's case), joins them, and takes a ret's `ret N` where esp is not known only when every such depth is
      0; a direct callee with no pop, a join of other depths, a write of esp it does not model give no pop (ESP_SCOPE;
      RELOCSAFE_ESP_ASSUMED=1: as before). offsetmatch.callee_pop_balanced walks sets of depths and sorts what it
      meets (see its docstring; _esp_step decides from the bytes: every part of esp and ebp, the operand size, and
      refuses what it does not model: AUD16B_om_leave16, AUD16B_om_sp16); AUD16B_pushed_ret_join, its _pop pin and
      AUD16B_sp16 pass. A callee with a path its walk cannot follow (a switch table) gave its callers a depth not
      known, as before; since unit rs10 (decision 173) it is lost (OFFSETMATCH_NO_CALLEE_LOST=1: as before).
  SE. A store to fs:[0] (seh_store: any fs: write whose bytes may cover it) registers a handler a fault runs, which
      may resume the code where no walk follows (aud16a's G_de_seh_pop: the handler resumes at a `ret 8`): decode
      gives it unknown flow (SEH_REFUSED; RELOCSAFE_NO_SEH_REFUSED=1: off), so every walk refuses or takes the worst;
      offsetmatch.callee_pop_balanced likewise (OFFSETMATCH_NO_SEH_REFUSED=1: off). dfequiv's mirror of its C++ EH
      check (a verified stub, no try blocks) is not made here: every registration is refused.
  XJ. x87 effects that depend on a value: every row against the SDM (_x87_effect's docstring); fptan and fsincos
      push only where |st0| < 2^63, so their effect is the join, not known (AUD16B_x87_fptan_range passes).
  BC. Every comparison of two orders compares every cell insn_cells names: dependence (dep_cells: the data pointer
      and the freed registers too) and x87_block_same (block_cells_why: each cell its run does not compare, from the
      same writers at each read and at the block's end where it is read later, the freed registers by the values the
      pops free, from X87's run; a call reads its callee's cells; a ret reads every cell, RET_CELLS,
      but the freed registers' contents, which only RELOCSAFE_RET_STFREE=1 reads there: on, it costs DynoTri::RayCast
      0x5a1fd0; off by the maintainer's decision 174 (the convention's return side, Assumptions); BLOCK_CELLS;
      RELOCSAFE_NO_BLOCK_CELLS=1, RELOCSAFE_NO_RET_CELLS=1: off).
      AUD16B_x87_fdp_order passes; RS9_fst_fdp_pair (`fst [a]; fst [b]` exchanged before a callee's fnstenv),
      RS9_fdp_read_in_block, RS9_stfree_callee, RS9_ret_cells and RS9_ret_stfree pin it.
  Small: _X87_FDP (dead) removed; offsetmatch.om_kind takes ud0 and ud1 for traps, as ud2.
The maintainer's decisions 173 and 174 (unit rs10, 2026-12-31, on unit rs9's questions):
  CL. A readable callee that offsetmatch.callee_pop_balanced's walk cannot follow (a switch table it does not follow,
      a trap, its cap, a call into its own cycle) is code the check reads: its callers get no pop (decision 173;
      OFFSETMATCH_CALLEE_LOST on by default, OFFSETMATCH_NO_CALLEE_LOST=1: as before). The walk follows a switch's
      dispatch where its guard dominates it, as dfequiv's jt_single proves a callee's (`cmp R, K` whose flags reach a
      `ja` falling through towards the dispatch, R unchanged between, or the two-level form's byte table read at such an
      index; the tables read from sections not written; every entry in the function's own code, in a read-only
      executable section, and walked; OFFSETMATCH_NO_TABLES=1: off). RS10_jt_* and RS10_callee_lost_trap pin it.
      frame_walk needs no change: it follows a dispatch by jump_table (every dword within 64 KB of the jump, extra
      entries only adding paths; the dispatch reaches only its table's entries: the Assumptions) and already gives no
      pop past a direct callee whose walk fails (ES).
  RS. The return side of decision 167's convention (decision 174): at a ret, the caller reads no x87 register the
      function freed, only st0 if it returns a float (Assumptions); RELOCSAFE_RET_STFREE stays off (BC).
  TJ. The integrator's reading of unit rs9's other point (an outcome, not a decision): a tail jump through a pointer
      at the entry depth (`jmp dword ptr [eax + 0x28]`, a memory operand with no index register) is code the check
      cannot read, inside the own-return-address assumption's scope (ES): taken as a call through a pointer and its
      ret (OFFSETMATCH_TAIL_LOST=1: lost, for comparisons). (Unit rs11: only through an absolute `[X]` now, C below.)
The audit aud17b's holes (unit rs11, 2027-01-01: the integrator's rulings, each family closed by one mechanism):
  A. One answer to "where may control go from this line" (fall_to, Side.fall_idx, successors()) for check(),
      listing_why and same_bytes: a line's fall goes to the code line its bytes end at, or past the listing's last
      byte only onto a trap both sides hold (int3: GameSystem::ExitGame 0x44b580's `call exit`, decisions 160 and
      175: no debug trap resumes it, no handler outside the code read does); anything else refuses (listing_why:
      "control leaves the listing past its end onto no trap"), and successors() gives None (a path not known) for a
      last jcc as for a last fall, which flags_read_after_call follows (AUD17B_end_jcc_loop,
      AUD17B_exact_fall_past_end).
  B. listing_why's padding exemption holds only where every computed jump follows its table (`jmp [R*4 + T]`, T a
      table of the listing); a jump through a register or another pointer may land on the padding
      (AUD17B_pad_computed_jump).
  C. offsetmatch's TJ takes a tail jump through a pointer for the assumption's case only through an absolute `[X]` in
      the image (_tail_pointer): `jmp dword ptr [esp]`, or through a register that may hold a copy of esp, jumps to
      the function's own return address (AUD17B_om_tail_ret_slot, RS11_om_tail_esp_copy); any other form is a path
      not followed (decision 173: lost).
  D. offsetmatch forgets ebp's depth after a direct call unless the callee's frame walk shows ebp preserved
      (_callee_keeps_ebp; AUD17B_om_bp_callee, AUD17B_om_bp_lost_callee).
  E. Past a call through a pointer a callee pops no more than its caller pushed (the ruling, aud17b's option (b)):
      frame_walk's mark (ESP_OPAQUE) holds intervals (the depth at the call up to the entry esp, _esp_opaque_call),
      which its own later moves shift, and a ret is taken only where every interval holds the entry esp
      (_esp_opaque_ret: d + delta <= 0 <= delta); _infer_esp takes only k <= 0; offsetmatch's depths likewise
      (_opaque_depths, _at_entry). AUD17B_opaque_pushed_ret refused; MSVC's `push esi; call [p]; pop esi; ret N`
      kept (RS11_*_bound_msvc). ESP_BOUND, OM_ESP_BOUND; RELOCSAFE_NO_ESP_BOUND=1, OFFSETMATCH_NO_ESP_BOUND=1: off.
  F. The x87 instruction pointer, its segment and the opcode (FIP, FCS, FOP, which fnstenv and fnsave store) are the
      cell fip (FP's note corrected): every non-control x87 instruction writes it (ffree, ffreep, fincstp, fdecstp,
      fnop may keep it), fnsave and fninit clear it, frstor and fldenv load it, a call writes it, fxsave is a
      barrier; where a line or a direct callee may read it, the writers reaching it must be the same paired lines at
      the same offset from the function's start with the same FOP bits (fip_why, prove's step 5; FIP_CHECK,
      RELOCSAFE_NO_FIP_CHECK=1: off). AUD17B_fip_order refused. A ret's read of it (a caller's fnstenv after the call)
      was RELOCSAFE_RET_FIP=1, off by default, an assumption; since the maintainer's decision 180 (unit rs12) a ret
      reads it (RET_FIP, on; RELOCSAFE_NO_RET_FIP=1: off, for comparisons only: the assumption back), which cost 17
      counted functions (docs/matching.md, round 12) until "Unit rs12" below compared a callee's places.
  TE. offsetmatch.callee_pop_balanced ends a path at a trap (OM_TRAP_END, decisions 160 and 175; the pop then the
      walk's own rets'), and proves a call cycle's pops by induction (OM_CYCLE_INDUCTION: each member's hypothesis
      the `ret N` its own rets say, every member walked again under the hypotheses, an answer kept only where every
      member it rests on confirms its own; since unit rs13 a whole component at once, "The audit aud18b's holes"
      below). OFFSETMATCH_NO_TRAP_END=1, OFFSETMATCH_NO_CYCLE_INDUCTION=1: as before. Action_PlayCutscene 0x440220 stays lost: its callees' walks reach C's, D's and E's refusals (a
      virtual tail call `jmp dword ptr [edx + 0x2c]` at 0x41e81d and 0x41e884; `__security_check_cookie`, whose
      frame walk refuses its SEH failure path, before `leave` in every /GS function with an ebp frame, 0x5b85fe
      among them; a loop of virtual calls in 0x572cd0 whose intervals grow past DEPTHS); with the three undone in a
      scratch probe it pops 0 on both sides.
  Small: seh_store refuses a load that may give the TIB's own linear address (fs:[0x18], any field TIB_NOSELF does
      not list, one through a register: a registration through it, RS11_seh_self); a jump table's bytes only where
      table_ok says (a section not written, not the import table, which lies in .rdata but the loader writes before
      any code runs: RS11_jt_*); an image with no section list gives no range to the section checks (the tests'
      stand-ins carry one: RS11_no_sections); block_cells_why reports in line order.
Unit rs12 (2027-01-01, the maintainer's decision 180: a ret reads the x87 instruction pointer):
  RF. RET_FIP on (RELOCSAFE_NO_RET_FIP=1: off, for comparisons): a caller's fnstenv or fnsave after the call stores
      the FIP, FCS and FOP the function leaves, so fip_why compares them at every ret; rs11's assumption (no caller
      reads them) is gone. It cost 17 counted functions (6416 to 6399), each a ret a callee's x87 code reaches.
  PL. A callee's writer compared by its place, not refused (FIP_PLACES; RELOCSAFE_NO_FIP_PLACES=1: off, rs11's rule):
      FIP holds a code address, equal on the two sides up to relocations where it is the same instruction of paired
      code, the same offset in two functions reccmp pairs. callee_fip_places walks the callee's code (image_insn,
      image_succ) carrying the places that may reach each instruction: a whole writer's ("at", the key of its
      function, its offset from that function's entry, its FOP bits; _fip_place), a partial writer's added (ffree,
      fincstp, fdecstp, fnop), FIP_IN for a path with none; a direct call puts its callee's set there, FIP_IN in it
      replaced by what reached the call (so a writer in a nested callee keeps that callee's own place); not known
      (FIP_UNKNOWN): a call through a pointer, into its own cycle of the call graph, a jump to an import, a line of
      unknown flow or not decodable, a path that leaves the code known, frstor and fldenv (fip from memory), a writer
      past its function's extent (code past a tail jump: another function's) or in a function with no pairing. The
      pairing (fn_pair) is reccmp's matched functions, by name (attach_functions: each image's entry to the
      original's address of the pair, and its size there: ours our PDB's, the original's the size reccmp gives it, up
      to the next entity it knows; a function of ours two originals pair with, none), the key compared on the two
      sides; nothing less certain (a placeholder's equal text, an unmatched function) pairs. fip_why takes a callee's
      writer only where both sides' sets are equal and hold one place: a join of places or a path with no writer
      refuses, since which path the callee takes is not compared (a callee is no proof). A callee whose every path to
      a ret writes none (its set FIP_IN alone: __security_check_cookie, whose x87 code lies on its failure path, which
      ends in a trap) keeps fip: no writer (_fip_writes). RS12_fip_* cases. Of RF's 17, 4 come back (6403): the
      other 13 have a callee whose places join (_ftol2's three exits, GUIMaker::DrawBox's paths), a path with no
      writer, or a call through a pointer on the path to the ret (docs/matching.md, round 12). FIP_PATHS (on since
      the maintainer's decision 184, 2027-01-01; RELOCSAFE_NO_FIP_PATHS=1: off; 6403 -> 6410): the FIP a paired callee
      leaves is a callee result, given the same on both sides as its return value is (unit rs13, after the audit
      aud18b: before, this said the callee takes the same path on both sides, which 184 does not say), so its set of
      places need only be equal on the two sides, and a path of it with no writer leaves what reached the call in the
      caller (_fip_with_caller: a line of its own, the same offset and opcode bits on both sides, or its entry value).
      What carries soundness under 184: what the callee passes on from its caller (FIP_IN, a path with no writer) is
      compared as the caller's own writers are, a place not known refuses, and each place names the function reccmp
      pairs (its key), so both callees are paired. The equality of the two sets is stricter than 184 needs: it adds
      that the paired callees' own writers lie at the same offsets with the same opcode bits (a paired callee whose
      x87 code lies elsewhere on one side refuses), which 184 gives as a callee result. RS12_paths_* cases.
  EJ. A jump that leaves the function (_exit_target: a jmp or jcc out of the listing, a tail call, or one through a
      pointer that is no switch's dispatch) reads fip: its callee's reads at its entry (callee_cell_reads; through a
      pointer none with CELL_CONVENTION), and with RET_FIP what the caller reads after the callee's ret: the tail
      callee's one place, the same on both sides, or, where it writes none (_tail_places: FIP_IN alone), the value at
      the jump, compared as a ret's; a jump out through a pointer refuses. Before, fip_why read neither: a tail callee
      that reads fip at its entry passed (RS12_fip_tail_reads). RS12_fip_tail_* cases.
The audit aud18b's holes (unit rs13, 2027-01-01: the integrator's rulings, each family closed by construction):
  TE. offsetmatch.callee_pop_balanced computes a call cycle's pops a whole strongly connected component of the call
      graph at a time (_cpb_component): the graph from each function's direct callees on its walk's paths
      (_cpb_callees, a walk that rests on no other answer), Tarjan's algorithm, each component after every one it
      calls; one hypothesis per member (the `ret N` its rets say, the calls of members at a WAIT depth), every member
      walked under the hypotheses, the answers kept only where every member's walk gives its own, else (no
      hypothesis, none new, INDUCTION_ROUNDS spent) every member none; no answer and no opaque mark is recorded before
      the component's. Before (rs11's _cycle_root), a member's answer could rest on a hypothesis whose owner's walk
      never checked it, and the answer depended on which function was asked first (AUD18B_om_cycle_unconfirmed), and
      a walk in progress left an opaque mark a caller took for code not read (AUD18B_om_cycle_opaque).
      RS13_om_cycle_orders asks every order of three cycles' members; RS13_om_rounds_spent pins the rounds' bound.
  TR. A trap (is_trap: int3, hlt, ud2, the table's rows with a ret's flow and no ret) reads the whole context its
      handler is handed (the ruling, aud18b's option a; decision 172 has what such a handler is handed checked):
      insn_cells gives it every cell (the xmm registers, the x87 positions, status word, freed registers, FDP and
      FIP with FCS and FOP, the control words, DF, the flags), and fip_why (_fip_reads), block_cells_why and
      callee_cell_reads take its read from there; check_texts takes every general register live at it and in place
      (as at a barrier). Before, fip_why read fip only at a ret (AUD18B_fip_trap), callee_cell_reads took a callee's
      trap for no read (AUD18B_fip_callee_trap), and a register renamed before a trap passed
      (AUD18B_trap_reg_rename, an ASSUMES case, now a refusal); block_cells_why read a trap's cells as a ret's.
      RS13_trap_cells, RS13_trap_callee_cells, RS13_trap_stfree and RS13_trap_reg_swap pin it.
  TJ. offsetmatch's TJ reads `jmp dword ptr [X]` as a tail call through a pointer only where read_only(image, X,
      X + 4) holds (.rdata and the import table there; the ruling): a writable static may hold a copy of the return
      address (AUD18B_om_tail_global_ret_slot: `mov eax, [esp]; mov [X], eax; jmp dword ptr [X]`, a ret that pops
      nothing); C's argument held for where the pointer lies, not for what it holds. A function-pointer global in
      .data is now a path not followed (RS13_om_tail_data). _tail_pointer's segment test is dropped (the prefix test
      implies it); the prefix test decides a segment override seh_store does not (gs: RS13_om_tail_gs).
  Notes. FIP_PATHS's wording follows decision 184 (PL above: the FIP a paired callee leaves is a callee result, and
      what the set equality adds); offsetmatch's _callee_keeps_ebp reads preserved alone (empty where the frame walk
      failed); block_cells_why's fip read at a ret never refuses with FIP_CHECK on (fip_why compares places), and is
      the one check of it with RELOCSAFE_NO_FIP_CHECK=1; unit rs12's mutant #21 (an orig exit paired with no line) is
      pinned by calling fip_why with such a pairing (RS13_fip_exit_unpaired: prove's pairings are one to one), its
      #9 (a callee's jump to an import followed) is equivalent (image_succ gives such a jump no successor).
Unit rs14 (2027-01-01), after the audit aud19b, each family closed by construction per the integrator's rulings:
  RA. A readable callee that writes its own return address's slot (AUD19B_*_ret_slot_write, _copy, _ret_slot_skip*:
      `add dword ptr [esp], 3; ret` returns past its return address; the pop walks proved esp at its entry value, not
      what the slot held). The return address is a value in its slot: frame_walk's slot 0 holds RA at the entry, and
      its copies are RA (exact: a `mov`, a pop, a `push dword ptr [esp]`, an exact store into a slot) or RAD (a value
      from it), in registers and slots, with _frame_merge joining them; where esp is lost past a call through a
      pointer (ESP_OPAQUE) the mark RA_SLOT keeps it, inside E's bound, until esp is known again; a store that may
      reach the slot, esp above it (_ra_dead: dead below esp), a join with a frame address, or a callee handed it
      that may leave it back, all end it. A ret returns home only where the slot holds RA and esp is its entry value:
      known there, or lost only where its `ret N` is taken (ES: past calls through a pointer, every path's interval
      holding the entry esp); a ret where esp was lost in code the walk reads (a direct callee whose pop it does not
      have, a join of depths; RS14_rs_ret_esp_lost, RS14_rs_ret_esp_ambiguous, FrameInfo.ret_esp; on since the
      maintainer's decision 188, which paid its one function; RELOCSAFE_NO_RET_ESP=1 off: see RET_ESP) and a walk that read a switch table past its end
      (jump_table's extra entries, at other depths: 0x5473e0, the audit's false positive; FrameInfo.tables) ask
      offsetmatch's walk, which knows a direct callee's pop and follows a table under its guard alone, before they
      take the return for not known (ret_home; else ret_n none, FrameInfo.ret_why). A direct callee whose return is
      not known (ret_known: every member of its call cycle, offsetmatch.returns_home where finfo's walk fails; an
      import thunk by the assumption) ends the caller's too. A callee neither walk follows (finfo fails, offsetmatch's
      walk gives no pop) is taken to return home, as code the check cannot read is, unless offsetmatch's walk finds
      its return address written, moved or transferred through, and a ret past it at an esp not known (lost only past
      such callees since it was last known, the mark ESP_UNREAD; RS14_rs_ret_esp_unread, an ASSUMES case, and
      _unread_and) as a ret at the entry esp, only with RELOCSAFE_NO_RET_UNREAD=1 (for comparisons): by default
      (RET_UNREAD, on since the maintainer's decision 188) its return is not known, which costs xCutscene 0x46db70,
      whose __security_check_cookie's failure path tail-jumps into a function that calls __SEH_prolog; a later unit
      models __SEH_prolog's frame to win it back). offsetmatch's walk tracks the same in its fifth state part (_ra_step, _ra_join: esp, ebp and
      copies of esp from mov, lea, push esp and pop, add and sub of a constant, xchg; the slot dead below a known
      depth): a ret where its slot may hold another value is lost (no pop; LOST for a direct caller). check_texts
      refuses a pair that calls a direct callee whose return is not known, before its early return for pairs that only
      move lines (AUD19B_ret_slot_skip: the lines after the call need not run next). The write back of the value
      itself (`pop ecx; ...; push ecx; ret`, AUD11B_xe_ret_rule_pin, RS14_ret_write_back) stays allowed.
      RELOCSAFE_NO_RA_HOME=1, OFFSETMATCH_NO_RA_HOME=1: as before.
  RB. A call or jump through the return address's value (`call dword ptr [esp]`, `mov eax, [esp]; call eax`:
      AUD19B_*_call_ret_slot*) is not a call of a function: its code is the caller's continuation, which may pop past
      the caller's return address, so E's bound ("no more than its caller pushed") is a function's only; both walks
      refuse a transfer through RA or RAD (the function's return not known). A read that only copies it (`push dword
      ptr [esp]`, AUD18B's controls, RS14_ret_copy_read) stays allowed; a store of it where the walk does not follow
      it (a static: RS14_ret_copy_stored), or a load into an x87 or xmm register, is refused.
  TC. A callee's trap reads the whole context wherever it is (the ruling; TR for the function's own): callee_live_in
      and mark_live_in's _live_graph take every register live at a trap (is_trap, the one source of every liveness
      and cell reader), callee_overwrites and callee_must_write take no trap for a ret (AUD19B_callee_trap_reg_*,
      RS14_live_trap).
  SW. The x87 status word (its condition codes C0-C3, C1 apart) is one cell like the others; the written assumption
      that they do not live across a call or ret is gone (the ruling: it was never the maintainer's). A trap reads it
      (FSW_READS), a ret reads it (RET_FSW: RELOCSAFE_NO_RET_FSW=1, off, for comparisons), a direct callee the check
      reads reads it where its code does (callee_cell_reads) and passes it through where its code does not write it
      (X87 keeps the values across the call, and x87_block_same compares what each such callee reads, call_sw), and
      after a callee the check cannot read it is that callee's result (decisions 167 and 171). x87_block_same's end
      check asks whether the status word is read after a block's end (a ret's read included), not only whether a
      compare ends the block. FSW_KILLS stays: a compare writes C0-C3 whole, while the cell rule takes the status
      word as one cell that a compare also reads (its sticky exception flags), so it does not subsume it.
Unit rs15 (2027-01-01), after the audit aud20b, by construction per the integrator's rulings: the two walks had each their
own partial idea of what an instruction reads and writes; now both read one table and one placing.
  ONE TABLE. TABLE_ROWS (decode(): each operand read and written, whole or part, by the SDM, the implicit ones, the
      flags, x87 and xmm state, the flow) is the one table of instruction effects: frame_walk, its access(), saved(),
      _acc_ra, _ra_step, the taint domain and the liveness read decode()'s Insn, and offsetmatch's walk reads the same
      row for every instruction (offsetmatch.table_insn: its _ra_step, and its pop walk, which refuses an instruction
      with no row, as frame_walk does, and takes the row's writes of esp and ebp with capstone's;
      OFFSETMATCH_NO_TABLE_ROWS=1: walked past, as before). Before, offsetmatch's
      _ra_step read capstone's access marks, which give cmpxchg's, cmpxchg8b's, the rotates' to memory, 13 setcc
      forms' and the SSE stores' writes as reads (W: AUD20B_om_ret_slot_*), took a part of a register's copy for the
      whole (P: `mov bl, al`, `xchg ah, al`), and placed no access with a segment override (AUD20B_om_call_ss). The
      instructions both images contain (unit rs15's scan of every instruction the report's functions reach, in either
      image: 373 forms) are each on a row but the SEH registration, refused by design; the rows were checked against
      the SDM, one case per kind (relocsafe_test.py's _RS15_ROWS; docs/matching.md, round 12), which found leave's
      load of [ebp] missing from its row (RS15_leave_ra: now on it, so the return address's tracking reads it).
  ONE PLACING. place() places a memory access for both walks: its base, index, displacement and size (a segment
      override es:, ds:, ss: or cs: flat, E: the segment model every implicit access rests on; gs: refused, decode;
      fs: the TIB, decision 162), a register holding a known copy of esp or a frame address, and a string
      instruction's access through its own register (S: `mov edi, esp; stosd` writes [esp]; a repeated one ecx elements
      from its start up, DF clear by decision 157 where no std or popfd of the walked code may set it, df_may_set, the
      count where the walk knows ecx, ECX_COUNT, `mov ecx, N`, else the whole run upward; before, frame objects only:
      AUD20B_rs_str_*, AUD20B_str_ret_slot_skip); a part of a register holds no copy of the whole (P). Its answers: a
      known range; frame objects only (an index, a bit string's register offset: the saved-slot exemption); anywhere
      (esp lost: _acc_ra then reads ESP_OPAQUE's intervals, and RA_SLOT's slot where one may reach it; before, no read
      with esp lost was taken to reach the slot, though RA_SLOT keeps it home). RELOCSAFE_NO_STR_PLACE=1: a string
      instruction's frame access of frame objects only, as before, for comparisons.
  T.  offsetmatch's verdict settles only what frame_walk could not judge (finfo's fallbacks, _om_settles): an exit where
      it lost esp (RET_ESP), and, where it read a switch table past its end, a node offsetmatch's walk (which follows
      the table under its guard alone) never reaches; never what frame_walk found (FrameInfo.ret_judged: an exit not
      home, a node of ra_bad, a join's). Before, where frame_walk followed a table its verdict replaced frame_walk's
      for the whole function (AUD20B_rs_table_ra_bad), and RET_ESP's over another exit found not home
      (AUD20B_rs_ret_esp_other_exit). RELOCSAFE_NO_OM_UNJUDGED=1: as before.
  F.  The return address through the status flags: since decision 166 they are taint cells, so both walks follow it
      there (RA_FLAGS; offsetmatch's "flags"): an instruction that reads a flag the return address reached reads it
      (`shl eax, 1; adc ebx, ebx` rebuilds it through CF: AUD20B_ret_flags_call), pushfd pushes it, one that defines
      all five of CF, PF, ZF, SF and OF from no such value clears it, a callee keeps it and is handed it; a transfer
      through a value built from it refuses. (The old text cited the Assumptions' "a value rebuilt from the flags, as
      from branches", which held only with RELOCSAFE_NO_TAINT_FLAGS=1.) RELOCSAFE_NO_RA_FLAGS=1: as before.
  K.  offsetmatch's walk takes a direct callee's ebx, esi, edi and ebp as kept only where that callee's frame walk
      shows them preserved (finfo), as frame_walk does; a call through a pointer and an import keep the convention
      (the accepted assumption). Before, always (AUD20B_om_callee_saved_ra). OFFSETMATCH_NO_CALLEE_KEPT=1: as before.
  X.  Side.dead_after(pos) starts at pos's successors (successors(), the one answer to "what may run next": a jmp's
      target, both of a jcc's ways, a fall only where the bytes end at the next line), as do dead_before, flags_dead_
      after, flags_dead_from and _reach; before, the line after pos, so x87_block_same's and block_cells_why's end
      checks at a block ending in a jump read code reached only from elsewhere and never the target
      (AUD20B_x87_block_jmp_fsw; pre-existing since unit rs4).
Unit rs16 (2027-01-02), after the audit aud21b, by construction per the integrator's rulings (each with a switch that
turns it off for comparisons; docs/matching.md, round 12; docs/decisions.md):
  I.  An index of scale 1 with no base is a base: Acc normalises `[reg*1 + d]` when decode() makes it, so place() and
      every other reader of an access see `[reg + d]`, a frame address plus a constant, "at" (before, "objects", an
      element of a frame array, the saved-slot exemption: AUD21B_rs_index_only, AUD21B_index_only_ret_slot). Every
      other indexed form is as the ruling of 2026-12-29 has it. RELOCSAFE_NO_INDEX_BASE=1: as before.
  PM. pop m32's row carries sp+4: its memory operand's address through esp is computed after the increment (the SDM),
      and decode() places it from esp before the instruction as every access is, so `pop dword ptr [esp]` writes the
      slot above, for every reader (offsetmatch's walk through place(), its R6; before, the slot the pop read:
      AUD21B_om_pop_mem, AUD21B_pop_mem_ret_slot). The frame walk refuses a pop to memory, as before.
      RELOCSAFE_NO_POP_SP_AFTER=1: as before.
  FA. AF is followed on its own (option (b)): RA_AF, AF's mark (offsetmatch's "af"; its reads and writes by
      _insn_status's flags, the rule RA_FLAGS follows for the five), which an instruction reading AF reads (lahf,
      pushfd: _af_reads), one writing the flags from a value of the return address sets (AF defined or left undefined:
      _af_writes), and only one defining AF from no such value clears; test, and, or,
      xor and the shifts leave AF undefined (FLAGS_STRICT) and keep the mark (AUD21B_ra_flags_af: `add dl, 8; test
      esi, esi; lahf`). RA_FLAGS is CF, PF, ZF, SF and OF's, as before. A callee handed the mark is handed it (decision
      151 speaks of a read across a call, not inside the callee), and may leave it. RS15_pin_flags_handed_control's
      `xor eax, eax` became `sub eax, eax` (every flag defined): the control, not the rule. RELOCSAFE_NO_RA_AF=1: one
      mark for the six flags, as before.
  XD. FDP and FSW are cells like the others for the mark (_ra_x87_cells, both walks' one rule: an instruction that may
      leave a value of the return address in an x87 or xmm cell makes its return not known): an x87 memory operand's
      address in FDP, which fnstenv stores (AUD21B_ra_fdp), a compare's outcome in FSW, which fnstsw reads
      (AUD21B_ra_fsw); FIP and FOP (the instruction's own address and opcode) as before. RELOCSAFE_NO_RA_FDP_FSW=1: as
      before.
  AL. offsetmatch's walk places an access through esp at a LOST depth "any" (_ra_base's UNPLACED), a push there too
      (not home, every pushed slot dropped), as this file's frame walk places one where it lost esp (clobber anywhere,
      RA_SLOT dropped: RS16_rs_lost_store), and a copy of esp made there is one of a depth not known; a join of more
      than DEPTHS depths is LOST, likewise (RS16_om_join_depths, RS16_om_join_push). Before, such an access was not
      judged, and `mov esp, ebp` took the path home (AUD21B_om_aligned_store, AUD21B_aligned_store_failed_walk). A
      depth not known (None) arises only with the bound switched off and is not judged, as before.
      OFFSETMATCH_NO_LOST_ANY=1: as before.
  AD. (The same case, by construction) offsetmatch's `and esp, imm` no longer loses esp: each depth D becomes the
      interval (D, D + ~imm), tagged so that no assumption takes it for the entry esp (offsetmatch._aligned, _at_entry;
      LOST past a call through a pointer), and an aligned frame's accesses, through esp or a copy of it, are placed
      where its esp may be. With AL alone the CRT's _ftol2 (0x5b4d0c: `and esp, -16`, then stores below its frame's
      top, `leave; ret`) had no pop, and GUI_GetLegoCount 0x45e680 and NuRndrSphereMtx 0x5436f0 lost their R6 with it;
      with AD its stores stay below its return address and AL costs nothing. OFFSETMATCH_NO_ALIGNED=1: LOST, as before.
  JT, DT. One reading of a switch table for both walks: offsetmatch.table_guards (the guard `cmp R, K; ja`, or its byte
      table's `movzx`, on every path into the dispatch; each entry the guard lets through read from a section not
      written and not the import table, rs11's table_ok, in the function's own code); jump_table answers from it,
      image_succ takes a function's entry for it, so frame_walk, every image walk and df_may_set (over the walk's own
      successors, rs11's) follow exactly the entries offsetmatch's walk follows, and a dispatch with no guard is not
      known (refused). Before, the dwords within 64 KB of the dispatch (AUD21B_rs_table_far_case: a case farther away
      missed; AUD21B_om_df_far_case: its std not seen by df_may_set). CallGraph.body reads a table's dwords in order
      (table_dwords: in the function's own code, capped at JT_CAP, refused past it: RS8_jump_table_cap's intent) and
      bounds them by table_bound, round 7's proof, as before; FrameInfo.tables (a walk reading a table past its end)
      holds only with the switch off. RELOCSAFE_NO_GUARDED_TABLES=1: this file's walks read the 64 KB, as before.
  The gaps (aud21b's notes): offsetmatch's seh_store and R6 (slot_bijection) read the instruction's row, not
      capstone's access marks (OFFSETMATCH_NO_ACCESS_ROWS=1: as before), and tools/insn_table_check.py (rs15's scan as
      a command) lists every instruction form both images contain and fails on any with no row.
Assumptions: C's object model (no code reaches a frame through a pointer it did not get from that
frame's own address: no dangling pointer into a dead or unallocated stack, rules c and d; since unit rs3's DL
checked, not assumed, for an address of its dead frame that a direct callee outside a cycle of the call graph, whose
own frame walk succeeds, leaves in a register or, pushed, in its argument cells at a ret (since unit rs4's DF at a
wild exit too, by the caller's esp after the call, and through arithmetic and joins, FD; since decision 161, unit
rs5, also one that a direct callee whose own walk fails leaves, one a callee leaves in a register it neither
preserves nor must write, and an indirect callee's and a cycle member's: DF's three parts, on, each with a switch
that turns it off for comparisons, RELOCSAFE_NO_DEAD_FAILED, RELOCSAFE_NO_DEAD_KEPT, RELOCSAFE_NO_DEAD_UNREAD;
since decision 163, unit rs5, one a callee given a frame address hands back in a register it does not preserve: CD,
RELOCSAFE_NO_CALLEE_DERIVED; since unit rs6, after the audit aud13b, through memory, the xmm registers and the x87 stack
(TD), one at or above its entry esp (F2), one a failed callee pushes into its argument cells (F5), and what a dead frame
holds where a function reads through a mark (F3)); still assumed for one left in memory, its argument cells by a `mov`
too (RS3_dead_left_arg_cell: C's object model as decision 156 reads it: a push into the argument cells is decision 161's,
checked), for what an indirect callee (a virtual call, a call through a pointer) reads through a mark and leaves in its
argument cells (its code is not known: C's object model), that such a callee follows the calling convention for the
xmm and x87 registers (CELL_CONVENTION: it reads none, and leaves the x87 stack empty but for st0; the maintainer's
decision 167, 2026-12-31, of a kind with decision 164's: a callee the check cannot read, a virtual call or an import,
reads no xmm or x87 register, and all of the x87 state is meant: st0..st7, the status word, the control word, the
data and instruction pointers (decision 171), and leaves the x87 stack empty except st0; its caller's half is checked,
CONVENTION_CALLER; decision 169: such a callee reads no status flag at its entry; decision 170: it leaves no mark in
the x87 control word, MXCSR or DF, which are cells, TAINT_CONTROL, and a direct callee is judged from its code; and
its return side, decision 174, 2026-12-31, for every function: at a ret, its caller reads no x87 register the function
freed, only st0 where it returns a float, so a ret does not read the freed registers' contents, which an fnsave in a
caller would store; RELOCSAFE_RET_STFREE=1 reads them for comparisons, which costs DynoTri::RayCast 0x5a1fd0: BC), for
a value rebuilt from the status flags or the x87 status word only with RELOCSAFE_NO_TAINT_FLAGS=1 (a comparison's
outcome, as a branch's; on since decision 166; F3 takes a mark in them at a ret for one no caller reads through only
with RELOCSAFE_NO_EXPOSE_FLAGS=1, unit rs7's EF); that the x87 control word, MXCSR and DF hold no frame address's bits
only with RELOCSAFE_NO_TAINT_CONTROL=1 (unit rs7's CW, replaced by decision 170); that no code is written while it
runs (decision 168: every check reads the image's bytes; tools/progress.py refuses to count where a section of code
of either image is writable, so such a write faults, and faults are ruled out below); a callee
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
so such a slot is read only by the pops that restore it and the accesses frame_walk places (place(),
unit rs15: through esp or a register holding a frame address at a known offset, plus the constant
displacement, a string instruction's through its own register, a rep's from its start up); the stack below esp is dead
(Windows x86 has no red zone: nothing reads below esp, which an exception's dispatch may
overwrite); EFLAGS across a call: compiled code never reads flags set before a call after it,
which is enforced on both sides of the function checked (flags_read_after_call: a line that may
read the flags a call left, with no whole write between, rejects); since round 10 (FLAGS_CALL) a
call reads the status flags its callee may read as given and keeps those it may keep to its ret,
from the callee's code (callee_flags), and only one that keeps none is a whole write; the only
assumptions left are tools/dfequiv.py's for AF (no callee reads an AF it is given, no caller reads
an AF a callee leaves: the maintainer's decisions of 2026-12-29); a flag an instruction leaves
undefined is not taken for written (round 10's FA, FLAGS_STRICT; before, compiled code was assumed
never to read one). With FLAGS_CALL off, as before: a call is taken to write them whole, and its
callees and tail jumps' targets are assumed to read none at their entry. DF is no status flag:
every call reads it (round 10's H2). A function's callers may read the flags it leaves at its ret
(tools/dfequiv.py's FLAGS_CALL takes them as a call's result): since unit fx4 (2026-12-29, after
unit aud5b's audit) a ret reads EFLAGS (flags_dead_after, flags_dead_seq; flags_dead_after_jcc
since round 10's FR), so two flag writers before it keep their order and the flags at every ret
are the same computation on both sides (FL_RET_CASES in tools/relocsafe_test.py;
RELOCSAFE_NO_FLAGS_RET=1 turns it off for comparisons; it cost nothing: docs/matching.md, round
12). Before, the callers were assumed not to read them; a function returns through its own return
address, with esp at its entry value (frame_walk infers esp after a call whose effect it cannot
see, an indirect one, from the rets back; not assumed of a function that loads esp from a value,
as __chkstk does; since unit rs9, the integrator's ruling on its scope, only past code the check
cannot read: a call through a pointer or an import, and in offsetmatch a tail call through a
pointer and, as before, a callee with a path its walk cannot follow; where a walk loses esp in
code it reads, it gives no pop: "Unit rs9" ES above; since unit rs11, within a bound: such a callee
pops no more than its caller pushed, E above, and a tail call only through an absolute pointer, C;
since unit rs14, the integrator's rulings A and B after the audit aud19b, in code the check reads the
return address is a value tracked in its slot, through esp, ebp and the copies of esp the walks follow (a
32-bit register copied by mov or xchg, lea, an add or sub of a constant, push and pop; not a part of one; unit rs15:
and through the status flags, F), by frame_walk (RA, RAD, RA_SLOT, RA_FLAGS, _ra_step, _ra_dead) and offsetmatch's
walk (_ra_step) alike, reading one instruction table and one placing (unit rs15): a ret where the slot may hold
another value, a transfer through the value, or a store of it the walk does not follow makes the
function's return not known, ret_known, and check_texts refuses a pair that calls such a callee; a
read that only copies it and a write back of the value itself stay allowed; a call through it is no
call of a function, so E's bound is a function's; RELOCSAFE_NO_RA_HOME=1 and
OFFSETMATCH_NO_RA_HOME=1: as before; a direct callee that neither walk can follow, in which
offsetmatch's walk finds nothing against its return address, gives no known return (RET_UNREAD),
and a ret at an esp the frame walk lost in code it reads is answered by offsetmatch's walk
(RET_ESP): both on since the maintainer's decision 188 (2027-01-01), which paid their one function,
xCutscene; RELOCSAFE_NO_RET_UNREAD=1 and RELOCSAFE_NO_RET_ESP=1 turn them off, for comparisons);
the game runs normally (decision 160: no debug trap, #DB or #AC, resumes its code) and no exception
handler outside the code read resumes the code read (decision 175), so a trap (int3, ud2) ends its
path: a listing may fall past its last byte onto one (A), and a pop walk's path ends there (TE); the
handler is handed the whole context, which a trap reads (TR, unit rs13);
(the maintainer's decision 180, 2027-01-01: no assumption on the x87 instruction pointer, segment
and opcode a function leaves at its ret, FIP, FCS, FOP: a ret reads them, RET_FIP, and fip_why
compares them where a ret, a line or a callee of the function reads them); an ebp frame keeps ebp as
its frame pointer throughout; (unit rs14, the integrator's ruling after the audit aud19b: the written
assumption "the x87 condition codes do not live across a call or ret" was never the maintainer's, and
is gone, as decision 176 chose no x87-status assumption on dfequiv's line and 180 dropped FIP's at a
ret: the status word is one cell like the others: a trap and a ret read it, a direct callee reads it
where its code does, callee_cell_reads, and passes it through where its code does not write it, and
after a callee the check cannot read it is that callee's result, decisions 167 and 171 on its entry:
FSW_READS, FSW_KILLS, X87's call_sw; since unit rs4's XC every instruction's effect on them is from
the SDM and read strictly); every direct call or jump to a
function is a `call`, `jmp` or `jcc` with a rel32 or rel8 displacement, and a function's code
lies between its entry and the next known function's, reachable from its entry (an exception
handler's funclet is not: its call sites count as in no known function), and is the extent
reccmp lists; a function called through a pointer has its address as a 4-byte value somewhere in
the image (compiled code does not compute code addresses: G, H); a function called through the import table
(`call dword ptr [slot]`, a thunk's or tail call's `jmp dword ptr [slot]`, the slot in the PE header's IAT) reads no
register as an argument, as a Win32 import is stdcall or cdecl (decision 164, 2026-12-31), taken only in DEAD_LEFT's
check of a mark at a call (mark_live_in, import_branch; RELOCSAFE_NO_IMPORT_ASSUME=1 turns it off), never for a
virtual call or any other call through a pointer (thiscall passes ecx); code the runtime enters (F2)
reads no register before writing it but ebp and esp, which the runtime sets from the frame the
same on both sides, so taking every register in place there is safe; (unit rs16: the walks follow a dispatch by its
guard alone, jump_table, so what follows is CallGraph.body's) a switch's dispatch reaches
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
import os
import re
import sys
from pathlib import Path

# (unit fx4) a ret reads EFLAGS: its caller may read the flags it leaves (see "flags at a ret" above)
FLAGS_AT_RET = not os.environ.get("RELOCSAFE_NO_FLAGS_RET")
# (unit rs1, round 10) a call reads the status flags its callee may read as given and keeps the ones it may keep to its
# ret, from the callee's code (callee_flags), as tools/dfequiv.py's FLAGS_CALL takes them; RELOCSAFE_NO_FLAGS_CALL=1:
# a call writes them whole and no callee reads them (the assumption before), for comparisons
FLAGS_CALL = not os.environ.get("RELOCSAFE_NO_FLAGS_CALL")
# (unit rs1, round 10) the callee facts do not depend on the order functions are asked in: finfo walks a function on
# a cycle of the call graph (scc) with every call into its own cycle taken as unknown, and has no depth cut;
# callee_live_in and callee_must_write are memoised by their depth; RELOCSAFE_ORDER_DEPENDENT=1: as before (a
# placeholder on the member of a cycle a walk entered first), for comparisons
ORDER_FREE = not os.environ.get("RELOCSAFE_ORDER_DEPENDENT")
# (unit rs1, round 10's EB) an escaped frame address reaches the whole frame, not only the part at or above it;
# RELOCSAFE_ESCAPE_ABOVE=1: as before, for comparisons
ESCAPE_WHOLE = not os.environ.get("RELOCSAFE_ESCAPE_ABOVE")
# (unit rs2, after the audit aud8b's FA) a flag an instruction leaves undefined is no flag it defines (AF after test,
# and, or and xor too), and one the two sides may compute otherwise is read nowhere: after operands of a commutative
# operation exchanged (line_sem, verify_pattern) and after the `test ah, M` that hides a compare's order (x87);
# RELOCSAFE_FLAGS_LAX=1: as before (status_written's "a flag the manuals leave undefined counts as written"), for
# comparisons
FLAGS_STRICT = not os.environ.get("RELOCSAFE_FLAGS_LAX")
# (unit rs3, after the audit aud9b's note on XE's ret rule) an address of its own frame a direct callee leaves in a
# register at a ret (FrameInfo.dead_left; one in its argument cells too) points into dead stack after the ret, where
# the caller's next callee's frame goes: the caller's walk marks the register ("dead",) and fails where any
# instruction reads it, and a side calling such a callee is rejected unless its own walk succeeds (DEAD_LEFT, see
# "XE's ret rule" in the docstring); RELOCSAFE_NO_DEAD_LEFT=1: as before (C's object model alone excluded it)
DEAD_LEFT = not os.environ.get("RELOCSAFE_NO_DEAD_LEFT")
# The three parts of DEAD_LEFT's family unit rs4 built, on since the maintainer's decision 161 (2026-12-31, "pay the
# cost now"; unit rs5): each has a switch that turns it off, for comparisons (RELOCSAFE_NO_DEAD_UNREAD=1,
# RELOCSAFE_NO_DEAD_FAILED=1, RELOCSAFE_NO_DEAD_KEPT=1). The old switches that turned them on (RELOCSAFE_DEAD_UNREAD=1
# and the others) are still accepted and change nothing.
# (unit rs4, DEAD_LEFT's DU) a callee the check cannot read, one called through a pointer or on the function's own cycle
# of the call graph: taken as one that may leave an address of its dead frame in eax, ecx or edx (a cycle member: in any
# register it may write); off, as before: it leaves none (the assumption before decision 161)
DEAD_UNREAD = not os.environ.get("RELOCSAFE_NO_DEAD_UNREAD")
# (unit rs4, DEAD_LEFT's DF) a direct callee whose own frame walk fails (an instruction it does not model, an unknown
# flow, a use of a mark its own callee left that may reach memory): taken as one that may leave an address of a dead
# frame in every register callee_dead_regs gives; off, as before: it leaves none
DEAD_FAILED = not os.environ.get("RELOCSAFE_NO_DEAD_FAILED")
# (unit rs4, DEAD_LEFT's DK) a mark, or a frame address, in a register a callee neither preserves nor must write: the
# callee may leave it there (RS4_dead_left_call_fd), so it stays after the call (a mark, or FD); off, as before: dropped
DEAD_KEPT = not os.environ.get("RELOCSAFE_NO_DEAD_KEPT")
# (unit rs5, DEAD_FAILED's precise form) a failed callee's marks by its lenient walk where that succeeds (only the
# registers it may leave a dead-frame address in: lenient_dead_regs), not every register it writes;
# RELOCSAFE_NO_LENIENT_FAILED=1: rs4's scan alone, for comparisons
LENIENT_FAILED = not os.environ.get("RELOCSAFE_NO_LENIENT_FAILED")
# (unit rs5, DEAD_KEPT's precise form) what a callee overwrites, for a mark kept across a call, from its own walk's
# restores (callee_overwrites); RELOCSAFE_NO_PRECISE_KEPT=1: callee_must_write, as before, for comparisons
PRECISE_KEPT = not os.environ.get("RELOCSAFE_NO_PRECISE_KEPT")
# (unit rs5, decision 163) a call given a frame address (a register its callee may read, a slot of its stack arguments,
# or any escaped frame address, which it may load): every register it does not preserve may hold one after it, FD (a
# frame address of unknown offset; before, dropped, so a callee that hands back what it was given, `mov eax, ecx`, made
# a ret mark nothing: RS5_dead_left_callee_result); RELOCSAFE_NO_CALLEE_DERIVED=1: dropped, as before, for comparisons
CALLEE_DERIVED = not os.environ.get("RELOCSAFE_NO_CALLEE_DERIVED")
# (unit rs5, decision 163's precise form) a direct callee whose own walk fails but whose lenient walk succeeds keeps, after
# a call given a frame address, the registers that walk shows preserved (lenient_preserved: no FD there);
# RELOCSAFE_NO_DERIVED_LENIENT=1: every register a failed callee does not preserve, as its failed walk gives, for
# comparisons
DERIVED_LENIENT = not os.environ.get("RELOCSAFE_NO_DERIVED_LENIENT")
# (unit rs5, rule C: DEAD_UNREAD's caller side) a mark's check at a call by mark_live_in: callee_live_in without its
# depth cut and with the call graph's cycles solved; RELOCSAFE_NO_PRECISE_LIVE=1: callee_live_in, as before
PRECISE_LIVE = not os.environ.get("RELOCSAFE_NO_PRECISE_LIVE")
# (unit rs5, decision 164's assumption) a call through the import table reads no register as an argument (a Win32
# import is stdcall or cdecl), in a mark's check (mark_live_in, and the walk's own call of an import); not a virtual
# call or any other call through a pointer; RELOCSAFE_NO_IMPORT_ASSUME=1: an import reads ecx and edx, as any indirect
IMPORT_NO_REGS = not os.environ.get("RELOCSAFE_NO_IMPORT_ASSUME")
# (unit rs5, PM) a mark per register part: a partial write of a marked register clears the parts it writes, and a store
# or push reads a mark only where it reads a marked part; RELOCSAFE_NO_PART_MARKS=1: a mark per register, as before
PART_MARKS = not os.environ.get("RELOCSAFE_NO_PART_MARKS")
# (unit rs6, after the audit aud13b's F6) every paired line's prefix bytes and table row compared, its text equal or
# not; RELOCSAFE_NO_HIDDEN_PREFIX=1: only lines whose texts differ, as before (for comparisons)
HIDDEN_PREFIX = not os.environ.get("RELOCSAFE_NO_HIDDEN_PREFIX")
# (unit rs6, after the audit aud13b) DEAD_LEFT's taint domain (TD in the docstring): a load's value takes the taint of
# the memory it reads (a tracked slot's value, and the summary cell for all other memory, FD once a frame address
# escaped: F1); the xmm registers (F4), the x87 stack by position and its status word, and the status flags are cells
# of their own; each part has a switch that turns it off for comparisons
TAINT_LOADS = not os.environ.get("RELOCSAFE_NO_TAINT_LOADS")
TAINT_SSE = not os.environ.get("RELOCSAFE_NO_TAINT_SSE")
TAINT_X87 = not os.environ.get("RELOCSAFE_NO_TAINT_X87")
# (the status flags and the x87 status word: on since the maintainer's decision 166 of 2026-12-31, "Pay 21": a
# frame address's bits in the flags are a value as any other; RELOCSAFE_NO_TAINT_FLAGS=1: off, the flags and the status
# word a comparison's outcome, as a branch's, which the walk does not follow either, as before)
TAINT_FLAGS = not os.environ.get("RELOCSAFE_NO_TAINT_FLAGS")
# (unit rs7, after the audit aud14b) the flags cells cleared where an instruction defines them: the status flags are two
# cells, flags (CF, PF, ZF, SF, OF) and af (AF); an instruction that defines every flag of a cell (_insn_status, the
# SDM's: a flag it leaves undefined is not defined) writes it from what it reads alone, the old taint gone (before,
# the flags cell was joined with its old taint at every write, and never cleared once marked: `add esp, 4` and every
# ret marked it); RELOCSAFE_NO_FLAGS_DEFINED=1: joined, as before
FLAGS_DEFINED = not os.environ.get("RELOCSAFE_NO_FLAGS_DEFINED")
# (unit rs7) F3's exposure by the flags cells and the status word too: a mark there at a ret is one its callers may read
# through (a value rebuilt from their bits: decision 166 follows those); off, they expose nothing (F3's rule as unit rs6
# wrote it, before the flags were cells); RELOCSAFE_NO_EXPOSE_FLAGS=1: off
EXPOSE_FLAGS = not os.environ.get("RELOCSAFE_NO_EXPOSE_FLAGS")
# (unit rs7; on since the maintainer's decision 170 of 2026-12-31, unit rs8) the control words and DF as cells (fcw,
# mxcsr, df: insn_cells); RELOCSAFE_NO_TAINT_CONTROL=1: off, for comparisons (the old RELOCSAFE_TAINT_CONTROL=1 is
# still accepted and changes nothing)
TAINT_CONTROL = not os.environ.get("RELOCSAFE_NO_TAINT_CONTROL")
# (unit rs8, decision 170's convention) a callee the check cannot read (a call through a pointer, an import) leaves no
# mark in the control words or DF (DEAD_UNREAD's cells: _unread_cells); a direct callee's from its code, as before;
# RELOCSAFE_NO_CONTROL_CONVENTION=1: it may leave one in each, as with any cell (rs7's measurement)
CONTROL_CONVENTION = not os.environ.get("RELOCSAFE_NO_CONTROL_CONVENTION")
# (unit rs8, after the audit aud15a's family) call_sites lists the other direct transfers to an address as jump sites
# (loop, loope, loopne, jecxz, xbegin, a far jump or call with an absolute address); RELOCSAFE_NO_ODD_SITES=1: not
ODD_SITES = not os.environ.get("RELOCSAFE_NO_ODD_SITES")
# (unit rs8, after the audit aud15a's family) a line of unknown flow (off the table, not decodable: xbegin, a system
# call, a far return) may go to any line of its function, as an indirect jump with no table: no line moves, and the
# renaming check takes every line for an entry with every register in place; RELOCSAFE_NO_UNKNOWN_ANY=1: its successors
# none and its targets no labels, as before (for comparisons)
UNKNOWN_ANY = not os.environ.get("RELOCSAFE_NO_UNKNOWN_ANY")
# (unit rs9, after the audit aud16b) check() refuses a function whose listing on either side is not well formed
# (listing_why: a branch into an instruction or a table, code over a table, a fall into one); RELOCSAFE_NO_LISTING_CHECK=1:
# check() does not (same_bytes always does)
LISTING_CHECK = not os.environ.get("RELOCSAFE_NO_LISTING_CHECK")
# (unit rs9, after the audit aud16b: the integrator's ruling on the own-return-address assumption's scope) frame_walk
# takes a ret's `ret N` where esp is not known only where it was lost past a call through a pointer (or an import):
# code the check cannot read (ESP_OPAQUE); where the walk lost it in code it reads (a join of two depths, `and esp`, a
# 16-bit write, a direct callee with no pop, any other write of esp it does not model), no pop, and esp after such an
# instruction is not inferred from the rets (_infer_esp: only after a call through a pointer). RELOCSAFE_ESP_ASSUMED=1:
# any esp not known taken, and inferred, as before (for comparisons)
ESP_SCOPE = not os.environ.get("RELOCSAFE_ESP_ASSUMED")
# (unit rs11, after the audit aud17b's E: the integrator's ruling, aud17b's option (b)) a callee through a pointer pops
# no more than its caller pushed (never the caller's own return address): _infer_esp takes esp after such a call only
# at or below the entry esp (k <= 0), and the mark ESP_OPAQUE holds, per path, the interval esp may be in after it
# (from esp at the call, d, up to the entry esp), moved by the later steps, so a ret takes its `ret N` only where every
# path's interval holds the entry esp (d + delta <= 0 <= delta); RELOCSAFE_NO_ESP_BOUND=1: the function's later moves
# absorbed in the depth not known, as before (AUD17B_opaque_pushed_ret's `call [eax]; push [esp]; ret 4` pops 4)
ESP_BOUND = not os.environ.get("RELOCSAFE_NO_ESP_BOUND")
# (unit rs9, after the audit aud16a's G_de_seh_pop: the integrator's ruling) an instruction that stores to fs:[0] (an SEH
# registration, or its restore) is unknown flow in every walk and check (decode): its handler may resume the function at
# code no walk follows; RELOCSAFE_NO_SEH_REFUSED=1: a store as any other, as before
SEH_REFUSED = not os.environ.get("RELOCSAFE_NO_SEH_REFUSED")
# (unit rs9, after the audit aud16b's AUD16B_x87_fdp_order) the reorder checks compare every cell insn_cells names:
# dependence's pairs (dep_cells) and x87_block_same's two orders (block_cells_why); RELOCSAFE_NO_BLOCK_CELLS=1: the
# block's stores, stack and fnstsw only, as before (dependence's cells stay)
BLOCK_CELLS = not os.environ.get("RELOCSAFE_NO_BLOCK_CELLS")
# (unit rs9) block_cells_why: a ret reads every cell but the flags (FLAGS_AT_RET's): its caller may read the data
# pointer (fnstenv), the freed registers (fnsave), the control words and DF it is left; RELOCSAFE_NO_RET_CELLS=1: none
RET_CELLS = not os.environ.get("RELOCSAFE_NO_RET_CELLS")
# (unit rs9) and the freed registers' contents (fnsave stores them) with RELOCSAFE_RET_STFREE=1: off, by the
# maintainer's decision 174 (a function's caller reads no x87 register it freed, only st0 if it returns a float: the
# Assumptions); on, it costs DynoTri::RayCast 0x5a1fd0 (its loads exchanged leave other values in the registers its
# fstp freed)
RET_STFREE = bool(os.environ.get("RELOCSAFE_RET_STFREE"))
# (unit rs6, F2) a callee's sp value at or above its entry esp at a ret, its caller's frame address: taken by the
# caller as its own sp value (or FD); RELOCSAFE_NO_ESP_GIVEN=1: dropped, as before
ESP_GIVEN = not os.environ.get("RELOCSAFE_NO_ESP_GIVEN")
# (unit rs6, F3) a function that may read through a mark reads eax, ecx and edx (a dead frame's saves of them:
# reads_marks), and where the function checked may leave one at its ret, its saves and its callees' are reads;
# RELOCSAFE_NO_MARK_READ_LIVE=1: off, as before
MARK_READ_LIVE = not os.environ.get("RELOCSAFE_NO_MARK_READ_LIVE")
# (unit rs6, F5) a failed callee that may leave a mark in its argument cells is refused as a walked one is;
# RELOCSAFE_NO_FAILED_CELLS=1: off
FAILED_CELLS = not os.environ.get("RELOCSAFE_NO_FAILED_CELLS")
# (unit rs6, TD) the cells a direct callee may read, from its code (callee_cell_reads); RELOCSAFE_NO_CELL_READS=1: a
# callee reads every cell
CELL_READS = not os.environ.get("RELOCSAFE_NO_CELL_READS")
# (unit rs11, after the audit aud17b's F) the x87 instruction pointer, its segment and the opcode (FIP, FCS, FOP: the
# cell fip) hold the last non-control x87 instruction's address and opcode, which fnstenv and fnsave store: where a
# line or a direct callee may read them, the writers that reach it must be the same paired lines on both sides, each at
# the same offset from its function's start with the same opcode bits (fip_why); RELOCSAFE_NO_FIP_CHECK=1: off
FIP_CHECK = not os.environ.get("RELOCSAFE_NO_FIP_CHECK")
# (unit rs11, F; the maintainer's decision 180, unit rs12) a ret reads fip (a caller's fnstenv or fnsave after the
# call stores what the function left there): on; RELOCSAFE_NO_RET_FIP=1: off, for comparisons only (rs11's assumption,
# which decision 180 removed: no caller reads it)
RET_FIP = not os.environ.get("RELOCSAFE_NO_RET_FIP")
# (unit rs12, after decision 180) a callee's x87 writer compared by its place, not refused: the fip a call leaves is
# the place of the one writer every path of the callee to its rets ends with (callee_fip_places), the same on both
# sides where the two places are the same offset, with the same opcode bits, in two functions reccmp pairs (fn_pair);
# RELOCSAFE_NO_FIP_PLACES=1: off (a callee's x87 code refuses, as under rs11's rule)
FIP_PLACES = not os.environ.get("RELOCSAFE_NO_FIP_PLACES")
# (unit rs12; on since the maintainer's decision 184, 2027-01-01) FIP_PATHS: the fip a paired callee leaves is a
# callee result, given the same on both sides as its return value is (decision 184; unit rs13: not "the callee takes the
# same path on both sides"): a callee's set of places is compared as a set, equal on the two sides, not only where it
# holds one (stricter than 184 needs: its own places are a callee result; "Unit rs12" PL says what the equality adds),
# and a path of it with no writer leaves what reached the call in the caller (_fip_with_caller), compared as the
# caller's own writers. RELOCSAFE_NO_FIP_PATHS=1: off (single places only)
FIP_PATHS = not os.environ.get("RELOCSAFE_NO_FIP_PATHS")
# (unit rs14, after the audit aud19b: the integrator's ruling on the condition codes) a ret reads the x87 status word's
# condition codes (its callers may read what it leaves; the written assumption "the x87 condition codes do not live
# across a call or ret" was never the maintainer's, and goes, as decision 176 chose no x87-status assumption on
# dfequiv's line and 180 dropped FIP's at a ret); RELOCSAFE_NO_RET_FSW=1: a ret ends them, as before, for comparisons
RET_FSW = not os.environ.get("RELOCSAFE_NO_RET_FSW")
# (unit rs14, after the audit aud19b: the integrator's rulings A and B) frame_walk tracks the function's own return
# address as a value in its slot (RA, RAD): a ret returns only where its slot holds it (ret_home), no call goes through
# it, and a direct callee's return is known only where its own walk shows the same (ret_known; check_texts refuses a
# pair that calls one whose return is not known); RELOCSAFE_NO_RA_HOME=1: not tracked, as before, for comparisons
RA_HOME = not os.environ.get("RELOCSAFE_NO_RA_HOME")
# (unit rs14, A's cost, for the maintainer) a direct callee that neither walk can follow (finfo fails, offsetmatch's walk
# gives no pop) and in which neither finds its return address written or transferred through: with
# RET_UNREAD (on since the maintainer's decision 188, 2027-01-01) its return is not known (refused), as the
# own-return-address assumption stands only for code the check cannot read; RELOCSAFE_NO_RET_UNREAD=1: off, for
# comparisons only (taken to return through its own return address). It costs xCutscene 0x46db70 (its call of
# __security_check_cookie, whose failure path tail-jumps into a function that calls __SEH_prolog), paid by decision 188
RET_UNREAD = not os.environ.get("RELOCSAFE_NO_RET_UNREAD")
# (unit rs14, A) a ret where esp is not known returns through its own return address only where its `ret N` is taken
# (ES: esp lost only past calls through a pointer, every path's interval holding the entry esp, no esp loaded from a
# value); elsewhere (a direct callee with no pop, a join of depths, a write of esp the walk does not model) it may pop
# another slot, and offsetmatch's walk, which knows a direct callee's pop, answers (finfo: RS14_rs_ret_esp_lost).
# On since the maintainer's decision 188 (2027-01-01; RELOCSAFE_NO_RET_ESP=1: off, for comparisons only): it costs
# xCutscene 0x46db70, as RET_UNREAD does
# (_exit's stub 0x5b57e4 rets at an esp lost past doexit 0x5b5710, whose own walk succeeds but whose pop neither walk
# has: it calls __SEH_prolog); off (and with OFFSETMATCH_NO_RA_HOME=1, whose walk then cannot answer), such a ret is
# taken to return home where its slot holds the return address, rs14's first rule
RET_ESP = not os.environ.get("RELOCSAFE_NO_RET_ESP")
# (unit rs6, TD) a callee whose code is not known (a call through a pointer, an import) reads no xmm register and no
# x87 position: the calling convention, as for its general registers (it reads ecx and edx, and its stack arguments):
# no convention MSVC 7.1 knows passes an argument in one, and the x87 stack is empty at a call;
# RELOCSAFE_NO_CELL_CONVENTION=1: it reads every cell
CELL_CONVENTION = not os.environ.get("RELOCSAFE_NO_CELL_CONVENTION")
# (unit rs7) a zero idiom (`xor r, r`, `sub r, r`) writes 0, whatever its register held: a mark or a frame address
# there is cleared, not carried, and not escaped; RELOCSAFE_NO_ZERO_CLEARS=1: as before
ZERO_CLEARS = not os.environ.get("RELOCSAFE_NO_ZERO_CLEARS")
# (unit rs7, after the audit aud14b) the convention's caller half, checked: an indirect call empties st1..st7 only where
# no position holds a mark at the call; RELOCSAFE_NO_CONVENTION_CALLER=1: whatever they hold, as before
CONVENTION_CALLER = not os.environ.get("RELOCSAFE_NO_CONVENTION_CALLER")

sys.setrecursionlimit(max(sys.getrecursionlimit(), 20000))

ROOT = Path(__file__).resolve().parent.parent

GPR = {}
for full, subs in (("eax", ("ax", "al", "ah")), ("ebx", ("bx", "bl", "bh")), ("ecx", ("cx", "cl", "ch")),
                   ("edx", ("dx", "dl", "dh")), ("esi", ("si",)), ("edi", ("di",)), ("ebp", ("bp",)),
                   ("esp", ("sp",))):
    GPR[full] = full
    for s in subs:
        GPR[s] = full

FL_AF, FL_ALL = 4, 63  # tools/dfequiv.py's FL_* masks: CF 1, PF 2, AF 4, ZF 8, SF 16, OF 32
FL_CALL = FL_ALL & ~FL_AF  # what a call through a pointer or an unknown callee reads and keeps (not AF: below)
FL_RET = FL_ALL & ~FL_AF  # what a ret hands its caller with FLAGS_AT_RET (not AF: the stated assumption, below)

# x87 stores (the x87 block check's loads: same_loads)
X87_MEM_WRITES = re.compile(r"^(fst|fstp|fist|fistp|fisttp|fbstp|fnstsw|fstsw|fnstcw|fstcw)$")
SSE_REG = re.compile(r"^xmm[0-7]$")

# A call: the callee may take arguments in any register (this exe has statics that take them in
# ebx, esi, edi and eax: docs/matching.md) and is not trusted to preserve any.
CALL_REGS = ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp")


# ----------------------------------------------------------------------------------------------------------------------
# The instruction table (unit rs3, 2026-12-31, after the audit aud9b: see the docstring's round 11). decode() accepts an
# instruction only in a form this table lists, with prefixes it allows, and takes what it reads and writes from here,
# never from capstone's access lists: capstone decodes the bytes (the mnemonic, the operands and their sizes), the table
# says what that instruction does (the Intel SDM, vol. 2, each row). Anything else (another mnemonic, form or prefix)
# is a barrier with unknown flow, as an instruction not decodable is: a missed effect is then a barrier, not a hole.
#
# A row: (mnemonics, forms, ops, implicit registers, implicit memory, flags, options).
#   forms: operand kinds, space-separated; per operand, comma-separated: r8 r16 r32 (a general register of that size),
#          m8 .. m128 (memory of that size, capstone's), m (memory of any size: lea's, nop's, fnsave's), i (an
#          immediate or a jump's target), st (an x87 register), xmm, cl and ax (that register); S stands for 8, 16 and
#          32, W for 16 and 32, the 16-bit form taking the operand-size prefix 0x66 (and only it); "-" no operand.
#   ops:   per explicit operand: r (read), w (written whole), rw, k (written on a condition, so read too: it may keep
#          its value), a (only its address computed: lea, nop), "-" (no access: an immediate, an x87 or xmm register,
#          which the x87 resources and the SSE barrier cover).
#   imp:   the general registers it reads and writes without naming them, "reads/writes" by register name (al, ax,
#          eax: the parts it touches), or {operand size in bits: "reads/writes"}.
#   mem:   its memory access without an operand: push (a fresh slot below esp), pop (the slot at esp, 4 bytes; pop32:
#          popal's 32), ret (its return address), leave (the slot at ebp, 4 bytes: unit rs15), call (call_effects'
#          model), xlat ([ebx, ebx + 256)), str (its
#          explicit operands are a string instruction's, through esi and edi).
#   fl:    the status flags as one resource for the reordering check: r (it may read one), w (it may change one,
#          to a defined value or not); flag by flag every check takes tools/dfequiv.py's ins_flags (insn_status), which
#          U_table_flags checks against this column.
#   opts:  seg (a segment override is allowed on its memory operand), lock (a lock prefix is allowed with a memory
#          destination: a barrier), rep (its F2 or F3 prefix is in the mnemonic, `rep movsd`), p66 (0x66 allowed,
#          nothing changes: nop), 66 (0x66 required: cbw, cwd, movsw, stosw), sse (an SSE instruction: one of its
#          mandatory prefixes 66, F2 or F3; a barrier but to frame_walk, round 9's S), barrier (it keeps its place: the
#          same text on both sides, every register in place, nothing moves past it), jmp, jcc, call, ret (its flow),
#          dfr, dfw (it reads, writes DF), x87=stk|ro|sw|cwr|cww|nop|save|rstor|stenv|ldenv|init|clex (the x87
#          resources: stk reads the stack and the control word and writes the stack and the status word; ro does not
#          write the stack; sw is fnstsw, cwr fnstcw, cww fldcw; unit rs7: save, rstor, stenv, ldenv, init and clex
#          the x87 state as a block, fnsave, frstor, fnstenv, fldenv, fninit and fnclex: insn_cells gives each
#          row's cells),
#          cc=u|cmp|keep (unit rs4, after the audit aud11b: what an x87 instruction does to the condition codes C0,
#          C2 and C3, the SDM's "FPU Flags Affected" of each: cmp, a compare's result from its operands (fcom, fucom,
#          ficom and their pops, ftst, fxam); keep, not affected (fcomi, fucomi); u, any other, undefined (fld, fst,
#          the arithmetic, fxch, fnstsw, fnstcw, fldcw, fnop) or defined from its operands (fsin, fcos, fsincos and
#          fptan set C2 when out of range, fprem and fprem1 set all four): a function of the instruction, its
#          operands and the status word before it, X87.step's reading; each but keep writes the status word),
#          msize=N (its memory operand's true size, where capstone's is not: fnsave's 108 bytes), spval (it reads esp
#          as a value, not only as the stack pointer: pushal stores it; unit rs4, after the audit aud11b), sp+4 (unit
#          rs16, after the audit aud21b's PM: its memory operand's address is computed with esp already incremented by
#          4, the SDM's POP: "If the ESP register is used as a base register for addressing a destination operand in
#          memory, the POP instruction computes the effective address of the operand after it increments the ESP
#          register"; decode() gives the access through esp its place from esp before the instruction, as every
#          other access's, so `pop dword ptr [esp]` writes [esp + 4, esp + 8): AUD21B_om_pop_mem).
# Not on the table, so barriers with unknown flow (each a test: U_table_off): arpl, lar, lsl, lds, les, lss, lfs, lgs,
# in, out, ins, outs, int, into, iretd, retf, lcall, ljmp, enter, cli, sti, sldt, salc, rdpmc, popcnt, lzcnt, tzcnt,
# adox, adcx, movbe, pause, `rep ret`, xsave and fxsave and their kin, ldmxcsr, MMX and AVX code, the SSE instructions
# neither image has, a ret, call or jump with the operand-size prefix (it truncates eip), and every instruction with
# the address-size prefix 0x67 (`[si]`, `jcxz`).
_MUL = {8: "al/ax", 16: "ax/ax dx", 32: "eax/eax edx"}          # mul, imul with one operand: edx:eax = eax * src
_DIV = {8: "ax/ax", 16: "ax dx/ax dx", 32: "eax edx/eax edx"}   # div, idiv: edx:eax / src; #DE a fault

_CMPXCHG = {8: "al/k:al", 16: "ax/k:ax", 32: "eax/k:eax"}       # the accumulator compared, and loaded when unequal
_CC = ("a", "ae", "b", "be", "e", "ne", "g", "ge", "l", "le", "o", "no", "p", "np", "s", "ns")
_ALU2 = "rS,rS rS,mS mS,rS rS,i mS,i"
_SHIFT = "rS,i mS,i rS,cl mS,cl"
TABLE_ROWS = [
    # general-purpose: moves
    ("mov", _ALU2, "w r", None, None, "", "seg"),
    ("movzx movsx", "W,r8 W,m8 r32,r16 r32,m16", "w r", None, None, "", "seg"),
    ("lea", "r32,m", "w a", None, None, "", ""),
    ("xchg", "rS,rS mS,rS rS,mS", "rw rw", None, None, "", "seg"),
    ("cdq", "-", "", "eax/edx", None, "", ""),
    ("cwd", "-", "", "ax/dx", None, "", "66"),
    ("cwde", "-", "", "ax/eax", None, "", ""),
    ("cbw", "-", "", "al/ax", None, "", "66"),
    ("bswap", "r32", "rw", None, None, "", ""),
    ("xlatb", "-", "", "al ebx/al", "xlat", "", ""),
    ("lahf", "-", "", "/ah", None, "r", ""),
    ("sahf", "-", "", "ah/", None, "w", ""),
    # arithmetic and logic
    ("add sub and or xor", _ALU2, "rw r", None, None, "w", "seg lock"),
    ("adc sbb", _ALU2, "rw r", None, None, "rw", "seg lock"),
    ("cmp", _ALU2, "r r", None, None, "w", "seg"),
    ("test", "rS,rS mS,rS rS,mS rS,i mS,i", "r r", None, None, "w", "seg"),
    ("inc dec neg", "rS mS", "rw", None, None, "w", "seg lock"),
    ("not", "rS mS", "rw", None, None, "", "seg lock"),
    ("mul", "rS mS", "r", _MUL, None, "w", "seg"),
    ("imul", "rS mS", "r", _MUL, None, "w", "seg"),
    ("imul", "W,W W,mW", "rw r", None, None, "w", "seg"),
    ("imul", "W,W,i W,mW,i", "w r -", None, None, "w", "seg"),
    ("div idiv", "rS mS", "r", _DIV, None, "w", "seg"),
    ("shl sal shr sar rol ror", _SHIFT, "rw r", None, None, "w", "seg"),
    ("rcl rcr", _SHIFT, "rw r", None, None, "rw", "seg"),
    ("shld shrd", "W,W,i mW,W,i W,W,cl mW,W,cl", "rw r r", None, None, "w", "seg"),
    ("bt", "W,W mW,W W,i mW,i", "r r", None, None, "w", "seg"),
    ("bts btr btc", "W,W mW,W W,i mW,i", "rw r", None, None, "w", "seg lock"),
    ("bsf bsr", "W,W W,mW", "k r", None, None, "w", "seg"),  # a zero source leaves the destination (Intel: undefined)
    ("xadd", "rS,rS mS,rS", "rw rw", None, None, "w", "seg lock"),
    ("cmpxchg", "rS,rS", "k r", _CMPXCHG, None, "w", ""),  # the destination written only when equal
    ("cmpxchg", "mS,rS", "rw r", _CMPXCHG, None, "w", "seg lock"),  # memory: written back either way
    ("cmpxchg8b", "m64", "rw", "eax edx ecx ebx/k:eax k:edx", None, "w", "seg lock"),
    ("bound", "r32,m64", "r r", None, None, "", "seg"),  # reads the index and the bounds, writes nothing (#BR: a fault)
    ("daa das", "-", "", "al/al", None, "rw", ""),  # al adjusted by AF and CF
    ("aaa aas", "-", "", "ax/ax", None, "rw", ""),  # al adjusted, ah incremented or decremented
    ("aam", "i", "-", "al/ax", None, "w", ""),  # ah = al / imm, al = al % imm (#DE for 0: a fault)
    ("aad", "i", "-", "ax/ax", None, "w", ""),  # al = al + ah * imm, ah = 0
    ("set" + " set".join(_CC), "r8 m8", "w", None, None, "r", "seg"),
    ("cmov" + " cmov".join(_CC), "W,W W,mW", "k r", None, None, "r", "seg"),
    ("clc stc", "-", "", None, None, "w", ""),
    ("cmc", "-", "", None, None, "rw", ""),
    ("cld std", "-", "", None, None, "", "dfw"),
    # the stack
    ("push", "r32 m32 i", "r", "esp/esp", "push", "", "seg"),
    ("pop", "r32 m32", "w", "esp/esp", "pop", "", "seg sp+4"),
    ("pushfd", "-", "", "esp/esp", "push", "r", "dfr"),
    ("popfd", "-", "", "esp/esp", "pop", "w", "dfw barrier"),
    ("pushal", "-", "", "eax ecx edx ebx esp ebp esi edi/esp", "push", "", "barrier spval"),
    ("popal", "-", "", "esp/eax ecx edx ebx ebp esi edi esp", "pop32", "", "barrier"),
    ("leave", "-", "", "ebp esp/ebp esp", "leave", "", "barrier"),  # (unit rs15) its load of [ebp, ebp + 4) on the row
    # control flow
    ("j" + " j".join(_CC), "i", "-", None, None, "r", "jcc barrier"),
    ("jecxz", "i", "-", "ecx/", None, "r", "jcc barrier"),
    ("loop loope loopne", "i", "-", "ecx/ecx", None, "r", "jcc barrier"),
    ("jmp", "i r32 m32", "r", None, None, "", "jmp barrier"),
    ("call", "i r32 m32", "r", None, "call", "", "call"),
    ("ret", "- i", "-", "esp/esp", "ret", "", "ret barrier"),
    ("int3 hlt ud2", "-", "", None, None, "", "ret barrier"),  # a trap: no successor; reads everything (is_trap)
    ("nop", "- m", "a", None, None, "", "p66"),
    ("cpuid", "-", "", "eax ecx/eax ebx ecx edx", None, "", "barrier"),
    ("rdtsc", "-", "", "/eax edx", None, "", "barrier"),
    # string instructions: their explicit operands are [esi] and es:[edi]; with rep, ecx counts them
    ("movsb", "m8,m8", "w r", "esi edi/esi edi", "str", "", "dfr"),
    ("movsw", "m16,m16", "w r", "esi edi/esi edi", "str", "", "dfr 66"),
    ("movsd", "m32,m32", "w r", "esi edi/esi edi", "str", "", "dfr"),
    ("rep movsb rep movsd", "m8,m8 m32,m32", "w r", "ecx esi edi/ecx esi edi", "str", "", "dfr rep"),
    ("rep movsw", "m16,m16", "w r", "ecx esi edi/ecx esi edi", "str", "", "dfr rep 66"),
    ("stosb stosd", "m8,r8 m32,r32", "w r", "edi/edi", "str", "", "dfr"),
    ("stosw", "m16,r16", "w r", "edi/edi", "str", "", "dfr 66"),
    ("rep stosb rep stosd", "m8,r8 m32,r32", "w r", "ecx edi/ecx edi", "str", "", "dfr rep"),
    ("rep stosw", "m16,r16", "w r", "ecx edi/ecx edi", "str", "", "dfr rep 66"),
    ("lodsb lodsd", "r8,m8 r32,m32", "w r", "esi/esi", "str", "", "dfr"),
    ("lodsw", "r16,m16", "w r", "esi/esi", "str", "", "dfr 66"),
    ("cmpsb cmpsd", "m8,m8 m32,m32", "r r", "esi edi/esi edi", "str", "w", "dfr"),
    ("cmpsw", "m16,m16", "r r", "esi edi/esi edi", "str", "w", "dfr 66"),
    ("repe cmpsb repne cmpsb repe cmpsd repne cmpsd", "m8,m8 m32,m32", "r r", "ecx esi edi/ecx esi edi", "str", "w",
     "dfr rep"),
    ("scasb scasd", "r8,m8 r32,m32", "r r", "edi/edi", "str", "w", "dfr"),
    ("scasw", "r16,m16", "r r", "edi/edi", "str", "w", "dfr 66"),
    ("repne scasb repe scasb repne scasd repe scasd", "r8,m8 r32,m32", "r r", "ecx edi/ecx edi", "str", "w", "dfr rep"),
    # x87: the register stack, status word and control word as three resources (decode's x87 rule); a memory operand
    # read or written by the row's code, at the size capstone gives (dword, qword, tbyte) or msize
    ("fld", "m32 m64 m80 st", "r", None, None, "", "seg x87=stk cc=u"),
    ("fild", "m16 m32 m64", "r", None, None, "", "seg x87=stk cc=u"),
    ("fbld", "m80", "r", None, None, "", "seg x87=stk cc=u"),
    ("fld1 fldz fldpi fldl2e fldl2t fldlg2 fldln2", "-", "", None, None, "", "x87=stk cc=u"),
    ("fst", "m32 m64", "w", None, None, "", "seg x87=ro cc=u"),
    ("fst", "st", "-", None, None, "", "x87=stk cc=u"),  # writes st(i)
    ("fstp", "m32 m64 m80 st", "w", None, None, "", "seg x87=stk cc=u"),
    ("fist", "m16 m32", "w", None, None, "", "seg x87=ro cc=u"),
    ("fistp fisttp", "m16 m32 m64", "w", None, None, "", "seg x87=stk cc=u"),
    ("fbstp", "m80", "w", None, None, "", "seg x87=stk cc=u"),
    ("fadd fsub fsubr fmul fdiv fdivr", "m32 m64 st st,st", "r -", None, None, "", "seg x87=stk cc=u"),
    ("faddp fsubp fsubrp fmulp fdivp fdivrp", "- st st,st", "- -", None, None, "", "x87=stk cc=u"),
    ("fiadd fisub fisubr fimul fidiv fidivr", "m16 m32", "r", None, None, "", "seg x87=stk cc=u"),
    ("fcom", "m32 m64 st", "r", None, None, "", "seg x87=ro cc=cmp"),
    ("fucom", "st", "-", None, None, "", "x87=ro cc=cmp"),
    ("fcomp", "m32 m64 st", "r", None, None, "", "seg x87=stk cc=cmp"),
    ("fucomp", "st", "-", None, None, "", "x87=stk cc=cmp"),
    ("fcompp fucompp", "-", "", None, None, "", "x87=stk cc=cmp"),
    ("ficom", "m16 m32", "r", None, None, "", "seg x87=ro cc=cmp"),
    ("ficomp", "m16 m32", "r", None, None, "", "seg x87=stk cc=cmp"),
    ("ftst fxam", "-", "", None, None, "", "x87=ro cc=cmp"),
    ("fcomi fucomi", "st st,st", "- -", None, None, "w", "x87=ro cc=keep"),
    ("fcompi fucompi", "st st,st", "- -", None, None, "w", "x87=stk cc=keep"),  # (capstone's names for fcomip, fucomip)
    ("fcmovb fcmove fcmovbe fcmovu fcmovnb fcmovne fcmovnbe fcmovnu", "st,st", "- -", None, None, "r", "x87=stk cc=u"),
    ("fchs fabs fsqrt fsin fcos fsincos fptan fpatan fprem fprem1 frndint fscale fxtract fyl2x fyl2xp1 f2xm1 "
     "fdecstp fincstp", "-", "", None, None, "", "x87=stk cc=u"),
    ("fxch", "st st,st", "- -", None, None, "", "x87=stk cc=u"),
    ("ffree ffreep", "st", "-", None, None, "", "x87=stk cc=u"),
    ("fnstsw", "ax m16", "w", None, None, "", "seg x87=sw cc=u"),
    ("fnstcw", "m16", "w", None, None, "", "seg x87=cwr cc=u"),
    ("fldcw", "m16", "r", None, None, "", "seg x87=cww cc=u"),
    ("fnop", "-", "", None, None, "", "x87=nop cc=u"),
    # (unit rs7, after the audit aud14b) the x87 state as a block: each row's x87 code gives its cells (insn_cells:
    # save reads every register, the status, control and tag words and the data pointer, then initializes them; rstor
    # loads them all; stenv stores the environment, the tag word a function of every register, and masks the
    # exceptions; ldenv loads the environment, its tag word able to give back a register's old contents; init
    # empties the stack and sets the words; clex clears the exception flags)
    ("wait", "-", "", None, None, "", "barrier cc=u"),
    ("fnclex", "-", "", None, None, "", "barrier x87=clex cc=u"),
    ("fninit", "-", "", None, None, "", "barrier x87=init cc=u"),
    ("fnsave", "m", "w", None, None, "", "seg barrier msize=108 x87=save cc=u"),
    ("frstor", "m", "r", None, None, "", "seg barrier msize=108 x87=rstor cc=u"),
    ("fnstenv", "m", "w", None, None, "", "seg barrier msize=28 x87=stenv cc=u"),
    ("fldenv", "m", "r", None, None, "", "seg barrier msize=28 x87=ldenv cc=u"),
    # SSE (a barrier, Chris's decision of 2026-12-29; frame_walk's view, decode(sse=True), its general registers and
    # memory): the instructions the two images have, each form the SDM gives it
    ("movaps movups movapd movupd movdqa movdqu", "xmm,xmm xmm,m128 m128,xmm", "w r", None, None, "", "seg sse"),
    ("movss", "xmm,xmm xmm,m32 m32,xmm", "w r", None, None, "", "seg sse"),
    ("movsd", "xmm,xmm xmm,m64 m64,xmm", "w r", None, None, "", "seg sse"),
    ("movlpd movhpd movlps movhps", "xmm,m64 m64,xmm", "w r", None, None, "", "seg sse"),
    ("movhlps movlhps", "xmm,xmm", "w r", None, None, "", "sse"),
    ("movq", "xmm,xmm xmm,m64 m64,xmm", "w r", None, None, "", "seg sse"),
    ("movd", "xmm,r32 xmm,m32 r32,xmm m32,xmm", "w r", None, None, "", "seg sse"),
    ("addps addpd subps subpd mulps mulpd divps divpd andps andpd andnps andnpd orps orpd xorps xorpd sqrtps "
     "sqrtpd unpcklps unpcklpd unpckhps unpckhpd pcmpeqb pcmpeqw pcmpeqd paddb paddw paddd paddq psubb psubw psubd "
     "psubq pxor pand pandn por pmaxsw pminsw cmpltps cmpltpd cmpleps cmplepd cmpnltps cmpnltpd cmpnleps cmpnlepd "
     "cmpeqps cmpeqpd cmpneqps cmpneqpd cmpunordps cmpunordpd cmpordps cmpordpd", "xmm,xmm xmm,m128", "rw r", None,
     None, "", "seg sse"),
    ("addss subss mulss divss sqrtss minss maxss", "xmm,xmm xmm,m32", "rw r", None, None, "", "seg sse"),
    ("addsd subsd mulsd divsd sqrtsd minsd maxsd", "xmm,xmm xmm,m64", "rw r", None, None, "", "seg sse"),
    ("psllq psrlq pslld psrld psllw psrlw psrad psraw", "xmm,xmm xmm,m128 xmm,i", "rw r", None, None, "", "seg sse"),
    ("pshufd pshuflw pshufhw", "xmm,xmm,i xmm,m128,i", "w r -", None, None, "", "seg sse"),
    ("shufps shufpd", "xmm,xmm,i xmm,m128,i", "rw r -", None, None, "", "seg sse"),
    ("cvtdq2pd cvtps2pd", "xmm,xmm xmm,m64", "w r", None, None, "", "seg sse"),
    ("cvtsd2si cvttsd2si", "r32,xmm r32,m64", "w r", None, None, "", "seg sse"),
    ("cvtss2si cvttss2si", "r32,xmm r32,m32", "w r", None, None, "", "seg sse"),
    ("pextrw", "r32,xmm,i", "w r -", None, None, "", "sse"),
    ("pinsrw", "xmm,r32,i xmm,m16,i", "rw r -", None, None, "", "seg sse"),
    ("pmovmskb movmskps movmskpd", "r32,xmm", "w r", None, None, "", "sse"),
    ("ucomiss comiss", "xmm,xmm xmm,m32", "r r", None, None, "w", "seg sse"),
    ("ucomisd comisd", "xmm,xmm xmm,m64", "r r", None, None, "w", "seg sse"),
    ("stmxcsr", "m32", "w", None, None, "", "seg sse"),  # MXCSR: an SSE barrier in any view but the walk's
]
PREFIX_SEG = {0x26: "es", 0x2E: "cs", 0x36: "ss", 0x3E: "ds", 0x64: "fs", 0x65: "gs"}
PREFIX_ALL = set(PREFIX_SEG) | {0xF0, 0xF2, 0xF3, 0x66, 0x67}


class Row:
    """One form family of the instruction table (TABLE_ROWS, parsed): forms [(kinds, 0x66 needed)], ops (one access
    code per explicit operand), imp {operand bits or None: (reads, writes, keeps)} by register name, mem, fl, opts."""
    __slots__ = ("forms", "ops", "imp", "mem", "fl", "opts", "msize", "x87")

    def __init__(self, forms, ops, imp, mem, fl, opts):
        self.forms = []
        for f in forms.split():
            if f == "-":
                self.forms.append(((), "66" in opts.split()))
                continue
            for s in ("8", "16", "32") if "S" in f else ("16", "32") if "W" in f else (None,):
                g = f.replace("S", s).replace("W", f"r{s}") if s else f
                g = g.replace("rr", "r").replace("mr", "m")
                kinds = tuple(g.split(","))
                self.forms.append((kinds, s == "16" if s else "66" in opts.split()))
        self.ops = tuple(ops.split())
        self.imp = {}
        for bits, spec in (imp.items() if isinstance(imp, dict) else ((None, imp),) if imp else ()):
            rd, wr = spec.split("/")
            keep = {n[2:] for n in wr.split() if n.startswith("k:")}
            self.imp[bits] = (set(rd.split()) | keep, {n.replace("k:", "") for n in wr.split()})
        self.mem, self.fl = mem, fl
        self.opts = set(opts.split())
        self.msize = next((int(o[6:]) for o in self.opts if o.startswith("msize=")), None)
        self.x87 = next((o[4:] for o in self.opts if o.startswith("x87=")), None)


TABLE = {}
for _names, _forms, _ops, _imp, _mem, _fl, _opts in TABLE_ROWS:
    for _name in re.findall(r"(?:rep\w* )?\w+", _names):
        TABLE.setdefault(_name, []).append(Row(_forms, _ops, _imp, _mem, _fl, _opts))


def operand_kind(cs, op):
    """An explicit operand's kind in the table's terms (r32, m16, i, st, xmm...), or None for any other (a segment,
    control, debug, MMX or AVX register)."""
    from capstone import x86
    if op.type == x86.X86_OP_REG:
        n = cs.reg_name(op.reg)
        if n in GPR:
            return f"r{8 * op.size}"
        if re.fullmatch(r"st\(\d\)", n):
            return "st"
        if SSE_REG.match(n):
            return "xmm"
        return None
    if op.type == x86.X86_OP_IMM:
        return "i"
    if op.type == x86.X86_OP_MEM:
        return f"m{8 * op.size}"
    return None


def transfer_why(m, code):
    """(unit rs7, after unit fx11's finding in dfequiv: kind_why) Why the bytes code (an instruction's, after its
    prefixes) encode another transfer than the near one capstone's name m says, or None (m no transfer, or the bytes
    its). table_row takes a row by capstone's name and an operand's kind by capstone's size, and capstone names a far
    call through memory (`ff /3`: 6 bytes read, CS pushed, a retf's return) `call` with a 4-byte operand, the near
    form's (`call ptr [eax]`); the other far and 16-bit forms are on no row (`ljmp`, `lcall`, `retf`, `jmp m48`, the
    0x66 transfers, `bnd jmp`, `repz ret`)."""
    op = code[0] if code else None
    reg = (code[1] >> 3) & 7 if len(code) > 1 else None
    if m == "call":
        ok = op == 0xE8 or op == 0xFF and reg == 2
    elif m == "jmp":
        ok = op in (0xE9, 0xEB) or op == 0xFF and reg == 4
    elif m == "ret":
        ok = op in (0xC2, 0xC3)
    elif m in ("loopne", "loope", "loop", "jecxz"):
        ok = op == 0xE0 + ("loopne", "loope", "loop", "jecxz").index(m)
    elif m[:1] == "j" and m[1:] in _CC:
        ok = op is not None and (0x70 <= op <= 0x7F or op == 0x0F and len(code) > 1 and 0x80 <= code[1] <= 0x8F)
    else:
        return None
    return None if ok else f"{m}: its bytes ({bytes(code[:2]).hex()}) encode another transfer (a far one)"


def table_row(cs):
    """(the table's row for the capstone instruction cs, its form, its prefix bytes, locked) or (None, why, ...):
    the mnemonic, the operand kinds and the prefixes must all be the row's (TABLE_ROWS), and (unit rs7) a transfer's
    bytes the near one its name says (transfer_why)."""
    m = cs.mnemonic
    locked = m.startswith("lock ")
    raw = bytes(cs.bytes)
    pfx = []
    for b in raw:
        if b not in PREFIX_ALL:
            break
        pfx.append(b)
    rows = TABLE.get(m[5:] if locked else m)
    if not rows:
        return None, f"{m}: no row", pfx, locked
    why = transfer_why(m, raw[len(pfx):])
    if why:
        return None, why, pfx, locked
    kinds = [operand_kind(cs, op) for op in cs.operands]
    for op in cs.operands:
        if op.type == 3 and any(r and cs.reg_name(r) not in GPRS for r in (op.mem.base, op.mem.index)):
            return None, f"{m}: an address through {cs.op_str}", pfx, locked  # (3: memory; a 16-bit or vector one)
    names = [cs.reg_name(op.reg) if op.type == 1 else None for op in cs.operands]

    def fits(want, got, name):
        if want == "m":
            return got is not None and got.startswith("m")
        if want in ("cl", "ax"):
            return name == want
        return want == got
    for row in rows:
        for want, need66 in row.forms:
            if len(want) != len(kinds) or not all(fits(w, g, n) for w, g, n in zip(want, kinds, names)):
                continue
            # the prefixes: each at most once, at most one segment override, never 0x67 (16-bit addresses)
            if len(set(pfx)) != len(pfx) or 0x67 in pfx or sum(b in PREFIX_SEG for b in pfx) > 1:
                return None, f"{m}: prefixes {bytes(pfx).hex()}", pfx, locked
            mem = any(k and k.startswith("m") for k in kinds)
            if any(b in PREFIX_SEG for b in pfx) and not (mem and "seg" in row.opts):
                return None, f"{m}: a segment override", pfx, locked
            if "sse" in row.opts:
                if sum(b in (0x66, 0xF2, 0xF3) for b in pfx) > 1 or 0xF0 in pfx:
                    return None, f"{m}: prefixes {bytes(pfx).hex()}", pfx, locked
                return (row, want), None, pfx, locked
            if (0x66 in pfx) != need66 and not ("p66" in row.opts):
                return None, f"{m}: the operand-size prefix", pfx, locked
            if (0xF2 in pfx or 0xF3 in pfx) != ("rep" in row.opts) or (0xF2 in pfx and 0xF3 in pfx):
                return None, f"{m}: a repeat prefix", pfx, locked
            if (0xF0 in pfx) != locked or (locked and not ("lock" in row.opts and kinds and kinds[0].startswith("m"))):
                return None, f"{m}: the lock prefix", pfx, locked
            return (row, want), None, pfx, locked
    return None, f"{m} {','.join(str(k) for k in kinds)}: no form", pfx, locked


# (unit rs16, after the audit aud21b's PM) pop m32's address through esp from esp after the increment (the row's sp+4,
# decode()); RELOCSAFE_NO_POP_SP_AFTER=1: from esp before it, as before, for comparisons
POP_SP_AFTER = not os.environ.get("RELOCSAFE_NO_POP_SP_AFTER")
# (unit rs16, after the audit aud21b's I) an index of scale 1 with no base is a base (Acc); RELOCSAFE_NO_INDEX_BASE=1:
# an index still, placed "objects" as before, for comparisons
INDEX_BASE = not os.environ.get("RELOCSAFE_NO_INDEX_BASE")


class Acc:
    """One memory access. kind: 'frame' (esp, or the frame ebp), 'static' (no register),
    'const' (static, in a read-only section of the image), 'ptr' (through a register), 'str'
    (a string instruction through esi/edi), 'fresh' (a push's slot below esp), 'callee' (all a
    callee can reach), 'tib' (fs:), 'any' (a bit string with a register offset: anywhere in the object its base or
    index points into). (Unit rs15, after the audit aud20b's E: the integrator's ruling) an es:, ds:, ss: or cs:
    override is a flat access at its offset, as every implicit one is (a string instruction's es:, esp's and ebp's
    ss:): 'static' or 'ptr' by its registers; gs: is refused (decode: unknown flow). rep: (unit rs15, S) a string
    instruction's access with a repeat prefix: ecx elements from [base + lo, base + hi) on, upward (place()).
    (Unit rs16, after the audit aud21b's I: the integrator's ruling) An address is normalised to its base and index
    when it is made: an index of scale 1 with no base is a base (`[ecx*1 + d]`, a SIB byte with no base, is `[ecx +
    d]`, the same address, as capstone prints it), so place() and every other reader of an access see one form; before,
    such an access through a frame address was placed "objects", an element of a frame array (AUD21B_rs_index_only).
    Every other indexed form stays indexed (the ruling of 2026-12-29: frame objects only)."""
    __slots__ = ("kind", "write", "base", "index", "scale", "lo", "hi", "rep")

    def __init__(self, kind, write, base=None, index=None, scale=1, lo=0, hi=0, rep=False):
        if index and not base and scale == 1 and INDEX_BASE:
            base, index = index, None
        self.kind, self.write, self.base, self.index, self.scale, self.lo, self.hi, self.rep = \
            kind, write, base, index, scale, lo, hi, rep

    def __repr__(self):
        where = ""
        if self.kind in ("frame", "static", "const", "ptr"):
            parts = [p for p in (self.base, f"{self.index}*{self.scale}" if self.index else None) if p]
            where = f"[{' + '.join(parts + [hex(self.lo)])}:{self.hi - self.lo}]"
        return f"{'store' if self.write else 'load'} {self.kind}{where}"


# (unit rs15, after the audit aud20b's F: the integrator's ruling) both walks follow the return address through the
# status flags (RA_FLAGS; offsetmatch's _ra_step its "flags"); RELOCSAFE_NO_RA_FLAGS=1: not followed, as before (F's
# hole), for comparisons
RA_FLAGS_ON = not os.environ.get("RELOCSAFE_NO_RA_FLAGS")
# (unit rs16, after the audit aud21b's XD: the integrator's ruling) the x87 data pointer and status word are cells like
# the others for the return address's mark (_ra_x87_cells: both walks; an instruction that writes either from a value
# of it makes its return not known, as one loading it into an x87 or xmm register does); the instruction pointer and
# opcode (FIP, FOP: its own address, no value) as before. RELOCSAFE_NO_RA_FDP_FSW=1: FDP and FSW left out, as before
RA_FDP_FSW = not os.environ.get("RELOCSAFE_NO_RA_FDP_FSW")
# (unit rs16, after the audit aud21b's FA: the integrator's ruling, option (b)) AF is followed on its own (RA_AF; in
# offsetmatch's _ra_step its "af"): a mark that an instruction leaving AF undefined (test, and, or, xor, the shifts:
# the SDM, FLAGS_STRICT) does not clear, so a value built from AF after one (`add dl, 8; test esi, esi; lahf`) still
# carries the return address's mark (AUD21B_ra_flags_af); only one that defines AF from no value of it clears it.
# Decision 151 speaks of a read across a call, not inside the callee: a callee handed the mark is handed it. Before,
# one mark for all six flags, cleared where the five were defined. RELOCSAFE_NO_RA_AF=1: as before, for comparisons
RA_AF_ON = RA_FLAGS_ON and not os.environ.get("RELOCSAFE_NO_RA_AF")


def _af_reads(ins):
    """(unit rs16, FA) May ins read AF: a flags reader (decode()'s flags) whose flags _insn_status gives with AF among
    them, or none at all (as insn_cells takes one: lahf, pushfd, aaa, daa; one with no flags known, every flag), the
    rule RA_FLAGS's reads follow for the five?"""
    return "flags" in ins.r and (ins.flm is None or not ins.flm[0] or bool(ins.flm[0] & FL_AF))


def _af_writes(ins):
    """(unit rs16, FA) (writes, defines): may ins write AF (a flags writer, to a defined value or not: a value from its
    operands may reach it), and does it define AF (_insn_status: add, sub, cmp, neg, inc, dec and their kin; not test,
    and, or, xor or the shifts, which leave it undefined, FLAGS_STRICT), the rule RA_FLAGS's clearing follows for the
    five?"""
    w = "flags" in ins.w
    return w, w and ins.flm is not None and bool(ins.flm[1] & FL_AF)


def _ra_x87_cells(ins):
    """(unit rs16) The x87 and xmm cells ins writes that may then hold a value of the return address it reads, for
    both walks' "its return address in an x87 or xmm register": every cell insn_cells says it writes but the status
    flags (RA_FLAGS, RA_AF: followed) and the FIP (the instruction's own address); FDP (a memory operand's address:
    `fcom dword ptr [eax + 3]` with eax the return address, which fnstenv stores: AUD21B_ra_fdp) and FSW (a compare's
    outcome: `ficom` of its slot, fnstsw: AUD21B_ra_fsw) among them since unit rs16."""
    return insn_cells(ins).w - set(FLAG_CELLS) - ({"fip"} if RA_FDP_FSW else {"fip", "fdp", "fsw"})
# (unit rs15, after the audit aud20b: the integrator's ruling) the one placing of a memory access for both walks (this
# file's frame walk: access(), _acc_ra, _mem_taint; offsetmatch's: _ra_operand). RELOCSAFE_NO_STR_PLACE=1: a string
# instruction's access through a frame address is one of frame objects only, as before (S's hole), for comparisons
STR_PLACE = not os.environ.get("RELOCSAFE_NO_STR_PLACE")
UNPLACED = "?"  # (place()'s base_of: a register holding a frame address at an offset the walk does not know)


def place(acc, base_of, df_clear=True, count=None):
    """(unit rs15, after the audit aud20b: the integrator's ruling, S and E) Where in the frame the memory access acc
    (decode()'s Acc, the one table's) may reach, for both walks: base_of(reg) gives what a general register (32-bit
    name) holds, an offset from the entry esp (an int, or a set of them), UNPLACED (a frame address at an offset not
    known: esp where the walk lost it), or None (no frame address). Returns
      None                no register of it holds a frame address: not placed in the frame (a static, a constant, the
                          TIB, a push's fresh slot, a callee's reach, a pointer: each walk's own rule for those, the
                          escaped frame's objects)
      ("at", offs, lo, hi, exact)  [off + lo, off + hi) for each off of offs (the base's offsets): exact, one access of
                          those bytes; a string instruction with a repeat prefix, ecx elements upward (DF clear,
                          decision 157; df_clear false, the walk's code may set it: "any"): count elements where the
                          walk knows ecx (count: `mov ecx, N` before it, ECX_COUNT), exact for a store (each element
                          written), else [off + lo, INF), not exact
      ("objects",)        an access through a frame address whose place in the object it points into is not known (an
                          index: an element of a frame array; decode()'s "any", a bit string with a register offset):
                          an access of frame objects only, not a saved register's slot nor the return address's (C's
                          object model, the saved-slot exemption, as frame objects are; not a frame address plus a
                          constant, which is "at")
      ("any",)            anywhere in the frame (a frame address at an offset not known; a string instruction whose
                          direction is not known)
    A string instruction's access (decode()'s "str", its explicit operand [esi] or es:[edi] by the table's row) is
    placed through its own register like any other (the ruling S; before, frame objects only, so `mov edi, esp; stosd`
    wrote the return address's slot unseen: AUD20B_rs_str_stos_arg); an es:, ds:, ss: or cs: override is flat (E: decode
    gives such an access its registers' kind), so `mov dword ptr es:[esp], 0` is [esp] (AUD20B_rs_es_ret_slot)."""
    if acc.kind in ("fresh", "callee", "static", "const", "tib"):
        return None
    if acc.kind == "str" and not STR_PLACE:
        own = (acc.base,) if acc.base in ("esi", "edi") else ("esi", "edi")
        return ("objects",) if any(base_of(r) is not None for r in own) else None
    regs = (acc.base,) if acc.kind == "str" and acc.base in ("esi", "edi") else (acc.base, acc.index) \
        if acc.kind != "str" else ("esi", "edi")
    held = [base_of(r) for r in regs if r]
    if all(h is None for h in held):
        return None
    if acc.kind == "str" and acc.base not in ("esi", "edi"):
        return ("any",)
    if acc.kind == "any" or acc.index:
        h = base_of(acc.base or acc.index)
        return ("any",) if h is None or h == UNPLACED else ("objects",)
    h = base_of(acc.base)
    if h == UNPLACED:
        return ("any",)
    offs = frozenset((h,)) if isinstance(h, int) else frozenset(h)
    if acc.kind == "str" and acc.rep:  # (one element is at its register whatever DF says; a rep's run goes its way)
        if not df_clear:
            return ("any",)
        if count is not None:
            return ("at", offs, acc.lo, acc.lo + count * (acc.hi - acc.lo), True)
        return ("at", offs, acc.lo, INF, False)
    return ("at", offs, acc.lo, acc.hi, True)


def df_may_set(entry, insn_at, succ_of):
    """(unit rs15, S) May DF be set at some instruction of the code reached from entry (insn_at(node) -> Insn,
    succ_of(node, ins) -> its successors)? DF is clear at the entry and after every call (decision 157), so only an
    instruction of that code that writes DF but cld (std, popfd) may set it; with none, every string instruction there
    runs upward (place()'s df_clear). A node not decoded, or whose successors are not known, ends its path, as it
    ends the walk's that asks (the walks place accesses only at nodes they reach along succ_of)."""
    seen, work = {entry}, [entry]
    while work:
        n = work.pop()
        ins = insn_at(n)
        if ins is None:
            continue
        if "df" in ins.w and not ins.call and ins.mnemonic != "cld":
            return True
        if ins.flow == "ret":
            continue
        try:
            nx = succ_of(n, ins)
        except (KeyError, IndexError, ValueError):
            nx = None
        for t in nx or ():
            if t not in seen:
                seen.add(t)
                work.append(t)
        if len(seen) > 40000:
            return True
    return False


class Insn:
    __slots__ = ("addr", "text", "mnemonic", "r", "w", "mem", "call", "barrier", "why_barrier", "targets", "flow",
                 "reg_ops", "pr", "pw", "dispatch", "xops", "ximp", "spval", "x87cc", "enc", "x87", "sse", "_cells",
                 "flm", "size")

    def __init__(self, addr, text):
        self.addr, self.text = addr, text
        self.size = None  # (unit rs11) its length in bytes, where decode() decoded it (Side.fall_idx: fall_to)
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
        # (unit rs4, after the audit aud11b) the table's operands, for the readers that need an operand's place, not
        # only the registers read and written: per explicit operand (kind, what, access code): ("reg", its register's
        # name: any register, al and sp too), ("mem", (base, index): 32-bit names or None), ("imm", None), ("other",
        # None); ximp: the general registers (by the names the row gives) it reads without naming them; spval: it
        # reads esp as a value, not only as the stack pointer (pushal: the row's spval)
        self.xops, self.ximp, self.spval = [], set(), False
        self.x87cc = None  # (unit rs4) the row's cc code: what it does to C0, C2 and C3 (u, cmp, keep)
        self.x87 = None  # (unit rs7) the row's x87 code (stk, ro, sw, cwr, cww, nop, save, rstor, stenv, ldenv, init, clex)
        self.sse = False  # (unit rs7) on an SSE row (its cells: insn_cells)
        self._cells = None  # (unit rs7) insn_cells, computed once
        self.flm = None  # (unit rs7) (reads, defines): its status flags by _insn_status, FL_* masks (no call or ret)
        # (unit rs6, after the audit aud13b's F6) what its bytes say beyond capstone's text: (its prefix bytes, its
        # table row and form, or why it is on none); None where no bytes were decoded. check_texts compares it for
        # every paired line, its text equal or not (capstone prints `f3 f2 a5` and `a5` alike)
        self.enc = None


_md = []


def disassembler():
    if not _md:
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        _md.append(md)
    return _md[0]


def _image_of(read):
    """(unit rs11) The image whose sections the section checks read for read: its own (an offsetmatch.Image's bound
    read), or read itself (a test's stand-in carrying a section list, or none)."""
    img = getattr(read, "__self__", None)
    return img if img is not None and hasattr(img, "sections") else read


def table_ok(read, lo, hi):
    """(unit rs11, after the audit aud17b) May the bytes [lo, hi) the image read reads be read as a jump table's: in
    one section that is not writable (offsetmatch.read_only: what the program reads there is what the image holds,
    decision 168's backing), and not in the import address table (import_slots), which lies in .rdata, a section not
    marked writable, but which the loader writes (each import's address) before any code runs?"""
    import offsetmatch
    iat = import_slots(read)
    return offsetmatch.read_only(_image_of(read), lo, hi) and not (iat and lo < iat[1] and iat[0] < hi)


def code_ok(read, lo, hi):
    """(unit rs9, after the audit aud16b: decision 168's backing) Does [lo, hi) of the image read reads lie in one
    section that is executable and not writable (offsetmatch.in_code, the one rule)? The image: read's own (an
    offsetmatch.Image's bound read), or a test's stand-in with sections (a read function carrying a section list); a
    read with neither: no range (unit rs11, after the audit aud17b: before, any range)."""
    import offsetmatch
    return offsetmatch.in_code(_image_of(read), lo, hi)


def decode(addr, text, read, sse=False):
    """Insn for one listing line: its registers, memory accesses and kind, from the instruction table (TABLE_ROWS;
    unit rs3): an instruction in no form the table lists, or with a prefix its row does not allow, is a barrier with
    unknown flow, as one not decodable is, and (unit rs9) one outside a read-only executable section (code_ok: every
    walk decodes here, by image_insn). read(addr, n) -> bytes. sse: an SSE instruction is decoded as any other, not
    made a barrier (frame_walk's view: round 9's S)."""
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
    if not code_ok(read, addr, addr + cs.size):
        ins.barrier, ins.why_barrier, ins.flow = True, "not in a read-only executable section", "unknown"
        return ins
    ins.size = cs.size
    m = cs.mnemonic
    ins.mnemonic = m
    found, why, pfx, locked = table_row(cs)
    if found is None:
        ins.enc = (bytes(pfx), None, why)
        ins.barrier, ins.why_barrier, ins.flow = True, f"not on the instruction table ({why})", "unknown"
        return ins
    row, form = found
    # (unit rs6, F6) a p66 row's 0x66 changes nothing (`66 90` is nop): it is no part of the encoding compared
    ins.enc = (bytes(b for b in pfx if not (b == 0x66 and "p66" in row.opts)), id(row), tuple(form))
    opts = row.opts
    ops = list(cs.operands)
    pr, pw = set(), set()

    def parts(name):
        fam, k = REG_PART[name]
        return {(fam, q) for q in PARTS[k]}

    def reads(name):
        ins.r.add(GPR[name])
        pr.update(parts(name))

    def writes(name):
        ins.w.add(GPR[name])
        pw.update(parts(name))
    # the flow, and a branch's targets
    flow = next((f for f in ("jmp", "jcc", "ret") if f in opts), None)
    if flow in ("jmp", "jcc") and len(ops) == 1 and ops[0].type == x86.X86_OP_IMM:
        ins.targets.append(ops[0].imm & 0xFFFFFFFF)
    if "call" in opts and len(ops) == 1 and ops[0].type == x86.X86_OP_IMM:
        ins.targets.append(ops[0].imm & 0xFFFFFFFF)
    ins.flow = flow
    if m == "jmp" and len(ops) == 1 and ops[0].type == x86.X86_OP_MEM:
        mo = ops[0].mem
        if mo.base == 0 and mo.index != 0 and mo.scale == 4 and mo.segment == 0 and ops[0].size == 4:
            ins.dispatch = mo.disp & 0xFFFFFFFF  # round 6, the final audit's F1
    # explicit operands, by the row's access codes
    kinds = form
    for k, op in enumerate(ops):
        code = row.ops[k] if k < len(row.ops) else "-"
        rd, wr = code in ("r", "rw", "k"), code in ("w", "rw", "k")
        if op.type == x86.X86_OP_REG:
            ins.xops.append(("reg", cs.reg_name(op.reg), code))
        elif op.type == x86.X86_OP_MEM:
            ins.xops.append(("mem", tuple(cs.reg_name(r_) if r_ else None for r_ in (op.mem.base, op.mem.index)), code))
        else:
            ins.xops.append(("imm" if op.type == x86.X86_OP_IMM else "other", None, code))
        if op.type == x86.X86_OP_REG:
            n = cs.reg_name(op.reg)
            if n in GPR:
                if rd:
                    reads(n)
                if wr:
                    writes(n)
                ins.reg_ops.append((rd, wr))
            continue
        if op.type != x86.X86_OP_MEM:
            continue
        mm = op.mem
        base = cs.reg_name(mm.base) if mm.base else None
        index = cs.reg_name(mm.index) if mm.index else None
        for r_ in (base, index):
            if r_:
                reads(r_)  # (a 32-bit register: the address-size prefix is on no row)
        if code in ("a", "-"):
            continue
        seg = cs.reg_name(mm.segment) if mm.segment else None
        base, index = (GPR[r_] if r_ else None for r_ in (base, index))
        lo = mm.disp & 0xFFFFFFFF if not base and not index else mm.disp
        if "sp+4" in row.opts and "esp" in (base, index) and POP_SP_AFTER:
            lo += 4  # ((unit rs16, PM) pop m32: its address from esp after the increment, the row's sp+4)
        hi = lo + (row.msize or op.size)
        if seg == "gs" or seg == "fs" and row.mem == "str" or seg not in (None, "es", "cs", "ds", "ss", "fs"):
            # (unit rs15, after the audit aud20b's E: the integrator's ruling) gs: (no flat place: refused), and a
            # string instruction through fs: (its esi read of the TIB, no walk's model)
            ins.barrier, ins.why_barrier, ins.flow = True, f"a {seg}: override ({m})", "unknown"
            return ins
        if row.mem == "str":
            kind = "str"  # through esi/edi, over a length in ecx
        elif seg == "fs":
            kind = "tib"  # the thread information block (SEH chain; decision 162)
        elif base is None and index is None:
            kind = "static"
        else:
            kind = "ptr"  # 'frame' is decided per side (Side), which knows the frame pointer
        if m in ("bt", "bts", "btr", "btc", "lock bts", "lock btr", "lock btc") and k == 0 and len(ops) == 2 \
                and ops[1].type == x86.X86_OP_REG:
            kind = "any"  # a bit string: the register's bit offset reaches any byte (the audit of round 8)
        # the read before the write (a read-modify-write reads the old bytes first): frame_walk takes the accesses in
        # this order, and a write first would forget the slot's pushes before the read could mark them used (the
        # audit of round 8: `add dword ptr [esp], 1` on a saved register's slot left the push a save)
        for w in ((False,) if rd else ()) + ((True,) if wr else ()):
            ins.mem.append(Acc(kind, w, base, index, mm.scale, lo, hi, kind == "str" and "rep" in opts))
    # implicit registers, by operand size where it decides them (mul's, a string instruction's)
    bits = 8 * ops[0].size if ops and ops[0].type != x86.X86_OP_IMM else None
    imp = row.imp.get(bits, row.imp.get(None)) if row.imp else None
    ins.spval = "spval" in opts
    if imp:
        ins.ximp = set(imp[0])
        for n in sorted(imp[0]):
            reads(n)
        for n in sorted(imp[1]):
            writes(n)
    # implicit memory
    if row.mem == "push":
        ins.mem.append(Acc("fresh", True))
    elif row.mem in ("pop", "pop32"):
        ins.mem.append(Acc("ptr", False, "esp", None, 1, 0, 32 if row.mem == "pop32" else 4))
    elif row.mem == "ret":
        ins.mem.append(Acc("ptr", False, "esp", None, 1, 0, 4))
    elif row.mem == "leave":
        # (unit rs15) mov esp, ebp; pop ebp: its load of [ebp, ebp + 4), which the return address's tracking reads
        # (`push dword ptr [esp]; mov ebp, esp; leave; call ebp` calls it: RS15_leave_ra); before, not on the row,
        # frame_walk's restore of ebp alone
        ins.mem.append(Acc("ptr", False, "ebp", None, 1, 0, 4))
    elif row.mem == "xlat":
        # al = [ebx + al]: capstone decodes no register and no memory operand (the fourth audit's C)
        ins.mem.append(Acc("ptr", False, "ebx", None, 1, 0, 256))
    # the status flags, DF and the x87 resources
    if "r" in row.fl:
        ins.r.add("flags")
    if "w" in row.fl:
        ins.w.add("flags")
    # the direction flag (round 10, H2): a resource of its own, which cld and std write and the string
    # instructions and pushf read, and every call reads and writes (below): its callee may run a string
    # instruction, so no cld or std passes a call, and no two of them pass each other
    if "dfr" in opts:
        ins.r.add("df")
    if "dfw" in opts:
        ins.w.add("df")
    x = row.x87
    ins.x87 = x
    ins.sse = "sse" in opts
    ins.x87cc = next((o[3:] for o in opts if o.startswith("cc=")), None)
    if ins.x87cc in ("u", "cmp"):
        ins.w.add("fsw")  # (unit rs4) fnstsw, fnstcw, fldcw and fnop too: the SDM leaves C0..C3 undefined after them
    if x == "sw":
        ins.r.add("fsw")
    elif x == "cwr":
        ins.r.add("fcw")
    elif x == "cww":
        ins.w.add("fcw")
    elif x == "ro":
        ins.r.update(("fpst", "fcw"))
        ins.w.add("fsw")
    elif x == "stk":
        ins.r.update(("fpst", "fcw"))
        ins.w.update(("fpst", "fsw"))
    elif x in ("save", "stenv"):
        # (unit rs7) every register (the tag word, and fnsave's copies), the status and control words; fnsave then
        # initializes the state, fnstenv masks the exceptions
        ins.r.update(("fpst", "fsw", "fcw"))
        ins.w.update(("fpst", "fsw", "fcw") if x == "save" else ("fcw",))
    elif x in ("rstor", "ldenv", "init"):
        ins.r.update(("fpst",) if x == "ldenv" else ())  # (fldenv's tag word: a freed register's contents back)
        ins.w.update(("fpst", "fsw", "fcw"))
    if "call" in opts:
        ins.call = True
        ins.mem += [Acc("fresh", True), Acc("callee", False), Acc("callee", True)]
        ins.r.update(CALL_REGS + ("esp", "fpst", "fcw", "fsw", "df"))
        ins.w.update(CALL_REGS + ("esp", "flags", "fpst", "fsw", "df"))
        ins.w.update(f"xmm{n}" for n in range(8))
        ins.r.update(f"xmm{n}" for n in range(8))
    # The register parts (family, part: 0 bits 0-7, 1 bits 8-15, 2 bits 16-31) read and written, for the renaming
    # check (check_texts): the table's, a family added whole (a call's) whole; a zero idiom reads none.
    for fam in ins.r & GPRSET:
        if not any(f == fam for f, _ in pr):
            pr |= {(fam, q) for q in (0, 1, 2)}
    for fam in ins.w & GPRSET:
        if not any(f == fam for f, _ in pw):
            pw |= {(fam, q) for q in (0, 1, 2)}
    if any(zero_idiom(ins, fam) for fam in GPRSET):
        pr = set()
    ins.pr, ins.pw = pr, pw
    # what keeps its place: a branch, the row's barriers, a locked instruction, SSE code
    if flow in ("jmp", "jcc"):
        ins.barrier, ins.why_barrier = True, f"a branch ({m})"
    elif "barrier" in opts or locked:
        ins.barrier, ins.why_barrier = True, m
    elif "sse" in opts and not sse:
        # SSE and AVX code is a barrier (Chris's decision, 2026-12-29): the SSE exceptions are not assumed masked,
        # and with one unmasked an SSE instruction may trap, and two of them, or one and a store, in another order
        # leave another state at the trap or other sticky flags in MXCSR. As every barrier: the same text on both
        # sides, every register in place, and nothing moves past it. (AVX code and the SSE instructions not on the
        # table are barriers with unknown flow.)
        ins.barrier, ins.why_barrier = True, f"SSE code ({m})"
    # (unit rs7) the status flags it reads and defines, for the flags cells (insn_cells: FLAGS_DEFINED)
    if ("flags" in ins.r or "flags" in ins.w) and not ins.call and not (flow == "ret" and m.startswith("ret")):
        ins.flm = _insn_status(cs, ins)
    if SEH_REFUSED and seh_store(ins):
        # (unit rs9, after the audit aud16a's G_de_seh_pop) a store that may reach fs:[0] registers an exception
        # handler (or restores one): a fault in the function or a callee then runs it, and it may resume at code no
        # walk follows (G_de_seh_pop: `ret 8` past a #DE, the walked path `ret 4`); unknown flow, which every walk and
        # check() refuse or take for any line (UF)
        ins.barrier, ins.why_barrier, ins.flow = True, "a store to fs:[0] or a load of the TIB's own address (an SEH " \
            "registration)", "unknown"
    return ins


# (unit rs11, after the audit aud17b) the TIB fields that never hold the TIB's own linear address (dfequiv's
# OE_TIB_NOSELF: the SEH chain's head, the stack's base and limit, the process and thread ids, the TLS array, the PEB,
# the last error); fs:[0x18] is the TIB's own address, and any other field is taken for one that may be
TIB_NOSELF = frozenset((0x0, 0x4, 0x8, 0x20, 0x24, 0x2c, 0x30, 0x34))


def seh_store(ins):
    """(unit rs9) Does ins store to the thread information block's offset 0 (fs:[0], the SEH chain's head), or may it
    (a tib store through a register: any offset)? (Unit rs11, after the audit aud17b: or does it load a value that may
    be the TIB's own linear address (fs:[0x18], any field TIB_NOSELF does not list, a tib load through a register), so
    that a store through it may reach fs:[0] by its flat address (`mov eax, dword ptr fs:[0x18]; mov dword ptr [eax],
    esp`: RS11_seh_self)? The load is refused, not the store through it, which decode, one instruction at a time, does
    not follow.)"""
    return any(acc.kind == "tib" and (acc.base or acc.index or (acc.lo < 4 and acc.hi > 0 if acc.write else
                                                                not (acc.lo in TIB_NOSELF and acc.hi <= acc.lo + 4)))
               for acc in ins.mem)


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
        # (unit rs11, after the audit aud17b's A) where each line's fall (a fall, a call's return, a jcc's fall) goes:
        # the next code line's index where the line's bytes end at its start (fall_to's one rule, listing_why's), else
        # None: past the code (a table, code listed after one, the listing's end: a trap there too, the stricter
        # reading), or into bytes no line shows
        starts = {a: k for k, a in enumerate(self.addrs[:tables]) if a is not None}
        ends = [a + ins.size for a, ins in zip(self.addrs[:tables], self.insns) if a is not None and ins.size]
        end = max(ends + [a + 4 for a, t in lines if a and re.match(r"^start \+ (0x[0-9a-f]+|\d+)$", t)], default=0)
        self.fall_idx = [starts.get(a + ins.size) if k < tables and a is not None and ins.size
                         and fall_to(read, a + ins.size, starts, end) == "line" else None
                         for k, (a, ins) in enumerate(zip(self.addrs, self.insns))]
        self.dispatches = {k for k, ins in enumerate(self.insns)
                           if ins.flow == "jmp" and not ins.targets and self.table_labels
                           and ins.dispatch is not None and ins.dispatch in table_addrs}
        # (unit rs8, after the audit aud15a's family) and an instruction of unknown flow (off the table, not decodable:
        # xbegin, whose fallback may be any line, a system call, a far return): control may go from it to any line, as
        # from such a jump; before, its successors were taken for none and its targets for no label, so a line moved
        # across a fallback label, and a renaming at it, passed (RS8_check_xbegin_*)
        self.unknown_labels = [k for k, ins in enumerate(self.insns)
                               if ins.flow == "jmp" and not ins.targets and k not in self.dispatches
                               or ins.flow == "unknown" and UNKNOWN_ANY]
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
        of the function, an undecodable line). (Unit rs15, after the audit aud20b's X) By successors(), the one answer
        to "what may run next" (a fall only where the line's bytes end at the next line's start)."""
        seen, work = set(), list(starts)
        while work:
            k = work.pop()
            succ = successors(self, k)
            if succ is None:
                return None
            for n in succ:
                if n >= len(self.insns):
                    return None
                if n not in seen:
                    seen.add(n)
                    work.append(n)
        return seen

    def flags_dead_after(self, pos, mask=FL_ALL):
        """True when, on every path from after line pos, every status flag of mask is defined before anything reads
        it (flags_dead_from: insn_status, the one definition, flag by flag; unit rs2). Follows every successor (round
        5, the fourth audit's B); a jump out of the listing and an unknown flow are not known. A call defines what
        its callee does not keep: flags_read_after_call checks that no line reads the flags after one. (Unit rs15,
        after the audit aud20b's X) "After line pos": its successors (successors()), a jump's target, not the line
        after it."""
        nx = successors(self, pos)
        return nx is not None and flags_dead_from(self, nx, mask)

    def dead_after(self, pos, reads, kills):
        """True when on every path from after line pos a line that kills(ins) comes before one
        that reads(ins). Follows the control flow; False where it is not known. (Unit rs15, after the audit aud20b's
        X) "After line pos" is its successors (successors(), the one answer to "what may run next"): a jmp's target,
        both of a jcc's ways. Before, the line after pos, which for a jump ending a block (x87_block_same's and
        block_cells_why's end checks) is code reached only from elsewhere, its target never read
        (AUD20B_x87_block_jmp_fsw)."""
        return self.dead_from(successors(self, pos), reads, kills)

    def dead_from(self, starts, reads, kills):
        """(unit rs15) True when on every path from the lines starts (each before it runs; None: not known) a line
        that kills(ins) comes before one that reads(ins): dead_after's and dead_before's walk, along successors()."""
        if starts is None:
            return False
        seen, work = set(), list(starts)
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
            if ins.flow in ("data", "unknown"):
                return False
            nx = successors(self, k)
            if nx is None:
                return False
            work.extend(nx)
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
        return self.dead_from([t], reads, kills)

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
        esp (or the frame ebp) read as a value anywhere but the prologue's `mov ebp, esp`, the
        epilogue's `mov esp, ebp`, leave, and arithmetic on esp itself. (Unit rs4, after the audit
        aud11b: from the table's operands, decode()'s xops, ximp and spval, by register family, as
        frame_walk reads them; before, from the text, which missed pushal's store of esp, an
        implicit read, AUD11B_pushal_escape, and `mov ax, sp`, a part of esp, AUD11B_sp_part_escape.
        An instruction off the table or not decodable may read either: it escapes.)"""
        out = []
        for k, ins in enumerate(self.insns):
            if ins.addr is None:
                continue  # a table entry: data
            if ins.why_barrier == "not decodable" or ins.why_barrier.startswith("not on the instruction table"):
                out.append(k)  # its reads are not known
                continue
            if self.ebp_frame and k <= 1:
                continue  # push ebp; mov ebp, esp
            m, ops = ins.mnemonic, ins.xops
            dest = ops[0][1] if ops and ops[0][0] == "reg" else None
            fam = lambda n: REG_PART[n][0] if n in REG_PART else None
            hit = False
            for n, (kind, what, code) in enumerate(ops):
                if kind == "mem" and code == "a":
                    # lea: the address computed into its destination; into esp (`lea esp, [ebp - 8]`) no escape
                    hit |= dest != "esp" and any(r in frame_regs for r in what if r)
                elif kind == "reg" and code in ("r", "rw", "k") and fam(what) in frame_regs:
                    if n == 0 and m in ("add", "sub", "and") and what == "esp":
                        continue  # esp arithmetic
                    if n == 1 and m == "mov" and dest == "esp" and what == "ebp":
                        continue  # mov esp, ebp
                    hit = True
            for r in ins.ximp:
                f = fam(r)
                if f == "esp" and ins.spval or f == "ebp" and f in frame_regs and m != "leave":
                    hit = True  # pushal stores esp, and ebp (leave's ebp is the epilogue's restore of esp)
            if hit:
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


X87_BLOCK_CELLS = frozenset(("fpst", "fsw", "fdp", "stfree", "fip"))  # (what x87_block_same proves the same itself)


def dep_cells(ins):
    """(unit rs9) The cells ins reads and writes in dependence's names: insn_cells' (the x87 positions as the stack,
    fpst; AF as EFLAGS, flags), a call every x87 cell (its callee's, which no line passes)."""
    if ins.call:
        return frozenset(("fdp", "stfree", "fip")), frozenset(("fdp", "stfree", "fip"))
    if ins.addr is None or ins.flow in ("unknown", "data"):
        return frozenset(), frozenset()
    c = insn_cells(ins)
    name = lambda x: "fpst" if x in ST_CELLS else "flags" if x == "af" else x
    return frozenset(map(name, c.r)), frozenset(map(name, c.w))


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
    # (unit rs2) a line reads the flags by the one definition too (insn_status: a call's callee, daa, das, aaa and
    # aas, which capstone gives no read of EFLAGS)
    ar, br = (x.r | {"flags"} if insn_status(side.read, x)[0] else x.r for x in (a, b))
    # (unit rs9, after the audit aud16b's AUD16B_x87_fdp_order) and every cell insn_cells names (dep_cells): the data
    # pointer and the freed registers too, which decode's names did not hold (`fst dword ptr [a]` and `fst dword ptr
    # [b]` were independent, the data pointer after them not)
    (acr, acw), (bcr, bcw) = dep_cells(a), dep_cells(b)
    ar, br, aw, bw = ar | acr, br | bcr, a.w | acw, b.w | bcw
    regs = (aw & (br | bw)) | (ar & bw)
    if flags_dead and "flags" in regs and "flags" not in ar and "flags" not in br:
        regs.discard("flags")
    if ignore_x87:
        regs -= X87_BLOCK_CELLS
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
        self.call_sw = {}  # (unit rs14) call line -> the status word it is handed (C0..C3, C1, the x87 lines run)
        self.done = set()  # the x87 lines and calls run so far (the sticky exception bits)
        # (unit rs9, BC) the pushes and pops in order, each pop with the value it leaves in the register it frees,
        # and the calls: equal in two orders, the freed registers hold the same values (block_cells_why's stfree)
        self.events, self.events_at = [], {}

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
        v = self.stack.pop(0)
        self.events.append(("pop", v))
        return v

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
            # (unit rs14, after the audit aud19b) the status word the callee is handed (x87_block_same compares it where
            # the callee reads it, FSW_READS), and after it: a callee the check cannot read leaves its own result
            # (decisions 167 and 171: it reads none); a direct one passes the caller's through where its code does not
            # write it (callee_cell_writes), else leaves a function of it and of its own code
            self.call_sw[k] = (self.cc, self.c1, frozenset(self.done - {k}))
            self.events_at[k] = tuple(self.events)
            self.events.append(("call", k))
            self.stack, self.n_in, self.epoch = [], 0, k
            if not ins.targets:
                self.cc, self.c1 = ("cc", k), ("c1", k)
            elif "fsw" in callee_cell_writes(side.read, ins.targets[0]):
                self.cc, self.c1 = ("cc", k, self.cc), ("c1", k, self.c1)
            return True
        if not m.startswith("f"):
            return not ins.barrier or ins.flow in ("jmp", "jcc", "ret")
        # (unit rs4) its operands by the table's (decode()'s xops; before, the text's `[` and st(N))
        mem = any(kind == "mem" for kind, _, _ in ins.xops)
        regs = [int(n[3]) for kind, n, _ in ins.xops if kind == "reg" and re.fullmatch(r"st\(\d\)", n)]
        if m in ("fnstsw", "fstsw"):
            # the condition codes, TOP (the stack depth) and the exception bits (what has run)
            raw = (self.cc, self.c1, (self.epoch, len(self.stack) - self.n_in), frozenset(self.done - {k}))
            # Its reader: the first later line of this order that uses eax, if `test ah, M`.
            mask = nxt = None
            if dest_reg(ins) == "ax":
                for n in rest:
                    if "eax" in side.insns[n].r | side.insns[n].w:
                        mm = re.match(r"^test ah, (0x[0-9a-f]+|\d+)$", side.text[n])
                        if mm:
                            mask, nxt = int(mm.group(1), 0), n
                        break
            self.seen[k] = ("sw", mask, self.consumed(raw, mask), raw, nxt)
            # (unit rs4) the SDM leaves C0..C3 undefined after it: a function of it and the word before
            self.cc, self.c1 = ("cc", k, self.cc, ()), ("c1", k, self.c1, ())
            return True
        if m == "fnop":
            self.cc, self.c1 = ("cc", k, self.cc, ()), ("c1", k, self.c1, ())
            return True
        ld = ("ld", self.load_key.get(k, k))
        if not self._apply(side, k, m, mem, regs, ld):
            return False
        return True

    def _apply(self, side, k, m, mem, regs, ld):
        """(step) The stack and the condition codes after the x87 line k (not fnstsw, fnop, a call): False when not
        modelled. (Unit rs4, after the audit aud11b) C0, C2 and C3 by the table's cc code (decode()'s x87cc), the SDM's
        reading: a compare's result from its operands, or (u) a function of the line, its operands and the status word
        before it, for an instruction that leaves them undefined (fld, fst, the arithmetic: before, kept, which is
        rs3's XS's reading too: AUD11B_x87_undef_cc) or defines them from its operands (fsin's C2:
        AUD11B_x87_fsin_c2); C1 likewise (a compare's 0, fxam's sign)."""
        cc0, c10 = self.cc, self.c1
        ins = side.insns[k]
        before = (self.st(0), self.st(1))  # (the top two: an input entry for each, as the state pads them anyway)
        if not self._stack(k, m, mem, regs, ld):
            return False
        if X87_COMPARE.match(m):
            if m == "fxam":
                self.c1 = ("sign", before[0])
            elif m == "ftst":
                self.c1 = 0
            return True
        if ins.x87cc != "u":
            return False  # (not modelled: keep is fcomi's, which X87 does not run)
        # its operands: what it reads of the stack before it (the top two entries cover every modelled line) and
        # its memory operand
        ops_in = (before, ld if mem else None)
        self.cc, self.c1 = ("cc", k, cc0, ops_in), ("c1", k, c10, ops_in)
        return True

    def _stack(self, k, m, mem, regs, ld):
        if m in ("fld", "fild") or m in X87_CONSTS:
            self.events.append(("push",))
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
        if sa[3] != sb[3] and FLAGS_STRICT and sa[4] is not None and not side.flags_dead_after(sa[4], FL_AF):
            # (unit rs2, FA) `test ah, M` defines its flags from ah & M alone, but leaves AF undefined: from all of ah
            return f"x87: the status word in ax after {side.addrs[k]:#x} differs and the AF its test leaves " \
                   f"undefined is read later"
    n = max(A.n_in, B.n_in)
    if A.epoch != B.epoch or A.state(n) != B.state(n):
        return "x87: the x87 stack differs at the end of the block"
    why = block_cells_why(side, a_order, b_order, hi, A, B) if BLOCK_CELLS else None
    if why:
        return why
    for k in A.call_sw:
        if A.call_sw[k] != B.call_sw[k] and FSW_READS(side.insns[k], side):
            # (unit rs14, after the audit aud19b's AUD19B_callee_fsw: a direct callee reads the status word where its
            # code does, callee_cell_reads; after the other cells, so each case's own rule still shows first)
            return f"x87: the status word the callee at {side.addrs[k]:#x} reads differs"
    # (unit rs14, after the audit aud19b) the condition codes at the block's end (after its last line, which X87 ran):
    # compared where the last line reads them (a ret, a trap: FSW_READS) or a line after it may before a kill. Before
    # (unit rs4), a block ending in a ret, a trap, a call or a compare was never compared (FSW_KILLS of its last line:
    # the written assumption "the condition codes do not live across a call or ret", which took a trap for a ret too:
    # AUD19B_trap_fsw; a call's are X87's own now: it compares what a callee reads, call_sw)
    last = side.insns[hi]
    if (A.cc, A.c1) != (B.cc, B.c1) and (FSW_READS(last, side) if last.flow == "ret" else
                                         not side.dead_after(hi, lambda ins: FSW_READS(ins, side), FSW_KILLS)):
        return "x87: the status word differs at the end of the block and is read later"
    return None


def block_cells_why(side, a_order, b_order, hi, A=None, B=None):
    """(unit rs9, after the audit aud16b's AUD16B_x87_fdp_order) Why the two orders of a block (x87_block_same's) do
    not give every cell insn_cells names the same value where it is read, or None: every cell but the x87 positions and
    the status word, which X87's run compares itself (the stack each call and the end see, fnstsw's word): the data
    pointer, the freed registers, the control words, the status flags, DF, the xmm registers. A cell's value at a point
    is a function of the lines that wrote it since the last line that wrote it whole (in order: a partial write, insn_
    cells' keep, joins the old value; a call keeps every cell it may not write, and writes any); the two orders must
    give the same such lines at each line that reads it (a call: the cells its callee may read, callee_cell_reads, an
    indirect one's by CELL_CONVENTION) and at the block's end, where the cell may be read after it (Side.dead_after:
    a reader before a whole write on some path; a call the cells its callee reads; a ret every cell, the flags as
    FLAGS_AT_RET says, the freed registers with RET_STFREE (off: it costs one), the others with RET_CELLS). Before, the
    stores, the stack and fnstsw only: two reordered `fld [a]; fstp [x]` pairs left the data pointer at another
    operand, which a direct callee's fnstenv read (AUD16B_x87_fdp_order). The freed registers (stfree) are compared by
    value, not by their writers: a pop leaves the value it pops in the register it frees, which two orders of the same
    pops may differ in, so A and B (X87's runs of the two orders) give their pushes, pops (each with its value) and
    calls in order, the same in both at each call whose callee reads stfree and at the end where it is read later (a
    sufficient condition: the same moves of the stack top with the same values freed leave the same contents; the
    registers free at the start are the same in both). BLOCK_CELLS off (RELOCSAFE_NO_BLOCK_CELLS=1): as before."""
    cells = CELLS - set(ST_CELLS) - {"fsw"}
    if A is not None:  # (the freed registers by value: X87's events, not the lines that wrote them)
        cells = cells - {"stfree"}

    def call_reads(ins):  # (a direct callee's cells from its code, an indirect one's by CELL_CONVENTION)
        if ins.targets:
            r = callee_cell_reads(side.read, ins.targets[0]) if CELL_READS else CELLS
            return frozenset(r) | (frozenset(("flags", "af")) if call_flags(side.read, ins)[0] else frozenset())
        return frozenset() if CELL_CONVENTION else CELLS

    def rwk(k):
        ins = side.insns[k]
        if ins.call:
            return call_reads(ins) & cells, cells, cells
        if ins.addr is None or ins.flow in ("unknown", "data"):
            return cells, cells, cells
        c = insn_cells(ins)
        return c.r & cells, c.w & cells, c.keep & cells

    def run(order):
        chain, seen = {c: () for c in cells}, {}
        for k in order:
            r, w, keep = rwk(k)
            for c in r:
                seen[(k, c)] = chain[c]
            for c in w:
                chain[c] = chain[c] + (k,) if c in keep else (k,)
        return chain, seen
    (ca, sa), (cb, sb) = run(a_order), run(b_order)
    for (k, c), v in sorted(sa.items()):  # (unit rs11: in order, the report the same from run to run)
        if sb.get((k, c)) != v:
            return f"x87: the {c} {side.addrs[k]:#x} `{side.text[k]}` reads comes from other lines in the two orders"
    if A is not None:
        for k in A.events_at:
            if "stfree" in call_reads(side.insns[k]) and A.events_at[k] != B.events_at.get(k):
                return f"x87: the stfree (the freed registers) {side.addrs[k]:#x} `{side.text[k]}` reads holds other " \
                       f"values in the two orders"
        ca, cb = dict(ca, stfree=tuple(A.events)), dict(cb, stfree=tuple(B.events))
    for c in sorted(set(ca)):
        if ca[c] == cb[c]:
            continue

        def reads(ins, c=c):
            if ins.flow == "ret" and not is_trap(ins):  # (unit rs13: a trap's reads are insn_cells', every cell)
                # (a ret's fip, RET_FIP: never what refuses with FIP_CHECK on, as fip_why compares the places of the
                # writers reaching the ret, stricter than these chains of writers; with RELOCSAFE_NO_FIP_CHECK=1 the one
                # check of it, by its writers, not their places; unit rs13, after the audit aud18b: said, kept)
                return FLAGS_AT_RET if c in FLAG_CELLS else RET_STFREE if c == "stfree" else \
                    RET_FIP and RET_CELLS if c == "fip" else RET_CELLS
            if ins.call:
                return c in call_reads(ins)
            if ins.addr is None or ins.flow in ("unknown", "data"):
                return True
            return c in insn_cells(ins).r

        def kills(ins, c=c):
            if ins.call or ins.addr is None or ins.flow in ("unknown", "data", "ret"):
                return False
            ic = insn_cells(ins)
            return c in ic.w and c not in ic.keep
        last = side.insns[hi]
        if (reads(last) if last.flow == "ret" else not side.dead_after(hi, reads, kills)):
            return f"x87: the {c} differs at the end of the block (other lines wrote it last) and is read later"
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
            regs = {r for kind, what, _ in ins.xops if kind == "mem" for r in what if r}  # (unit rs4: the table's)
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
        if "eax" in call_operand_regs(ins):
            return True
        return not (side is not None and ins.targets and "eax" not in callee_live_in(side.read, ins.targets[0]))
    return ins.flow == "ret" or ("eax" in ins.r and ins.text not in ("xor eax, eax", "sub eax, eax"))


def EAX_KILLS(ins):
    if ins.call:
        return True  # eax is the callee's to clobber
    if ins.text == "fnstsw ax":
        return True  # the status word only ever differs in ax, which this rewrites whole
    dest = dest_reg(ins)
    return dest == "eax" and ("eax" in ins.w) and (ins.mnemonic in ("mov", "movzx", "movsx", "lea", "pop")
                                                    or ins.text in ("xor eax, eax", "sub eax, eax"))


def FSW_READS(ins, side=None):
    """Does ins read the x87 condition codes (C0..C3 and C1, X87's cc and c1) its predecessors left: fnstsw, fstsw,
    fnstenv, fstenv, fnsave, fsave, fwait and wait, as before; (unit rs14, after the audit aud19b: the integrator's
    ruling, the status word one cell like the others) a trap (is_trap: its handler is handed the whole context,
    AUD19B_trap_fsw); a ret (RET_FSW: its callers may read what it leaves, AUD19B_ret_fsw; decision 176 chose no
    x87-status assumption, 180 dropped FIP's at a ret); a direct call whose callee reads the status word, from its code
    (callee_cell_reads with side's image; every direct callee without a side or with RELOCSAFE_NO_CELL_READS=1:
    AUD19B_callee_fsw); a line of unknown flow. A call the check cannot read (through a pointer, an import) reads none
    (decisions 167 and 171)."""
    if is_trap(ins):
        return True
    if ins.flow == "ret":
        return RET_FSW
    if ins.call:
        return bool(ins.targets) and (side is None or not CELL_READS
                                      or "fsw" in callee_cell_reads(side.read, ins.targets[0]))
    if ins.addr is None or ins.flow in ("unknown", "data"):
        return True
    return ins.mnemonic in ("fnstsw", "fstsw", "fnstenv", "fstenv", "fnsave", "fsave", "fwait", "wait")


def FSW_KILLS(ins):
    """Does ins write the condition codes whole, whatever they held: a compare (C0, C2, C3 from its operands, C1 0 or
    fxam's sign), and (unit rs14) a call the check cannot read (the word after it is that callee's result: decisions
    167 and 171 on its entry). Not a direct call (its callee passes them through where its code does not write them),
    nor a ret or a trap (they read them: FSW_READS). Before unit rs14 every call and ret killed them (the written
    assumption, which took a trap, a ret's flow, for one too). The cell rule (insn_cells' fsw) does not subsume it: a
    compare keeps the status word's sticky exception flags, so the cell fsw is never written whole but by frstor,
    fldenv, fninit and fnsave, while the condition codes are."""
    return bool(X87_COMPARE.match(ins.mnemonic or "")) or ins.call and not ins.targets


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
    for name, lines, read in (("orig", orig_lines, read_orig), ("ours", recomp_lines, read_ours)):
        why = listing_why(lines, read) if LISTING_CHECK else None
        if why:
            v.rejects.append(f"{name}'s listing is not well formed: {why}")
    if v.rejects:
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
    k = side.unknown_labels[0]
    if side.insns[k].flow == "unknown":
        return (f"{name}: an instruction of unknown flow ({side.text[k]}: {side.insns[k].why_barrier}): its "
                f"successors, and so the blocks, are not known")
    return (f"{name}: an indirect jump ({side.text[k]}) and no jump table listed for it: "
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
        # (unit rs3, DEAD_LEFT) a side that reads an address of a callee's dead frame, or calls a callee that may
        # leave one in a register while its own frame walk fails (which would show it never reads one)
        for side, name in ((O, "orig"), (R, "ours")):
            why = dead_left_reject(side)
            if why:
                v.rejects.append(f"{name}: {why}")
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
        if v.rejects:
            return v.rejects
        # 5. (unit rs11, F) Where the x87 instruction pointer may be read, the same writer at the same place on both
        #    sides (the moves' checks compare which lines write a cell, not where they lie).
        why = fip_why(O, R, p)
        if why:
            v.rejects.append(why)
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


# `xor r, r` or `sub r, r`, any size (line_sem's zero idiom: it reads nothing)
ZERO_IDIOM = re.compile(r"^(xor|sub) (e[a-d]x|[a-d]x|[a-d][lh]|e[sd]i|[sd]i|ebp|bp), \2$")


def zero_idiom(ins, reg):
    return ins.text in (f"xor {reg}, {reg}", f"sub {reg}, {reg}")


def full_write(ins, reg):
    """Does ins write all 32 bits of reg without reading it?"""
    if zero_idiom(ins, reg):
        return True
    if reg not in ins.w or reg in ins.r or ins.call:
        return False
    return dest_reg(ins) == reg or (ins.mnemonic in ("cdq",) and reg == "edx")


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


def _fip_reads(side, k):
    """(unit rs11, F) Does line k of side read fip (the x87 instruction pointer, its segment, the opcode)? fnstenv and
    fnsave (insn_cells), a direct call whose callee may (callee_cell_reads), one through a pointer only without
    CELL_CONVENTION (decision 171: such a callee reads none of the x87 state), a ret with RET_FIP, and a line of
    unknown flow or a table entry (anything)."""
    ins = side.insns[k]
    if ins.addr is None or ins.flow in ("unknown", "data"):
        return True
    if ins.call:
        if ins.targets:
            return not CELL_READS or "fip" in callee_cell_reads(side.read, ins.targets[0])
        return not CELL_CONVENTION
    if ins.flow == "ret" and (ins.mnemonic or "").startswith("ret"):
        return RET_FIP
    t = _exit_target(side, k)
    if t == "?":  # (unit rs12) a jump out through a pointer: its callee's reads (as a call's), then the caller's
        return not CELL_CONVENTION or RET_FIP
    if t is not None:  # (unit rs12) a tail call: its callee's reads, and, where a path of it may keep fip, its caller's
        return not CELL_READS or "fip" in callee_cell_reads(side.read, t) or \
            RET_FIP and any(x[0] != "at" for x in _tail_places(side.read, t))
    return "fip" in insn_cells(ins).r


def _tail_places(read, t):
    """(unit rs12) What fip may hold when the function at t, a tail call's callee, returns: FIP_IN alone where it writes
    none (callee_cell_writes), else its places (callee_fip_places) where FIP_PLACES is on, else not known."""
    if "fip" not in callee_cell_writes(read, t):
        return frozenset((FIP_IN,))
    return callee_fip_places(read, t) if FIP_PLACES else frozenset((FIP_UNKNOWN,))


def _exit_target(side, k):
    """(unit rs12) Where line k leaves the function by a jump: its target, for a jmp or jcc to a function (a tail call:
    the target out of the listing, as check_texts's tail), "?" for a jump through a pointer or an import that is not
    a switch's dispatch (its target not known: it may leave), or None (no jump, or one that stays in the listing)."""
    ins = side.insns[k]
    if ins.flow not in ("jmp", "jcc") or ins.call or ins.addr is None or side.target_idx[k] is not None \
            or k in side.dispatches:
        return None
    return ins.targets[0] if ins.targets else "?"


def _fip_writes(side, k):
    """(unit rs11, F) How line k writes fip: "whole" (a non-control x87 instruction: its own address and opcode; fnsave,
    fninit: cleared; frstor, fldenv: from memory, the same on both sides where the memory is), "keep" (it may: a control
    instruction on a stack row, fnop), "call" (a callee that may: its own code's address, which this check does not
    compare), or None. (Unit rs12) A direct callee none of whose paths to a ret writes it (callee_fip_places: only
    FIP_IN, as __security_check_cookie, whose x87 code lies on its failure path) keeps it: None."""
    ins = side.insns[k]
    if ins.call:
        if ins.targets:
            if "fip" not in callee_cell_writes(side.read, ins.targets[0]):
                return None
            return None if FIP_PLACES and callee_fip_places(side.read, ins.targets[0]) == {FIP_IN} else "call"
        return "call"
    if ins.addr is None or ins.flow in ("unknown", "data"):
        return "call"
    c = insn_cells(ins)
    if "fip" not in c.w:
        return None
    return "keep" if "fip" in c.keep else "whole"


def _fip_reaching(side):
    """(unit rs11, F) {line: the fip writers that may reach it}: ("line", k) a whole or partial writer, ("call", k) a
    callee's or a line's of unknown effect, ("in",) the value at the function's entry, ("any",) at a line the runtime
    enters; over successors(). A line with no known successors (an unknown flow, a jump into a table, a fall onto a
    trap: successors() None) may reach any line: what leaves it reaches every line (a line of unknown flow none with
    RELOCSAFE_NO_UNKNOWN_ANY=1, as Side.unknown_labels takes it)."""
    n = len(side.insns)
    reach = {0: frozenset((("in",),))}
    for k in side.runtime:
        reach[k] = reach.get(k, frozenset()) | {("any",)}
    anywhere = frozenset()
    work = list(reach)
    while work:
        k = work.pop()
        cur = reach.get(k, frozenset()) | anywhere
        w = _fip_writes(side, k)
        out = cur if w is None else frozenset((("call" if w == "call" else "line", k),)) | (cur if w == "keep" else
                                                                                            frozenset())
        succ = successors(side, k)
        if succ is None and side.insns[k].flow not in ("ret", "data") and not out <= anywhere \
                and (UNKNOWN_ANY or side.insns[k].flow != "unknown"):  # (RELOCSAFE_NO_UNKNOWN_ANY=1: as Side takes it)
            anywhere = anywhere | out
            succ = range(n)
        for t in succ or ():
            if t < n and not out <= reach.get(t, frozenset()):
                reach[t] = reach.get(t, frozenset()) | out
                work.append(t)
    return {k: v | anywhere for k, v in reach.items()}


def _fip_value(side, k):
    """(unit rs11, F) What a whole fip writer at line k leaves, up to the function's place: its offset from the
    function's start and its opcode bits (FOP: the low 3 bits of its first opcode byte and its ModR/M byte), or None
    where not decoded."""
    a = side.addrs[k]
    start = next((x for x in side.addrs if x is not None), None)
    cs = next(disassembler().disasm(side.read(a, 16), a), None) if a is not None else None
    if cs is None or start is None:
        return None
    return a - start, (cs.opcode[0] & 7, cs.modrm)


FIP_IN, FIP_UNKNOWN = ("in",), ("?",)  # (unit rs12) callee_fip_places's two non-places
_fip_places = {}


def fn_pair(read, addr):
    """(unit rs12) The function at addr of the image read reads, as reccmp pairs it: (key, size), key the original's
    address of the pair (the same on both sides for two functions reccmp pairs: its matched functions, by name) and
    size its extent in this image, or None where no pairing is known. From the image's funcs, {entry: (key, size)}
    (attach_functions; a test's stand-in read carries its own); an image with none pairs nothing."""
    f = getattr(read, "funcs", None)
    if f is None:
        f = getattr(getattr(read, "__self__", None), "funcs", None)
    return f.get(addr) if f else None


def attach_functions(compare, orig_img, ours_img):
    """(unit rs12) Give the two images (offsetmatch.Image) the funcs fn_pair reads: reccmp's matched functions (its
    database's, paired by name), each image's entry to (the original's address, its size there: ours the recomp size
    our PDB gives, the original's the size reccmp gives it, else its largest, up to the next entity reccmp knows). A
    function of ours that two originals pair with, or one with no size, is left out (no pairing known)."""
    if getattr(orig_img, "funcs", None) is not None and getattr(ours_img, "funcs", None) is not None:
        return
    o, r, seen = {}, {}, set()
    try:
        matches = list(compare._db.get_functions())
    except AttributeError:
        matches = []
    for m in matches:
        a, b = m.orig_addr, m.recomp_addr
        so, sr = m.get("orig_size") or m.get("orig_max_size"), m.get("recomp_size")
        if a is None or b is None or not so or not sr:
            continue
        if b in seen:
            r.pop(b, None)
            continue
        seen.add(b)
        o[a], r[b] = (a, so), (a, sr)
    orig_img.funcs, ours_img.funcs = o, r


def _fip_place(read, fn, root, a, ins):
    """(unit rs12) The place a whole or partial fip writer ins at a, in the walk of the function at root (fn: its
    fn_pair), leaves: ("at", key, its offset from root, its opcode bits as _fip_value's), or FIP_UNKNOWN where the
    function has no pairing, the offset lies outside its extent (code past a tail jump: another function's), or the
    value comes from memory (frstor, fldenv)."""
    if fn is None or not 0 <= a - root < fn[1] or ins.x87 in ("rstor", "ldenv"):
        return FIP_UNKNOWN
    cs = next(disassembler().disasm(read(a, 16), a), None)
    if cs is None:
        return FIP_UNKNOWN
    return "at", fn[0], a - root, (cs.opcode[0] & 7, cs.modrm)


def callee_fip_places(read, addr):
    """(unit rs12, after decision 180) What the x87 instruction pointer, its segment and the opcode (fip) may hold at the
    rets of the function at addr, where its caller reads them after the call: the set of places its paths to a ret end
    with, by a forward walk of its code (image_insn, image_succ) that carries at each instruction the places that may
    reach it: FIP_IN (what fip held at the entry: a path with no writer), ("at", key, offset, opcode bits) (a writer of
    the function walked, _fip_place), FIP_UNKNOWN (a place not known). A whole writer (insn_cells: fip written, not
    kept) replaces the set, a partial one (ffree, fincstp, fnop: kept) adds its place; a direct call puts its callee's
    set there, FIP_IN in it replaced by what reached the call; a call through a pointer or into its own cycle of the
    call graph, a jump to an import, a line of unknown flow or not decodable, a path that leaves the code known: not
    known. A join keeps every place: two sides agree only where each gives one place, the same (fip_why)."""
    key = (read, addr)
    if key in _fip_places:
        return _fip_places[key]
    _fip_places[key] = frozenset((FIP_UNKNOWN,))  # (recursion: a call back into the cycle, below)
    fn, cyc, succ = fn_pair(read, addr), scc(read, addr), image_succ(read, addr)
    states, work, exits, steps = {addr: frozenset((FIP_IN,))}, [addr], set(), 0
    while work:
        a = work.pop()
        steps += 1
        cur = states[a]
        ins = image_insn(read, a)[0]
        # (a jump to an import: not known. Unit rs13, after the audit aud18b: also what image_succ's None for a jump
        # through a pointer that is no table gives below, so rs12's mutant #9, which drops it, is equivalent; kept)
        if ins is None or ins.why_barrier == "not decodable" or steps > 40000 or ins.flow == "unknown" \
                or ins.flow == "jmp" and import_branch(read, ins):
            exits = {FIP_UNKNOWN}
            break
        ins = _walk_insn(ins, read)
        if ins.call:
            if not ins.targets or ins.targets[0] in cyc:
                out = frozenset((FIP_UNKNOWN,))
            else:
                out = frozenset(x for y in callee_fip_places(read, ins.targets[0]) for x in (cur if y == FIP_IN
                                                                                          else (y,)))
        else:
            c = insn_cells(ins)
            out = cur if "fip" not in c.w else frozenset((_fip_place(read, fn, addr, a, ins),)) | (
                cur if "fip" in c.keep else frozenset())
        try:
            nx = succ(a, ins)
        except (KeyError, IndexError, ValueError):
            nx = None
        if ins.flow == "ret" and ins.mnemonic.startswith("ret"):
            exits |= out
        if nx is None:
            if ins.flow != "ret":
                exits = {FIP_UNKNOWN}
                break
            continue
        for t in nx:
            if t not in states or not out <= states[t]:
                states[t] = states.get(t, frozenset()) | out
                work.append(t)
    _fip_places[key] = frozenset(exits)
    return _fip_places[key]


def _call_places(side, k):
    """(unit rs12) The places fip may hold after line k, a writer of kind "call" (_fip_writes): its direct callee's
    (callee_fip_places) where FIP_PLACES is on, else (a call through a pointer, a line of unknown effect) not known."""
    ins = side.insns[k]
    if FIP_PLACES and ins.call and ins.targets and ins.addr is not None:
        return callee_fip_places(side.read, ins.targets[0])
    return frozenset((FIP_UNKNOWN,))


def _fip_with_caller(side, places, reach, k, O, p):
    """(unit rs12, FIP_PATHS) places, a callee's set at the call at line k of side, with FIP_IN (a path on which the
    callee writes no fip) replaced by what reaches the call in the caller (reach, _fip_reaching's): a line of its own,
    as the original's line (ours through the pairing p, where its offset and opcode bits are the original line's), or
    the function's entry value; anything else (a callee before it, the runtime's entry) not known."""
    ours = side is not O
    out = set()
    for y in places:
        if y != FIP_IN:
            out.add(y)
            continue
        for z in reach.get(k, frozenset()):
            if z[0] == "line" and (not ours or _fip_value(side, z[1]) == _fip_value(O, p[z[1]])):
                out.add(("line", p[z[1]] if ours else z[1]))
            elif z[0] == "in":
                out.add(("entry",))
            else:
                out.add(FIP_UNKNOWN)
    return frozenset(out)


def fip_why(O, R, p):
    """(unit rs11, after the audit aud17b's F: AUD17B_fip_order) Why the x87 instruction pointer, its segment and the
    opcode (fip: FIP, FCS, FOP, which fnstenv and fnsave store) may differ between the two sides where it is read, or
    None. fip holds the address and opcode of the last non-control x87 instruction (the SDM, vol. 1, 8.1.8 and 8.1.9),
    so a line moved past the writer, or a line of another length before it, gives its reader another value though the
    same line wrote it last (orig's fstp 6 bytes in, ours 16: the reorder checks compare writers, not places). At every
    line that may read fip (_fip_reads) the writers that reach it (_fip_reaching) must be the same on both sides under
    the pairing p (ours line j is orig line p[j]), each a line at the same offset from its function's start with the
    same opcode bits, or the entry value; a callee's write (its own code's address, which this does not compare) or a
    line the runtime enters refuses. FCS is the code segment on both sides; where a processor keeps FOP as it was (the
    SDM's FOP compatibility), the rule is stricter than needed."""
    if not FIP_CHECK:
        return None
    ro, rr = _fip_reaching(O), _fip_reaching(R)
    paired = set(p.values())
    for i in range(len(O.insns)):
        if i not in paired and _fip_reads(O, i):
            return f"x87: orig {O.addrs[i]:#x} `{O.text[i]}` may read the instruction pointer and pairs with no line"
    if RET_FIP:
        # (unit rs12, decision 180) a jump that leaves the function: what its caller reads after the callee's ret is
        # what the callee leaves (a tail call's: one place, the same on both sides, or none written, the value at the
        # jump, which the reads below compare); a jump out through a pointer: not known
        for i in range(len(O.insns)):
            if i not in paired and _exit_target(O, i) is not None:
                return f"x87: orig {O.addrs[i]:#x} `{O.text[i]}` leaves the function and pairs with no line"
        for j in p:
            tr, to = _exit_target(R, j), _exit_target(O, p[j])
            if tr is None and to is None:
                continue
            where = f"ours {R.addrs[j]:#x} `{R.text[j]}`"
            if "?" in (tr, to) or None in (tr, to):
                return f"x87: {where} leaves the function to code not known, which leaves the instruction pointer " \
                       f"its caller may read"
            so, sr = _tail_places(O.read, to), _tail_places(R.read, tr)
            if so == sr == {FIP_IN}:
                continue
            if so != sr or len(so) != 1 or next(iter(so))[0] != "at":
                return f"x87: the instruction pointer the caller of {where} (a tail call) may read comes from its " \
                       f"callee's x87 code: " + ("a place not known or not paired" if FIP_UNKNOWN in so | sr else
                                                 "a path with no x87 writer" if FIP_IN in so | sr else
                                                 "more than one place" if len(so) > 1 or len(sr) > 1 else
                                                 "another place on each side")
    for j in range(len(R.insns)):
        if j not in p and _fip_reads(R, j):
            return f"x87: ours {R.addrs[j]:#x} `{R.text[j]}` may read the instruction pointer and pairs with no line"
        if not _fip_reads(R, j):
            continue
        a, b = rr.get(j, frozenset()), ro.get(p[j], frozenset())
        mapped = frozenset((x[0], p.get(x[1])) if len(x) == 2 else x for x in a)
        bad = next((x for x in a if x[0] == "any"), None) or next((x for x in b if x[0] == "any"), None)
        where = f"ours {R.addrs[j]:#x} `{R.text[j]}`" if R.addrs[j] is not None else f"ours line {j}"
        if bad:
            return f"x87: the instruction pointer {where} may read comes from the runtime's entry"
        if mapped != b:
            return f"x87: the instruction pointer {where} may read comes from other lines on the two sides"
        for x in a:
            if x[0] == "line" and _fip_value(R, x[1]) != _fip_value(O, p[x[1]]):
                return f"x87: the instruction pointer {where} may read is ours {R.addrs[x[1]]:#x} `{R.text[x[1]]}`" \
                       f" and orig {O.addrs[p[x[1]]]:#x}: another offset or opcode on each side"
            if x[0] == "call":
                # (unit rs12) a callee's writer: one place on each side, the same offset with the same opcode bits
                # in functions reccmp pairs (callee_fip_places); anything else (a join of places, a path with no
                # writer, a place not known or not paired) refuses. With FIP_PATHS (on since decision 184: a paired
                # callee's fip a callee result), the two sets equal, a path with no writer leaving what reached the
                # call, compared as the caller's own writers (the equality of its own places stricter than needed)
                so, sr = _call_places(O, p[x[1]]), _call_places(R, x[1])
                if FIP_PATHS:
                    so, sr = _fip_with_caller(O, so, ro, p[x[1]], O, p), _fip_with_caller(R, sr, rr, x[1], O, p)
                    ok = so == sr and all(y[0] in ("at", "line", "entry") for y in so)
                else:
                    ok = so == sr and len(so) == 1 and next(iter(so))[0] == "at"
                if not ok:
                    at = f" at ours {R.addrs[x[1]]:#x}" if R.addrs[x[1]] is not None else ""
                    what = ("a place not known or not paired" if FIP_UNKNOWN in so | sr else
                            "a path with no x87 writer" if FIP_IN in so | sr else
                            "more than one place" if (len(so) > 1 or len(sr) > 1) and not FIP_PATHS else
                            "another place on each side")
                    return f"x87: the instruction pointer {where} may read comes from a callee's x87 code{at}: {what}"
    return None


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
    flow after the block: is every status flag defined before a read (insn_status, flag by flag)?"""
    m = FL_ALL
    for k in seq[start + 1:]:
        ins = side.insns[k]
        r, d = insn_status(side.read, ins)
        if r & m:
            return False
        m &= ~d
        if not m or ins.flow == "ret":
            return True  # (a ret's read above: FLAGS_AT_RET's)
    return flags_dead_from(side, [hi] if side.insns[hi].flow in ("jmp", "jcc") else [hi + 1], m)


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


_callee_flags = {}


def callee_flags(read, addr):
    """(reads, keeps): the status flags (FL_* masks) the function at addr may read as its caller left them before
    defining them, and may leave at a ret as its caller gave them, from its code (round 10, unit rs1): a forward walk
    from its entry over the instructions decoded from the image (following jumps, a tail jump's target too), each
    instruction's reads and definitions by _insn_status (tools/dfequiv.py's ins_flags, the SDM's table: an instruction
    in none of its tables reads every flag; a trap reads every flag, unit rs2), a call inside it by its callee's, a
    call through a pointer reading and keeping
    every flag, as is a call into the function's own cycle of the call graph (scc), so that the answers do not
    depend on which function is asked first; an unknown jump or code not decoded: every flag. AF never: the
    stated assumptions (tools/dfequiv.py, the maintainer's decisions of 2026-12-29) that no callee reads an AF it is
    given and no caller reads an AF a callee leaves."""
    key = (read, addr)
    if key in _callee_flags:
        return _callee_flags[key]
    _callee_flags[key] = (FL_CALL, FL_CALL)  # (recursion: never met, a call into the walk's own cycle is not followed)
    try:
        out = _callee_flags_walk(read, addr, scc(read, addr))
    except RecursionError:
        out = None
    _callee_flags[key] = (FL_CALL, FL_CALL) if out is None else (out[0] & FL_CALL, out[1] & FL_CALL)
    return _callee_flags[key]


def _callee_flags_walk(read, addr, cycle):
    """callee_flags' walk: (reads, keeps), or None where every flag is the answer; a call to a function in cycle
    (addr's own, scc) reads and keeps every flag."""
    state, work, reads, keeps, steps = {addr: FL_ALL}, [addr], 0, 0, 0
    while work:
        a = work.pop()
        steps += 1
        if steps > 20000:
            return None
        ins, size = image_insn(read, a)
        if ins is None:
            return None
        s, nxt = state[a], a + size
        if ins.call:
            t = ins.targets[0] if ins.targets else None
            r, k = callee_flags(read, t) if t is not None and t not in cycle else (FL_ALL, FL_ALL)
            reads, out, succ = reads | (r & s), s & k, [nxt]
        elif ins.flow == "ret" and (ins.mnemonic or "").startswith("ret"):
            keeps |= s
            continue
        elif ins.flow in ("unknown", "data") or (ins.flow in ("jmp", "jcc") and not ins.targets):
            return None
        else:
            r, d = insn_fact(read, a, ins, _insn_status)  # (unit rs2: the one table; a trap reads every flag)
            reads, out = reads | (r & s), s & ~d
            if ins.flow == "ret":
                continue  # (int3, hlt, ud2: no successor)
            succ = [ins.targets[0]] if ins.flow == "jmp" else [ins.targets[0], nxt] if ins.flow == "jcc" else [nxt]
        for t in succ:
            if (state.get(t, 0) | out) != state.get(t) or t not in state:
                state[t] = state.get(t, 0) | out
                work.append(t)
    return reads, keeps


def call_flags(read, ins):
    """(reads, keeps) of a call: callee_flags of a direct call's callee, every flag but AF through a pointer; with
    FLAGS_CALL off, none (a call writes them whole, no callee reads them: the assumption before round 10)."""
    if not FLAGS_CALL:
        return 0, 0
    return callee_flags(read, ins.targets[0]) if ins.targets else (FL_CALL, FL_CALL)


def _insn_status(cs, ins):
    """(reads, defines) of the instruction ins (capstone's cs; neither a call nor a ret): the status flags it may read
    and the ones it certainly defines, FL_* masks, by tools/dfequiv.py's ins_flags (the SDM's tables: a flag it leaves
    undefined is not defined; an instruction in none of them reads every flag and defines none), a barrier's too (its
    other effects are not modelled, its flags are: `lock adc` reads CF), and a trap reads every flag (its handler
    sees them: into, int3, hlt, ud2). With FLAGS_STRICT off, test, and, or and xor define AF as well, as before
    (status_written's "a flag the manuals leave undefined counts as written: compiled code never reads one", an
    assumption the maintainer never accepted: aud8b's FA, A8B_flags_af_test_lahf)."""
    from dfequiv import ins_flags
    m = ins.mnemonic or ""
    if m == "into" or (ins.flow == "ret" and not m.startswith("ret")):
        return FL_ALL, 0
    r, d = ins_flags(cs)
    if m in ("test", "and", "or", "xor") and not FLAGS_STRICT:
        d |= FL_AF
    return r, d


def undefined_flags(mnemonic):
    """The status flags (FL_*) the commutative operation mnemonic (COMMUTATIVE; two operands) leaves undefined,
    tools/dfequiv.py's FL_UNDEF (the SDM's): AF after and, or, xor and test, SF, ZF, AF and PF after imul, none after
    add and adc; "zero": AF after the zero idiom `xor r, r` (unit rs3). With FLAGS_STRICT off: none (as before)."""
    from dfequiv import FL_UNDEF
    return FL_UNDEF.get(mnemonic, 0) if FLAGS_STRICT else 0


def insn_status(read, ins):
    """(reads, defines): the status flags (FL_* masks) ins may read and certainly defines, the one definition every
    flags check uses (unit rs2, after the audit aud8b's FB: flags_dead_after_jcc counted no barrier as a read,
    flags_dead_after every barrier, flags_read_after_call none, each by its own table): a call's are its callee's
    (call_flags: it reads what its callee may read as given, and defines what it does not keep), a ret's what it
    hands its caller (FL_RET with FLAGS_AT_RET, else none), an unknown flow's and a table entry's every flag, any
    other instruction's by _insn_status."""
    if ins.flow in ("unknown", "data") or ins.addr is None:
        return FL_ALL, 0
    if ins.call:
        r, k = call_flags(read, ins)
        return r, FL_ALL & ~k
    if ins.flow == "ret" and (ins.mnemonic or "").startswith("ret"):
        return (FL_RET if FLAGS_AT_RET else 0), 0
    return insn_fact(read, ins.addr, ins, _insn_status)


def flags_dead_from(side, starts, mask):
    """On every path from each line of starts (before it runs), is every status flag of mask (FL_*) defined before a
    line reads it (insn_status)? Flag by flag (unit rs2: before, EFLAGS as one resource, which only a whole write
    killed); a path ends where none is left or at a ret or trap (its read checked); not known (False) at a jump out of
    the listing, an unknown flow and the listing's end."""
    seen, work, n = {}, [(k, mask) for k in starts], len(side.insns)
    while work:
        k, m = work.pop()
        if k >= n:
            return False
        m &= ~seen.get(k, 0)
        if not m:
            continue
        seen[k] = seen.get(k, 0) | m
        ins = side.insns[k]
        r, d = insn_status(side.read, ins)
        if r & m:
            return False
        m &= ~d
        if not m or ins.flow == "ret":
            continue
        if ins.flow in ("data", "unknown"):
            return False
        nx = successors(side, k)  # ((unit rs15, X) the one answer to "what may run next")
        if nx is None:
            return False
        work.extend((t, m) for t in nx)
    return True


def flags_read_after_call(side):
    """(call line, reading line) for the first line that may read a status flag a call left, on
    some path from the call with no line between that certainly defines that flag (insn_status, the
    one definition: unit rs2), or None: what lets the check take a call as defining the flags it does
    not keep (flags_dead_seq, flags_dead_after, flags_dead_after_jcc) is enforced here, on both sides (the
    fourth audit's E). A path ends where every flag is defined, at another call (checked in turn), a ret,
    a jump out of the listing (a tail call: no function reads the flags at its entry); an unknown flow
    and a table entry count as reads (insn_status). (Unit rs11, after the audit aud17b's A) and so does
    every way out of the listing's code but a jump's (successors() None: a fall, a call's return or a
    jcc's fall past the end, onto the trap listing_why requires there, which reads every flag as a listed
    one does, or into code not listed): before, a fall or a call at the listing's end ended the path, and
    a jcc out of the listing dropped its own fall."""
    n = len(side.insns)
    for k, ins in enumerate(side.insns):
        if not ins.call:
            continue
        first = successors(side, k)
        if first is None:
            return k, k  # (its return leaves the listing's code)
        stale, work = {}, [(t, FL_ALL) for t in first]
        while work:
            t, left = work.pop()
            if t >= n:
                continue
            left &= ~stale.get(t, 0)
            if not left:
                continue
            stale[t] = stale.get(t, 0) | left
            x = side.insns[t]
            if x.call or (x.flow == "ret" and (x.mnemonic or "").startswith("ret")):
                continue
            r, d = insn_status(side.read, x)
            if r & left:
                return k, t
            left &= ~d
            if not left or x.flow == "ret":
                continue
            nx = successors(side, t)
            if nx is None:
                if x.flow in ("jmp", "jcc") and x.targets and side.target_idx[t] is None:
                    # a tail jump (a jcc out of the listing has read its flags above); a jcc's fall goes on
                    if x.flow == "jmp":
                        continue
                    if side.fall_idx[t] is None:
                        return k, t
                    nx = [side.fall_idx[t]]
                else:
                    return k, t
            work += [(u, left) for u in nx]
    return None


def flags_dead_after_jcc(side, k):
    """Are the flags dead after the jump at line k, on its fall-through and at its target (a verified compare swap's
    other flags): every one defined before a read (flags_dead_from; unit rs2: the one definition, so a barrier that
    reads them counts, A8B_flags_lock_adc, A8B_flags_into)?"""
    t = side.target_idx[k]
    return t is not None and flags_dead_from(side, [k + 1, t], FL_ALL)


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
            # (unit rs2, FA) the same result and defined flags, but the flags op leaves undefined come from operands
            # in exchanged roles: dead after it on both sides
            u = undefined_flags(cm)
            if u and not all(side.flags_dead_after(k, u) for side, k in ((O, p[j + 1]), (R, j + 1))):
                return None
            return {j, j + 1}
        return None
    return None


def verify_fld_pattern(O, R, p, j):
    """fld a; fmul b  /  fld b; fmul a (or fadd), a and b memory operands, the condition codes dead after."""
    if j + 1 >= len(R.text):
        return None
    o1, o2, r1, r2 = O.text[p[j]], O.text[p[j + 1]], R.text[j], R.text[j + 1]
    m1, _, a = o1.partition(" ")
    m2, _, b = o2.partition(" ")
    n1, _, ra = r1.partition(" ")
    n2, _, rb = r2.partition(" ")
    if m1 == n1 == "fld" and m2 == n2 and m2 in ("fmul", "fadd") and a == rb and b == ra and a != b \
            and "[" in a and "[" in b and "st(" not in a + b:
        # (unit rs3, after the audit aud9b) the same value, but fld and fmul (fadd) leave C0, C2 and C3 undefined,
        # from operands in exchanged roles: the condition codes dead after the pair on both sides (a compare
        # rewrites them before any fnstsw, fnstenv or fnsave reads them, a ret, a trap or a direct callee that reads
        # them, FSW_READS, or a call through a pointer, whose result they are, FSW_KILLS: unit rs14, SW; before, a
        # call or ret ended them, the written assumption that is gone). Before, only that assumption covered it.
        if not all(side.dead_after(k, lambda ins, side=side: FSW_READS(ins, side), FSW_KILLS)
                   for side, k in ((O, p[j + 1]), (R, j + 1))):
            return None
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


def call_operand_regs(ins):
    """The registers a call's operand names (`call dword ptr [eax + 0x1c]`, `call esi`), by family, from the table's
    operands (decode()'s xops; unit rs4: before, the text's register names)."""
    return operand_regs(ins)


_iat = {}


def import_slots(read):
    """(unit rs5, decision 164) The import address table of the image read reads, [lo, hi): its PE header's IAT
    directory (offsetmatch.Image's pe, read being its bound read), or a test image's .iat (read's, or its image's);
    None where neither."""
    if read in _iat:
        return _iat[read]
    r = getattr(read, "iat", None)
    if r is None:
        r = getattr(getattr(read, "__self__", None), "iat", None)  # (unit rs11: a test's image stand-in's)
    pe = getattr(getattr(read, "__self__", None), "pe", None)
    if r is None and pe is not None:
        try:
            dd = pe.OPTIONAL_HEADER.DATA_DIRECTORY[12]  # IMAGE_DIRECTORY_ENTRY_IAT
            lo = pe.OPTIONAL_HEADER.ImageBase + dd.VirtualAddress
            r = (lo, lo + dd.Size) if dd.Size else None
        except (AttributeError, IndexError):
            r = None
    _iat[read] = r
    return r


def import_branch(read, ins):
    """(unit rs5, decision 164) Is ins a call or a jump through a slot of the image's import table (`call dword ptr
    [0x5c70a8]`, a thunk's or a tail call's `jmp dword ptr [...]`): a Win32 import, which by the assumption reads no
    register as an argument? Only an absolute operand in the table (IMPORT_NO_REGS on); not `call esi` with esi loaded
    from it, nor any other call through a pointer."""
    if not IMPORT_NO_REGS or ins.targets or not (ins.call or ins.flow == "jmp"):
        return False
    iat = import_slots(read)
    if iat is None or len(ins.xops) != 1 or ins.xops[0][0] != "mem" or ins.xops[0][1] != (None, None):
        return False
    acc = next((x for x in ins.mem if x.kind == "static"), None)
    return acc is not None and iat[0] <= acc.lo and acc.hi <= iat[1]


def operand_regs(ins):
    """(unit rs4) The general-register families ins's explicit operands name: a register operand's, a memory
    operand's base and index (decode()'s xops)."""
    out = set()
    for kind, what, _ in ins.xops:
        if kind == "reg" and what in REG_PART:
            out.add(REG_PART[what][0])
        elif kind == "mem":
            out |= {r for r in what if r}
    return out


def dest_reg(ins):
    """(unit rs4) The name of ins's first explicit operand when it is a register (any register, al and sp too), else
    "": the table's operands (decode()'s xops; before, the text up to its first comma)."""
    return ins.xops[0][1] if ins.xops and ins.xops[0][0] == "reg" else ""


def callee_live_in(read, addr, depth=0, ret_use=frozenset(), exposed=False):
    """The registers the function at addr may read before writing them (its register arguments,
    and the callee-saved ones it pushes): a backward liveness over its code, decoded from the
    image, by register part (al, ah and the upper half apart). A call inside it reads what its
    callee may (three levels deep, else every register) and writes what it must
    (callee_must_write); an indirect call reads ecx, edx and the registers its operand names
    (round 3's rule 3) and writes none; a ret reads ret_use (nothing, for a callee: what its
    caller reads after it is the caller's own liveness; the caller's live-out, for CallGraph); a trap
    every register (is_trap: its handler is handed the whole context; unit rs14, after the audit aud19b: before,
    none, AUD19B_callee_trap_reg_rename); a save push (frame_walk) reads nothing, and a restore pop's register counts as read when it is live
    after the pop; an unknown jump or anything not decodable: every register."""
    key = (read, addr, ret_use, exposed) + ((min(depth, 3),) if ORDER_FREE else ())  # (round 10: by depth)
    if key in _callee_live:
        return _callee_live[key]
    allr = GPRSET - {"esp"}
    _callee_live[key] = allr  # recursion
    every = {(f, q) for f in allr for q in (0, 1, 2)}

    def whole(fams):
        return {(f, q) for f in fams for q in (0, 1, 2)}
    # ret_use: what a ret reads (nothing for a callee: its outputs are the caller's business;
    # the caller's live-out after a call site, CallGraph)
    fi = finfo(read, addr, depth) if not ret_use else FrameInfo()
    saves = fi.saves
    # (unit rs6, F3) exposed: the function checked may leave a mark at its ret (check_texts), so its callees' dead
    # frames may be read after it: a save of eax, ecx or edx is a read of it, here and in every callee below
    if exposed:
        saves = frozenset(a for a in saves if dest_reg(image_insn(read, a)[0]) in CALLEE_SAVED)
    graph, work, result = {}, [addr], None
    while work and result is None:
        a = work.pop()
        if a in graph:
            continue
        if len(graph) > 3000:
            result = allr
            break
        ins, size = image_insn(read, a)  # (round 10: decoded once, as the walk runs at each depth)
        if ins is None:
            result = allr
            break
        nxt = a + size
        if ins.call:
            if ins.targets:
                use = callee_live_in(read, ins.targets[0], depth + 1, exposed=exposed) if depth < 3 else allr
                kill = callee_must_write(read, ins.targets[0]) if depth < 3 else set()
            else:
                # the standard convention (call_effects): ecx, edx and the operand's registers
                use, kill = {"ecx", "edx"} | call_operand_regs(ins), set()
            graph[a] = (whole(set(use) - {"esp"}), whole(set(kill) - set(use) - {"esp"}), [nxt])
            work.append(nxt)
            continue
        if ins.flow == "ret":
            # (unit rs14, after the audit aud19b: a trap reads the whole context, is_trap's one source) a trap's
            # handler is handed every register: all of them live there; a ret reads ret_use
            graph[a] = (whole(allr) if is_trap(ins) else whole(ret_use), set(), [])
            continue
        if ins.flow == "unknown" or (ins.flow in ("jmp", "jcc") and not ins.targets):
            result = allr
            break
        use, kill = set(ins.pr), set(ins.pw)  # (unit rs3: the instruction table's parts)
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
                ri = image_insn(read, a)[0]
                fam = "ebp" if ri.mnemonic == "leave" else dest_reg(ri)
                out = set().union(*[live.get(t, every) for t in graph[a][2]]) if graph[a][2] else set()
                if any(f == fam for f, _ in out):
                    result.add(fam)
        result = frozenset(result)
    if not ret_use and reads_marks(read, addr):
        result = frozenset(result) | MARK_READ_REGS  # (unit rs6, F3: it may read a dead frame's saves)
    _callee_live[key] = frozenset(result)
    return _callee_live[key]


# (unit rs6, F3) the registers a read through a callee's mark may read the values of: what the dead frames' save
# pushes hold (a callee-saved register's save slot stays under the saved-slot exemption)
MARK_READ_REGS = frozenset(("eax", "ecx", "edx"))
_reads_mark_memo = {}


def reads_marks(read, addr):
    """(unit rs6, after the audit aud13b's F3) May the function at addr read through a mark a callee left (an address of
    its dead frame)? Its walk failed on a use of one (FrameInfo.dead_read), or failed while one of its calls may leave
    one (a direct callee's dead_left, dead_wild, a failed one's failed_dead_regs or argument cells, an indirect call
    with DEAD_UNREAD, a call into its own cycle, code not known). Then it may read what the dead frames below it hold,
    which their save pushes put there (MSVC's `push ecx` for a local), the values of its own registers at its call,
    while callee_live_in took a save push for no read (AUD13B_dead_content_renamed: K `push ecx; lea eax, [esp]; pop
    ecx; ret`, G loads through K's mark, F renamed ecx to edx before calling G): callee_live_in and mark_live_in give
    it eax, ecx and edx (MARK_READ_REGS). A callee-saved register's save stays no read: the saved-slot exemption (no
    pointer reaches its slot; C's object model, the Assumptions). A function whose walk succeeds reads through no mark
    (its walk would fail); one that only passes a mark up to its caller is its caller's question, and where the
    function checked leaves one at its ret, check_texts takes every save below it (and its own) for a read
    (callee_live_in's exposed). With MARK_READ_LIVE off: no, as before."""
    if not (DEAD_LEFT and MARK_READ_LIVE):
        return False
    key = (read, addr)
    if key in _reads_mark_memo:
        return _reads_mark_memo[key]
    _reads_mark_memo[key] = True  # (recursion: never met, finfo cuts at the cycle)
    fi = finfo(read, addr)
    res = bool(fi.dead_read)
    if not fi.ok and not res:
        cyc, succ = scc(read, addr), image_succ(read, addr)
        seen, work = {addr}, [addr]
        while work and not res:
            a = work.pop()
            ins = image_insn(read, a)[0]
            if ins is None:
                res = True
                break
            if ins.call:
                if not ins.targets:
                    res = DEAD_UNREAD  # (an indirect callee, an import too: DEAD_UNREAD's)
                elif ins.targets[0] in cyc:
                    res = True
                else:
                    ci = finfo(read, ins.targets[0])
                    res = bool(ci.dead_left or ci.dead_wild) if ci.ok else \
                        DEAD_FAILED and (bool(failed_dead_regs(read, ins.targets[0]))
                                         or failed_arg_cells(read, ins.targets[0]))
            try:
                nx = succ(a, ins)
            except (KeyError, IndexError, ValueError):
                nx = None
            if nx is None:
                if not (ins.flow == "ret" or ins.flow == "jmp" and import_branch(read, ins)):
                    res = True  # (code not known: it may)
                continue
            for t in nx:
                if t not in seen:
                    seen.add(t)
                    work.append(t)
    _reads_mark_memo[key] = res
    return res


_callee_writes = {}


def callee_must_write(read, addr, depth=0):
    """The registers the function at addr writes whole on every path to a ret, after its last
    pop of them (so their values after the call depend only on what it reads): a forward
    analysis over its code; a call inside it adds what its callee must write. A pop, leave
    (ebp), popal or xchg adds nothing and takes its registers out (round 5, the fourth audit's
    A): a pop may restore a saved register, whose push callee_live_in counts as reading nothing,
    so its value after the call is its entry value, not a function of what the callee reads.
    Empty when its code is not fully known."""
    key = (read, addr) + ((min(depth, 3),) if ORDER_FREE else ())  # (round 10: by depth, as it cuts at 3)
    if key in _callee_writes:
        return _callee_writes[key]
    _callee_writes[key] = frozenset()
    state, work, at_ret = {addr: None}, [addr], []
    full = GPRSET - {"esp"}
    state[addr] = frozenset()
    steps = 0
    while work:
        a = work.pop()
        steps += 1
        if steps > 20000:
            return _callee_writes[key]
        ins, size = image_insn(read, a)  # (round 10: decoded once, as the walk runs at each depth)
        if ins is None:
            return _callee_writes[key]
        cur = state[a]
        nxt = a + size
        if ins.call:
            add = callee_must_write(read, ins.targets[0], depth + 1) if ins.targets and depth < 3 else frozenset()
            out, succ = cur | add, [nxt]
        elif ins.flow == "ret":
            at_ret.append(cur)  # (a trap too, as before: fewer registers written, the safe side)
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


_callee_over = {}


def callee_overwrites(read, addr):
    """(unit rs5, DEAD_KEPT's precise form) The registers the function at addr overwrites on every path to every ret
    with a value that is not its entry value of the register, unless it reads that register (callee_live_in): its
    own frame walk's facts, where the walk succeeds (finfo ok), and callee_must_write where it does not. A forward
    analysis over its code, as callee_must_write's, but a pop takes its register out only where the walk shows it a
    restore (FrameInfo.restores: from a save of that register, always), and puts it in otherwise: any other pop's
    value is a slot a push of another value wrote, or one a push of the register's entry value that is no save
    (callee_live_in counts such a push as a read of it), or one of its arguments, never the entry value of the
    register unread. callee_must_write takes any pop out (it may restore a saved register), so a cleanup `pop ecx`
    after a call left ecx unknown: a caller's mark in ecx stayed after the call (DEAD_KEPT) and failed its walk at the
    next callee reading ecx. leave as a pop of ebp; popal and xchg take their registers out, as before; a call
    inside adds its callee's callee_must_write; an indirect call adds nothing."""
    key = (read, addr)
    if key in _callee_over:
        return _callee_over[key]
    _callee_over[key] = frozenset()
    fi = finfo(read, addr)
    if not fi.ok or not PRECISE_KEPT:
        res = callee_must_write(read, addr)
        _callee_over[key] = res
        return res
    full = GPRSET - {"esp"}
    state, work, at_ret, steps = {addr: frozenset()}, [addr], [], 0
    while work:
        a = work.pop()
        steps += 1
        if steps > 20000:
            return _callee_over[key]
        ins, size = image_insn(read, a)
        if ins is None:
            return _callee_over[key]
        cur, nxt = state[a], a + size
        if ins.call:
            out, succ = cur | (callee_must_write(read, ins.targets[0], 1) if ins.targets else frozenset()), [nxt]
        elif ins.flow == "ret":
            if not is_trap(ins):  # (unit rs14: is_trap's one source; a trap's path reaches no ret)
                at_ret.append(cur)
            continue
        elif ins.flow == "unknown" or (ins.flow in ("jmp", "jcc") and not ins.targets):
            return _callee_over[key]
        else:
            m = ins.mnemonic
            if m in ("pop", "leave"):
                r = "ebp" if m == "leave" else dest_reg(ins)
                if r not in full or a in fi.restores:
                    out = cur - (ins.w & full) - ({"ebp"} if m == "leave" else set())
                else:
                    out = cur | {r}
            elif m in ("popal", "popad", "xchg"):
                out = cur - (full if m in ("popal", "popad") else ins.w)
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
    res = frozenset.intersection(*at_ret) if at_ret else frozenset()
    _callee_over[key] = res
    return res


_mark_live = {}


def _whole(fams):
    return frozenset((f, q) for f in fams if f != "esp" for q in (0, 1, 2))


def mark_live_in(read, addr):
    """(unit rs5, rule C: DEAD_UNREAD's caller side) The registers the function at addr may read before writing them,
    for DEAD_LEFT's check of a mark at a call (_frame_insn's refused use, mark_used_after): callee_live_in's backward
    liveness, by register part, with neither of its two cuts, each of which read every register: a nested callee at
    any depth reads its own mark_live_in (callee_live_in: every register past three levels), and the function's cycle
    of the call graph (scc) is solved whole, the least fixpoint over its members, each from none, a call into the
    cycle reading the member's current answer and writing what its callee overwrites (callee_live_in: every register
    at a call back into a function it is computing). Sound: a register read on a path is read after finitely many
    calls, so in finitely many rounds. A property of the image, not of the order asked (each cycle is solved at
    once, below the cycles it calls). With decision 164's assumption (IMPORT_NO_REGS), a call through the import
    table reads no register and a jump through it (a thunk, a tail call) ends the path, as a ret (import_branch);
    any other call through a pointer reads ecx, edx and its operand's registers, as before; a trap reads every
    register (is_trap; unit rs14, after the audit aud19b: before, none). A nested direct call
    writes what its callee overwrites (callee_overwrites). A save push reads nothing and a restore's register counts
    as read when it is live after the restore (the function's own finfo, as callee_live_in). Off
    (RELOCSAFE_NO_PRECISE_LIVE=1): callee_live_in."""
    if not PRECISE_LIVE:
        return callee_live_in(read, addr)
    key = (read, addr)
    if key in _mark_live:
        return _mark_live[key]
    allr = frozenset(GPRSET - {"esp"})
    comp = scc(read, addr) or frozenset((addr,))
    for m in comp:
        _mark_live[(read, m)] = allr  # (never met: a callee outside the cycle cannot reach it)
    graphs = {m: _live_graph(read, m, comp) for m in comp}
    cur = {m: frozenset() for m in comp}
    while True:
        new = {m: _live_solve(graphs[m], m, cur) for m in comp}
        if new == cur:
            break
        cur = new
    for m in comp:
        _mark_live[(read, m)] = cur[m]
    return cur[addr]


def _live_graph(read, addr, comp):
    """(unit rs5, mark_live_in) The function at addr's code as (use, kill, successors, the callee in comp or None) by
    address, and its restores; None where it is not fully known (an unknown flow, a jump not followed, a line not
    decoded, more than 3000 lines: every register, as callee_live_in)."""
    fi = finfo(read, addr)
    graph, work = {}, [addr]
    while work:
        a = work.pop()
        if a in graph:
            continue
        if len(graph) > 3000:
            return None
        ins, size = image_insn(read, a)
        if ins is None:
            return None
        nxt = a + size
        if ins.call:
            if ins.targets and ins.targets[0] in comp:
                graph[a] = (frozenset(), _whole(set(callee_overwrites(read, ins.targets[0]))), [nxt], ins.targets[0])
            elif ins.targets:
                use = set(mark_live_in(read, ins.targets[0]))
                graph[a] = (_whole(use), _whole(set(callee_overwrites(read, ins.targets[0])) - use), [nxt], None)
            else:
                use = call_operand_regs(ins) | (set() if import_branch(read, ins) else {"ecx", "edx"})
                graph[a] = (_whole(use), frozenset(), [nxt], None)
            work.append(nxt)
            continue
        if ins.flow == "ret" or import_branch(read, ins):
            # (unit rs14, after the audit aud19b: a trap reads the whole context, is_trap's one source) a trap's
            # handler is handed every register: all of them live there
            graph[a] = (_whole(GPRSET) if is_trap(ins) else frozenset(), frozenset(), [], None)
            continue
        if ins.flow == "unknown" or (ins.flow in ("jmp", "jcc") and not ins.targets):
            return None
        use, kill = set(ins.pr), set(ins.pw)
        if a in fi.saves:
            use = set()  # a save: its value only returns to the register (frame_walk)
        succ = [ins.targets[0]] if ins.flow == "jmp" else [ins.targets[0], nxt] if ins.flow == "jcc" else [nxt]
        graph[a] = (frozenset(u for u in use if u[0] != "esp"), frozenset(kill - use), succ, None)
        work += succ
    restores = {}
    for a in fi.restores:
        if a in graph:
            ri = image_insn(read, a)[0]
            restores[a] = "ebp" if ri.mnemonic == "leave" else dest_reg(ri)
    return graph, restores, (read, addr)


def _live_solve(g, addr, cur):
    """(unit rs5, mark_live_in) The live-in of one function's graph (_live_graph), its cycle's calls reading cur."""
    allr = frozenset(GPRSET - {"esp"})
    if g is None:
        return allr
    graph, restores, fn = g
    every = _whole(allr)
    live = {a: set() for a in graph}
    changed = True
    while changed:
        changed = False
        for a, (use, kill, succ, t) in graph.items():
            out = set().union(*[live.get(x, every) for x in succ]) if succ else set()
            new = (use | _whole(cur[t]) if t is not None else use) | (out - kill)
            if new != live[a]:
                live[a] = new
                changed = True
    result = {f for f, _ in live[addr]}
    for a, fam in restores.items():  # a restored register read after its restore reads its entry value
        out = set().union(*[live.get(x, every) for x in graph[a][2]]) if graph[a][2] else set()
        if any(f == fam for f, _ in out):
            result.add(fam)
    if reads_marks(*fn):
        result |= MARK_READ_REGS  # (unit rs6, F3: as callee_live_in)
    return frozenset(result)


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
      restores   pop nodes that restore a saved register (from a save of that register, always)
      dead_left  (unit rs3, DEAD_LEFT) where it may leave an address of its own frame, dead after the ret, at a ret:
                 registers by name, its argument cells as ("arg", offset from its entry esp)
      dead_wild  (DEAD_LEFT; unit rs4) at an exit where esp was loaded from a value (its esp after the ret not known):
                 {register: the lowest offset from its entry esp of a frame address it may hold there}; its caller
                 decides by its own esp after the call (below it: dead)
      dead_read  (DEAD_LEFT) why its walk failed using such an address a callee left (None: it did not)
      live_left  (unit rs6, F2) {register: the offset from its entry esp of the frame address at or above it (its
                 caller's frame) it holds at every ret, or None where the exits disagree or another value may be there}
                 for each register that may hold one at a ret: its caller takes it as its own frame address (or FD)
      ret_home   (unit rs14, A and B) the walk succeeded and every ret returns through the function's own return
                 address: its slot holds it there (a write of another value over [entry esp, entry esp + 4) clears
                 it; one of the value itself, `pop ecx; ...; push ecx; ret`, keeps it), no call goes through it, it is
                 stored nowhere the walk does not follow, and every direct callee's return is known (ret_known); a
                 walk that reaches no ret (every path ends at a trap) returns nowhere, home too
      ret_why    why ret_home is false (None where it is true)"""
    __slots__ = ("ret_n", "params", "preserved", "exit_pres", "saves", "restores", "ok", "dead_left", "dead_read",
                 "dead_wild", "live_left", "ret_home", "ret_why", "tables", "ret_n_walk", "ret_esp", "ret_judged")

    def __init__(self):
        self.dead_left, self.dead_read, self.dead_wild, self.live_left = set(), None, {}, {}
        self.ret_home, self.ret_why, self.tables, self.ret_n_walk = False, "its frame walk failed", False, None
        self.ret_esp, self.ret_judged = [], frozenset()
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


DEAD = ("dead",)  # (unit rs3, DEAD_LEFT) a register value: an address of a callee's dead frame
FD = ("fd",)  # (unit rs4, DEAD_LEFT) a value that may be derived from an address of this function's own frame, offset unknown


def _dead(v):
    return v is not None and v[0] == "dead"


ALLPARTS = frozenset((0, 1, 2))  # a register's parts: its low byte, its second byte, its upper half (REG_PART's)


def _dead_parts(v):
    """(unit rs5, PM) The parts of a register value that hold a callee's mark: DEAD all, ("dead", parts) those."""
    return frozenset() if not _dead(v) else ALLPARTS if len(v) == 1 else v[1]


def _mark(parts):
    """(unit rs5, PM) A register value holding a callee's mark in parts: DEAD for all, None for none."""
    parts = frozenset(parts)
    return DEAD if parts >= ALLPARTS else ("dead", parts) if parts else None


def _parts_read(ins, f):
    """(unit rs5, PM) The parts of register family f that ins reads (the table's parts; all where it names none)."""
    return frozenset(q for g, q in ins.pr if g == f) or ALLPARTS


def _reads_mark(ins, f, v):
    """(unit rs5, PM) Does ins, reading register f (value v) as a value, read a part of it that holds a mark?"""
    return _dead(v) and (not PART_MARKS or bool(_dead_parts(v) & _parts_read(ins, f)))


RA = ("ra",)  # (unit rs14, A) a value: the function's own return address (at its entry, in [entry esp, entry esp + 4))
RAD = ("rad",)  # (unit rs14, A) a value that may be the return address or derived from it


# (unit rs15, S) frame_walk's mark in a state's registers: ecx holds the constant ("k", N) (`mov ecx, N`, on every path
# into the node), a repeat prefix's count for place(); dropped by any other write of ecx (a call's too)
ECX_COUNT = "ecx:count"
# (unit rs15, after the audit aud20b's F: the integrator's ruling) frame_walk's mark in a state's registers: the status
# flags may hold a value from the return address (RAD; the flags are taint cells since decision 166): an instruction
# that reads them reads it (`shl eax, 1; adc ebx, ebx` rebuilds it bit by bit through CF), one that defines all five of
# CF, PF, ZF, SF and OF from no such value clears it, a callee keeps it (it may keep the flags) and is handed it
RA_FLAGS = "ra:flags"
# (unit rs16, after the audit aud21b's FA: the integrator's ruling, option (b)) AF's own mark: RA_FLAGS is CF, PF, ZF,
# SF and OF's, RA_AF AF's (_af_reads, _af_writes), which an instruction leaving AF undefined (test, and, or, xor, the
# shifts) does not clear
RA_AF = "ra:af"
RA_SLOT = "ra:slot"  # (unit rs14, A) frame_walk's mark in a state's registers where esp is not known: the slot holds RA
# (unit rs14, RET_ESP) the mark where esp is not known only past direct callees neither walk follows (code the check
# cannot follow, the assumption's case with RELOCSAFE_NO_RET_UNREAD=1), since it was last known
ESP_UNREAD = "esp:unread"


def _ra(v):
    return v is not None and v[0] in ("ra", "rad")


def _ra_kept(st):
    """(unit rs14, A) Does the return address's slot hold it in the state st: by its slot where esp is known, by the mark
    RA_SLOT where it is not (esp lost past a call through a pointer, ESP_OPAQUE)?"""
    return (st[2].get(0) or (None,))[0] == RA if st[0] is not None else st[1].get(RA_SLOT) == RA


def _framed(v):
    return v is not None and v[0] in ("sp", "fd")


def value_reads(ins):
    """(unit rs4) The general-register families ins reads as values, by the table (decode()'s xops, ximp, spval): its
    explicit register operands it reads, the registers of an address it only computes (lea's), and the registers it
    reads without naming them, esp only where it is read as a value (pushal), not as the stack pointer; not the base or
    index of a memory access."""
    out = set()
    for kind, what, code in ins.xops:
        if kind == "reg" and code in ("r", "rw", "k") and what in REG_PART:
            out.add(REG_PART[what][0])
        elif kind == "mem" and code == "a":
            out |= {r for r in what if r}
    for r in ins.ximp:
        if r in REG_PART and (REG_PART[r][0] != "esp" or ins.spval):
            out.add(REG_PART[r][0])
    return out


# (unit rs6, TD) the taint domain's cells beyond the general registers, kept in the walk's register map with FD, DEAD
# or nothing (no mark): the xmm registers, the x87 stack by position from its top (st0 .. st7), the x87 status word,
# the status flags. A tracked stack slot holds its value; all other memory is one summary cell, FD once a frame
# address escaped (esc < INF: _mem_taint). (Unit rs7, after the audit aud14b) and the rest of the x87 state: the
# contents of the registers the stack does not hold (stfree: a pop or ffree leaves a register's contents in place,
# which fnsave stores and fldenv's tag word gives back), the data pointer (fdp: an x87 instruction's memory operand
# leaves its address there, which fnstenv and fnsave store); and, with TAINT_CONTROL, the control words and DF (fcw,
# mxcsr, df: what rounds, or steers, the instructions that read them)
XMM_CELLS = tuple(f"xmm{n}" for n in range(8))
ST_CELLS = tuple(f"st{n}" for n in range(8))
X87_STATE = ("stfree", "fdp", "fip")  # (unit rs11: fip, the instruction pointer FIP, FCS and the opcode FOP)
CONTROL_CELLS = ("fcw", "mxcsr", "df")
FIP_KEPT = frozenset(("ffree", "ffreep", "fincstp", "fdecstp"))  # (unit rs11) x87 control instructions on stk rows
CELLS = frozenset(XMM_CELLS + ST_CELLS + ("fsw", "flags", "af") + X87_STATE + CONTROL_CELLS)
FLAG_CELLS = ("flags", "af")  # (unit rs7: CF, PF, ZF, SF and OF; AF)
FL_FIVE = FL_ALL & ~FL_AF


def _cells_on():
    """(unit rs6, TD) The cells the switches turn on."""
    return frozenset((XMM_CELLS if TAINT_SSE else ()) + (ST_CELLS + X87_STATE if TAINT_X87 else ())
                     + (("flags", "af", "fsw") if TAINT_FLAGS else ())
                     + (CONTROL_CELLS if TAINT_CONTROL else ())) if DEAD_LEFT else frozenset()


def _unread_cells():
    """(unit rs8) The cells a callee the check cannot read (a call through a pointer, an import) may leave a mark in
    (DEAD_UNREAD): every cell switched on but, with CONTROL_CONVENTION (decision 170), the control words and DF."""
    return _cells_on() - set(CONTROL_CELLS) if CONTROL_CONVENTION else _cells_on()


class Cells:
    """(unit rs7) What one instruction does to the cells (insn_cells): r, the cells it reads (an x87 position by its
    name before the instruction, st0 its top); w, the cells it writes; keep, those of w a write may leave in part (the
    old taint stays, joined); eff, its x87 stack effect by position (_x87_effect's tuple), or None where it writes the
    stack in a way that tuple does not give (state: the row's x87 code then says how); fdp, it writes the data pointer
    from its memory operand's address."""
    __slots__ = ("r", "w", "keep", "eff", "state", "fdp")


def is_trap(ins):
    """(unit rs13, after the audit aud18b: the integrator's ruling) Is ins a trap: a row of the table with a ret's flow
    and no ret (int3, hlt, ud2: "ret barrier", no successor)? The exception it raises hands its handler the whole
    context (CONTEXT: every general register, EFLAGS, the x87 state with FIP, FCS, FOP and FDP and the eight
    registers' contents, the xmm registers, the control words), which decision 172 has the check compare as it does
    what a handler outside the code read is handed; decisions 160 and 175 say no handler resumes the code. So a trap
    reads every cell (insn_cells) and sees every register in place (check_texts); every rule that reads cells takes
    the trap's read from insn_cells (fip_why's _fip_reads, block_cells_why, callee_cell_reads). (ud0, ud1, into and
    int n are off the table: unknown flow, which every rule takes for a read of everything already.)"""
    return ins.flow == "ret" and not (ins.mnemonic or "").startswith("ret")


def insn_cells(ins):
    """(unit rs7, after the audit aud14b) The cells ins reads and writes, implicit ones included, from its table row
    (decode()'s xops, r and w, and the row's x87 code) and _x87_effect: the one place the walk (_frame_marks, the call)
    and every scan (callee_cell_reads, callee_cell_writes, callee_dead_regs, mark_used_after) take them from; before,
    each scan had its own reading, and the x87-state rows (fnsave, frstor, fnstenv, fldenv, fninit) had no cells
    (AUD14B_cells_fnsave_read). Per kind:
      xmm: an operand by its access code, written whole only by XMM_WHOLE's moves and movss/movsd from memory.
      the x87 stack: stk and ro rows by _x87_effect (reads by position; a pop leaves the register's contents in
        stfree); fnsave reads every position and stfree (it stores all eight registers) and then empties the stack
        (the positions' contents to stfree); frstor writes every position and stfree; fnstenv reads every position (its
        tag word says which are empty, zero, special); fldenv writes every position and stfree from every position,
        stfree and memory (its tag word may make a freed register valid again); fninit empties the stack.
      fsw: as the table (decode()'s fsw); written in part (the exception flags are sticky) but by frstor, fldenv,
        fninit and fnsave, which set it whole.
      fdp: written whole by a stk or ro row with a memory operand (the SDM, vol. 1, 8.1.8: on a processor without
        CPUID.(EAX=07H,ECX=0):EBX[6] every such instruction; with it only an unmasked exception, which the masked
        exceptions exclude: either way at most that operand's address), by frstor and fldenv (from memory), and
        cleared by fnsave and fninit; read by fnstenv and fnsave (AUD14B_dead_left_fdp).
      flags: as the table (decode()'s flags), kept in part.
      fcw, mxcsr, df (TAINT_CONTROL): fcw read by every stk and ro row (its rounding and precision), fnstcw, fnstenv
        and fnsave, written whole by fldcw, frstor, fldenv, fninit, fnsave, in part by fnstenv (it masks the
        exceptions); mxcsr read by stmxcsr and the SSE arithmetic, written by nothing on the table (ldmxcsr is a
        barrier with unknown flow); df read by the string instructions and pushfd, written by cld, std and popfd.
      a trap (is_trap: int3, hlt, ud2; unit rs13, the integrator's ruling after the audit aud18b): every cell, as its
        handler is handed them all (before, none: fip_why read fip only at a ret, AUD18B_fip_trap, and callee_cell_reads
        took a callee's trap for no read, AUD18B_fip_callee_trap), and it writes none.
    A call's cells are its callee's (_callee_cells, callee_cell_writes), not these."""
    if ins._cells is not None:
        return ins._cells
    c = Cells()
    r, w, keep = set(), set(), set()
    m = ins.mnemonic
    mem = any(kind == "mem" for kind, _, _ in ins.xops)
    for kind, x, code in ins.xops:
        if kind == "reg" and SSE_REG.match(x or ""):
            if code in ("r", "rw", "k"):
                r.add(x)
            if code in ("w", "rw", "k"):
                w.add(x)
                if code != "w" or m not in XMM_WHOLE and not (m in ("movss", "movsd") and mem):
                    keep.add(x)
    c.eff, c.state, c.fdp = None, None, False
    x = ins.x87
    allst = set(ST_CELLS)
    if x in ("stk", "ro"):
        c.eff = _x87_effect(ins)
        c.fdp = mem
        r.add("fcw")
        if c.eff is None:
            r |= allst
            if x == "stk":
                w |= allst | {"stfree"}
                keep |= allst | {"stfree"}
        else:
            rd, pops, pushes, wrote, rot = c.eff
            r |= {f"st{q}" for q in rd}
            if x == "stk":
                if pops or pushes or rot:
                    w |= allst
                else:
                    w |= {f"st{q}" for q in wrote}
                if pops or m in ("ffree", "ffreep"):
                    w.add("stfree")
                    keep.add("stfree")
                if m in ("ffree", "ffreep"):
                    w |= {f"st{q}" for kind, n, _ in ins.xops if kind == "reg" and re.fullmatch(r"st\(\d\)", n or "")
                          for q in (int(n[3]),)}
        if mem:
            w.add("fdp")
        # (unit rs11, after the audit aud17b's F) the instruction pointer, its segment and the opcode (fip): every
        # non-control x87 instruction sets them (the SDM, vol. 1, 8.1.8 and 8.1.9); ffree, ffreep, fincstp and
        # fdecstp are control instructions there, so they may keep them (keep: the old writers stay in the chain)
        w.add("fip")
        if m in FIP_KEPT:
            keep.add("fip")
    elif x == "sw":
        c.eff = (set(), 0, 0, set(), 0)
    elif x == "cwr":
        c.eff = (set(), 0, 0, set(), 0)
        r.add("fcw")
    elif x == "cww":
        c.eff = (set(), 0, 0, set(), 0)
        w.add("fcw")
    elif x == "nop":
        c.eff = (set(), 0, 0, set(), 0)
        w.add("fip")  # (unit rs11: fnop, a control instruction: it may keep fip)
        keep.add("fip")
    elif x in ("save", "rstor", "stenv", "ldenv", "init", "clex"):
        c.state = x
        if x == "save":
            r |= allst | {"stfree", "fsw", "fcw", "fdp", "fip"}
            w |= allst | {"stfree", "fsw", "fcw", "fdp", "fip"}
            keep.add("stfree")
        elif x == "rstor":
            w |= allst | {"stfree", "fsw", "fcw", "fdp", "fip"}
        elif x == "stenv":
            r |= allst | {"fsw", "fcw", "fdp", "fip"}
            w.add("fcw")
            keep.add("fcw")
        elif x == "ldenv":
            r |= allst | {"stfree"}
            w |= allst | {"stfree", "fsw", "fcw", "fdp", "fip"}
        elif x == "init":
            w |= allst | {"stfree", "fsw", "fcw", "fdp", "fip"}
            keep.add("stfree")
        else:
            c.state, c.eff = None, (set(), 0, 0, set(), 0)
    if "fsw" in ins.r:
        r.add("fsw")
    if "fsw" in ins.w:
        w.add("fsw")
        if c.state not in ("save", "rstor", "ldenv", "init"):
            keep.add("fsw")
    # the status flags: flags (CF, PF, ZF, SF, OF) and af, read and defined as _insn_status says (FLAGS_DEFINED: a
    # cell all of whose flags it defines is written whole); a call's, a ret's and an undecoded one's both, kept
    if ins.flm is not None and FLAGS_DEFINED:
        rd, df = ins.flm
        if rd & FL_FIVE or "flags" in ins.r and not rd:
            r.add("flags")
        if rd & FL_AF or "flags" in ins.r and not rd:
            r.add("af")
        if "flags" in ins.w:
            w.update(FLAG_CELLS)
            if df & FL_FIVE != FL_FIVE:
                keep.add("flags")
            if not df & FL_AF:
                keep.add("af")
    else:
        if "flags" in ins.r:
            r.update(FLAG_CELLS)
        if "flags" in ins.w:
            w.update(FLAG_CELLS)
            keep.update(FLAG_CELLS)
    if "df" in ins.r:
        r.add("df")
    if "df" in ins.w:
        w.add("df")  # (cld, std: a constant; popfd: from memory)
    if ins.sse:
        r.add("mxcsr")  # (stmxcsr stores it; the arithmetic and conversions round by it: every SSE row, a superset)
    if is_trap(ins):
        r |= CELLS  # (unit rs13: its handler is handed the whole context)
    c.r, c.w, c.keep = frozenset(r), frozenset(w), frozenset(keep)
    ins._cells = c
    return c


def _callee_cells(read, ins):
    """(unit rs6, TD) The cells the callee of the call ins may read: a direct callee's by callee_cell_reads (an xmm
    register, an x87 position or the status word it may read before it writes it), a call through a pointer every
    one switched on, none with CELL_CONVENTION (the calling convention); the flags where callee_flags says it may read
    one, a direct callee's (unit rs8, decision 169: a call through a pointer, an import too, reads no status flag with
    CELL_CONVENTION: no flag is an argument)."""
    if ins.targets:
        out = callee_cell_reads(read, ins.targets[0]) if CELL_READS else CELLS
    else:
        out = frozenset() if CELL_CONVENTION else CELLS
    out = out & _cells_on() - set(FLAG_CELLS)
    if "flags" in _cells_on() and (ins.targets or not CELL_CONVENTION) and call_flags(read, ins)[0]:
        out = out | {"flags"}  # ((unit rs7) af never: the stated assumption, no callee reads an AF it is given)
    return out


_cell_live = {}
_cell_net = {}  # (unit rs6) a function's x87 depth at its rets from its entry, where known (callee_cell_reads)


def callee_cell_reads(read, addr):
    """(unit rs6, TD) The cells of XMM_CELLS, ST_CELLS and fsw the function at addr may read before it writes them, at
    its entry, by a forward walk of its code (image_insn, image_succ) with, at each instruction, the cells written on
    every path to it (an xmm register written whole, XMM_WHOLE) and the x87 stack's depth from its entry (each
    instruction's pops and pushes, _x87_effect): a read of position i at depth k reads its caller's position i - k
    where i >= k; a depth not known (two paths that disagree, a rotation, an instruction _x87_effect does not know)
    reads every position. The status word is never written whole (its exception flags are sticky): any read of it is
    its caller's. A direct callee's reads count less what is written before the call (its x87 positions shifted by
    the depth), and the depth after it is the depth before plus the callee's own net depth at its rets (_cell_net:
    one where every ret agrees; else not known); a call through a pointer reads nothing with CELL_CONVENTION (the
    calling convention) and leaves the depth not known (a float result in st0 or none); a call into its own cycle of
    the call graph, code not known: every cell."""
    key = (read, addr)
    if key in _cell_live:
        return _cell_live[key]
    _cell_live[key] = CELLS  # (recursion: a call back into the cycle)
    _cell_net[key] = None
    every = CELLS - set(FLAG_CELLS)  # (unit rs7: and the rest of the x87 state, the control cells; the flags:
    # callee_flags)
    cyc, succ = scc(read, addr), image_succ(read, addr)
    states, work, out, rets = {addr: (frozenset(), 0)}, [addr], set(), set()
    steps = 0
    while work and out != every:
        a = work.pop()
        steps += 1
        written, depth = states[a]
        ins = image_insn(read, a)[0]
        if ins is None or ins.why_barrier == "not decodable" or steps > 40000:
            out = set(every)
            break
        ins = _walk_insn(ins, read)

        def take(cells, shift=None):
            for c in cells:
                if c in ST_CELLS:
                    q = int(c[2])
                    if shift is None:
                        out.update(ST_CELLS)
                    elif q >= shift:
                        out.add(f"st{q - shift}")
                elif c not in written and c not in FLAG_CELLS:
                    out.add(c)
                    if c == "stfree":
                        out.update(ST_CELLS)  # (unit rs7: a freed register may be one its caller's stack held)
        if ins.call:
            if not ins.targets and CELL_CONVENTION:
                depth = None
            elif not ins.targets or ins.targets[0] in cyc:
                out = set(every)
                break
            else:
                take(callee_cell_reads(read, ins.targets[0]), depth)
                net = _cell_net.get((read, ins.targets[0]))
                depth = None if depth is None or net is None else depth + net
                if depth is not None and depth < 0:
                    depth = None
        elif ins.flow == "unknown":
            out = set(every)
            break
        else:
            # (unit rs7) the instruction's cells by insn_cells, the one reading the walk takes too: the x87 positions by
            # its stack effect at the depth (every one where either is not known), every other cell unless written whole
            # before (an xmm register by XMM_WHOLE's moves, the data pointer by an x87 memory operand)
            c = insn_cells(ins)
            take(c.r - set(ST_CELLS))
            st_r = c.r & set(ST_CELLS)
            if st_r or set(ST_CELLS) & c.w:
                eff = c.eff
                if eff is None or eff[4] or depth is None:
                    if st_r:
                        out.update(ST_CELLS)
                    depth = None
                else:
                    take(st_r, depth)
                    depth = depth - eff[1] + eff[2]
                    if depth < 0:
                        depth = None  # (it pops what its caller pushed: their positions are not followed)
            written = written | (c.w - c.keep - set(ST_CELLS) - {"stfree"})
        if ins.flow == "jmp" and import_branch(read, ins):
            out = set(every)  # (an import: anything)
            break
        try:
            nx = succ(a, ins)
        except (KeyError, IndexError, ValueError):
            nx = None
        if ins.flow == "ret" and ins.mnemonic.startswith("ret"):
            rets.add(depth)
        if nx is None:
            if ins.flow != "ret":
                out = set(every)
                break
            continue
        for t in nx:
            if t not in states:
                states[t] = (written, depth)
                work.append(t)
            else:
                w0, d0 = states[t]
                m = (w0 & written, d0 if d0 == depth else None)
                if m != states[t]:
                    states[t] = m
                    work.append(t)
    _cell_live[key] = frozenset(out) & every
    if out != every and len(rets) == 1 and None not in rets:
        _cell_net[key] = next(iter(rets))
    return _cell_live[key]


def _t_join(*ts):
    """(unit rs6, TD) The join of taints: DEAD (a callee's mark, any part) over FD (a frame address, known or not) over
    none (None, or any other value)."""
    out = None
    for t in ts:
        if _dead(t):
            return DEAD
        if _framed(t):
            out = FD
    return out


def _slot_taint(v):
    return DEAD if _dead(v) else FD if _framed(v) else None


# xmm writes that replace the whole register (the SDM: the others keep bits of it, so its taint joins the old one)
XMM_WHOLE = frozenset(("movaps", "movups", "movapd", "movupd", "movdqa", "movdqu", "movq", "movd", "pshufd", "pshuflw",
                       "pshufhw", "cvtdq2pd", "cvtps2pd"))


def _x87_effect(ins):
    """(unit rs6, TD) An x87 instruction's effect on the stack by position: (positions read before it, pops, pushes,
    positions written after it, the stack rotated: 0, 1 fincstp, -1 fdecstp), from its mnemonic and operands (the
    SDM, vol. 2), or None where the walk does not know it (then every position takes every read taint). A position
    written takes the join of everything the instruction reads; a freed one (ffree) holds no value.
    (Unit rs9, after the audit aud16b's AUD16B_x87_fptan_range) Each row against the SDM for an effect that depends on
    an operand's value or on the status word, the effect here the join of its alternatives (insn_cells takes it from
    here, so the walk and every scan): fptan and fsincos push only where |st0| < 2^63 (else C2 is set and the stack
    kept): a push or none, which this tuple cannot give: None (every position from every read; before, a push
    always). fsin and fcos write st0 or keep it (C2): st0 written from st0, the same join; fprem and fprem1 write st0
    from st0 and st1 whatever C2 says; fpatan, fyl2x and fyl2xp1 always pop, fxtract always pushes (a zero with #Z
    masked too), fbstp always pops, fscale writes st0; fcmovcc writes st0 from st0 or st(i) (EFLAGS): their join; the
    compares' unordered results change the condition codes (fsw) or EFLAGS (fcomi, fucomi), not the stack; a masked
    exception (the Assumptions) gives the default result and the same stack effect. The x87 block check's own run
    (X87.step) models none of fptan, fsincos, fxtract, fprem, fpatan or fyl2x: a block with one fails."""
    m = ins.mnemonic
    sts = [int(w[3]) for kind, w, _ in ins.xops if kind == "reg" and re.fullmatch(r"st\(\d\)", w or "")]
    mem = any(kind == "mem" for kind, _, _ in ins.xops)
    other = sts[0] if len(sts) == 1 else 1
    if m in ("fld", "fild", "fbld"):
        return ({sts[0]} if sts else set()), 0, 1, {0}, 0
    if m in ("fld1", "fldz", "fldpi", "fldl2e", "fldl2t", "fldlg2", "fldln2"):
        return set(), 0, 1, {0}, 0
    if m in ("fst", "fist"):
        return {0}, 0, 0, ({sts[0]} if sts and not mem else set()), 0
    if m in ("fstp", "fistp", "fisttp", "fbstp"):
        return {0}, 1, 0, ({sts[0] - 1} if sts and not mem and sts[0] > 0 else set()), 0
    if m in ("fadd", "fsub", "fsubr", "fmul", "fdiv", "fdivr", "fiadd", "fisub", "fisubr", "fimul", "fidiv", "fidivr"):
        if mem or not sts:
            return {0}, 0, 0, {0}, 0
        return {0, *sts}, 0, 0, ({sts[0]} if len(sts) == 2 else {0, sts[0]}), 0
    if m in ("faddp", "fsubp", "fsubrp", "fmulp", "fdivp", "fdivrp"):
        return {0, other if sts else 1}, 1, 0, ({(other if sts else 1) - 1} if (other if sts else 1) > 0 else set()), 0
    if m in ("fcom", "fucom", "ficom", "ftst", "fxam", "fcomi", "fucomi"):
        return {0, *(sts or ([] if mem or m in ("ftst", "fxam") else [1]))}, 0, 0, set(), 0
    if m in ("fcomp", "fucomp", "ficomp", "fcompi", "fucompi"):
        return {0, *(sts or ([] if mem else [1]))}, 1, 0, set(), 0
    if m in ("fcompp", "fucompp"):
        return {0, 1}, 2, 0, set(), 0
    if m.startswith("fcmov"):
        return {0, *sts}, 0, 0, {0}, 0
    if m in ("fchs", "fabs", "fsqrt", "fsin", "fcos", "frndint", "f2xm1"):
        return {0}, 0, 0, {0}, 0
    if m == "fxtract":
        return {0}, 0, 1, {0, 1}, 0
    if m in ("fsincos", "fptan"):
        return None  # ((unit rs9) a push where |st0| < 2^63, else none (C2 set, the stack kept): their join, unknown)
    if m in ("fpatan", "fyl2x", "fyl2xp1"):
        return {0, 1}, 1, 0, {0}, 0
    if m in ("fprem", "fprem1", "fscale"):
        return {0, 1}, 0, 0, {0}, 0
    if m == "fxch":
        return {0, other}, 0, 0, {0, other}, 0
    if m in ("fincstp", "fdecstp"):
        return set(), 0, 0, set(), 1 if m == "fincstp" else -1
    if m == "ffree":
        return set(), 0, 0, set(), 0
    if m in ("fnstsw", "fnstcw", "fldcw", "fnop", "wait", "fnclex"):
        return set(), 0, 0, set(), 0
    return None


class _DeadRead(Exception):
    """(DEAD_LEFT) the walk met a read of an address a callee left of its dead frame."""


_sse_insns = {}


def _walk_insn(ins, read):
    """frame_walk's view of ins (round 9, S): an SSE instruction, a barrier to the reordering check
    (Chris's decision, 2026-12-29), decoded with its general registers and memory operands
    (decode(sse=True)), as frame_walk needs only those; any other instruction as it is."""
    if ins.barrier and ins.flow is None and ins.why_barrier.startswith("SSE code") and ins.addr is not None:
        key = (read, ins.addr)
        if key not in _sse_insns:
            _sse_insns[key] = decode(ins.addr, ins.text, read, sse=True)
        return _sse_insns[key]
    return ins


def frame_walk(entry, insn_at, succ_of, read, depth=0, lenient=False):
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
      - a pointer that is not a frame address, and a callee: once a frame address escaped (a
        frame address pushed, stored, passed in a register the callee reads, or read by any
        instruction but a copy, a lea or a memory operand's base), every slot (round 10's EB: a
        pointer into the middle of an object may be indexed back; with ESCAPE_WHOLE off, as
        before, the slots at or above the lowest one that escaped), again but the saved
        registers' slots;
      - a callee: its stack arguments ([esp, esp + params) at the call; an indirect call, or a
        callee whose params are not known: every slot at or above esp) and its own frame below.
    A call's callee keeps the registers it preserves (its FrameInfo; an indirect call: ebx, esi,
    edi and ebp, the standard convention, as MSVC gives a custom convention only to a static
    whose address is never taken, which is never called indirectly) and moves esp by its ret_n.
    An indirect call's ret_n is inferred from the code after it: esp at a ret is its entry value
    (a function returns through its own return address), so a backward pass from the rets gives
    esp after the call where the instructions between have known effects.
    lenient (unit rs5, DEAD_FAILED's precise form): a walk of a function whose own walk failed on a use of a callee's
    mark (FrameInfo.dead_read), that goes on past such a use where it only reads memory through the mark (_lenient_use:
    what it loads is taken for a mark) and gives up (None) at any other; its FrameInfo serves only lenient_dead_regs
    (the registers it may leave a dead-frame address in), never as the function's facts (its ok, preserved, saves)."""
    fi = FrameInfo()
    esp_after = {}
    for _ in range(5):
        try:
            res = _frame_pass(entry, insn_at, succ_of, read, esp_after, depth, lenient=lenient)
        except _DeadRead as e:
            fi.dead_read = str(e)
            return fi
        if res is None:
            return fi
        states, ctx = res
        new = _infer_esp(states, ctx, insn_at, succ_of, read, depth)
        if new == esp_after:
            break
        esp_after, last = new, esp_after
    else:
        esp_after = last
    if ctx.get("pending"):
        # (unit rs4) a wild callee's dead_wild needs this walk's esp after the call (_infer_esp): a pass that did not
        # know it took the register as unknown (ctx "pending"); a last pass with the final esp_after, strict, takes
        # it as dead where it is still not known
        try:
            res = _frame_pass(entry, insn_at, succ_of, read, esp_after, depth, True, lenient=lenient)
        except _DeadRead as e:
            fi.dead_read = str(e)
            return fi
        if res is None:
            return fi
        states, ctx = res
    exits = ctx["exits"]
    if not exits:
        # (unit rs14) no ret: every path ends at a trap (or loops): it returns nowhere, so not elsewhere either
        fi.ret_home, fi.ret_why = not ctx.get("ra_bad"), ctx.get("ra_bad")
        return fi
    rets, live = set(), {}
    for n, (d, regs, imm) in exits.items():
        fi.exit_pres[n] = frozenset(f for f in GPRS if f != "esp" and regs.get(f) == ("in", f))
        # esp at a ret is its entry value (a function returns through its own return address),
        # so where the walk lost esp the ret still pops its immediate; not where esp was loaded
        # from a value (__chkstk returns with esp lowered)
        # (unit rs9, ESP_SCOPE) and only where it was lost past calls through a pointer, every path with esp known
        # at 0 (ESP_OPAQUE's depths)
        # (unit rs11, ESP_BOUND) every path's interval holding the entry esp (_esp_opaque_ret)
        rets.add(imm if d == 0 or (d is None and not ctx.get("wild") and (
            not ESP_SCOPE or _esp_opaque_ret(regs.get(ESP_OPAQUE)))) else None)
        # (unit rs3, DEAD_LEFT) dead after the ret: what is below esp then, its own frame, its return address and the
        # arguments a `ret N` pops (RS3_dead_left_ret_push); where esp was loaded from a value (ret_n None: __chkstk,
        # __SEH_prolog return with esp lowered) not known, so below the entry esp (the part above is the caller's,
        # unit rs2's rule below)
        # (unit rs4, after the audit aud11b) where esp was loaded from a value the threshold is the caller's: its esp
        # after the call (dead_wild); before, 0 (the entry esp), which missed the return address's slot
        # (AUD11B_dead_left_wild_ret_slot). A frame-derived value of unknown offset (FD) and a callee's mark (DEAD)
        # count at any exit (AUD11B_dead_left_derived).
        wild = d is None and ctx.get("wild")
        top = INF if wild else (d or 0) + 4 + (INF if imm is None else imm)
        for f, v in regs.items():
            if _dead(v) or v == FD or _sp(v) and v[1] < top and not wild:
                fi.dead_left.add(f)
            elif _sp(v) and wild:
                fi.dead_wild[f] = min(fi.dead_wild.get(f, INF), v[1])
            elif _sp(v) and DEAD_LEFT and ESP_GIVEN:
                # (unit rs6, after the audit aud13b's F2) an address at or above its entry esp, which it may have made
                # from its own esp (`lea eax, [esp + 4]; ret`) with no frame address given: its caller's frame, which
                # the caller's walk took for nothing (AUD13B_dead_left_esp_given); now handed to it (live_left)
                live.setdefault(f, set()).add(v[1])
        fi.dead_left |= {("arg", off) for off, v1 in ctx.get("exit_cells", {}).get(n, {}).items() if v1 < top}
        if any(_sp(v) and v[1] >= 0 for v in regs.values()):
            # (unit rs2, XE's family) a register holding an address at or above the entry esp at a ret hands its
            # caller a pointer into the caller's own frame (`mov eax, esp; ret`, then [eax + 4] there), which the
            # caller's walk does not follow: as an escape of an argument's address, every slot above it reached
            _escaped(INF, 0, ctx)
    for f, offs in live.items():
        # one offset at every exit, or None (FD for the caller): another offset, or another value, at some exit
        same = len(offs) == 1 and all(_sp(x[1].get(f)) for x in exits.values())
        fi.live_left[f] = next(iter(offs)) if same else None
    fi.preserved = frozenset.intersection(*fi.exit_pres.values())
    fi.ret_n = rets.pop() if len(rets) == 1 else None
    # (unit rs14, after the audit aud19b: A, B) every ret through its own return address, or its pop lost and its return
    # not known (ret_home false: ret_known, which check_texts and its callers' walks read)
    home = [n for n in exits if not ctx.get("exit_home", {}).get(n)]
    # (unit rs14, A: RET_ESP) a ret where esp is not known: home only where its `ret N` is taken (as rets above)
    # (it rests on offsetmatch's walk tracking the return address: OFFSETMATCH_NO_RA_HOME=1, as with RET_ESP off)
    import offsetmatch
    # (and not where esp was lost only past direct callees neither walk gives a pop of, ESP_UNREAD: the assumption's
    # case, as for a callee neither walk follows, RET_UNREAD)
    esp_lost = [n for n, (d, regs, imm) in exits.items() if d is None and RA_HOME and RET_ESP and ESP_SCOPE
                and offsetmatch.OM_RA_HOME and (ctx.get("wild") or not _esp_opaque_ret(regs.get(ESP_OPAQUE)))
                and not (regs.get(ESP_UNREAD) and not ctx.get("wild"))]
    # (unit rs15, after the audit aud20b's T: the integrator's ruling) what the walk found against its return: the nodes
    # of ra_bad, and the exits not home but for those esp-lost ones offsetmatch's walk may settle (ret_judged, finfo)
    fi.ret_judged = frozenset(ctx.get("ra_bad_at", ())) | frozenset(n for n in home if n not in esp_lost)
    home += [n for n in esp_lost if n not in home]
    # (offsetmatch's walk answers only for the rets: not where the walk found its return address written, transferred
    # through, or a callee whose return is not known, ra_bad)
    fi.ret_esp = esp_lost if not ctx.get("ra_bad") else []
    fi.ret_why = ctx.get("ra_bad") or (f"a ret where its return address's slot may hold another value, or esp other "
                                       f"than its entry value ({len(home)} of {len(exits)})" if home else None)
    fi.ret_home = fi.ret_why is None or not RA_HOME
    # (unit rs14) a walk that followed a switch table reads it past its end (jump_table: extra entries, at other
    # depths; the audit aud19b's note on 0x5473e0): finfo asks offsetmatch's walk, which follows a table under its
    # guard alone, before it takes the return for not known. (Unit rs16) Since jump_table reads a table under its guard
    # (GUARDED_TABLES), as offsetmatch's walk does, no walk reads one past its end: only with
    # RELOCSAFE_NO_GUARDED_TABLES=1
    fi.tables = not GUARDED_TABLES and any(ins is not None and ins.flow == "jmp" and not ins.targets
                                           and _TABLE_JMP.match(ins.text) for ins in map(insn_at, states))
    fi.ret_n_walk = fi.ret_n
    if not fi.ret_home:
        fi.ret_n = None
    fi.params = ctx["params"]
    used = ctx["used"]
    fi.saves = frozenset(n for n, ok in ctx["push_ok"].items() if ok and n not in used)
    fi.restores = frozenset(n for n, src in ctx["pop_src"].items()
                            if n not in ctx["pop_bad"] and src and src <= fi.saves)
    fi.ok = True
    return fi


def _frame_pass(entry, insn_at, succ_of, read, esp_after, depth, strict=False, lenient=False):
    """One forward pass of frame_walk: ({node: in-state}, the context), or None when the flow or
    an instruction is not known. (Unit rs6, F5) A lenient pass that took memory for holding a mark (ctx argdead,
    mem_dead: flags of the whole walk, not of a node's state) runs again with them set from its start, until they no
    longer grow, so a load the pass met before it set them (a loop's back edge, another path) takes them too."""
    pre = {}
    for _ in range(8):
        res = _frame_pass1(entry, insn_at, succ_of, read, esp_after, depth, strict, lenient, pre)
        if res is None or not lenient:
            return res
        got = {k: res[1][k] for k in ("argdead", "mem_dead") if res[1].get(k)}
        if got == pre:
            return res
        pre = got
    return None


def _frame_pass1(entry, insn_at, succ_of, read, esp_after, depth, strict, lenient, pre):
    ctx = {"used": set(), "push_ok": {}, "pop_src": {}, "pop_bad": set(), "params": 0, "exits": {},
           "unknown": {}, "cleanup": {}, "strict": strict,
           "lenient": _ret_reaching(entry, insn_at, succ_of) if lenient else None,
           "df_scan": (entry, insn_at, succ_of), **pre}
    if lenient and ctx["lenient"] is None:
        return None
    # (unit rs14, A) the return address in its slot at the entry: a tracked value like a push's (no push node)
    init = (0, {f: ("in", f) for f in GPRS if f != "esp"}, {0: (RA, frozenset())} if RA_HOME else {}, INF)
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
        if ins.call and len(succ) == 1:
            nxt = insn_at(succ[0])
            mm = re.match(rf"^add esp, {IMM}$", nxt.text) if nxt else None
            if mm:
                ctx["cleanup"][n] = int(mm.group(1), 0)
        prev = ctx.pop("ra_bad", None)
        out = _frame_step(ins, n, states[n], ctx, read, esp_after, depth)
        if "ra_bad" in ctx:  # ((unit rs15, T) the nodes where the walk found against its return: ra_bad_at)
            ctx.setdefault("ra_bad_at", set()).add(n)
            prev = prev or ctx["ra_bad"]
        if prev is not None:
            ctx["ra_bad"] = prev
        if out is None:
            return None
        if ctx.pop("cut", None) == n:
            continue  # (unit rs5, a lenient walk) a use it does not follow, where no ret is reachable: the path ends
        for s in succ:
            if s not in states:
                states[s] = out
                work.append(s)
            else:
                prev = ctx.pop("ra_bad", None)
                m = _frame_merge(states[s], out, ctx)
                if "ra_bad" in ctx:
                    ctx.setdefault("ra_bad_at", set()).add(None)  # ((unit rs15, T) at a join: no one node)
                    prev = prev or ctx["ra_bad"]
                if prev is not None:
                    ctx["ra_bad"] = prev
                if m != states[s]:
                    states[s] = m
                    work.append(s)
    return states, ctx


def _ret_reaching(entry, insn_at, succ_of):
    """(unit rs5, a lenient walk) The nodes of the function entered at entry from which a ret is reachable (by succ_of;
    int3, hlt and ud2 end a path at no ret), or None where its flow is not known."""
    succs, work = {}, [entry]
    while work:
        n = work.pop()
        if n in succs:
            continue
        if len(succs) > 40000:
            return None
        ins = insn_at(n)
        if ins is None:
            return None
        sc = succ_of(n, ins)
        if sc is None:
            return None
        succs[n] = list(sc)
        work += sc
    preds = {}
    for n, sc in succs.items():
        for x in sc:
            preds.setdefault(x, []).append(n)
    reach = {n for n in succs if insn_at(n).flow == "ret" and insn_at(n).mnemonic.startswith("ret")}
    work = list(reach)
    while work:
        for p in preds.get(work.pop(), ()):
            if p not in reach:
                reach.add(p)
                work.append(p)
    return frozenset(reach)


def _frame_merge(a, b, ctx):
    d = a[0] if a[0] == b[0] else None
    regs = {k: v for k, v in a[1].items() if b[1].get(k) == v}
    for k in set(a[1]) | set(b[1]):
        x, y = a[1].get(k), b[1].get(k)
        if RA_HOME and x != y and (_ra(x) or _ra(y)) and (_dead(x) or _dead(y) or _framed(x) or _framed(y)):
            ctx["ra_bad"] = "its return address joined with a frame address or a mark"  # (unit rs14: one value)
        if _dead(x) or _dead(y):
            # (unit rs3, DEAD_LEFT) on one path: a use is checked. (Unit rs5, PM) The parts marked on either path; all
            # where the other holds a frame address (a part read then may be one of this frame's)
            regs[k] = _mark(_dead_parts(x) | _dead_parts(y)) if PART_MARKS and not (_framed(x) or _framed(y)) \
                else DEAD
        elif DEAD_LEFT and x != y and (_framed(x) or _framed(y)):
            regs[k] = FD  # (unit rs4) a frame address on one path: still one, of unknown offset, at a ret
        elif RA_HOME and x != y and (_ra(x) or _ra(y)):
            regs[k] = RAD  # (unit rs14, A) the return address on one path: still maybe it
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
            fd = DEAD_LEFT and any(z and _framed(z[0]) for z in (x, y))  # (unit rs4) FD, as for a register
            ra = RA_HOME and any(z and _ra(z[0]) for z in (x, y))  # (unit rs14, A) RAD, as for a register
            if fd and ra:
                ctx["ra_bad"] = "its return address joined with a frame address in a slot"
            slots[off] = (FD if fd else RAD if ra else None, (x[1] if x else frozenset()) | (y[1] if y else frozenset()))
        else:
            for z in (x, y):
                if z:
                    ctx["used"].update(z[1])  # dropped: a later read of it is not seen
    # H1 (unit rs1, after the audit aud6b): a frame address that a register holds on a path into
    # the join and the join forgets (the paths disagree) escapes, as one the walk stops following
    # elsewhere does (_frame_insn: a call, a part written, loop). A plain copy (`mov eax, esp`) escapes nothing while the walk
    # follows it; after the join a store through it went through a register of no known value,
    # which reaches only the escaped frame's objects, so it was seen nowhere and the callee kept
    # the ecx it had overwritten (AUD6_merge_lost_frame_ptr). A slot's value needs nothing: a
    # frame address is pushed only with its escape, which every path through the push carries.
    # (unit rs2, after the audit aud8b's EBM) through _escaped, as every escape: the whole frame under ESCAPE_WHOLE
    # (before, at the address's offset here alone, so a store below it after the join was unseen: EB's own case with
    # the address dropped at a join, A8B_merge_escape_below)
    esc = min(a[3], b[3])
    for k in set(a[1]) | set(b[1]):
        x, y = a[1].get(k), b[1].get(k)
        if x != y:
            for v in (x, y):
                if _sp(v):
                    esc = _escaped(esc, v[1], ctx)
    if ESP_SCOPE:
        regs.pop(ESP_OPAQUE, None)
        mark = _esp_mark_join(a, b) if d is None else None
        if mark:
            regs[ESP_OPAQUE] = mark  # ((unit rs9) the two sides' depths: _frame_step)
    regs.pop(RA_SLOT, None)
    if RA_HOME and d is None and _ra_kept(a) and _ra_kept(b):
        regs[RA_SLOT] = RA  # ((unit rs14) its slot holds it on both sides; where esp is known there, its slot's value)
    return (d, regs, slots, esc)


def _escaped(esc, off, ctx, args=None):
    """The escape mark after a frame address at offset off (None: one whose offset is not known) escapes, esc the mark
    before (the lowest offset a pointer may reach; INF: none escaped), the one escape rule every place uses (unit rs2,
    after the audit aud8b's EBM: _frame_merge had its own): the whole frame (-INF; round 10's EB: a pointer into the
    middle of an object may be indexed back), with ESCAPE_WHOLE off the frame at or above off; and every argument
    (ctx["params"] None) when args, by default when the address is an argument's (off >= 0) or not known."""
    if (off is None or off >= 0) if args is None else args:
        ctx["params"] = None  # an argument's address: anything above it may be reached
    return -INF if off is None or ESCAPE_WHOLE else min(esc, off)


def _unknown(ctx, n, d):
    """Note node n, where esp is d before it, as one whose effect on esp is not known. A d known
    on any visit is kept (a later visit may arrive with esp lost through n's own back edge)."""
    if d is not None or n not in ctx["unknown"]:
        ctx["unknown"][n] = d


ESP_OPAQUE = "esp:opaque"  # (unit rs9) frame_walk's mark in a state's registers where esp is not known (ESP_SCOPE)
ESP_DEPTHS = 8  # (unit rs9) the most known depths the mark holds (a loop that moves esp: lost)


def _esp_opaque_ret(mark):
    """(unit rs11, after the audit aud17b's E) May a ret run at the entry esp on every path, by the mark ESP_OPAQUE
    (("opaque", D), D the intervals (lo, hi) of esp's offset from its entry value the paths into the ret may have: a
    path with esp known at e gives (e, e), one through a call through a pointer the interval _frame_step gives)? Only
    where every interval holds 0: a ret's `ret N` is then taken by the own-return-address assumption, inside the bound
    (a callee through a pointer pops no more than its caller pushed: ESP_BOUND); none where esp is lost in code read."""
    return bool(mark) and all(lo <= 0 <= hi for lo, hi in mark[1])


def _esp_opaque_call(iv):
    """(unit rs11, ESP_BOUND) The interval of esp's offset after a call through a pointer, iv the interval before it:
    the callee pops its own arguments, no more than its caller pushed (esp rises at most to the entry esp) and never
    fewer than none, so (lo, max(hi, 0)); RELOCSAFE_NO_ESP_BOUND=1: any offset (-INF, INF), the old reading (every
    later move absorbed, the ret taken)."""
    return (iv[0], max(iv[1], 0)) if ESP_BOUND else (-INF, INF)


def _frame_step(ins, n, st, ctx, read, esp_after, depth):
    """(unit rs9, after the audit aud16b) _frame_step0's state, with the mark ESP_OPAQUE (ESP_SCOPE) where esp is not
    known after ins: ("opaque", D), D the intervals (lo, hi) esp's offset from its entry value may be in on the paths
    into it (unit rs11: before, the depths of the paths that had esp known, the others' left out); on every path esp
    was lost only past calls the check cannot read (a call through a pointer or an import, whose pop _infer_esp did
    not find). No mark: lost in code the walk reads on some path. Set where ins is such a call and esp was known
    before it, at e: (e, max(e, 0)), the callee popping no more than its caller pushed (ESP_BOUND, the integrator's
    ruling on aud17b's E; RELOCSAFE_NO_ESP_BOUND=1: (-INF, INF), any later move absorbed, as before); kept where esp
    was not known before, each interval moved by ins's step (a push, a pop, `add` or `sub esp, imm`, a direct call
    whose pop is known; another such call raises its top to 0 at least: _esp_opaque_call), and dropped where ins
    loses esp in code the walk reads (_esp_known_step); a join (_frame_merge) unites the two sides' D (a side with esp
    known adds (d, d); a side with no mark drops it). A ret takes its `ret N` where esp is not known only with the
    mark and every interval holding 0 (_esp_opaque_ret): AUD16B_pushed_ret_join's two depths joined, AUD16B_sp16's
    `sub sp, 4`, AUD17B_opaque_pushed_ret's `call [eax]; push [esp]; ret 4` (esp 4 below its entry at the ret) give no
    pop; MSVC's `push esi; call [ptr]; pop esi; ret 4` keeps it (esp in [-4 - n, 0] after the call, n the arguments
    pushed, [-n, 4] at the ret)."""
    out = _frame_step0(ins, n, st, ctx, read, esp_after, depth)
    if out is None or not ESP_SCOPE:
        return out
    had = out[1].get(ESP_OPAQUE)
    if out[0] is not None:
        want = None
    elif st[0] is not None:
        want = ("opaque", frozenset((_esp_opaque_call((st[0], st[0])),))) if ins.call and not ins.targets else None
    else:
        old = st[1].get(ESP_OPAQUE)
        step = _esp_known_step(ins, read, depth) if old else None
        want = None if step is None else ("opaque", frozenset(_esp_opaque_call(iv) for iv in old[1])
                                          if step == "opaque" else frozenset((lo + step, hi + step)
                                                                             for lo, hi in old[1]))
    if want == had:
        return out
    regs = dict(out[1])
    if want:
        regs[ESP_OPAQUE] = want
    else:
        regs.pop(ESP_OPAQUE, None)
    return (out[0], regs) + tuple(out[2:])


def _esp_known_step(ins, read, depth):
    """(unit rs9, ESP_SCOPE) How ins, run with esp not known, moves a known depth: the bytes (a push -4, a pop 4, `add`
    or `sub esp, imm`, a direct call its callee's pop, 0 where it writes no esp), "opaque" for a call through a pointer
    or an import (every path's depth not known after it), or None where it loses esp in code the walk reads (a direct
    callee whose pop is not known, a call into a cycle of calls, any other write of esp)."""
    ins = _walk_insn(ins, read)
    if ins.call:
        if not ins.targets:
            return "opaque"
        if cycle_callee(ins.targets[0]):
            return None
        return finfo(read, ins.targets[0], depth + 1).ret_n
    if "esp" not in ins.w and ins.mnemonic != "leave":
        return 0
    if ins.mnemonic in ("push", "pushfd"):
        return -4
    if ins.mnemonic in ("pop", "popfd"):
        return 4
    mm = re.match(rf"^(add|sub) esp, {IMM}$", ins.text)
    return int(mm.group(2), 0) * (1 if mm.group(1) == "add" else -1) if mm else None


def _esp_mark_join(a, b):
    """(unit rs9, ESP_SCOPE) The mark ESP_OPAQUE after a join of the states a and b where esp is not known after it:
    the union of the two sides' intervals (a side with esp known at d adds (d, d): unit rs11), None where a side has
    esp not known and no mark, or past ESP_DEPTHS intervals."""
    sides = []
    for st in (a, b):
        if st[0] is not None:
            sides.append(frozenset(((st[0], st[0]),)))
        elif st[1].get(ESP_OPAQUE):
            sides.append(st[1][ESP_OPAQUE][1])
        else:
            return None
    u = sides[0] | sides[1]
    return ("opaque", u) if len(u) <= ESP_DEPTHS else None


def _frame_step0(ins, n, st, ctx, read, esp_after, depth):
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
    if DEAD_LEFT and out is not None and not ins.call and ins.flow != "ret":
        out = _frame_marks(_walk_insn(ins, read), n, st, out, ctx)
    if RA_HOME and out is not None and not ins.call and ins.flow != "ret":
        out = _ra_step(_walk_insn(ins, read), n, st, out, ctx)
    if out is not None and ESP_UNREAD in out[1] and (out[0] is not None or not ins.call and "esp" in getattr(
            ins, "w", ()) and not re.match(r"^(push|pop)\b|^(add|sub) esp, (0x[0-9a-f]+|\d+)$", ins.text or "")):
        # (unit rs14, RET_ESP) esp known again, or written at an esp not known other than by a push, a pop or a move
        # by a constant: ESP_UNREAD ends
        out = (out[0], {k: v for k, v in out[1].items() if k != ESP_UNREAD}) + tuple(out[2:])
    if RA_HOME and out is not None and out[0] is not None and RA_SLOT in out[1]:
        # (unit rs14, A) esp known again (`mov esp, ebp`, leave): the mark back in its slot
        regs, slots = dict(out[1]), dict(out[2])
        if st[0] is None and regs.pop(RA_SLOT) == RA and out[0] <= 0:
            slots[0] = (RA, frozenset())
        regs.pop(RA_SLOT, None)
        out = (out[0], regs, slots) + tuple(out[3:])
    if RA_HOME:
        out = _ra_dead(out)
    if out is not None and (ECX_COUNT in out[1] or ins.mnemonic == "mov"):
        # (unit rs15, S) ecx's constant, for a repeat prefix's count (place())
        mm = re.match(rf"^mov ecx, {IMM}$", ins.text or "")
        if mm or "ecx" in getattr(ins, "w", ()) or ins.call:
            regs = dict(out[1])
            regs.pop(ECX_COUNT, None)
            if mm:
                regs[ECX_COUNT] = ("k", int(mm.group(1), 0))
            out = (out[0], regs) + tuple(out[2:])
    if ctx.pop("taint", False) and out is not None:
        # (unit rs5, a lenient walk) ins loaded through a callee's mark: what it loads, from a dead frame, may be
        # anything, an address of a dead frame too: its register holds a mark (with TAINT_LOADS, _mem_taint gives
        # the same: a load through a mark loads a mark). (Unit rs6: _lenient_use refuses any memory write, so no push
        # gets here: the slot rs5 marked here was dead code)
        regs = dict(out[1])
        for f in (_walk_insn(ins, read).w & GPRSET) - {"esp"}:
            regs[f] = DEAD
        out = (out[0], regs) + tuple(out[2:])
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
                slots[off] = (_slot_taint(slots[off][0]), slots[off][1])  # (unit rs6, TD: its taint kept)
    return (d, regs, slots, esc)


def _df_clear(ctx, acc):
    """(unit rs15, S) place()'s df_clear for the access acc in the walk ctx: DF clear where no instruction of the
    walked code may set it (df_may_set, once per walk); only a string instruction's access asks."""
    if acc.kind != "str" or not ctx or "df_scan" not in ctx:
        return acc.kind != "str"
    if "df_clear" not in ctx:
        ctx["df_clear"] = not df_may_set(*ctx["df_scan"])
    return ctx["df_clear"]


def _count(regs):
    """(unit rs15, S) The repeat count the frame walk knows in ecx (ECX_COUNT), or None."""
    v = regs.get(ECX_COUNT)
    return v[1] if v else None


def _walk_base(d, regs, marks=False):
    """(unit rs15) The frame walk's base_of for place(): esp's offset (UNPLACED where the walk lost it; with marks, the
    intervals ESP_OPAQUE's mark gives it there, where it has one), a register's frame address's ("sp", offset), None
    for any other value."""
    def base_of(r):
        if r == "esp":
            mk = regs.get(ESP_OPAQUE) if marks and d is None else None
            return d if d is not None else mk[1] if mk else UNPLACED
        v = regs.get(r)
        return v[1] if _sp(v) else None
    return base_of


def _acc_ra(acc, d, regs, slots, df_clear=True):
    """(unit rs14, A) May the read acc, in a state with esp at d, registers regs and slots slots, read a byte of a slot
    holding the function's return address (RA, RAD)? (Unit rs15, after the audit aud20b: place(), the one placing) A
    frame access at a known offset, a string instruction's among them (S): the slots it overlaps, a rep's from its start
    up. One of frame objects only (an index, decode()'s "any" for a bit string: the saved-slot exemption, keyed on the
    slot's value, as access() takes it): none. One in the frame at an offset not known (esp lost): any slot holding it,
    and the slot RA_SLOT marks (before, none: the walk keeps no slot with esp lost, but the mark says the slot holds
    it; with esp's intervals from ESP_OPAQUE's mark, only where one may reach the slot). A pointer no frame address
    is in: none (the escaped frame's objects, as access() takes it)."""
    if acc.write:
        return False
    p = place(acc, _walk_base(d, regs, marks=True), df_clear, _count(regs))
    if p is None or p[0] == "objects":
        return False
    if p[0] == "any":
        return any(_ra(v) for v, _ in slots.values()) or regs.get(RA_SLOT) == RA
    for off in p[1]:
        a, b = off if isinstance(off, tuple) else (off, off)
        lo, hi = a + p[2], b + p[3]
        if any(_ra(v) and o < hi and o + 4 > lo for o, (v, _) in slots.items()) \
                or d is None and regs.get(RA_SLOT) == RA and lo < 4 and hi > 0:
            return True
    return False


def _ra_step(ins, n, st, out, ctx):
    """(unit rs14, after the audit aud19b: the integrator's rulings A and B) The return address's value through ins
    (not a call or ret: _frame_insn's own), st the state before it, out _frame_insn's after: where ins reads it (a
    register holding RA or RAD, a slot holding it: _acc_ra), each general register it writes holds RAD but where the
    walk made an exact copy (mov, xchg, a pop of its slot; `mov r, [slot]` of the slot's 4 bytes here); a push's slot
    holds the copy (`push dword ptr [esp]`: RA; a part of it, RAD); a `mov` of it into a frame slot is kept there
    (access(): ctx ra_copy); a jump through it, a store of it anywhere else, or an x87 or xmm register it is loaded into
    (places the walk does not follow) make its return not known (ctx ra_bad). (Unit rs15, after the audit aud20b's F:
    the integrator's ruling) The flags it writes from such a value hold it too (the mark RA_FLAGS; the flags are taint
    cells since decision 166), and an instruction reading a flag then reads it: `shl eax, 1; adc ebx, ebx` rebuilds
    it in ebx, and a transfer through that refuses; one defining all five of CF, PF, ZF, SF and OF from no such value
    clears the mark. (Before, this text cited "the Assumptions: a value rebuilt from the status flags, as from
    branches", which held only with RELOCSAFE_NO_TAINT_FLAGS=1; the branches' own is no value either walk follows.)"""
    copy = ctx.pop("ra_copy", None) == n
    d0, regs0, slots0 = st[0], st[1], st[2]
    src = {f for f in (ins.r & GPRSET) - {"esp"} if _ra(regs0.get(f))}
    if ZERO_IDIOM.match(ins.text or ""):
        src = set()
    if RA_FLAGS_ON and "flags" in ins.r and _ra(regs0.get(RA_FLAGS)) and (ins.flm is None or ins.flm[0]):
        src.add(RA_FLAGS)  # ((unit rs15, F) a flag read: a value from the return address the flags may hold)
    if RA_AF_ON and _ra(regs0.get(RA_AF)) and _af_reads(ins):
        src.add(RA_AF)  # ((unit rs16, FA) an AF read: lahf, pushfd)
    mem = [acc for acc in ins.mem if _acc_ra(acc, d0, regs0, slots0, _df_clear(ctx, acc))]
    if not src and not mem:
        drop = set()
        if RA_FLAGS in out[1] and "flags" in ins.w and ins.flm is not None and ins.flm[1] & FL_FIVE == FL_FIVE:
            drop.add(RA_FLAGS)  # ((unit rs15, F) all five defined from no value of it)
        if RA_AF in out[1] and _af_writes(ins)[1]:
            drop.add(RA_AF)  # ((unit rs16, FA) AF defined from no value of it; left undefined, it keeps the mark)
        if drop:
            return (out[0], {k: v for k, v in out[1].items() if k not in drop}) + tuple(out[2:])
        return out
    t, m = ins.text, ins.mnemonic
    if ins.flow in ("jmp", "jcc") and not ins.targets:
        ctx["ra_bad"] = f"`{t}`: a jump through its own return address"
    d, regs, slots, esc = out
    regs, slots = dict(regs), dict(slots)
    exact = None  # (`mov r32, [slot]`, a 4-byte load of a slot holding it: that value)
    if len(mem) == 1 and m in ("mov", "push") and not src and mem[0].hi - mem[0].lo == 4:
        p = place(mem[0], _walk_base(d0, regs0))  # ((unit rs15) the one placing: one slot's 4 bytes exactly)
        if p is not None and p[0] == "at" and p[4]:
            exact = (slots0.get(next(iter(p[1])) + p[2]) or (None,))[0]
            exact = exact if _ra(exact) else None
    for f in (ins.w & GPRSET) - {"esp"}:
        if _ra(regs.get(f)) and m in ("mov", "xchg", "pop"):
            continue  # (an exact copy the walk made)
        if _dead(regs.get(f)) or _framed(regs.get(f)):
            ctx["ra_bad"] = f"`{t}`: its return address joined with a frame address or a mark"
        regs[f] = exact if exact is not None and m == "mov" else RAD
    if m == "pushfd" and d is not None and (RA_FLAGS in src or RA_AF in src):
        slots[d] = (RAD, slots[d][1] if d in slots else frozenset((n,)))  # ((unit rs15, F) the flags pushed)
    elif m == "push" and d is not None and mem:  # (a push of memory: the walk keeps no value for it)
        if d in slots:
            slots[d] = (exact or RAD, slots[d][1])
        else:
            slots[d] = (exact or RAD, frozenset((n,)))
    elif any(acc.write and acc.kind != "fresh" for acc in ins.mem) and not copy:
        ctx["ra_bad"] = f"`{t}`: its return address stored where the walk does not follow it"
    if _ra_x87_cells(ins):
        ctx["ra_bad"] = f"`{t}`: its return address in an x87 or xmm register"
    if RA_FLAGS_ON and "flags" in ins.w:
        regs[RA_FLAGS] = RAD  # ((unit rs15, F) the flags it writes from a value of it: taint cells, decision 166)
    if RA_AF_ON and _af_writes(ins)[0]:
        regs[RA_AF] = RAD  # ((unit rs16, FA) and AF, defined or left undefined from it)
    return (d, regs, slots, esc)


def _ra_dead(out):
    """(unit rs14, A) The state out with the return address's slot forgotten where esp lies above it (d > 0: the slot is
    below esp, dead: Windows x86 has no red zone, an exception's dispatch may overwrite it), so only a write of the value
    again (`pop ecx; ...; push ecx; ret`) makes a ret there return through it."""
    if out is None or out[0] is None or out[0] <= 0 or 0 not in out[2]:
        return out
    slots = dict(out[2])
    del slots[0]
    return (out[0], out[1], slots) + tuple(out[3:])


def _mem_taint(acc, st, ctx):
    """(unit rs6, TD) The taint of what the memory access acc (a read) may load, in the state st before it: the
    tracked slots it may reach (a frame access at a known offset: those it overlaps, and the summary cell where a byte
    of it is in none; any other frame access, by an index or with esp lost: every slot; a pointer that is no frame
    address: the escaped frame's slots, objects only, as access() takes it), the summary cell (all other memory: FD once
    a frame address escaped, esc < INF; a read-only constant none), and its address's own (a mark in its base or index,
    a frame address of unknown offset, a frame address as an index: a value read through it may be a function of its
    bits, a table indexed by them). With TAINT_LOADS off: none, as before (F1's holes)."""
    if not TAINT_LOADS or acc.write or acc.kind in ("const", "fresh", "callee"):
        return None
    d, regs, slots, esc = st[0], st[1], st[2], st[3]
    t = None
    for r, index in ((acc.base, False), (acc.index, True)):
        if r and r != "esp":
            v = regs.get(r)
            t = _t_join(t, DEAD if _dead(v) else FD if v == FD or index and _sp(v) else None)
    summ = FD if esc < INF else None
    # ((unit rs15, after the audit aud20b) place(), the one placing: a frame access at a known offset, a string
    # instruction's through its own register among them; any other frame access, every slot)
    pl = place(acc, _walk_base(d, regs), _df_clear(ctx, acc), _count(regs))
    framed = pl is not None
    base = next(iter(pl[1])) if pl is not None and pl[0] == "at" else None
    if base is not None:
        base, span = base + pl[2], pl[3] - pl[2]
    # (unit rs6, F5: a lenient walk) past a call whose callee may leave a mark in its argument cells, those cells
    # (ctx argdead: frame ranges), where no push since wrote a slot, may hold a mark; past a store of a mark (ctx
    # mem_dead), any memory may
    argdead = ctx.get("argdead", ()) if ctx else ()
    mem_dead = DEAD if ctx and ctx.get("mem_dead") else None
    if framed and base is not None:
        lo, hi = base, base + span
        over = [off for off in slots if off < hi and off + 4 > lo]
        for off in over:
            t = _t_join(t, _slot_taint(slots[off][0]))
        uncovered = [b for b in range(lo, min(hi, lo + 65)) if not any(off <= b < off + 4 for off in over)]
        if hi - lo > 64 or uncovered:
            hit = any(a0 < hi and lo < a1 and (hi - lo > 64 or any(a0 <= b < a1 for b in uncovered))
                      for a0, a1 in argdead)
            t = _t_join(t, summ, mem_dead, DEAD if hit else None)
    elif framed:
        for v, _ in slots.values():
            t = _t_join(t, _slot_taint(v))
        t = _t_join(t, summ, mem_dead, DEAD if argdead else None)
    elif esc < INF:
        for off, (v, _) in slots.items():
            if off + 4 > esc:
                t = _t_join(t, _slot_taint(v))
        t = _t_join(t, summ, mem_dead, DEAD if argdead else None)
    else:
        t = _t_join(t, mem_dead)
    return t


def _cell_reads(ins):
    """(unit rs6, TD) The cells ins reads, among those switched on. (Unit rs7) insn_cells', the one reading."""
    return insn_cells(ins).r & _cells_on()


def _cell_writes(ins):
    """(unit rs6, TD) The cells ins writes, among those switched on. (Unit rs7) insn_cells', the one reading."""
    return insn_cells(ins).w & _cells_on()


_cell_scan = {}


def callee_cell_writes(read, addr):
    """(unit rs6, TD) The cells (CELLS) the function at addr may write, by a scan of its code and its callees' (each
    instruction's _cell_writes; a call through a pointer, a call into its own cycle of the call graph, code not
    known: every cell). A cell it never writes keeps its caller's value, and its caller's taint, across a call."""
    key = (read, addr)
    if key in _cell_scan:
        return _cell_scan[key]
    _cell_scan[key] = CELLS  # (recursion: a call back into the cycle, below)
    cyc, succ = scc(read, addr), image_succ(read, addr)
    seen, work, out = {addr}, [addr], set()
    while work:
        a = work.pop()
        ins = image_insn(read, a)[0]
        if ins is None or ins.why_barrier == "not decodable" or len(seen) > 40000:
            out = CELLS
            break
        ins = _walk_insn(ins, read)
        if ins.call:
            out |= CELLS if not ins.targets or ins.targets[0] in cyc else callee_cell_writes(read, ins.targets[0])
        elif ins.flow == "unknown":
            out = CELLS
            break
        else:
            out |= insn_cells(ins).w  # (unit rs7: the one reading; before, its own, which missed the x87-state rows)
        if ins.flow == "jmp" and import_branch(read, ins):
            out = CELLS  # (an import: anything)
            break
        try:
            nx = succ(a, ins)
        except (KeyError, IndexError, ValueError):
            nx = None
        if nx is None:
            if ins.flow != "ret":
                out = CELLS
                break
            continue
        for t in nx:
            if t not in seen:
                seen.add(t)
                work.append(t)
    _cell_scan[key] = frozenset(out)
    return _cell_scan[key]


def _dead_use(ins, n, ctx, why):
    """(unit rs6, TD) A use of a mark the walk refuses, met by _frame_marks (a store of a value that may hold one): the
    strict walk fails (FrameInfo.dead_read), a lenient one gives up or, on a path that reaches no ret, ends it."""
    if ctx.get("lenient") is not None:
        if n in ctx["lenient"]:
            if TAINT_LOADS and FAILED_CELLS:
                ctx["mem_dead"] = True  # (unit rs6, F5: a lenient walk goes on, any memory may now hold a mark)
                return True
            return None
        ctx["cut"] = n
        return True
    raise _DeadRead(f"`{ins.text}` stores {why}, which may hold an address of a callee's dead frame (DEAD_LEFT)")


def _frame_marks(ins, n, st, out, ctx):
    """(unit rs4, DEAD_LEFT) The marks after ins (neither a call nor a ret), from the state before (st) and after (out)
    _frame_insn: a register it writes and the walk dropped (no copy, lea or add it follows) holds a callee's mark (DEAD)
    when ins read one as a value (value_reads) or wrote a part of it, else a frame address of unknown offset (FD) when it
    read one, or esp, or wrote a part of one: dfequiv's taint, through arithmetic to the ret (before, `inc eax` dropped
    a frame address and the ret marked nothing: AUD11B_dead_left_derived).
    (Unit rs6, TD, after the audit aud13b's F1 and F4) One taint domain over every place a value lives: what ins reads
    is the general registers it reads as values, the memory it loads (_mem_taint: a tracked slot's value, the summary
    cell, the address's own taint) and the cells it reads (_cell_reads: xmm, x87 positions, status word, flags); what
    it writes takes their join: a general register as above, an xmm register (joined with its old taint where the write
    keeps bits of it), the x87 positions it writes (_x87_effect), the status word, the flags, and memory: a value that
    may hold a mark stored anywhere fails the walk (as a push or `mov` store of a marked register did), one that may
    be a frame address stored in a tracked slot by a push is that slot's, anywhere else it goes to the summary cell (an
    escape: esc). A missed path is then an over-approximation: a load from memory, a copy through xmm (F4) or the x87
    stack carries the taint. Returns None where a lenient walk gives up."""
    pre, regs = st[1], dict(out[1])
    vals = value_reads(ins)
    if ZERO_IDIOM.match(ins.text) and DEAD_LEFT and ZERO_CLEARS:
        vals = set()  # (unit rs7) `xor eax, eax`, `sub al, al`: the value written is 0, whatever the register held
    reads_mark = any(_reads_mark(ins, g, pre.get(g)) for g in vals)
    reads_fd = "esp" in vals or any(_framed(pre.get(g)) for g in vals)
    loaded = _t_join(*[_mem_taint(acc, st, ctx) for acc in ins.mem if not acc.write])
    cells = _cell_reads(ins)
    tin = _t_join(loaded, *[pre.get(c) for c in cells])
    reads_mark = reads_mark or _dead(tin)
    reads_fd = reads_fd or _framed(tin)
    for f in (ins.w & GPRSET) - {"esp"}:
        if f in regs:
            continue
        written = frozenset(q for g, q in ins.pw if g == f)
        part = not ALLPARTS <= written
        # (unit rs5, PM) a partial write of a marked register clears the parts it writes, of a value that holds no
        # mark: the others keep theirs (before, the whole register stayed marked); a value read of a marked part, or
        # a frame address in what it reads or keeps, marks it whole
        left = (_dead_parts(pre.get(f)) - written if PART_MARKS else ALLPARTS) if part and _dead(pre.get(f)) \
            else frozenset()
        fd = reads_fd or part and _framed(pre.get(f))
        if reads_mark or left and fd:
            regs[f] = DEAD
        elif left:
            regs[f] = _mark(left)
        elif fd:
            regs[f] = FD
    on = _cells_on()
    t_all = DEAD if reads_mark else FD if reads_fd else None
    # the cells it writes, by insn_cells (unit rs7: the one reading every scan takes too): each takes the join of what
    # ins reads, and its old taint where the write may leave part of it (keep)
    c = insn_cells(ins)

    def put(cell, v):
        if v is None:
            regs.pop(cell, None)
        else:
            regs[cell] = v
    for w in c.w & on & set(XMM_CELLS):
        put(w, _t_join(t_all, pre.get(w) if w in c.keep else None))
    if TAINT_X87 and DEAD_LEFT and set(ST_CELLS) & c.w:
        eff = c.eff
        stk = [pre.get(q) for q in ST_CELLS]
        free = pre.get("stfree")
        if c.state in ("save", "init"):
            # the stack emptied: each register's contents stay, free (fnsave stored them first: memory, below)
            free, stk = _t_join(free, *stk), [None] * 8
        elif c.state in ("rstor", "ldenv") or eff is None:
            # every register from what it reads (frstor's and fldenv's memory; fldenv's tag word: any register's old
            # contents, free ones too, in any position; an x87 instruction _x87_effect does not know: any position's)
            v = _t_join(t_all, *stk, free) if c.state != "rstor" else t_all
            free, stk = v if c.state else _t_join(v, free), [v] * 8
        else:
            _, pops, pushes, wrote, rot = eff
            if ins.mnemonic == "fxch":
                o = [q for q in eff[0] if q] or [1]
                stk[0], stk[o[0]] = stk[o[0]], stk[0]
            elif ins.mnemonic in ("ffree", "ffreep"):
                for kind, w, _ in ins.xops:
                    if kind == "reg" and re.fullmatch(r"st\(\d\)", w or ""):
                        free = _t_join(free, stk[int(w[3])])  # (its contents stay: free)
                        stk[int(w[3])] = None
            elif rot:
                stk = stk[1:] + stk[:1] if rot > 0 else stk[-1:] + stk[:-1]
            else:
                free = _t_join(free, *stk[:pops])  # (a popped register's contents stay, free: fnsave stores them)
                stk = stk[pops:] + [None] * pops  # a popped register is empty: a read of it gives the indefinite
                stk = [None] * pushes + stk[:8 - pushes]
                for q in wrote:
                    stk[q] = t_all
        for q, v in zip(ST_CELLS, stk):
            put(q, v)
        if "stfree" in on:
            put("stfree", free)
    if "fdp" in c.w and "fdp" in on:
        if c.fdp:
            # (unit rs7, after the audit aud14b) the data pointer takes its memory operand's address: a frame address
            # through esp or a register holding one, a mark through a marked register (AUD14B_dead_left_fdp)
            v = None
            for kind, what, _ in ins.xops:
                if kind == "mem":
                    for r_ in what:
                        if r_ in REG_PART:
                            g = REG_PART[r_][0]
                            v = _t_join(v, FD if g == "esp" else DEAD if _dead(pre.get(g)) else
                                        FD if _framed(pre.get(g)) else None)
            put("fdp", v)
        else:
            put("fdp", t_all if c.state in ("rstor", "ldenv") else None)  # (fnsave, fninit: cleared)
    if "fip" in c.w and "fip" in on:
        # (unit rs11) the instruction pointer: the instruction's own address (no frame address), kept where a control
        # instruction may leave it; from memory by frstor and fldenv; cleared by fnsave and fninit
        put("fip", t_all if c.state in ("rstor", "ldenv") else pre.get("fip") if "fip" in c.keep else None)
    for w in c.w & on & ({"fsw"} | set(FLAG_CELLS) | set(CONTROL_CELLS)):
        # the condition codes a function of what it reads, the exception flags sticky: the old word's taint stays;
        # a flag it leaves keeps its value: the old taint stays (keep); fldcw's word from memory (whole)
        put(w, _t_join(t_all, pre.get(w) if w in c.keep else None))
    # memory it writes
    stores = [acc for acc in ins.mem if acc.write and acc.kind not in ("callee",)]
    esc = out[3]
    slots = out[2]
    if stores and not ins.call:
        t = t_all
        for acc in stores:
            for r, index in ((acc.base, False), (acc.index, True)):
                if r and r != "esp" and acc.kind != "fresh":
                    v = pre.get(r)
                    t = _t_join(t, FD if v == FD or index and _sp(v) else None)
        if _dead(t) and DEAD_LEFT and (TAINT_LOADS or _cells_on()):
            # (the store of a marked register itself: _frame_insn's own refusal, before this)
            if _dead_use(ins, n, ctx, "a value derived from memory or a cell (xmm, x87, flags)") is None:
                return None
            if ins.mnemonic in ("push", "pushfd") and out[0] is not None:
                slots = dict(slots)  # (a lenient walk that goes on: the pushed slot holds the mark)
                old = slots.get(out[0])
                slots[out[0]] = (DEAD, old[1] if old else frozenset((n,)))
        elif _framed(t):
            if ins.mnemonic in ("push", "pushfd") and out[0] is not None:
                slots = dict(slots)
                old = slots.get(out[0])
                if not (old and _framed(old[0])):
                    slots[out[0]] = (FD, old[1] if old else frozenset((n,)))
            else:
                esc = _escaped(esc, None, ctx, args=False)  # (the summary cell: a frame-derived value in memory)
    return (out[0], regs, slots, esc) + tuple(out[4:])


# (unit rs5) the instructions a lenient walk follows past a load through a callee's mark: each reads memory only, and
# writes a general register and the status flags, nothing else. (Unit rs6, after the audit aud13b: rs5's list had push
# too, which _lenient_use never reached, as a push writes its slot, a memory write it refuses: removed)
LENIENT_LOADS = frozenset(("mov", "movzx", "movsx", "cmp", "test", "add", "sub", "and", "or", "xor", "adc", "sbb",
                           "imul"))


def _lenient_use(ins, dead, ctx):
    """(unit rs5, a lenient walk: DEAD_FAILED's precise form) May the walk go on past ins, which uses a callee's mark (a
    register in dead) in a way the walk refuses? Only where ins reads memory through the mark and does nothing else
    with it: no call, barrier or esp write but a push's, no memory write, no mark stored or pushed, a mnemonic of
    LENIENT_LOADS with a memory operand; what it loads is then taken for a mark (ctx "taint": its written registers, a
    push's slot). Any other use: no (the lenient walk gives up, and the scan's answer stands). The use is not taken for
    safe: a lenient walk's result is only where its function may leave a dead-frame address, never its facts.
    (Unit rs6, F5) Also a store of a mark (`mov [mem], reg`, `push reg`), not through one, with TAINT_LOADS: it goes on,
    taking every later load from memory but a tracked slot for a mark (ctx "mem_dead"; a pushed slot holds the mark
    itself), as the cells may now hold one; before, it gave up, and rs4's scan said "may" for every cell up the call
    graph (F5's cascade)."""
    addr_regs = {r for acc in ins.mem for r in (acc.base, acc.index) if r}
    if TAINT_LOADS and FAILED_CELLS and not ins.call and not ins.barrier and ins.flow is None \
            and ins.mnemonic in ("mov", "push") and not (dead & addr_regs) and dead & value_reads(ins) \
            and all(acc.write for acc in ins.mem) and len(ins.mem) == 1 and ins.mem[0].kind != "callee":
        ctx["mem_dead"] = True
        return True
    if ins.call or ins.barrier or ins.flow is not None or ins.mnemonic not in LENIENT_LOADS or not ins.mem:
        return False
    if any(acc.write for acc in ins.mem):
        return False  # a store through the mark
    if "esp" in ins.w:
        return False
    if not dead & {r for acc in ins.mem for r in (acc.base, acc.index) if r}:
        return False
    ctx["taint"] = True
    return True


def _frame_insn(ins, n, st, ctx, read, esp_after, depth):
    """The state after ins (node n), or None when ins is not modelled."""
    ins = _walk_insn(ins, read)
    d, regs, slots, esc = st[0], dict(st[1]), dict(st[2]), st[3]
    m, t = ins.mnemonic, ins.text
    if ins.flow in ("unknown", "data"):
        return None
    dead = {f for f, v in regs.items() if _dead(v)}
    if dead and ins.flow != "ret":
        # (unit rs3, DEAD_LEFT) a register holding an address of a callee's dead frame: a call whose callee may read
        # it (or through it). (Unit rs4) Any other use only where it may reach memory: an access through it (with an
        # offset it reaches any byte, the live frame too: RS2_xe_ret_frame), a store of it (a push too), esp loaded
        # from it, a barrier reading it; a computation in registers carries the mark to what it writes
        # (_frame_marks), a value read (a compare, a test) is none. Before, any read or partial write failed the walk,
        # so a callee that only tested it failed and left no mark (AUD11B_dead_left_two_levels).
        if ins.call:  # its callee's reads (a call's own pr is every register), and the registers its operand names
            # ((unit rs5, rule C) mark_live_in; an import reads none: decision 164)
            touched = set(mark_live_in(read, ins.targets[0]) if not cycle_callee(ins.targets[0]) else GPRSET) \
                if ins.targets else set() if import_branch(read, ins) else {"ecx", "edx"}
            touched |= operand_regs(ins)
            # (unit rs6, TD) and its cells: any xmm register, x87 position or the status word (no callee's reads of
            # them are known), the flags where it may read one (callee_flags)
            touched |= _callee_cells(read, ins)
        else:
            vals = value_reads(ins)
            touched = {r for acc in ins.mem for r in (acc.base, acc.index) if r}
            if any(acc.write for acc in ins.mem) or "esp" in ins.w:
                # (unit rs5, PM) a value stored or pushed: a mark only where it reads a marked part (`mov word ptr
                # [esi], ax` after `mov ax, ...` stores no bit of the mark left in eax's upper half)
                touched |= {g for g in vals
                            if g in touched or _reads_mark(ins, g, regs.get(g)) or not _dead(regs.get(g))}
            if ins.barrier:
                touched |= ins.r & GPRSET
        if dead & touched:
            if ctx.get("lenient"):
                if not _lenient_use(ins, dead, ctx):
                    if n in ctx["lenient"]:
                        return None  # (unit rs5) a use the lenient walk does not follow: no lenient result
                    ctx["cut"] = n  # (unit rs5) on a path that reaches no ret: it leaves nothing at one
            else:
                raise _DeadRead(f"`{t}` uses {', '.join(sorted(dead & touched))}, which may hold an address of a "
                                f"callee's dead frame (DEAD_LEFT: its callee's FrameInfo.dead_left)")
    ops = t.split(" ", 1)[1].split(", ") if " " in t else []
    used = ctx["used"]

    def saved(off):
        v = slots[off][0]
        # (unit rs14) and a slot holding the return address: the saved-slot exemption is keyed on the slot's value,
        # and names the return address with the saved registers (the Assumptions)
        return v is not None and (v[0] == "in" and v[1] in CALLEE_SAVED or _ra(v))

    def mark(lo, hi, objects_only=False):
        for off, (_, src) in slots.items():
            if off < hi and off + 4 > lo and not (objects_only and saved(off)):
                used.update(src)

    def clobber(lo, hi, objects_only=False, exact=False, keep_ra=False):
        """A store that may reach [lo, hi): the slots it overlaps are forgotten. Unless it
        certainly rewrites a slot's four bytes (exact: a store to [lo, hi) itself, and the slot
        within it), the pushed value may survive in part or whole and be read later without
        being seen: the slot's pushes are marked used (round 5, the fourth audit's D: a byte
        store into a saved slot, then a dword load of it)."""
        for off in [o for o in slots if o < hi and o + 4 > lo and not (objects_only and saved(o))
                    and not (keep_ra and _ra(slots[o][0]))]:
            if not (exact and lo <= off and off + 4 <= hi):
                used.update(slots[off][1])
            del slots[off]

    def param(hi):
        if ctx["params"] is not None:
            ctx["params"] = None if hi == INF else max(ctx["params"], hi - 4)

    def escape(off, args=None):
        nonlocal esc
        esc = _escaped(esc, off, ctx, args)  # (the one rule: the whole frame, under ESCAPE_WHOLE)

    def region_ok(x):
        """Does the offset x lie in a known region: the entry frame (at or above the and's d)
        or the aligned one (at or below its origin)? Always, in a frame with no `and esp`."""
        return ctx.get("aligned") is None or x is None or x <= ALIGNED or x >= ctx["aligned"]

    def frame_of(reg):
        if reg == "esp":
            return d
        v = regs.get(reg)
        return v[1] if _sp(v) else None

    def below_origin(base, index, hi):
        """Round 9's O: does [base + index*s + disp] lie below the aligned origin A at index 0 (hi:
        disp + its size), with base a frame address and index none? Then it is in an object of the
        aligned region, which lies below A (the entry frame's objects, the arguments, the saves and
        the return address are above it), and by C's object model every byte the access or the
        pointer reaches is below A: no argument. (Before, such an indexed access or address was
        one of anywhere, an argument too, so the function's arguments were not known and its
        callers forgot every slot above esp at the call: `rep movsd` from a buffer at [esp + 0x10]
        into [edi], 0x5aafe0; `lea esi, [esp + edx*4 + 0x40]`, 0x4a3ca0.)"""
        b = frame_of(base) if base else None
        return ctx.get("aligned") is not None and b is not None and b < ALIGNED // 2 and b + hi <= ALIGNED \
            and not (index and (index == "esp" or _sp(regs.get(index))))

    def access(acc):
        """A memory access: the frame bytes it may touch, marked or clobbered. (Unit rs15, after the audit aud20b:
        the integrator's rulings S and E) Placed by place(), the one placing both walks read: a frame access at a
        known offset through esp or any register holding a frame address (a string instruction's through its own
        register too, a rep's from its start up: S; an es:, ds:, ss: or cs: override flat: E); one of frame objects
        only (an index, a bit string's register offset); one anywhere (esp lost). Before, a string instruction's
        access through a frame address was one of frame objects only, so `mov edi, esp; stosd` wrote the return
        address's slot unseen (AUD20B_rs_str_stos_arg), and an es: override's too (AUD20B_es_saved_slot)."""
        pl = place(acc, _walk_base(d, regs), _df_clear(ctx, acc), _count(regs))
        objects = exact = False
        if pl is not None:
            if pl[0] == "at":
                base = next(iter(pl[1]))
                lo, hi, exact = base + pl[2], base + pl[3], pl[4]
                if ctx.get("aligned") is not None and lo < ALIGNED // 2 and hi > ALIGNED:
                    # Round 9's F: at or above the aligned origin A, which lies at most mask bytes
                    # below esp0 + a (a: the and's d): the byte A + c is the entry frame's
                    # esp0 + a - mask + c .. esp0 + a + c. The part below A is the aligned region's.
                    a, k = ctx["aligned"], ctx["aligned_mask"]
                    op = clobber if acc.write else mark
                    if lo < ALIGNED:
                        op(lo, ALIGNED, **({"exact": exact} if acc.write else {}))
                    elo, ehi = a - k + max(lo - ALIGNED, 0), a + (hi - ALIGNED)
                    op(elo, ehi)
                    if ehi > 0:
                        param(ehi)
                    return
                if not (region_ok(lo) and region_ok(hi - 1) and (hi <= ALIGNED + 0 or lo > ALIGNED)):
                    lo, hi, exact = -INF, INF, False  # between the regions: anywhere
            else:
                # indexed (an element of a frame array), a bit string's register offset: a frame object, which a
                # saved callee-saved register's slot is not (C's object model; MSVC allocates frame space by sub esp
                # or by pushing eax, ecx or edx); esp lost: anywhere
                lo, hi, objects = -INF, INF, pl[0] == "objects"
                if acc.kind in ("ptr", "str") and below_origin(acc.base, acc.index, acc.hi):
                    hi = ALIGNED  # round 9's O: an object of the aligned region
            if hi > 0:
                param(hi)
        elif esc < INF and acc.kind not in ("fresh", "callee", "static", "const", "tib"):
            lo, hi, objects = esc, INF, True  # a pointer may reach the escaped frame's objects
        else:
            return
        if acc.write:
            clobber(lo, hi, objects, exact)
            if RA_SLOT in regs and not objects and lo < 4 and hi > 0 and not (
                    exact and (lo, hi) == (0, 4) and m == "mov" and len(ops) == 2 and regs.get(ops[1]) == RA):
                del regs[RA_SLOT]  # ((unit rs14) esp not known: a store that may reach its return address's slot)
            if RA_HOME and exact and hi - lo == 4 and m == "mov" and len(ops) == 2 and ops[1] in GPRS \
                    and _ra(regs.get(ops[1])):
                slots[lo] = (regs[ops[1]], frozenset())  # (unit rs14, A) its return address stored in a frame slot
                ctx["ra_copy"] = n  # (_ra_step: a copy the walk follows)
        else:
            mark(lo, hi, objects)

    # registers read as values (not as an address, a copy or a lea): a frame address escapes
    def framed_reg(p):
        # (unit rs2, after the audit aud8b's SUB16) by any of its names: `mov dx, sp` reads 16 bits of esp, which
        # with other bits (an argument's upper half) make the address again; before, only the 32-bit names counted
        f = REG_PART[p][0] if p in REG_PART else None
        return f is not None and (f == "esp" or _sp(regs.get(f)))

    def read_of(p):
        """The offset a read of register name p escapes: its frame address's for the 32-bit name, None (the whole
        frame and every argument: bits of the address) for a part of it."""
        return frame_of(p) if p in GPRS else None
    # (unit rs2, after the audit aud8b's XE) the copies the walk follows: mov of two 32-bit registers, and xchg of two
    # but esp (the walk's xchg branch); `xchg eax, esp` (the branch for esp loaded from a value) left the old esp in
    # eax unseen, as no read of it: now each register it names is read as a value (A8B_xchg_esp). A part of a
    # register (SUB16: `mov dx, sp`, `add ax, 4`, `lea ax, [esp + 4]`) is no copy the walk follows either.
    whole_regs = not any(o in REG_PART and o not in GPRS for o in ops)
    simple = (m == "push") or (m == "lea" and bool(ops) and ops[0] in GPRS) \
        or (m == "mov" and not any("[" in o for o in ops) and whole_regs) \
        or (m == "xchg" and not any("[" in o for o in ops) and "esp" not in ops and whole_regs) \
        or (m in ("add", "sub") and len(ops) == 2 and ops[0] in GPRS and re.fullmatch(IMM, ops[1]) is not None)
    if m in ("mov", "xchg") and any("[" in o for o in ops):
        for o in ops:
            if framed_reg(o):
                escape(read_of(o))  # a frame address stored
    elif m == "lea" and not simple:
        if any(framed_reg(x) for x in REG_TOKEN.findall(ops[-1] if ops else "")):
            escape(None)  # (SUB16) part of a frame address computed (`lea ax, [esp + 4]`)
    elif not simple and not (ZERO_IDIOM.match(t) and ZERO_CLEARS):
        # ((unit rs7) a zero idiom reads no value of its register: a frame address there is dropped, not escaped)
        bare = [p.strip() for p in re.sub(r"\[[^\]]*\]", "", ",".join(ops)).split(",")] if ops else []
        for k, p in enumerate(bare):
            if framed_reg(p) and not (k == 0 and p == "esp" and m == "and"):
                escape(read_of(p))
    if d is None and len(ops) in (1, 2) and ops[-1] == "esp" and (m == "push" or m == "mov" and ops[0] in GPRS):
        # H1 (unit rs1): esp copied where the walk has lost it (d not known) is an address in the frame
        # the walk cannot follow, which a later `mov esp, ebp` may make known again: anywhere
        escape(None)
    # (unit rs2, XE's family) a frame address in a register the instruction reads without naming it, other than as
    # its memory operand's base or index (an access, which the walk follows) or esp as the stack pointer (push, pop,
    # call, ret, leave): cdq's and cwd's eax, xlatb's al, cmpxchg's accumulator, sahf's ah, jecxz's and a rep
    # prefix's ecx, cpuid's eax and ecx (the walk's barrier branch below has none decoded); a call's registers are
    # its callee's (below); leave's ebp the walk follows. cmpxchg8b reads all four of edx:eax and ecx:ebx as values,
    # its base among them (`cmpxchg8b [ecx]` stores ecx; RS2_xe_cmpxchg8b_base); the others that read their base as
    # a value too write it (mul's, div's, cmpxchg's eax: a derived write, below)
    implicit = {"eax", "ecx"} if m == "cpuid" else {"eax", "ebx", "ecx", "edx"} if m == "cmpxchg8b" else \
        set() if ins.call or m == "leave" else \
        (ins.r & GPRSET) - {"esp"} - operand_regs(ins) \
        - {r for acc in ins.mem for r in (acc.base, acc.index) if r}
    for f in sorted(implicit):
        if _sp(regs.get(f)):
            # (SUB16) a part of it read (xlatb's al, sahf's ah, cwd's ax): bits of the address, the whole frame
            escape(regs[f][1] if m == "cpuid" or {(f, q) for q in (0, 1, 2)} <= ins.pr else None)
    if ins.barrier and ins.flow is None:
        if m == "leave":
            pass
        elif ins.x87 in ("save", "rstor", "stenv", "ldenv", "init") and DEAD_LEFT and TAINT_X87:
            # (unit rs7, after the audit aud14b) the x87 state as a block: its memory operand an access as any other
            # (fnsave's and frstor's 108 bytes, fnstenv's and fldenv's 28: the row's msize), its cells by insn_cells
            # (_frame_marks); no general register. Before, refused: a function with one left only rs4's scan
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
            mk = regs.get(ESP_OPAQUE)
            # ((unit rs14) esp not known, nor at or below its entry value: the push may write the slot; with
            # RELOCSAFE_ESP_ASSUMED=1, esp assumed within its bound, as before)
            if RA_SLOT in regs and ESP_SCOPE and not (mk and all(hi <= 0 for _, hi in mk[1])):
                del regs[RA_SLOT]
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
        argcells = False
        # ((unit rs14) esp not known: its return address's slot kept across the call where the callee's arguments are
        # not known from its code, no more than its caller pushed: E's bound, as below)
        ra_kept = regs.get(RA_SLOT) == RA and (not ins.targets or cycle_callee(ins.targets[0])
                                               or finfo(read, ins.targets[0], depth + 1).params is None)
        if RA_HOME and not ins.targets and (any(_ra(regs.get(r)) for r in operand_regs(ins)) or any(
                not acc.write and (_acc_ra(acc, d, regs, slots, _df_clear(ctx, acc)) or acc.base == "esp" and d is None)
                for acc in ins.mem)):
            # (unit rs14, after the audit aud19b's AUD19B_rs_call_ret_slot: the integrator's ruling B) a call through its
            # own return address (`call dword ptr [esp]`, `mov eax, [esp]; call eax`) runs its caller's code after the
            # call, no function's entry: not the assumption's case of a callee through a pointer
            ctx["ra_bad"] = f"`{t}`: a call through its own return address"
        for acc in ins.mem:
            access(acc)
        if ins.targets:
            if cycle_callee(ins.targets[0]):
                ci, reads = FrameInfo(), GPRSET - {"esp"}  # a call into the cycle being walked (round 10)
            else:
                ci = finfo(read, ins.targets[0], depth + 1)
                reads = callee_live_in(read, ins.targets[0])
                if RA_HOME and not ret_known(read, ins.targets[0], depth + 1):
                    # (unit rs14, after the audit aud19b's AUD19B_rs_ret_slot_write: A) a callee that may return
                    # elsewhere than its return address: the code after the call need not run next (a call into the
                    # cycle being walked: ret_known takes the whole cycle, by induction)
                    ctx["ra_bad"] = f"`{t}`: its callee's return is not known ({_ret_why(read, ins.targets[0])})"
            pres, params, pop = ci.preserved, ci.params, ci.ret_n
            if DEAD_LEFT and (any(isinstance(x, tuple) for x in ci.dead_left)
                              or not ci.ok and not cycle_callee(ins.targets[0])
                              and failed_arg_cells(read, ins.targets[0])):  # (unit rs6, F5: a failed one's too)
                if ctx.get("lenient") is not None:
                    if n not in ctx["lenient"]:
                        ctx["cut"] = n  # (unit rs5) on a path that reaches no ret: it leaves nothing at one
                        return st
                    if d is None or not (TAINT_LOADS and FAILED_CELLS):
                        return None  # (no lenient result, as before)
                    # (unit rs6, F5) a lenient walk goes on past it: what it loads from the callee's argument cells
                    # (below: [esp, esp + n) at the call, n as the clobber below takes it), where the callee may have
                    # left a mark, and from any place in the frame it cannot locate, is taken for a mark (_mem_taint's
                    # argdead); its arguments' slots are forgotten as at any call. Before, it gave up, and its
                    # function's failed walk said "may" to its own callers through rs4's scan: a cascade up the call
                    # graph (sprintf's helpers to every caller of sprintf)
                    argcells = True
                else:
                    raise _DeadRead(f"`{t}`: its callee may leave an address of its dead frame in its argument cells "
                                    f"(DEAD_LEFT)")
            if params is None and pop:
                # Round 7, A: a callee that pops n bytes reads and writes only those arguments
                # (the assumption's "n from its code: the bytes it pops"), also where its own
                # walk lost track of its frame (an aligned one, `and esp, -16`)
                params = pop
            elif params is None and pop == 0 and n in ctx["cleanup"]:
                # Round 9's C: a caller-cleans callee (it pops nothing) whose walk cannot bound
                # what it reads above its return address (an indexed access, a string copy of a
                # frame buffer) reads and writes only the n bytes the `add esp, n` right after
                # the call removes (the assumption's "for a caller-cleans call the add esp, n
                # right after it"), as for an indirect call
                params = ctx["cleanup"][n]
        else:
            # an indirect callee: its stack arguments are the n bytes it pops (a callee-cleans
            # convention has a fixed argument list), or for a caller-cleans call those the
            # `add esp, k` after it removes (the last pushed go first); else any slot above esp
            reads, pres, pop = {"ecx", "edx"}, CALLEE_SAVED, None
        if pop is None and (not ESP_SCOPE or not ins.targets):
            # how far it moves esp: from the code after it (_infer_esp); (unit rs9, ESP_SCOPE) only for a callee the
            # check cannot read (through a pointer, an import): a direct one with no pop lost esp in code it reads
            _unknown(ctx, n, d)
            if d is not None and n in esp_after:
                pop = esp_after[n] - d
        if not ins.targets:
            params = pop if pop else ctx["cleanup"].get(n)
        if argcells:
            hi = INF if params is None or not region_ok(d + params - 1) else d + params
            ctx["argdead"] = ctx.get("argdead", frozenset()) | {(d, hi)}
        # (unit rs5, decision 163) is it given a frame address: in a register it may read, in a slot of its stack
        # arguments (where esp is lost, any slot), or through memory (any escaped one)
        given = DEAD_LEFT and CALLEE_DERIVED and (
            any(_framed(regs.get(f)) for f in reads) or esc < INF or
            any(_framed(v) for off, (v, _) in slots.items()
                if d is None or off >= d and (params is None or off < d + params)) or
            any(_framed(regs.get(c)) for c in _callee_cells(read, ins)))  # (unit rs6, TD: a cell it may read)
        st_before = _t_join(*[regs.get(c) for c in ST_CELLS]) if TAINT_X87 and DEAD_LEFT else None
        # (unit rs14, A) is it handed the return address: a register it may read, or a slot of its stack arguments (where
        # they are not known, no more than its caller pushed: below the entry esp)
        ra_handed = RA_HOME and (any(_ra(regs.get(f)) for f in reads) or d is not None and any(
            _ra(v) for off, (v, _) in slots.items()
            if off >= d and (off < 0 if params is None or not region_ok(d + params - 1) else off < d + params))
            or RA_FLAGS_ON and _ra(regs.get(RA_FLAGS))  # ((unit rs15, F) the flags, which a callee may read)
            or RA_AF_ON and _ra(regs.get(RA_AF)))  # ((unit rs16, FA) and AF: decision 151 is a read across a call)
        for f in reads:
            if _sp(regs.get(f)):
                escape(regs[f][1])
        if _framed(regs.get("fdp")) and "fdp" in _callee_cells(read, ins):
            # (unit rs7) the data pointer holds a frame address (an x87 operand's, which the walk follows as an access,
            # no escape) and the callee may store it (fnstenv, fnsave): the frame escapes
            escape(None)
        if d is None:
            for _, src in slots.values():
                used.update(src)
            slots.clear()
        else:
            top = INF if params is None or not region_ok(d + params - 1) else d + params
            mark(d, top)
            # (unit rs14, A) where its arguments are not known (every slot above esp), a slot holding the return address
            # is kept: a callee reads and writes only its own stack arguments, no more than its caller pushed (never the
            # caller's return address: E's bound, as for its pops), and its accesses through a pointer reach frame
            # objects only (the saved-slot exemption); where they are known from its code, they may cover it
            clobber(d, top, keep_ra=top == INF)
            # the callee's frame and the return address: below esp, dead (Windows x86 has no red
            # zone: nothing reads below esp, which an exception's dispatch may overwrite)
            clobber(-INF, d, exact=True)
        if esc < INF:
            mark(esc, INF, True)
            clobber(esc, INF, True)
        must = set(callee_overwrites(read, ins.targets[0])) if ins.targets and not cycle_callee(ins.targets[0]) \
            else set()
        for f in list(regs):
            if f not in pres:
                if _sp(regs[f]):
                    # H1 (unit rs1): a frame address the callee does not read (else it escaped above)
                    # nor is shown to keep: it may leave it there, so the code after the call may
                    # still store through it (CS_rs1_lost_at_call)
                    escape(regs[f][1])
                if DEAD_LEFT and DEAD_KEPT and (_dead(regs[f]) or _framed(regs[f])) and \
                        not (f in must and f not in reads):
                    # (unit rs4) a callee that need not write it may leave it: still a mark, or a frame address of
                    # unknown offset (before, dropped, so a ret after it marked nothing)
                    regs[f] = DEAD if _dead(regs[f]) else FD
                else:
                    del regs[f]
        if given:
            # (unit rs5, decision 163) what it hands back may be derived from the frame address it was given (`mov eax,
            # ecx`; a pointer loaded from a frame object): every register it does not preserve, FD (a mark stays one);
            # a failed callee's preserved ones by its lenient walk kept (DERIVED_LENIENT: such a register holds its
            # value from before the call, which the loop above judged)
            keep = set(pres)
            if DERIVED_LENIENT and ins.targets and not cycle_callee(ins.targets[0]) and not ci.ok:
                keep |= lenient_preserved(read, ins.targets[0])
            cw = _cells_on() & (callee_cell_writes(read, ins.targets[0]) if ins.targets
                                and not cycle_callee(ins.targets[0]) else CELLS)
            for f in (GPRSET - {"esp"} - keep) | cw:  # (unit rs6, TD: the cells it may write)
                if not _dead(regs.get(f)):
                    regs[f] = FD
        if DEAD_LEFT:
            # (unit rs3) an address of its dead frame: a use of it that may reach memory fails the walk. (Unit rs4) A
            # callee whose walk fails, by callee_dead_regs: before, none (AUD11B_dead_left_failed_walk). A wild one's
            # dead_wild by this walk's esp after the call: below it, dead (AUD11B_dead_left_wild_ret_slot). With
            # DEAD_UNREAD, an indirect callee's eax, ecx and edx, a cycle member's by callee_dead_regs.
            new = set()
            if ins.targets and not cycle_callee(ins.targets[0]):
                if ci.ok:
                    new = {f for f in ci.dead_left if isinstance(f, str)}
                    for f, off in ci.dead_wild.items():
                        if pop is not None:
                            if off < 4 + pop:
                                new.add(f)
                        elif ctx["strict"]:
                            new.add(f)
                        else:
                            ctx["pending"] = True
                            regs.pop(f, None)
                elif DEAD_FAILED:
                    new = failed_dead_regs(read, ins.targets[0])
            elif DEAD_UNREAD:
                new = callee_dead_regs(read, ins.targets[0]) if ins.targets \
                    else {"eax", "ecx", "edx"} | _unread_cells()  # ((unit rs8) decision 170: no control word)
            for f in new:
                regs[f] = DEAD
            if ESP_GIVEN and ins.targets and not cycle_callee(ins.targets[0]) and ci.ok:
                # (unit rs6, F2) its caller's frame address it hands back (its sp value at or above its entry esp): this
                # walk's own (esp at the call - 4 + the callee's offset), or FD where not known (an escape)
                for f, off in ci.live_left.items():
                    if f in new:
                        continue
                    x = None if off is None or d is None else d - 4 + off
                    if x is not None and region_ok(x):
                        regs[f] = ("sp", x)
                    else:
                        regs[f] = FD
                        escape(None)
                if pop is not None:
                    for f, off in ci.dead_wild.items():
                        if off >= 4 + pop and f not in new:  # (a wild exit's address above its caller's esp)
                            regs[f] = FD
                            escape(None)
            if st_before or any(c in new for c in ST_CELLS):
                # (unit rs6, TD) the x87 stack by position: the callee may push or pop, so each position may hold any
                # value one held before the call, or one it left
                # ((unit rs15) tx: before, t, the line's text, which the messages below then printed as a taint)
                tx = DEAD if any(c in new for c in ST_CELLS) else _t_join(st_before, *[regs.get(c) for c in ST_CELLS])
                for c in ST_CELLS + (("stfree",) if "stfree" in _cells_on() else ()):
                    regs[c] = _t_join(tx, regs.get(c))  # (unit rs7: a register it pops or frees keeps its contents)
            if not ins.targets and CELL_CONVENTION and (st_before is None or not CONVENTION_CALLER):
                # (the calling convention, CELL_CONVENTION) the x87 stack is empty at a call and at the return but for
                # a float result in st0: a callee whose code is not known leaves the other positions empty. (Unit rs7,
                # after the audit aud14b) the convention's other half is the caller's, whose code the walk reads: only
                # where no position holds a value of this function's that may be a mark at the call (st_before; a
                # position the walk takes for nothing is empty or holds a value with no mark, which the callee cannot
                # read, decision 167, nor move); where one does, the call keeps every position's mark, its own
                # (DEAD_UNREAD's) and the old ones (AUD14B_cells_convention_below: before, dropped whatever F pushed)
                for c in ST_CELLS[1:]:
                    regs.pop(c, None)
        if RA_HOME and ra_handed:
            # (unit rs14, A) a callee handed its return address (in a register it reads, or in its stack arguments: a
            # copy, which the ruling allows) may hand it back in any register it does not preserve
            for f in (GPRSET - {"esp"}) - set(pres):
                if _dead(regs.get(f)) or _framed(regs.get(f)):
                    ctx["ra_bad"] = f"`{t}`: its callee is handed its return address and may leave a frame address"
                regs[f] = RAD
            if RA_FLAGS_ON:
                regs[RA_FLAGS] = RAD  # ((unit rs15, F) and in the flags it leaves)
            if RA_AF_ON:
                regs[RA_AF] = RAD  # ((unit rs16, FA) AF too)
        if d is None or pop is None:
            for _, src in slots.values():
                used.update(src)
            # (unit rs14, A) esp lost past the call: the return address's slot, no longer kept by its offset, is in the
            # mark RA_SLOT while it holds it
            regs.pop(RA_SLOT, None)
            if RA_HOME and (ra_kept if d is None else (slots.get(0) or (None,))[0] == RA):
                regs[RA_SLOT] = RA
            # (RET_ESP) lost past a direct callee neither walk follows (its frame walk fails, offsetmatch's gives no
            # pop: RET_UNREAD's case): ESP_UNREAD, on this path since esp was last known (a callee whose own walk
            # succeeds, one whose pop offsetmatch's walk has, or one of the cycle being walked, ends it; a call through
            # a pointer keeps it, code the check cannot read too)
            if ins.targets and pop is None and (d is not None or regs.get(ESP_UNREAD)):
                regs.pop(ESP_UNREAD, None)
                if RA_HOME and RET_ESP and not RET_UNREAD and not cycle_callee(ins.targets[0]) and not ci.ok:
                    import offsetmatch
                    img = _om_image(read)
                    if img is not None and offsetmatch.callee_pop_balanced(img, ins.targets[0]) is None:
                        regs[ESP_UNREAD] = ESP_UNREAD
            return (None, regs, {}, esc)
        return (d + pop, regs, slots, esc)
    if ins.flow == "ret":
        if not m.startswith("ret"):
            return (d, regs, slots, esc)  # int3, hlt, ud2: no successor
        mm = re.match(rf"^ret {IMM}$", t)
        imm = int(mm.group(1), 0) if mm else (0 if t.strip() in ("ret", "retn") else None)
        ctx["exits"][n] = (d, regs, imm)
        # (unit rs14, A) it returns through its own return address only where its slot holds it (esp at the entry)
        # (RELOCSAFE_ESP_ASSUMED=1: a ret where esp is not known is taken for one at the entry esp, as before, and its
        # slot for the return address's)
        ctx.setdefault("exit_home", {})[n] = d == 0 and (slots.get(0) or (None,))[0] == RA or d is None and (
            regs.get(RA_SLOT) == RA or not ESP_SCOPE)
        # (unit rs3) the addresses of its own frame it leaves in its argument cells: dead_left those dead after the ret;
        # (unit rs6, F5) and a callee's mark a lenient walk pushed there (the walk itself refuses that push)
        ctx.setdefault("exit_cells", {})[n] = {off: v[1] if _sp(v) else -INF for off, (v, _) in slots.items()
                                               if off >= 0 and (_framed(v) or _dead(v))}
        return (d, regs, slots, esc)
    for acc in ins.mem:
        if m != "leave":  # ((unit rs15) leave's load of [ebp] is its restore of ebp, below, as a pop's is above)
            access(acc)
    if ins.flow in ("jmp", "jcc"):
        for f in (ins.w & GPRSET) - {"esp"}:
            if _sp(regs.pop(f, None)):  # loop counts ecx down
                # (H1, unit rs1: a frame address counted down, below it too). (Unit rs3, after the audit aud9b: the pop
                # is needed, AUD9B_loop_pop_pin; the escape is redundant, as the implicit-read rule escaped loop's
                # ecx already, and kept for any jump that writes a register; see LR)
                escape(None)
        return (d, regs, slots, esc)
    mm = re.match(r"^lea (e[a-d]x|e[sd]i|e[sb]p), \[(e[a-d]x|e[sd]i|e[sb]p)\]$", t)
    if mm and mm.group(1) == mm.group(2):
        return (d, regs, slots, esc)  # `lea esi, [esi]`: padding, no effect
    # esp
    leave_done = False  # (unit rs3: the table gives leave its ebp write; where the walk restores ebp, that is it)
    if "esp" in ins.w or m == "leave":
        mm = re.match(rf"^(add|sub) esp, {IMM}$", t)
        if mm and d is not None:
            d = d + int(mm.group(2), 0) * (1 if mm.group(1) == "add" else -1)
        elif t == "mov esp, ebp" and _sp(regs.get("ebp")):
            d = regs["ebp"][1]
        elif re.match(r"^and esp, 0xffff[0-9a-f]{4}$", t) and d is not None and d > ALIGNED // 2 \
                and ctx.get("aligned") is None and _sp(regs.get("ebp")) and regs["ebp"][1] >= d \
                and ((1 << 32) - int(t.split(", ")[1], 16)) & ((1 << 32) - int(t.split(", ")[1], 16) - 1) == 0:
            # Round 7, A: the aligned frame (ALIGNED); ebp keeps the entry frame's address, at or
            # above d (round 9's F: _ftol2's `push ebp; mov ebp, esp; sub esp, 0x20; and esp, -16`;
            # before, only ebp at d); any power of two (round 9's F: `and esp, -8`, 35 functions
            # in each image; before, a mask whose last hex digit is 0)
            ctx["aligned"] = d
            ctx["aligned_mask"] = (1 << 32) - int(t.split(", ")[1], 16) - 1
            d = ALIGNED
        elif m == "leave" and _sp(regs.get("ebp")):
            leave_done = True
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
                    leave_done = True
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
                elif not re.match(rf"^(add|sub) esp, {IMM}$", t) and not ESP_SCOPE:
                    _unknown(ctx, n, d)  # ((unit rs9) with ESP_SCOPE not inferred: esp lost in code the walk reads)
                d = None
                for _, src in slots.values():
                    used.update(src)
                slots = {}
    # general registers
    w = (ins.w & GPRSET) - {"esp"} - ({"ebp"} if leave_done else set())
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
        mi = re.match(rf"^\[(esp|ebp|e[a-d]x|e[sd]i) \+ (ebp|e[a-d]x|e[sd]i)(?:\*[1248])?(?: ([+-]) {IMM})?\]$", ops[1])
        if mi and below_origin(mi.group(1), mi.group(2),
                               (int(mi.group(4), 0) * (-1 if mi.group(3) == "-" else 1) if mi.group(4) else 0) + 1):
            escape(None, args=False)  # round 9's O: an element of an object of the aligned region (no argument)
        elif any(framed_reg(x) for x in REG_TOKEN.findall(ops[1])):  # (SUB16: by any name, `[si + 4]` too)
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
        v = regs.pop(f, None)
        if _sp(v):
            # H1 (unit rs1): a frame address overwritten in part keeps the rest of its bits (`mov al,
            # 0xff`: within 255 bytes of it, either way); one computed from (read, then written: `mul`,
            # a string instruction's esi) is a frame address the walk no longer follows
            if not {(f, q) for q in (0, 1, 2)} <= ins.pw:
                escape(None)
            elif f in ins.r:
                escape(v[1])
    return (d, regs, slots, esc)


def _infer_esp(states, ctx, insn_at, succ_of, read, depth):
    """{node: esp after it}, for the instructions whose effect on esp is not known (an indirect
    call, a call whose callee's ret_n is not known, `mov esp, ebp` with ebp not tracked): from a
    backward pass from the rets (esp 0 at each: a function returns through its own return
    address) over instructions whose effect on esp is known. A call must not lower esp, and (unit
    rs11, ESP_BOUND) must not pop more than its caller pushed: esp after it at most the entry esp
    (k <= 0), so a ret whose esp the function's own moves after the call put elsewhere is no pop."""
    if not ctx["unknown"]:
        return {}
    delta, succs = {}, {}
    for n in states:
        ins = insn_at(n)
        succs[n] = succ_of(n, ins) or []
        ins = _walk_insn(ins, read)
        t, m = ins.text, ins.mnemonic
        if ins.flow == "ret":
            delta[n] = "ret" if m.startswith("ret") else None
        elif ins.call:
            delta[n] = finfo(read, ins.targets[0], depth + 1).ret_n \
                if ins.targets and not cycle_callee(ins.targets[0]) else None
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
            # (unit rs11, ESP_BOUND) a call pops no more than its caller pushed: esp after it at or below the entry's
            if not insn_at(n).call or (k - d >= 0 and (k - d) % 4 == 0 and (k <= 0 or not ESP_BOUND)):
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
        except Exception:  # (KeyError, IndexError, ValueError; pefile's PEFormatError outside the image): not decoded
            cs = None
        _decoded[key] = (decode(a, (cs.mnemonic + " " + cs.op_str).strip(), read), cs.size) if cs else (None, 0)
    return _decoded[key]


_insn_facts = {}


def insn_fact(read, a, ins, f):
    """f(capstone instruction, ins) for the instruction at a in an image (image_insn decoded it), cached by f: the
    flags ins_flags gives callee_flags (round 10: the walks run
    at each depth, and capstone is their cost)."""
    key = (read, a, f.__code__)
    if key not in _insn_facts:
        cs = next(disassembler().disasm(read(a, 16), a))
        _insn_facts[key] = f(cs, ins)
    return _insn_facts[key]


_TABLE_JMP = re.compile(r"^jmp dword ptr \[(e[a-d]x|e[sd]i|ebp)\*4 \+ (0x[0-9a-f]+)\]$")  # (jump_table's form)


JT_CAP = 4096  # (unit rs8) the most dwords table_dwords reads (a table its cap cuts is not known: RS8_jump_table_cap)
# (unit rs16, after the audit aud21b's JT and DT: the integrator's ruling) the walks follow a dispatch's entries under
# its guard (jump_table: offsetmatch.table_guards); RELOCSAFE_NO_GUARDED_TABLES=1: relocsafe's walks read the dwords
# within 64 KB of the dispatch, as before (the JT and DT holes), for comparisons
GUARDED_TABLES = not os.environ.get("RELOCSAFE_NO_GUARDED_TABLES")


def jump_table(read, a, text, entry=None):
    """(unit rs16, after the audit aud21b's JT: the integrator's ruling) The targets of the switch dispatch `jmp dword
    ptr [reg*4 + TABLE]` at a in the function at entry: the entries its guard lets through, as offsetmatch's walk
    follows them (offsetmatch.table_guards, the one reading of a table for both walks: the guard `cmp R, K; ja`, or its
    byte table's `movzx`, on every path into the dispatch; each entry read from a section not written and not the
    import table, rs11's table_ok, and in the function's own code, at or above entry and below TABLE). None for any
    other jump, and where the guard is not known on every path (or a read is refused, or the read carries no section
    list): not known, a path the walk cannot follow, which refuses. Before, the dwords from TABLE on while each was an
    address within 64 KB of the jump, the first one past taken for the table's end ("every entry of a table is a label
    of its function"), so a case farther away was no path of the frame walk (AUD21B_rs_table_far_case), which answers
    for the function alone, and none of df_may_set's (AUD21B_om_df_far_case). A table with no guard is not read
    (CallGraph.body's table_dwords reads one, under its own bound)."""
    if not GUARDED_TABLES:
        out = table_dwords(read, None, text, a)
        return out
    if entry is None or not _TABLE_JMP.match(text):
        return None
    img = _om_image(read)
    if img is None:
        return None
    import offsetmatch
    return offsetmatch.table_targets(img, entry, a)


def table_dwords(read, f, text, near=None):
    """(unit rs16; before, jump_table's own reading) The dwords of the table of the dispatch `jmp dword ptr [reg*4 +
    TABLE]` of the function f, in order, for CallGraph.body, which bounds them by the code before the dispatch
    (table_bound, round 7; the bound must lie within them): from TABLE on while each may be read as a table's (table_ok:
    else None, unit rs11) and is an address in f's own code (at or above f and below TABLE, in a read-only executable
    section: code_ok), at most JT_CAP of them (None past it: RS8_jump_table_cap, a table its cap cuts is not known).
    Before (jump_table), while each lay within 64 KB of the dispatch: an upper limit for the bound only, which a table
    past it refused, as past this one. near (RELOCSAFE_NO_GUARDED_TABLES=1's jump_table, for comparisons): while each
    lies within 64 KB of near, as before unit rs16."""
    import struct
    mm = _TABLE_JMP.match(text)
    if not mm:
        return None
    table, out = int(mm.group(2), 16), []
    while True:
        if len(out) >= JT_CAP:
            return None
        lo = table + 4 * len(out)
        if not table_ok(read, lo, lo + 4):
            return None
        try:
            raw = read(lo, 4)
        except (KeyError, IndexError, ValueError):
            break
        if len(raw) < 4:
            break
        t = struct.unpack("<I", raw)[0]
        inside = near - 0x10000 <= t < near + 0x10000 if near is not None else \
            f <= t < table and code_ok(read, t, t + 1)
        if not inside:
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


def image_succ(read, entry=None):
    """The successors of an instruction of the image read reads, for a walk of the function at entry (frame_walk, the
    scans, code_calls, df_may_set's): succ(a, ins) -> a list, or None where not known. (Unit rs16, after the audit
    aud21b's JT) A switch dispatch's are its entries under its guard (jump_table, offsetmatch.table_guards: the one
    reading both walks follow), None where its guard is not known on every path from entry."""
    def succ(a, ins):
        size = image_insn(read, a)[1]
        if ins.flow == "ret":  # (a ret, or a trap: is_trap, no successor)
            return []
        if ins.flow in ("jmp", "jcc"):
            if not ins.targets:
                return jump_table(read, a, ins.text, entry) if ins.flow == "jmp" else None
            return [ins.targets[0]] + ([a + size] if ins.flow == "jcc" else [])
        if ins.flow in ("unknown", "data"):
            return None
        return [a + size]
    return succ


_calls_of, _scc, _calls_cut = {}, {}, set()
_cut = [frozenset()]  # the cycle (scc) of the function finfo is walking: calls into it are taken as unknown


def code_calls(read, addr):
    """The direct call targets in the code reachable from addr (image_insn, image_succ: the
    instructions frame_walk may walk, and every one callee_live_in, callee_must_write and
    callee_flags may decode), sorted. (Unit rs8, after the audit aud15a: a walk cut short by a cap that still answers)
    A walk its cap (40000 instructions) cuts records the function in _calls_cut, and finfo refuses it (not ok); every
    other walk that reads scc has a cap of its own at or below 40000 that gives its conservative answer first. A path
    that ends at an instruction it cannot decode (or one of unknown flow, image_succ's None) adds no call: every walk
    that reads the function's code meets that instruction and refuses (frame_walk, the scans: unknown code, every
    register), so no cycle through code past it is needed."""
    key = (read, addr)
    if key not in _calls_of:
        succ, seen, work, out = image_succ(read, addr), {addr}, [addr], set()
        while work:
            if len(seen) >= 40000:
                _calls_cut.add(key)
                break
            a = work.pop()
            ins = image_insn(read, a)[0]
            if ins is None:
                continue
            if ins.call and ins.targets:
                out.add(ins.targets[0])
            try:
                nx = succ(a, ins) or []
            except (KeyError, IndexError, ValueError):
                nx = []
            for t in nx:
                if t not in seen:
                    seen.add(t)
                    work.append(t)
        _calls_of[key] = tuple(sorted(out))
    return _calls_of[key]


def on_cycle(read, addr):
    """Is the function at addr on a cycle of the direct call graph (scc)?"""
    return bool(scc(read, addr))


def scc(read, addr):
    """The functions on a cycle of the direct call graph (code_calls) with the one at addr (its
    strongly connected component, when it has more than one function or a call of itself), or the
    empty set. Tarjan's algorithm over the functions reachable from addr; a property of the image,
    not of the order functions are asked in (round 10)."""
    key = (read, addr)
    if key in _scc:
        return _scc[key]
    index, low, stack, onstack = {addr: 0}, {addr: 0}, [addr], {addr}
    work = [(addr, iter(code_calls(read, addr)))]
    while work:
        v, it = work[-1]
        w = next(it, None)
        if w is not None:
            if (read, w) in _scc:
                continue  # resolved by an earlier search, which reached everything w reaches (not v)
            if w not in index:
                index[w] = low[w] = len(index)
                stack.append(w)
                onstack.add(w)
                work.append((w, iter(code_calls(read, w))))
            elif w in onstack:
                low[v] = min(low[v], index[w])
            continue
        work.pop()
        if work:
            u = work[-1][0]
            low[u] = min(low[u], low[v])
        if low[v] == index[v]:
            comp = []
            while True:
                x = stack.pop()
                onstack.discard(x)
                comp.append(x)
                if x == v:
                    break
            cyc = frozenset(comp) if len(comp) > 1 or v in code_calls(read, v) else frozenset()
            for x in comp:
                _scc[(read, x)] = cyc
    return _scc[key]


def finfo(read, addr, depth=0):
    """FrameInfo of the function at addr in an image, from its code (frame_walk; a call inside
    it uses its callee's, recursively). A function on a cycle of the call graph (scc) is walked
    with every call into its own cycle taken as a call of unknown effect (FrameInfo(), and every
    register read: cycle_callee), so the walk meets no function it is walking and each answer is
    the same in any order the functions are asked in (round 10). With ORDER_FREE off, as before:
    the member of a cycle a walk entered first, or more than 40 levels, nothing known, kept, so
    the answers depended on which function was asked first."""
    key = (read, addr)
    if key in _finfo:
        return _finfo[key]
    _finfo[key] = FrameInfo()  # recursion (never met with ORDER_FREE: cycle_callee)
    if depth > 40 and not ORDER_FREE:
        return _finfo[key]
    _cut.append(scc(read, addr) if ORDER_FREE else frozenset())
    try:
        # (unit rs8) a function whose call walk its cap cut (code_calls): its cycle is not known; refused
        fi = FrameInfo() if key in _calls_cut else \
            frame_walk(addr, lambda a: image_insn(read, a)[0], image_succ(read, addr), read, depth)
    finally:
        _cut.pop()
    import offsetmatch
    if RA_HOME and offsetmatch.OM_RA_HOME and fi.ok and not fi.ret_home and (getattr(fi, "tables", False)
                                                                           or getattr(fi, "ret_esp", None)):
        # (unit rs14, A) its walk followed a switch table past the entries its guard lets through, at other depths:
        # offsetmatch's walk, which follows a table under its guard alone (decision 173) and tracks the return address
        # the same way (_ra_step), answers (0x5473e0's first table, `cmp ebx, 3`, read into its second by jump_table)
        # (RET_ESP) likewise a walk with a ret where esp is not known, lost in code it reads (a direct callee whose pop
        # it does not have: offsetmatch's walk has it); only where offsetmatch's walk tracks the return address
        # (OFFSETMATCH_NO_RA_HOME=1: no answer, the return not known)
        # (unit rs15, after the audit aud20b's T: the integrator's ruling) offsetmatch's verdict settles only what this
        # walk could not judge: an exit where it lost esp (ret_esp), and, where it followed a table past its end, the
        # nodes offsetmatch's walk, which follows the table under its guard alone, never reaches; it never overrules
        # what this walk found (ret_judged: an exit not home, a node of ra_bad, a join's). Before, its verdict replaced
        # this walk's for the whole function (AUD20B_rs_table_ra_bad, AUD20B_rs_ret_esp_other_exit)
        img = _om_image(read)
        if img is not None and offsetmatch.returns_home(img, addr) and (not OM_UNJUDGED or _om_settles(fi, img, addr)):
            fi.ret_home, fi.ret_n, fi.ret_why = True, fi.ret_n_walk, None
    _finfo[key] = fi
    return fi


# (unit rs15, after the audit aud20b's T: the integrator's ruling) finfo's fallbacks to offsetmatch's walk settle only
# what frame_walk could not judge (_om_settles); RELOCSAFE_NO_OM_UNJUDGED=1: its verdict for the whole function, as
# before, for comparisons
OM_UNJUDGED = not os.environ.get("RELOCSAFE_NO_OM_UNJUDGED")


def _om_settles(fi, img, addr):
    """(unit rs15, T) May offsetmatch's walk of the function at addr (img) settle what its frame walk fi left: every node
    where the frame walk found against its return (FrameInfo.ret_judged) one offsetmatch's walk never reaches, where the
    frame walk followed a switch table past its end (FrameInfo.tables: such a node lies on no path the guard lets
    through); none at all otherwise (an exit where esp was lost, ret_esp, is the only thing left to settle)."""
    import offsetmatch
    if not fi.ret_judged:
        return True
    reached = offsetmatch._OM_REACHED.get((img, addr))
    return bool(fi.tables) and reached is not None and all(n is not None and n not in reached for n in fi.ret_judged)


def ret_known(read, addr, depth=0):
    """(unit rs14, after the audit aud19b: the integrator's ruling A) Is the return of the function at addr known: does
    every ret of its code return through its own return address (finfo's ret_home), and every member's of its cycle of
    the call graph (scc; each member's walk takes a call into the cycle for one of unknown effect, so by induction on the
    calls' depth every member then returns home)? Where a member's frame walk fails (finfo not ok), offsetmatch's
    walk of it answers (offsetmatch.returns_home: its own tracking of the return address, on an image's bytes; none for
    a test's stand-in without sections: not known). Code the check cannot read returns through its own return address
    (the assumption, which stands only there, the integrator's ruling): a function whose code is a jump through the
    import table (an import thunk: import_branch). A direct callee whose return is not known may return elsewhere in
    its caller (`add dword ptr [esp], 3; ret`: AUD19B_rs_ret_slot_write, AUD19B_ret_slot_skip): its caller's walk loses
    its own (ret_home), and check_texts refuses a pair that calls one. RELOCSAFE_NO_RA_HOME=1: always."""
    if not RA_HOME:
        return True
    ins = image_insn(read, addr)[0]
    if ins is not None and ins.flow == "jmp" and import_branch(read, ins):
        return True
    comp = scc(read, addr) or frozenset((addr,))
    return all(_member_home(read, c, depth) for c in comp)


_OM_IMAGE = {}  # (unit rs14) a test stand-in's read -> its offsetmatch image (_om_image), kept with it


def _om_image(read):
    """(unit rs14) The offsetmatch image for read: its own (an offsetmatch.Image's bound read), else one over read
    itself where it carries a section list (a test's stand-in), else None."""
    img = _image_of(read)
    if hasattr(img, "read") and hasattr(img, "sections"):
        return img
    if not hasattr(read, "sections"):
        return None
    if read not in _OM_IMAGE:
        def rd(a, n, read=read):
            try:
                return read(a, n)
            except Exception:  # (a stand-in's bytes end: no instruction there)
                return b""
        # ((unit rs15) and read itself, rs_read: offsetmatch's walk decodes by this file's table (table_insn) and asks
        # this file's walks (finfo) through the read they are given, as this file's own walks are)
        _OM_IMAGE[read] = type("_ReadImage", (), {"read": staticmethod(rd), "sections": read.sections,
                                                  "rs_read": staticmethod(read)})()
    return _OM_IMAGE[read]


def _member_home(read, c, depth=0):
    """(unit rs14) ret_known's answer for one member c: finfo's ret_home where its walk is ok, else offsetmatch's."""
    fi = finfo(read, c, depth)
    if fi.ok:
        return fi.ret_home
    import offsetmatch
    img = _om_image(read)
    if img is not None and offsetmatch.returns_home(img, c):
        return True
    # (neither walk follows it: not known with RET_UNREAD, on since decision 188; else known where offsetmatch's walk found
    # nothing against its return address, RET_UNREAD's note)
    return not RET_UNREAD and img is not None and not offsetmatch._RA_WHY.get((img, c))


def _ret_why(read, addr):
    """(unit rs14) Why ret_known(read, addr) is false: the first member of its cycle whose walk says so."""
    comp = scc(read, addr) or frozenset((addr,))
    for c in sorted(comp):
        if not _member_home(read, c):
            fi = finfo(read, c)
            if fi.ok:
                return f"{c:#x}: {fi.ret_why}"
            import offsetmatch
            img = _om_image(read)
            om = offsetmatch._RA_WHY.get((img, c)) if img is not None else None
            return f"{c:#x}: its frame walk failed, and " + (om or ("offsetmatch's walk gives it no pop" if img is not None
                                                                   else "no image for offsetmatch's walk"))
    return None


def cycle_callee(target):
    """Is a call to target, in the function finfo is walking, a call into that function's own
    cycle of the call graph (round 10: taken as unknown, FrameInfo() and every register read)?
    A function outside the cycle cannot reach it (else it would be on it), so no other walk meets
    one of its functions."""
    return target in _cut[-1]


_dead_scan = {}


def callee_dead_regs(read, addr, imports_end=False):
    """(unit rs4, DEAD_LEFT) The registers a callee whose frame walk fails (FrameInfo.ok false: an instruction the walk
    does not model, an unknown flow, a use of a mark its own callee left) may leave an address of a dead frame in at its
    ret: none when no instruction of its code (image_insn, image_succ) reads esp as a value (value_reads; not esp
    arithmetic) and none of its direct callees may leave one (a walked one's dead_left and dead_wild, a failed one's by
    this rule, recursively), and no indirect call is in it (with DEAD_UNREAD); else every register it may write (its
    own instructions' writes, a walked callee's registers it does not keep, an indirect callee's eax, ecx and edx, and
    what its callees may leave). Every register (but esp) where its code is not known (not decodable, off the table, an
    unknown flow) or for a call into its own cycle of the call graph. Before, such a callee left none
    (AUD11B_dead_left_failed_walk). An address it stores in memory by a `mov` (its argument cells too) rests on C's
    object model, as for any callee's store (RS3_dead_left_arg_cell, decision 156); one it pushes into its argument
    cells is checked: failed_arg_cells (unit rs6, F5; before, this docstring rested those on decision 156 too, while the
    Assumptions section said decision 161 checks them: AUD13B_dead_left_failed_arg_cell). (Unit rs6, TD) Its writes
    include the cells (CELLS): an xmm register, the x87 positions and status word, the flags it writes; a walked
    callee's live_left registers (F2) count as ones it may leave."""
    key = (read, addr, imports_end)
    if key in _dead_scan:
        return _dead_scan[key]
    every = ALLREGS | _cells_on()  # (unit rs6, TD: the cells too)
    _dead_scan[key] = every  # (never met: a callee off addr's cycle cannot reach it)
    cyc, succ = scc(read, addr), image_succ(read, addr)
    seen, work, writes, takes, res = {addr}, [addr], set(), False, None
    fdp_made = fdp_read = False  # (unit rs7: an x87 operand's frame address in the data pointer; a reader of it)
    while work:
        a = work.pop()
        ins = image_insn(read, a)[0]
        if ins is None or ins.why_barrier == "not decodable" \
                or ins.why_barrier.startswith("not on the instruction table") or len(seen) > 40000:
            res = every
            break
        if imports_end and ins.flow == "jmp" and import_branch(read, ins):
            # (unit rs6, F5's scan: failed_arg_cells) a jump through the import table ends the path: the import returns
            # to this function's caller, with its own argument cells, which no check reads (as an indirect callee's)
            continue
        try:
            nx = succ(a, ins)
        except (KeyError, IndexError, ValueError):
            nx = None
        if nx is None:
            res = every
            break
        if ins.call and ins.targets and ins.targets[0] in cyc:
            res = every
            break
        if ins.call and ins.targets and "fdp" in callee_cell_reads(read, ins.targets[0]):
            fdp_read = True
        if ins.call and ins.targets:
            fi = finfo(read, ins.targets[0])
            left = ({f for f in fi.dead_left if isinstance(f, str)} | set(fi.dead_wild)
                    | (set(fi.live_left) if ESP_GIVEN else set())) if fi.ok \
                else set(failed_dead_regs(read, ins.targets[0]))
            writes |= (ALLREGS - fi.preserved) | _cells_on() if fi.ok else every
            if left or fi.ok and any(isinstance(f, tuple) for f in fi.dead_left) \
                    or not fi.ok and failed_arg_cells(read, ins.targets[0]):
                takes, writes = True, writes | left
        elif ins.call:
            writes |= {"eax", "ecx", "edx"} | _unread_cells()  # ((unit rs8) decision 170: no control word)
            takes |= DEAD_UNREAD
        else:
            writes |= (ins.w & GPRSET) - {"esp"}
            writes |= _cell_writes(ins)
            ops = ins.xops
            arith = ins.mnemonic in ("add", "sub", "and") and ops and ops[0][:2] == ("reg", "esp") \
                and not any(x[0] == "reg" and REG_PART.get(x[1], ("",))[0] == "esp" for x in ops[1:])  # esp's own
            if "esp" in value_reads(ins) and not arith:
                takes = True
            # (unit rs7, after the audit aud14b) an x87 memory operand through esp leaves a frame address in the data
            # pointer (insn_cells' fdp), which fnstenv and fnsave store: where this code or a callee may read it, it
            # may come back in anything (as esp read as a value); else it may be left there only (AUD14B_dead_left_fdp)
            c = insn_cells(ins)
            if c.fdp and any("esp" in what for kind, what, _ in ins.xops if kind == "mem"):
                fdp_made = True
            if "fdp" in c.r:
                fdp_read = True
        for t in nx:
            if t not in seen:
                seen.add(t)
                work.append(t)
    if res is None and fdp_made and fdp_read:
        takes = True
    if res is None:
        res = frozenset(writes) if takes else frozenset({"fdp"}) & _cells_on() if fdp_made else frozenset()
    _dead_scan[key] = res
    return res


_lenient = {}


def lenient_dead_regs(read, addr):
    """(unit rs5, DEAD_FAILED's precise form) The registers the function at addr, whose own frame walk failed on a use
    of a callee's mark (FrameInfo.dead_read), may leave an address of a dead frame in at a ret, by a lenient walk
    (frame_walk's lenient: it goes on past a load through a mark, taking what it loads for a mark): those it leaves a
    mark, FD or an address of its dead frame in (its dead_left) and every dead_wild register; None where the lenient
    walk gives up too (another use of a mark, or one its own walk does not model), or where it may leave one in its
    argument cells. Its restores are the walk's, which a load through a mark cannot change: a register it saves and
    restores holds its entry value at the ret, which its caller's walk judges (DEAD_KEPT), not a mark of this callee's
    (rs4's scan, callee_dead_regs, takes every register it writes, its restored ones too). A function on a cycle of the
    call graph is walked as finfo walks it (its calls into its own cycle unknown)."""
    key = (read, addr)
    if key in _lenient:
        return _lenient[key]
    _lenient[key] = None  # (never met: the walk meets no function of a cycle it is not on)
    res = None
    if finfo(read, addr).dead_read:
        _cut.append(scc(read, addr) if ORDER_FREE else frozenset())
        try:
            fi = frame_walk(addr, lambda a: image_insn(read, a)[0], image_succ(read, addr), read, 0, lenient=True)
        finally:
            _cut.pop()
        if fi.ok and not any(isinstance(f, tuple) for f in fi.dead_left):
            res = frozenset({f for f in fi.dead_left if isinstance(f, str)} | set(fi.dead_wild)
                            | (set(fi.live_left) if ESP_GIVEN else set()))
        if fi.ok:
            _lenient_pres[key] = fi.preserved
            _lenient_cells[key] = any(isinstance(f, tuple) for f in fi.dead_left)
    _lenient[key] = res
    return res


_lenient_cells = {}


def failed_arg_cells(read, addr):
    """(unit rs6, after the audit aud13b's F5) May the direct callee at addr, whose own walk fails, leave an address of
    a dead frame in its argument cells, by a push (FrameInfo.dead_left's ("arg", n))? Its lenient walk's answer where
    that walk succeeds (lenient_dead_regs); where it gives up or does not apply (a walk that failed for another reason
    than a mark), not known, so yes where rs4's scan says it may leave one at all (callee_dead_regs), no where the scan
    says none (it makes no frame address and gets none from a callee). Its caller then refuses the call as one to a
    walked callee that leaves one there (AUD11B_dead_left_arg_push), its walk failing, and a failed side's
    dead_left_reject refuses it (callee_left_regs None). Before, the lenient walk's no-answer fell back to the scan's
    registers, which say nothing of the cells (AUD13B_dead_left_failed_arg_cell). With FAILED_CELLS off: no, as before."""
    if not (DEAD_LEFT and DEAD_FAILED and FAILED_CELLS) or not callee_dead_regs(read, addr):
        return False
    key = (read, addr)
    if LENIENT_FAILED and lenient_dead_regs(read, addr) is not None:
        return False
    if LENIENT_FAILED and key in _lenient_cells:
        return _lenient_cells[key]
    # not known: yes where the scan, with a jump through the import table ending the path (a thunk: the import's own
    # cells, unchecked as every indirect callee's), still says it may leave one
    return bool(callee_dead_regs(read, addr, imports_end=True))


_lenient_pres = {}


def lenient_preserved(read, addr):
    """(unit rs5, decision 163's precise form) The registers the function at addr, whose own walk failed on a use of a
    callee's mark, holds its entry values in at every ret its lenient walk reaches (lenient_dead_regs; none where that
    walk gives up). Sound for what the registers hold: the lenient walk models every instruction as the walk does,
    but a load through a mark, whose result it takes for a mark (never an entry value), and a path that reaches no
    ret, which hands its caller nothing. Used only by decision 163's FD (no register's value after the call is taken
    from it: the failed walk's FrameInfo stays the callee's)."""
    lenient_dead_regs(read, addr)
    return _lenient_pres.get((read, addr), frozenset())


def failed_dead_regs(read, addr):
    """(unit rs5, DEAD_FAILED) The registers a direct callee whose own walk fails, outside the walk's cycle, may leave an
    address of a dead frame in: rs4's scan (callee_dead_regs), and where its lenient walk succeeds, only those both
    give (each is an over-approximation)."""
    scan = callee_dead_regs(read, addr)
    if not scan or not LENIENT_FAILED:
        return scan
    len_ = lenient_dead_regs(read, addr)
    return scan if len_ is None else frozenset(scan & len_)


def callee_may_leave(read, ins):
    """(DEAD_LEFT) May the callee of the call ins leave an address of its dead frame (in a register or its argument
    cells), by what its caller's walk takes after the call?"""
    if not ins.targets:
        return DEAD_UNREAD
    if cycle_callee(ins.targets[0]) if _cut[-1] else False:
        return DEAD_UNREAD
    fi = finfo(read, ins.targets[0])
    if fi.ok:
        return bool(fi.dead_left or fi.dead_wild)
    return DEAD_FAILED and (bool(failed_dead_regs(read, ins.targets[0])) or failed_arg_cells(read, ins.targets[0]))


def dead_left_reject(side):
    """(unit rs3, DEAD_LEFT) why one side of the function checked may read an address of a direct callee's dead frame
    (its callee's FrameInfo.dead_left): its frame walk met such a read (FrameInfo.dead_read), or failed (so it shows
    no read absent) with such a callee; None: neither. With DEAD_LEFT off: None."""
    if not DEAD_LEFT:
        return None
    fi = side_frame(side)
    if fi.dead_read:
        return fi.dead_read
    if fi.ok:
        return None
    for k, ins in enumerate(side.insns):
        if ins.call and callee_may_leave(side.read, ins):
            left = callee_left_regs(side.read, ins)
            used = sorted(f for f in left if mark_used_after(side, k, f)) if left is not None else None
            if used is None or used:
                return (f"`{ins.text}`: its callee may leave an address of its dead frame"
                        f"{' in ' + ', '.join(used) if used else ''}, and this side's frame walk fails, so no use of "
                        f"it is excluded (DEAD_LEFT)")
    return None


def callee_left_regs(read, ins):
    """(unit rs4, DEAD_LEFT) The registers in which the callee of the call ins may leave an address of its dead frame,
    as frame_walk takes them after the call (its dead_left and every dead_wild register; with DEAD_FAILED, a failed
    walk's callee_dead_regs; with DEAD_UNREAD, an indirect callee's eax, ecx and edx, a cycle member's
    callee_dead_regs); None where it may leave one in its argument cells."""
    if not ins.targets:
        return {"eax", "ecx", "edx"} | _unread_cells() if DEAD_UNREAD else set()
    if cycle_callee(ins.targets[0]) if _cut[-1] else False:
        return set(callee_dead_regs(read, ins.targets[0])) if DEAD_UNREAD else set()
    fi = finfo(read, ins.targets[0])
    if fi.ok:
        if any(isinstance(f, tuple) for f in fi.dead_left):
            return None
        return {f for f in fi.dead_left if isinstance(f, str)} | set(fi.dead_wild)
    if failed_arg_cells(read, ins.targets[0]):
        return None  # (unit rs6, F5)
    return set(failed_dead_regs(read, ins.targets[0])) if DEAD_FAILED else set()


def mark_used_after(side, k, f):
    """(unit rs4, DEAD_LEFT) May register f, as the call at line k leaves it, be used on a path from after line k
    before a whole write of it: read by any instruction (as a value, an address, a copy, a store; by a callee that may
    read it: its callee_live_in, a cycle member every register, an indirect callee ecx and edx, as frame_walk takes
    them)? A barrier, an unknown flow or a jump not followed uses it (Side.dead_after: not known). A call writes it only
    where its callee must write it and does not read it (callee_must_write); a ret ends the path, as in frame_walk.
    For a side whose frame walk fails: what the walk would follow, one register at a time."""
    def reads_of(ins):
        r = value_reads(ins) | {x for acc in ins.mem for x in (acc.base, acc.index) if x}
        if not ins.call:
            r |= ins.r & GPRSET  # (a call's: every register its callee may read; by the callee below)
        r = {REG_PART[x][0] if x in REG_PART else x for x in r}
        if ins.call:
            if not ins.targets:
                r |= set() if import_branch(side.read, ins) else {"ecx", "edx"}  # (unit rs5: decision 164)
            elif cycle_callee(ins.targets[0]) if _cut[-1] else False:
                r |= GPRSET
            else:
                r |= set(mark_live_in(side.read, ins.targets[0]))  # (unit rs5, rule C)
            r |= operand_regs(ins)
        return r

    def reads(ins):
        if f in CELLS:
            # (unit rs6, TD) a cell: read by an instruction that reads it (_cell_reads: what _frame_marks takes, its
            # value into what it writes), by any call (its callee: _callee_cells, as the walk takes it)
            ins = _walk_insn(ins, side.read)
            return ins.barrier and ins.flow is not None or ins.flow in ("unknown", "data") or f in _cell_reads(ins) \
                or ins.call and f in _callee_cells(side.read, ins)
        return ins.barrier or ins.flow in ("unknown", "data") or f in reads_of(ins)

    def kills(ins):
        if f in CELLS:
            # (unit rs6, TD) only an xmm register written whole (XMM_WHOLE, as _frame_marks takes it); an x87 position,
            # the status word and the flags never (their old taint stays: _frame_marks). (Unit rs7) by insn_cells: a
            # cell written whole (an xmm register, the data pointer); a position or a freed register never
            ins = _walk_insn(ins, side.read)
            c = insn_cells(ins)
            return not ins.call and f in c.w and f not in c.keep and f not in ST_CELLS and f != "stfree"
        if ins.call:
            return bool(ins.targets) and not (cycle_callee(ins.targets[0]) if _cut[-1] else False) and \
                f in callee_overwrites(side.read, ins.targets[0])
        return f in ins.w and {(f, q) for q in (0, 1, 2)} <= ins.pw
    return not side.dead_after(k, reads, kills)


def side_frame(side):
    """FrameInfo of one side's listing (by line), computed once."""
    if getattr(side, "_frame", None) is None:
        def insn_at(k):
            ins = side.insns[k]
            return None if ins.why_barrier == "not decodable" else ins
        side._frame = frame_walk(0, insn_at, lambda k, ins: successors(side, k), side.read)
    return side._frame


def call_effects(side, ins, exposed=False):
    """(reads, must-write, preserves) of a call's callee: the registers it may read, those it
    writes whole on every path, and those holding their entry values at its every ret. From its
    code for a direct call (callee_live_in, callee_must_write, finfo); an indirect call reads ecx
    and edx (thiscall, fastcall), writes eax, ecx and edx and preserves ebx, esi, edi and ebp
    (the standard convention: MSVC gives a custom convention only to a static whose address is
    never taken, which is never called indirectly)."""
    if ins.targets:
        t = ins.targets[0]
        # (unit rs6, F3) exposed: the side may leave a mark at its ret, so its callees' dead frames may be read after
        # it, and their saves of eax, ecx and edx are reads (callee_live_in's exposed)
        return set(callee_live_in(side.read, t, exposed=exposed)), set(callee_must_write(side.read, t)), \
            set(finfo(side.read, t).preserved)
    return {"ecx", "edx"}, set(), set(CALLEE_SAVED)


def successors(side, k):
    """The lines control can go to after line k: a list, or None when not known. (Unit rs11, after the audit aud17b's
    A) Every way control leaves a line is one of them or makes them not known: a fall, a call's return and a jcc's or
    a loop's fall go to the next code line only where the line's bytes end at its start (Side.fall_idx, fall_to's one
    rule, which listing_why reads too); past the listing's code (its end, a table, code reccmp lists after a table,
    which Side decodes as data), not known. Before, a last jcc's fall was dropped (`k + 1 < n`: AUD17B_end_jcc_loop's
    loop exit not seen at all), and a fall or a jump into a table's or a later line went to a data line, no
    successor."""
    ins = side.insns[k]
    if ins.flow == "unknown":
        return None
    if ins.flow in ("ret", "data"):
        return []
    if ins.flow in ("jmp", "jcc"):
        t = side.target_idx[k]
        if t is None:
            if k in side.dispatches:
                out = sorted(side.table_labels)
                return None if any(side.insns[x].flow == "data" for x in out) else out
            return None
        if side.insns[t].flow == "data":
            return None  # (a jump past the code: into a table, or onto code listed after one)
        if ins.flow == "jmp":
            return [t]
        f = side.fall_idx[k]
        return None if f is None else [t, f]
    f = side.fall_idx[k]
    return None if f is None else [f]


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
        groups.append((reads, "ops"))  # (unit rs2: an operation's operands, which check_texts tells from an address)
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


def _exposes(fi, ret_live):
    """(unit rs6, F3) May a side whose walk gives fi leave a mark its callers can read through at a ret: in a register
    they may read after it (ret_live), an xmm register or x87 position, its argument cells, a wild exit's register?
    The status flags and the x87 status word hold no address (a value rebuilt from their bits, as one rebuilt from
    branches, is not followed: the Assumptions); (unit rs7) with EXPOSE_FLAGS they do, as any cell."""
    quiet = () if EXPOSE_FLAGS else ("flags", "af", "fsw")
    return any(isinstance(f, tuple) or f in ret_live or f in CELLS and f not in quiet for f in fi.dead_left) \
        or any(f in ret_live for f in fi.dead_wild)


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
    if HIDDEN_PREFIX:
        # (unit rs6, after the audit aud13b's F6) a paired line's bytes, not only its text: capstone's text hides some
        # prefixes (`f3 f2 a5`, two repeat prefixes, and `f0 f2 a5`, lock on a movs, print as `a5`'s `movsd`), and
        # only lines whose texts differ were compared below, so a pair of moves only (every paired text equal) was
        # never (AUD13B_hidden_rep_moved, AUD13B_hidden_lock_moved). The prefix bytes and the table row (Insn.enc)
        # must be the same; what else differs is in the operands' displacements and immediates, which the equal
        # texts show the same up to reccmp's relocations (a line whose text differs: below)
        for j in range(n):
            a, b = O.insns[p[j]], R.insns[j]
            if O.text[p[j]] == R.text[j] and a.enc != b.enc and (a.addr is not None or b.addr is not None):
                v.rejects.append(f"orig {where(O, p[j])} `{O.text[p[j]]}` and ours {where(R, j)} `{R.text[j]}`: the "
                                 f"same text, other bytes (prefixes {(a.enc or (b'',))[0].hex() or 'none'} and "
                                 f"{(b.enc or (b'',))[0].hex() or 'none'}, or another table row)")
                return
    if RA_HOME:
        # (unit rs14, after the audit aud19b's AUD19B_ret_slot_skip: the integrator's ruling A) a call of a direct
        # callee whose return is not known (ret_known): it may return elsewhere than after the call, onto lines whose
        # order or registers the two sides differ in (before the early return below: a pair that only moves lines)
        for S in (O, R):
            for k, ins in enumerate(S.insns):
                if ins.call and ins.targets and not ret_known(S.read, ins.targets[0]):
                    v.rejects.append(f"{'orig' if S is O else 'ours'} {where(S, k)} `{S.text[k]}`: its callee's "
                                     f"return is not known ({_ret_why(S.read, ins.targets[0])})")
                    return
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
    exposed = DEAD_LEFT and MARK_READ_LIVE and any(_exposes(f, ret_live) for f in (fo, fr))
    sems, callee = [], {}
    for j in range(n):
        ins, rins = oi[j], R.insns[j]
        mode = "identity" if j in proven else None
        if mode is None and fo.ok and fr.ok:
            if p[j] in fo.saves and j in fr.saves and ins.mnemonic == rins.mnemonic == "push" and not (
                    exposed and not {dest_reg(ins), dest_reg(rins)} <= CALLEE_SAVED):
                # (unit rs6, F3) where a side may leave a mark at its ret, its dead frame may be read after it: a save of
                # eax, ecx or edx there is a push of its value (its partner must hold orig's), as callee_live_in takes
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
            (ro, wo, po), (rr, wr_, pr_) = call_effects(O, ins, exposed), call_effects(R, rins, exposed)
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
        elif ins.flow == "unknown" or (ins.barrier and ins.flow is None) or is_trap(ins) or succ[j] is None:
            use.append(whole(GPRSET))  # (unit rs13: a trap's handler is handed every register)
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
        zo, zr = ZERO_IDIOM.match(O.text[p[j]]), ZERO_IDIOM.match(R.text[j])
        if zo and zr and zo.group(1) == "xor" and undefined_flags("zero"):
            # (unit rs3, after the audit aud9b's AUD9B_zero_xor_af) a zero idiom reads nothing for the renaming check
            # (line_sem), but under FLAGS_STRICT the AF xor leaves undefined is a function of its operands, whose
            # values the check does not follow (they are dead there: rel holds none), so they may differ: AF must be
            # dead after it on both sides
            u = undefined_flags("zero")
            if not (O.flags_dead_after(p[j], u) and R.flags_dead_after(j, u)):
                say(j, f"a zero idiom on values that may differ: the flags it leaves undefined ({u:#x}) are read later")
                return
        for prs, comm in groups:
            ok = all(holds(f, (a, q), (b, q)) for a, b, qs in prs for q in qs)
            if not ok and comm and len(prs) == 2:
                (a1, b1, q1), (a2, b2, q2) = prs
                ok = q1 == q2 and all(holds(f, (a1, q), (b2, q)) and holds(f, (a2, q), (b1, q)) for q in q1)
                u = undefined_flags(oi[j].mnemonic) if ok and comm == "ops" else 0
                if u and not (O.flags_dead_after(p[j], u) and R.flags_dead_after(j, u)):
                    # (unit rs2, FA) the operands exchanged: the flags the operation leaves undefined may differ
                    say(j, f"its operands exchanged, the flags it leaves undefined ({u:#x}) are read later")
                    return
            if not ok:
                a, b, qs = next((a, b, qs) for a, b, qs in prs if not all(holds(f, (a, q), (b, q)) for q in qs))
                bad = next((a, q) for q in qs if not holds(f, (a, q), (b, q)))
                held = '/'.join(sorted({y[0] if len(qs) == 3 else name(y) for y in f.get(bad, ())})) or 'no register'
                what = (a, b) if len(qs) == 3 else (name(bad), name((b, bad[1])))
                say(j, f"orig's {what[0]} is not in our {what[1]} (ours holds it in {held})")
                return
        ins = oi[j]
        exit_ = j in tail or (ins.flow == "ret" and (ins.mnemonic or "").startswith("ret"))
        other_barrier = ins.barrier and ins.flow is None or is_trap(ins)  # (unit rs13: every register in place)
        if exit_ or other_barrier or ins.flow == "unknown" or succ[j] is None:
            need = tail[j] if j in tail else use[j] if exit_ else whole(GPRSET) & set(f) \
                if other_barrier else set(f)
            bad = sorted(x for x in need if not holds(f, x, x))
            if bad:
                what = 'tail call' if j in tail else 'ret' if exit_ else 'trap' if is_trap(ins) else 'barrier' \
                    if other_barrier else 'unknown flow'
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
        if ODD_SITES:
            # (unit rs8, after the audit aud15a's family) the other direct transfers to an address: loop, loope,
            # loopne and jecxz (e0..e3 rel8), xbegin (c7 f8 rel32: its fallback), a far jump or call with an absolute
            # address (ea, 9a ptr16:32; refused by decode, so its caller is UNKNOWN); before, a tail jump of these kinds
            # to f added nothing to f's live-out
            for k in range(len(data) - 1):
                if 0xE0 <= data[k] <= 0xE3:
                    t = (lo + k + 2 + struct.unpack_from("<b", data, k + 1)[0]) & 0xFFFFFFFF
                    jumps.setdefault(t, []).append(lo + k)
            k = data.find(b"\xc7\xf8")
            while 0 <= k <= len(data) - 6:
                t = (lo + k + 6 + struct.unpack_from("<i", data, k + 2)[0]) & 0xFFFFFFFF
                jumps.setdefault(t, []).append(lo + k)
                k = data.find(b"\xc7\xf8", k + 1)
            for op in (0xEA, 0x9A):
                k = data.find(bytes((op,)))
                while 0 <= k <= len(data) - 7:
                    jumps.setdefault(struct.unpack_from("<I", data, k + 1)[0], []).append(lo + k)
                    k = data.find(bytes((op,)), k + 1)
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
        succ = image_succ(self.read, f)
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
                mm = re.match(r"^jmp dword ptr \[\w+\*4 \+ (0x[0-9a-f]+)\]$", ins.text) \
                    if ins is not None and not ins.targets else None
                # ((unit rs16) a dispatch's dwords in order, table_dwords, which table_bound bounds below: the body's
                # own reading under round 7's proof; the walks follow a table's entries by its guard, jump_table)
                nx = table_dwords(self.read, f, ins.text) if mm and ins.flow == "jmp" and _TABLE_JMP.match(ins.text) \
                    else succ(a, ins) if ins is not None else None
                if nx is None:
                    ok = False
                    break
                starts[a] = size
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


TABLE_ENTRY = re.compile(r"^(start \+ (0x[0-9a-f]+|\d+)|0x[0-9a-f]+)$")  # (reccmp's jump table and data table entries)
PLACEHOLDER = re.compile(r"<OFFSET\d+>")


def _placeholders(cs, text):
    """(unit rs7) The values the placeholders of reccmp's text stand for in the capstone instruction cs: {placeholder:
    value}, by aligning the text with capstone's own (reccmp's text is capstone's with some hex numbers replaced by a
    name or a placeholder, parse_asm), or None where they do not align."""
    own = f"{cs.mnemonic} {cs.op_str}".strip()
    nums = re.findall(r"0x[0-9a-f]+", own)
    pat = "".join(re.escape(part) + ("(.+?)" if k < len(nums) else "")
                  for k, part in enumerate(re.split(r"0x[0-9a-f]+", own)))
    mm = re.fullmatch(pat, text)
    if mm is None:
        return None
    out = {}
    for g, n in zip(mm.groups(), nums):
        if PLACEHOLDER.search(g):
            if not PLACEHOLDER.fullmatch(g) or out.get(g, int(n, 16)) != int(n, 16):
                return None
            out[g] = int(n, 16)
    if len(set(PLACEHOLDER.findall(text))) != len(out):
        return None
    return out


TRAP_BYTE = b"\xcc"  # (unit rs11) int3: the one byte past a listing's end a fall may reach (fall_to)


def fall_to(read, b, starts, end):
    """(unit rs11, after the audit aud17b's A) Where control goes when it leaves a line of a listing at the address b
    (a fall, a call's return, a jcc's or a loop's fall: every way but a jump's, a ret's and a trap's), the one rule
    listing_why and check()'s successors() read: "line" where b starts a code line (starts: the listing's code lines'
    addresses); "trap" where b is past the listing's last byte (end) and holds int3 in a read-only executable section
    (code_ok): the path ends there, at a trap, by decisions 160 (no debug traps) and 175 (no handler outside the code
    read resumes it); else None: into a table's entry, into bytes no line shows, or past the end onto anything but a
    trap (code reccmp did not list, which no check reads). listing_why accepts a fall only to a line or a trap, so two
    listings same_bytes pairs both trap where a call at their end returns (GameSystem::ExitGame 0x44b580's `call exit`
    with int3 after on both sides); check() takes a trap past the end for a path not known (successors() None: every
    register in place there), the stricter reading."""
    if b in starts:
        return "line"
    if b >= end and code_ok(read, b, b + 1):
        try:
            if read(b, 1) == TRAP_BYTE:
                return "trap"
        except Exception:  # (outside the image)
            return None
    return None


def listing_why(lines, read):
    """(unit rs9, after the audit aud16b: AUD16B_exact_jump_mid, AUD16B_exact_table_run) Why one side's listing
    (reccmp's lines of one function, [(address or None, text)]; read(addr, n) its image's bytes) is not well formed, or
    None: the one check of a listing's shape, which same_bytes (the exact count, and offsetmatch.listing_bytes_why for
    offsetmatch's) and check() run on each side's whole listing. Well formed: (1) every code line (an instruction at its
    address) decodes there, in a read-only executable section (code_ok), to a kind offsetmatch.om_kind models (its one
    dispatch: fall, call, jump, jcc, ret, trap); (2) no code line overlaps another line, a code line or a table's entry
    (a jump table's 4 bytes, `start + n`; a data table's byte); (3) every direct branch target (a jump's, a conditional
    jump's, a call's) inside the listing's extent, and every jump table entry's target, is the start of a code line;
    (4) control leaves a code line (fall, call, jcc) only for a code line's start or, past the listing's last byte,
    for an int3 (fall_to's one rule, which check()'s successors() reads too: a trap, so two listings that both fall
    past their end onto one trap alike where the call there returns: GameSystem::ExitGame's `call exit`), never into
    a table's entry, into bytes no line shows or past the end onto other bytes; but from alignment padding
    (is_padding's forms) that no flow of the listing enters (from its start, a direct target or a table's entry,
    through the lines that fall), in a listing whose every jump through a register or memory is a switch's dispatch
    through a listed jump table (any other, `jmp eax`, may land on any line, as check()'s UNKNOWN_ANY reads it: unit
    rs11, after the audit aud17b's B, AUD17B_pad_computed_jump; no counted listing with such padding has one): MSVC
    pads a jump table to 4 bytes after a jmp or ret (108 counted functions), and
    check() takes such padding for no line control reaches as well (Side.runtime_entered; any other line no flow
    enters may be the runtime's: an EH funclet, which must not fall into a table either). Then every byte that runs is
    one line's, at that line's start, which the texts and same_bytes compare. (Unit rs11, after the audit aud17b's
    A) Before, any fall past the last byte passed, as "a call that does not return", which nothing checked: a loop's
    last jcc (AUD17B_end_jcc_loop) or a call whose callee returns into other bytes on each side
    (AUD17B_exact_fall_past_end) passed; of the counted functions one exact one falls past its end, onto int3 on both
    sides, and offsetmatch's R7 reads the original's two lines after its listing itself (offsetmatch.r7_tail: they are
    lines of the listing checked). Before, same_bytes compared each line's
    bytes outside its displacement and immediate fields and skipped the tables' entries: sound only where control
    enters every instruction at its start; a jne into a relocated immediate ran `c2 40 00` (ret 0x40) in orig and `c2
    50 00` in ours, and a ja onto a jump table ran its entries (absolute addresses, which differ), with texts reccmp
    finds equal."""
    import offsetmatch as om
    md = disassembler()
    spans, code, targets, computed, jt_at = [], {}, [], [], set()  # (jt_at: the jump tables' entries' addresses)
    start = next((a for a, _ in lines if a is not None), None)
    table = None
    for a, t in lines:
        if a is None:
            table = t  # (`Jump table:`, `Data table:`)
            continue
        if table and TABLE_ENTRY.match(t) or t.startswith("start + ") and TABLE_ENTRY.match(t):
            jt = t.startswith("start + ")
            spans.append((a, a + (4 if jt else 1), f"{a:#x} `{t}` (a table's entry)"))
            if jt:
                targets.append((a, t, start + int(t.split()[-1], 0), True))
                jt_at.add(a)
            continue
        table = None
        try:
            ins = next(md.disasm(read(a, 16), a), None)
        except Exception:  # (outside the image)
            ins = None
        if ins is None or ins.address != a:
            return f"{a:#x} `{t}`: not decodable"
        if not code_ok(read, a, a + ins.size):
            return f"{a:#x} `{t}`: not in a read-only executable section"
        kind, why = om.om_kind(ins)
        if kind is None:
            return f"{a:#x}: {why}"
        spans.append((a, a + ins.size, f"{a:#x} `{t}`"))
        code[a] = (a + ins.size, kind, t, bool(PADDING.match(f"{ins.mnemonic} {ins.op_str}".strip())))
        if kind in ("jump", "jcc", "call") and ins.operands and ins.operands[0].type == om.OP_IMM:
            targets.append((a, t, ins.operands[0].imm & 0xFFFFFFFF, False))
        elif kind == "jump":
            # (unit rs11, after the audit aud17b's B) a jump through a register or memory: a switch's dispatch (`jmp
            # dword ptr [R*4 + T]`, T a listed jump table's entry, as decode's dispatch and Side.dispatches read it)
            # reaches its table's entries (assumption P); any other may land on any line (check()'s UNKNOWN_ANY)
            op = ins.operands[0] if ins.operands else None
            mo = op.mem if op is not None and op.type == om.OP_MEM else None
            computed.append((a, None if mo is None or mo.base or not mo.index or mo.scale != 4 or mo.segment
                             or op.size != 4 else mo.disp & 0xFFFFFFFF))
    if not spans:
        return None
    spans.sort()
    for (_, hi, what), (lo2, _, what2) in zip(spans, spans[1:]):
        if hi > lo2:
            return f"{what} overlaps {what2}"
    end = spans[-1][1]
    entries = {lo: what for lo, _, what in spans if lo not in code}
    wild = [a for a, tab in computed if tab is None or tab not in jt_at]  # (jumps that follow no listed table)
    entered = {start} | {x for _, _, x, _ in targets}  # (the lines the listing's own flow enters, in address order)
    for a in sorted(code):
        if a in entered and code[a][1] in ("fall", "call", "jcc"):
            entered.add(code[a][0])
    for a, (b, kind, t, pad) in code.items():
        # (unit rs11, A) every way control leaves a line but a jump's, a ret's and a trap's, by fall_to's one rule: to
        # a code line, or past the end onto int3 (a trap); (B) padding no flow enters is exempt only in a listing whose
        # every jump through a register or memory follows a listed table (else such a jump may enter it)
        if kind in ("fall", "call", "jcc") and fall_to(read, b, code, end) is None \
                and (a in entered or not pad or wild):
            return f"{a:#x} `{t}`: control " + ("leaves the listing past its end onto no trap (int3)" if b >= end else
                                                "falls into " + (entries[b] if b in entries else
                                                                 f"{b:#x}, no line's start")) \
                + (f" (a padding line, but {wild[0]:#x} jumps through no listed table)" if pad and a not in entered
                   else "")
    for a, t, x, entry in targets:
        if (entry or start <= x < end) and x not in code:
            return f"{a:#x} `{t}`: its target {x:#x} is no code line's start" \
                + (f" ({entries[x]})" if x in entries else "")
    return None


def same_bytes(orig_lines, recomp_lines, read_orig, read_ours, sect_orig=None, sect_ours=None, listing=None):
    """(unit rs6, after the audit aud13b's point 2) Why two listings whose texts are equal line for line (reccmp's
    exact) are not the same code byte for byte up to relocations, or None where they are. reccmp's "exact" compares
    the listings' texts only (SequenceMatcher on parse_asm's text), and capstone's text hides some prefixes (`f0 f3 31
    c0` prints as `xor eax, eax`, `f3 f2 a5` as `a5`'s `movsd`): each paired line must have the same length and the
    same bytes outside its displacement and immediate fields, which hold the addresses reccmp relocates (and the
    constants the equal texts show equal). A table's lines (reccmp's `Jump table:` or `Data table:`, then its entries,
    `start + n` or a byte) are data, which the texts show. "Up to relocations": neither image has a .reloc section; an
    address is relocated where reccmp's text shows it by a name (the annotations' and the PDB's: the names rest on
    the annotations) or by a placeholder.
    (Unit rs7, after the audit aud14b) The listing goes on after a table: its code lines are compared as any other
    (before, the compare stopped at the first table line: AUD14B_exact_code_after_table). And a placeholder: reccmp
    names an address it has no name for `<OFFSETn>`, numbered by first use on each side, so two unnamed addresses print
    the same where each is the n-th; same_bytes checks that they are one place (AUD14B_exact_placeholder): every use of
    a placeholder stands for one address on each side (_placeholders), and the two addresses are, in .text, the same
    offset from their functions' starts, each a line of its listing (a table's or an instruction's, which the texts
    compare); in .rdata, a memory operand whose bytes there are the same over its size; anywhere else, or without
    sect_orig and sect_ours (address -> section name), not known; the same value on both sides is the same bytes
    (a constant reccmp took for an address: `or edx, 0x428000`).
    (Unit rs8) listing: (the orig listing, ours) whole, where orig_lines and recomp_lines are only some of their
    lines paired (tools/offsetmatch.py's lines of equal text, listing_bytes_why): the functions' starts and the lines a
    placeholder in .text may stand for are the whole listings'.
    (Unit rs9, after the audit aud16b) Each whole listing must be well formed first (listing_why: every byte that runs
    is a code line's, entered at its start, in a read-only executable section): the fields this skips are then only
    ever run as the operands they are (AUD16B_exact_jump_mid, AUD16B_exact_table_run)."""
    if len(orig_lines) != len(recomp_lines):
        return "the listings have other lengths"
    md = disassembler()

    def one(read, a):
        ins = next(md.disasm(read(a, 16), a), None)
        return ins if ins is not None and ins.address == a else None
    whole_o, whole_r = listing or (orig_lines, recomp_lines)
    for name, whole, read in (("orig", whole_o, read_orig), ("ours", whole_r, read_ours)):
        why = listing_why(whole, read)  # (unit rs9) each listing well formed: every byte that runs is a line's
        if why:
            return f"{name}'s listing: {why}"
    start_o = next((a for a, _ in whole_o if a is not None), None)
    start_r = next((a for a, _ in whole_r if a is not None), None)
    at_o = {a for a, _ in whole_o if a is not None}
    at_r = {a for a, _ in whole_r if a is not None}
    places = {}  # placeholder -> (orig address, ours address)
    table = False
    for (oa, ot), (ra, rt) in zip(orig_lines, recomp_lines):
        if ot != rt:
            return f"orig {oa:#x} `{ot}` and ours {ra:#x} `{rt}`: not paired" if oa is not None and ra is not None \
                else f"`{ot}` and `{rt}`: not paired"
        if oa is None or ra is None:
            if oa is not None or ra is not None:
                return f"`{ot}`: a table line on one side only"
            table = True  # (`Jump table:`, `Data table:`)
            continue
        if table and TABLE_ENTRY.match(ot) or ot.startswith("start + ") and TABLE_ENTRY.match(ot):
            continue  # (an entry: its text, equal, says it; a jump table's `start + n` is no instruction's text)
        table = False
        a, b = one(read_orig, oa), one(read_ours, ra)
        if a is None or b is None:
            return f"orig {oa:#x} or ours {ra:#x} `{ot}`: not decodable"
        if a.size != b.size or a.disp_offset != b.disp_offset or a.disp_size != b.disp_size \
                or a.imm_offset != b.imm_offset or a.imm_size != b.imm_size:
            return f"orig {oa:#x} `{ot}` ({bytes(a.bytes).hex()}) and ours {ra:#x} ({bytes(b.bytes).hex()}): " \
                   f"another encoding"
        fields = set()
        for off, size in ((a.disp_offset, a.disp_size), (a.imm_offset, a.imm_size)):
            if size:
                fields.update(range(off, off + size))
        if any(x != y for k, (x, y) in enumerate(zip(a.bytes, b.bytes)) if k not in fields):
            return f"orig {oa:#x} `{ot}` ({bytes(a.bytes).hex()}) and ours {ra:#x} ({bytes(b.bytes).hex()}): " \
                   f"other bytes outside the relocated fields"
        if PLACEHOLDER.search(ot):
            po, pr = _placeholders(a, ot), _placeholders(b, rt)
            if po is None or pr is None or po.keys() != pr.keys():
                return f"orig {oa:#x} `{ot}`: its placeholders do not align with the instruction's fields"
            sizes = {}
            for op in a.operands:
                if op.type == 3:  # (memory: its displacement's object, of the operand's size)
                    sizes[op.mem.disp & 0xFFFFFFFF] = op.size
            for ph, vo in po.items():
                vr = pr[ph]
                if places.setdefault(ph, (vo, vr)) != (vo, vr):
                    return f"orig {oa:#x} `{ot}`: {ph} stands for another address than before"
                why = None
                so, sr = (sect_orig(vo), sect_ours(vr)) if sect_orig and sect_ours else (None, None)
                if vo == vr:
                    pass  # (the same value: the field's bytes are the original's, nothing relocated: `or edx, 0x428000`)
                elif so is None or so != sr:
                    why = "its section not known, or another on each side"
                elif so == ".text":
                    if vo - start_o != vr - start_r or vo not in at_o or vr not in at_r:
                        why = "in .text, not a line of the listing at the same offset from the start on both sides"
                elif so == ".rdata":
                    n = sizes.get(vo)
                    if n is None or read_orig(vo, n) != read_ours(vr, n):
                        why = "in .rdata, not a memory operand with the same bytes on both sides"
                else:
                    why = f"in {so}, whose contents are not known"
                if why:
                    return f"orig {oa:#x} `{ot}`: {ph} (orig {vo:#x}, ours {vr:#x}) not shown one place: {why}"
    return None


class Checker:
    """relocsafe for this tree: reccmp's Compare (tools/offsetmatch.reccmp_compare) and both images."""

    def __init__(self):
        sys.path.insert(0, str(ROOT / "tools"))
        import offsetmatch
        self.compare = offsetmatch.reccmp_compare()
        self.orig = offsetmatch.Image(offsetmatch.ORIG)
        self.ours = offsetmatch.Image(offsetmatch.RECOMP)
        attach_functions(self.compare, self.orig, self.ours)  # (unit rs12: fip_why's callee places, fn_pair)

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

    def exact_bytes(self, addr):
        """(unit rs6, after the audit aud13b's point 2) Why a reccmp-exact function's code is not the original's byte
        for byte up to relocations (same_bytes), or None where it is; tools/progress.py counts an exact function only
        then."""
        res = self.compare.compare_address(addr)
        if res is not None and not res.is_function():
            return None  # (a vtable, data: no code)
        if res is None or res.rdiff is None:
            return "reccmp gives no listing to compare"
        if any(code != "equal" for code, *_ in res.rdiff.codes):
            return "reccmp's listings are not paired line for line"
        return same_bytes(lines_of(res.rdiff.orig_inst), lines_of(res.rdiff.recomp_inst, True), self.orig.read,
                          self.ours.read, *((lambda a, img=img: (img.section(a) or (None,))[0])
                                            for img in (self.orig, self.ours)))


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
