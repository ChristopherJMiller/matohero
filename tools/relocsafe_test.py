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
    "E_xmm": (False, "register xmm0"),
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
    ] + absorbed_cases()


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
    return [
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


def main():
    failed = 0
    for name, test, what in decode_cases() + site_cases():
        ok = bool(test())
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
        print(f"{'ok  ' if not why else 'FAIL'} {name}: {'safe' if v.safe else 'rejected'}"
              + (f" ({v.rejects[0][:150]})" if v.rejects else "") + ("; " + "; ".join(why) if why else ""))
        failed += bool(why)
    total = len(EXPECT) + len(site_cases()) + len(decode_cases())
    print(f"{total - failed}/{total} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
