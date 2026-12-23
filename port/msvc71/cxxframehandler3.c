/* The C++ exception handler clang's tables name, on MSVC 7.1's CRT. Built by the clang build only
 * (CMakeLists.txt, when it links against toolchain/msvc71); tools/build.py never sees port/.
 *
 * clang emits x86 C++ EH tables for the 2005 CRT: FuncInfo version 3 (magic 0x19930522), each
 * function's handler thunk `mov eax, offset FuncInfo; jmp ___CxxFrameHandler3`. 7.1's CRT has
 * only __CxxFrameHandler, and its __InternalCxxFrameHandler takes version 1 alone: it compares
 * the magic (low 29 bits) with 0x19930520 and otherwise calls _inconsistency(), which ends in
 * terminate() and abort(). So the first exception dispatched through a clang frame with
 * destructors ended the game with "Runtime Error! This application has requested the Runtime to
 * terminate it in an unusual way."
 *
 * Version 3 only adds fields after version 1's seven (pESTypeList, EHFlags); the unwind and try
 * block maps are the same, and so is the funclets' frame convention (EBP = registration node +
 * 0xc, as 7.1's _CallSettingFrame sets it). This handler gives 7.1's a copy of the first seven
 * fields with version 1's magic (the top three flag bits kept). The copy lives in this frame,
 * which stays on the stack for as long as 7.1's handler uses it: it unwinds and runs catch
 * blocks below this frame, and a catch's continuation jumps past it only after it is done. */

/* MSVC 7.1's handler (libcmt's frame.obj): FuncInfo in eax, then cdecl with the handler's four
 * arguments (exception record, registration node, context, dispatcher context). Called from asm
 * only. */
extern void __CxxFrameHandler(void);

__declspec(naked) void __CxxFrameHandler3(void) {
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 28
        mov ecx, [eax]
        and ecx, 0xe0000000
        or ecx, 0x19930520
        mov [esp], ecx
        mov ecx, [eax + 4]
        mov [esp + 4], ecx
        mov ecx, [eax + 8]
        mov [esp + 8], ecx
        mov ecx, [eax + 12]
        mov [esp + 12], ecx
        mov ecx, [eax + 16]
        mov [esp + 16], ecx
        mov ecx, [eax + 20]
        mov [esp + 20], ecx
        mov ecx, [eax + 24]
        mov [esp + 24], ecx
        mov eax, esp
        push dword ptr [ebp + 20]
        push dword ptr [ebp + 16]
        push dword ptr [ebp + 12]
        push dword ptr [ebp + 8]
        call __CxxFrameHandler
        mov esp, ebp
        pop ebp
        ret
    }
}
