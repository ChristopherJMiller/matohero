/* Statically linked library code our functions call, named for reccmp so calls into it
 * compare as matches. Not compiled; reccmp only reads the markers. */

// LIBRARY: BIONICLE 0x5b4d0c
// _ftol2

// LIBRARY: BIONICLE 0x5b6500
// _CIpow

// LIBRARY: BIONICLE 0x5b5980
// _chkstk

// LIBRARY: BIONICLE 0x5b4c97
// __security_check_cookie

// LIBRARY: BIONICLE 0x5b4daf
// vsprintf

// LIBRARY: BIONICLE 0x5b4c0e
// sprintf

// LIBRARY: BIONICLE 0x5b4ca5
// printf

// LIBRARY: BIONICLE 0x5b5349
// `eh vector destructor iterator'

// LIBRARY: BIONICLE 0x5b53a9
// `eh vector constructor iterator'

// GLOBAL: BIONICLE 0x639088
extern unsigned int __security_cookie;

// LIBRARY: BIONICLE 0x5b6248
// fread

// LIBRARY: BIONICLE 0x5b6314
// fclose

// LIBRARY: BIONICLE 0x5b646c
// fwrite

// LIBRARY: BIONICLE 0x5b6aea
// fopen

// LIBRARY: BIONICLE 0x5b6afd
// remove

// LIBRARY: BIONICLE 0x5b6e3b
// ftell

// LIBRARY: BIONICLE 0x5b6f0b
// fseek

// LIBRARY: BIONICLE 0x5b6f60
// _alldiv

// LIBRARY: BIONICLE 0x5b6930
// _allmul

// LIBRARY: BIONICLE 0x5b68c0
// _aulldiv

// LIBRARY: BIONICLE 0x5b6a7c
// malloc

// LIBRARY: BIONICLE 0x5b6964
// free

// LIBRARY: BIONICLE 0x5b5820
// strstr

// LIBRARY: BIONICLE 0x5b58c0
// strchr

/* d3dx9_30.dll's import thunks (the D3DX headers don't declare dllimport, so calls go
 * through a jmp to the import). Addresses from the jmp's import slot. */
// LIBRARY: BIONICLE 0x587dc2
// _D3DXMatrixScaling@16

// LIBRARY: BIONICLE 0x587dc8
// _D3DXMatrixRotationX@8

// LIBRARY: BIONICLE 0x587dce
// _D3DXMatrixOrthoLH@20

// LIBRARY: BIONICLE 0x587dd4
// _D3DXCreateTextureFromFileInMemory@16

// LIBRARY: BIONICLE 0x587dda
// _D3DXCreateFontA@48

// LIBRARY: BIONICLE 0x587de0
// _D3DXCreateCubeTextureFromFileInMemory@16

// LIBRARY: BIONICLE 0x587de6
// _D3DXCreateEffect@36

// LIBRARY: BIONICLE 0x587dec
// _D3DXCreateEffectPool@4

/* dinput8.dll's (dinput.h doesn't declare it dllimport either). */
// LIBRARY: BIONICLE 0x5898b0
// _DirectInput8Create@20

// LIBRARY: BIONICLE 0x5b4a22
// _D3DXCreateEffectCompiler@28

// LIBRARY: BIONICLE 0x5b4a28
// _D3DXCreateBuffer@8

// LIBRARY: BIONICLE 0x5b4a2e
// _D3DXCompileShader@40

// LIBRARY: BIONICLE 0x5b5be0
// strncpy

// LIBRARY: BIONICLE 0x5b7010
// memset

// LIBRARY: BIONICLE 0x5b7780
// memmove

// LIBRARY: BIONICLE 0x5b7070
// strcpy

// LIBRARY: BIONICLE 0x5b7080
// strcat

// LIBRARY: BIONICLE 0x5b57d3
// exit

// LIBRARY: BIONICLE 0x5b57e4
// _exit

// LIBRARY: BIONICLE 0x5b7603
// raise

// LIBRARY: BIONICLE 0x5b7210
// strlen

// LIBRARY: BIONICLE 0x5b71a9
// wcsstr

// LIBRARY: BIONICLE 0x5b7173
// swscanf

// LIBRARY: BIONICLE 0x5b7168
// abs

/* xinput1_1.dll's import thunks. */
// LIBRARY: BIONICLE 0x58b45c
// _XInputGetCapabilities@12

// LIBRARY: BIONICLE 0x58b462
// _XInputGetState@8

// LIBRARY: BIONICLE 0x5c4fad
// _strdup

// LIBRARY: BIONICLE 0x5935b0
// std::vector<ShaderCompilerBufferAllocator *,std::allocator<ShaderCompilerBufferAllocator *> >::_Insert_n

// LIBRARY: BIONICLE 0x5934b0
// std::vector<ShaderCompilerBufferAllocator *,std::allocator<ShaderCompilerBufferAllocator *> >::_Xlen

// LIBRARY: BIONICLE 0x593070
// std::vector<ShaderCompilerBufferAllocator *,std::allocator<ShaderCompilerBufferAllocator *> >::_Ufill

// LIBRARY: BIONICLE 0x5926d0
// std::vector<ShaderCompilerBufferAllocator *,std::allocator<ShaderCompilerBufferAllocator *> >::_Ucopy<ShaderCompilerBufferAllocator * *>

// LIBRARY: BIONICLE 0x591940
// std::fill<ShaderCompilerBufferAllocator * *,ShaderCompilerBufferAllocator *>

// LIBRARY: BIONICLE 0x591bb0
// std::copy_backward<ShaderCompilerBufferAllocator * *,ShaderCompilerBufferAllocator * *>

// LIBRARY: BIONICLE 0x5b74d4
// _except_handler3

// LIBRARY: BIONICLE 0x5b4a34
// operator new(unsigned int)

/* operator delete(void *), paired by its symbol (2026-12-22): by the name `operator delete(void *)`
 * it never paired; our calls to it showed that text only while reccmp numbered three overloads by
 * their arguments, and /OPT:ICF folds the two empty placement deletes away. */
// LIBRARY: BIONICLE 0x5b52d2 SYMBOL
// ??3@YAXPAX@Z

// LIBRARY: BIONICLE 0x5b7abd
// operator delete[]

/* d3d9.dll's import thunk. */
// LIBRARY: BIONICLE 0x587df2
// _Direct3DCreate9@4

// LIBRARY: BIONICLE 0x5b4d90
// _allshl

// LIBRARY: BIONICLE 0x5b5500
// floor

// LIBRARY: BIONICLE 0x5b561d
// srand

// LIBRARY: BIONICLE 0x5b562a
// rand

// LIBRARY: BIONICLE 0x5b6120
// isalnum

// LIBRARY: BIONICLE 0x5b60e6
// ispunct

// LIBRARY: BIONICLE 0x5b6294
// sscanf

// LIBRARY: BIONICLE 0x5b5db0
// qsort

/* The statically linked CRT's internals: each original address holds the same routine as
 * ours (same code over its extent; the differences are CRT data and calls, named below). */
// LIBRARY: BIONICLE 0x5b8457
// _flsbuf

// LIBRARY: BIONICLE 0x5b85fe
// _output

// LIBRARY: BIONICLE 0x5b9a9b
// _getptd

// LIBRARY: BIONICLE 0x5b5710
// doexit

/* The statically linked CRT's internals (found by walking the original's and our copy's code in
 * step: the same instructions, differing only in the addresses of the data and callees below). */

// LIBRARY: BIONICLE 0x5b4c66
// report_failure

// LIBRARY: BIONICLE 0x5b51e4
// __global_unwind2

// LIBRARY: BIONICLE 0x5b5226
// __local_unwind2

// LIBRARY: BIONICLE 0x5b52ba
// _NLG_Notify

// LIBRARY: BIONICLE 0x5b564c
// __crtExitProcess

// LIBRARY: BIONICLE 0x5b568e
// _initterm

// LIBRARY: BIONICLE 0x5b59bd
// _amsg_exit

// LIBRARY: BIONICLE 0x5b6033
// isdigit

// LIBRARY: BIONICLE 0x5b606d
// isxdigit

// LIBRARY: BIONICLE 0x5b60ac
// isspace

// LIBRARY: BIONICLE 0x5b6a8e
// _fsopen

// LIBRARY: BIONICLE 0x5b7c48
// _callnewh

// LIBRARY: BIONICLE 0x5b8570
// write_char

// LIBRARY: BIONICLE 0x5b85a3
// write_multi_char

// LIBRARY: BIONICLE 0x5b85c7
// write_string

// LIBRARY: BIONICLE 0x5b8e20
// __security_error_handler

// LIBRARY: BIONICLE 0x5b8f6c
// __SEH_prolog

// LIBRARY: BIONICLE 0x5b8fa7
// __SEH_epilog

// LIBRARY: BIONICLE 0x5b90a4
// _lock_file2

// LIBRARY: BIONICLE 0x5b90f6
// _unlock_file2

// LIBRARY: BIONICLE 0x5ba361
// _unlock

// LIBRARY: BIONICLE 0x5ba376
// _mtinitlocknum

// LIBRARY: BIONICLE 0x5ba416
// _lock

// LIBRARY: BIONICLE 0x5ba4cf
// _NMSG_WRITE

// LIBRARY: BIONICLE 0x5ba647
// _FF_MSGBANNER

// LIBRARY: BIONICLE 0x5baea1
// __isctype_mt

// LIBRARY: BIONICLE 0x5bafe8
// __updatetlocinfo_lk

// LIBRARY: BIONICLE 0x5bb0a9
// __updatetlocinfo

// LIBRARY: BIONICLE 0x5bb0e4
// _filbuf

// LIBRARY: BIONICLE 0x5bb1c5
// _read_lk

// LIBRARY: BIONICLE 0x5bb44d
// _inc

// LIBRARY: BIONICLE 0x5bb463
// _input

// LIBRARY: BIONICLE 0x5bc28e
// _close_lk

// LIBRARY: BIONICLE 0x5bc3d7
// _write_lk

// LIBRARY: BIONICLE 0x5bc593
// _write

// LIBRARY: BIONICLE 0x5bda30
// __sbh_find_block

// LIBRARY: BIONICLE 0x5bda5b
// __sbh_free_block

// LIBRARY: BIONICLE 0x5bdd73
// __sbh_alloc_new_region

// LIBRARY: BIONICLE 0x5bde2a
// __sbh_alloc_new_group

// LIBRARY: BIONICLE 0x5be20f
// __sbh_alloc_block

// LIBRARY: BIONICLE 0x5be50b
// _openfile

// LIBRARY: BIONICLE 0x5be673
// _errno

// LIBRARY: BIONICLE 0x5be67c
// __doserrno

// LIBRARY: BIONICLE 0x5be685
// _dosmaperr

// LIBRARY: BIONICLE 0x5be6f8
// _getstream

// LIBRARY: BIONICLE 0x5be81a
// _lseek_lk

// LIBRARY: BIONICLE 0x5be88e
// _lseek

// LIBRARY: BIONICLE 0x5c0111
// _ValidateEH3RN

// LIBRARY: BIONICLE 0x5c0a82
// _getbuf

// LIBRARY: BIONICLE 0x5c0ac6
// _isatty

// LIBRARY: BIONICLE 0x5c0b50
// wctomb

// LIBRARY: BIONICLE 0x5c0b80
// _aulldvrm

// LIBRARY: BIONICLE 0x5c0c15
// __crtMessageBoxA

// LIBRARY: BIONICLE 0x5c0d0e
// calloc

// LIBRARY: BIONICLE 0x5c143a
// __crtInitCritSecAndSpinCount

// LIBRARY: BIONICLE 0x5c1509
// __crtGetStringTypeA

// LIBRARY: BIONICLE 0x5c1ae0
// _lseeki64_lk

// LIBRARY: BIONICLE 0x5c1b63
// _set_osfhnd

// LIBRARY: BIONICLE 0x5c1bdf
// _free_osfhnd

// LIBRARY: BIONICLE 0x5c1c5e
// _get_osfhandle

// LIBRARY: BIONICLE 0x5c1c9f
// _lock_fhandle

// LIBRARY: BIONICLE 0x5c1d3f
// _unlock_fhandle

// LIBRARY: BIONICLE 0x5c1d61
// _alloc_osfhnd

// LIBRARY: BIONICLE 0x5c1edd
// _ungetc_lk

// LIBRARY: BIONICLE 0x5c1f8e
// _resetstkoflw

// LIBRARY: BIONICLE 0x5c2131
// mbtowc

// LIBRARY: BIONICLE 0x5c3083
// _tsopen_lk

// LIBRARY: BIONICLE 0x5c336a
// _sopen

// LIBRARY: BIONICLE 0x5c44ca
// __ansicp

// LIBRARY: BIONICLE 0x5c4511
// __convertcp

// LIBRARY: BIONICLE 0x5c473e
// atol

// LIBRARY: BIONICLE 0x5c47c6
// _chsize_lk

// LIBRARY: BIONICLE 0x5c4f41
// _setmode_lk

// LIBRARY: BIONICLE 0x5c51d8
// _RtlUnwind@16

/* The CRT's data those functions use (original address, our map's name without its leading underscore). */
// GLOBAL: BIONICLE 0x639110
extern FILE _iob[];

// GLOBAL: BIONICLE 0x5f1558
extern const char __lookuptable[];

// GLOBAL: BIONICLE 0x5f90ac
extern _PVFV __xp_a[];

// GLOBAL: BIONICLE 0x5f90b4
extern _PVFV __xp_z[];

// GLOBAL: BIONICLE 0x5f90b8
extern _PVFV __xt_a[];

// GLOBAL: BIONICLE 0x5f90c0
extern _PVFV __xt_z[];

// GLOBAL: BIONICLE 0x639090
extern const unsigned long __NLG_Destination[];

// GLOBAL: BIONICLE 0x6390a0
extern void (*_aexit_rtn)(int);

// GLOBAL: BIONICLE 0x6390a4
extern int __app_type;

// GLOBAL: BIONICLE 0x6390f0
extern _PVFV _cfltcvt_tab[6];

// GLOBAL: BIONICLE 0x639108
extern char *__nullstring;

// GLOBAL: BIONICLE 0x63910c
extern unsigned short *__wnullstring;

// GLOBAL: BIONICLE 0x639394
extern unsigned long __tlsindex;

// GLOBAL: BIONICLE 0x639560
extern struct _XCPT_ACTION _XcptActTab[];

// GLOBAL: BIONICLE 0x6395e8
extern struct ioinfo __badioinfo;

// GLOBAL: BIONICLE 0x639618
extern struct threadlocaleinfostruct __initiallocinfo;

// GLOBAL: BIONICLE 0x63966c
extern struct threadlocaleinfostruct *__ptlocinfo;

// GLOBAL: BIONICLE 0x639ad0
extern int __mb_cur_max;

// GLOBAL: BIONICLE 0x639ad4
extern char *__decimal_point;

// GLOBAL: BIONICLE 0x639b0c
extern const unsigned short *_pctype;

// GLOBAL: BIONICLE 0x3544944
extern int _umaskval;

// GLOBAL: BIONICLE 0x3544948
extern unsigned int _osplatform;

// GLOBAL: BIONICLE 0x3544954
extern unsigned int _winmajor;

// GLOBAL: BIONICLE 0x3544980
extern char _exitflag;

// GLOBAL: BIONICLE 0x3544984
extern int _C_Termination_Done;

// GLOBAL: BIONICLE 0x3544988
extern int _C_Exit_Done;

// GLOBAL: BIONICLE 0x3544994
extern int __error_mode;

// GLOBAL: BIONICLE 0x35449b4
extern unsigned int _cflush;

// GLOBAL: BIONICLE 0x35449c4
extern PFLS_GETVALUE_FUNCTION gpFlsGetValue;

// GLOBAL: BIONICLE 0x35449c8
extern PFLS_SETVALUE_FUNCTION gpFlsSetValue;

// GLOBAL: BIONICLE 0x3544b20
extern int _adbgmsg;

// GLOBAL: BIONICLE 0x3544c40
extern int _newmode;

// GLOBAL: BIONICLE 0x3544d00
extern unsigned int __lc_codepage;

// GLOBAL: BIONICLE 0x3544d2c
extern int _commode;

// GLOBAL: BIONICLE 0x3544df8
extern int _fmode;

// GLOBAL: BIONICLE 0x362a540
extern void *__sbh_pHeaderDefer;

// GLOBAL: BIONICLE 0x362a544
extern int __sbh_cntHeaderList;

// GLOBAL: BIONICLE 0x362a548
extern void *__sbh_pHeaderList;

// GLOBAL: BIONICLE 0x362a54c
extern unsigned int __sbh_threshold;

// GLOBAL: BIONICLE 0x362a550
extern void *__sbh_pHeaderScan;

// GLOBAL: BIONICLE 0x362a554
extern int __sbh_sizeHeaderList;

// GLOBAL: BIONICLE 0x362a558
extern int __sbh_indGroupDefer;

// GLOBAL: BIONICLE 0x362a55c
extern void *_crtheap;

// GLOBAL: BIONICLE 0x362a560
extern int __active_heap;

// GLOBAL: BIONICLE 0x362a564
extern int _nhandle;

// GLOBAL: BIONICLE 0x362a580
extern struct ioinfo *__pioinfo[64];

// GLOBAL: BIONICLE 0x362a688
extern void **__piob;

// GLOBAL: BIONICLE 0x362b6a0
extern int _nstream;

// GLOBAL: BIONICLE 0x362b6ac
extern _PVFV *__onexitend;

// GLOBAL: BIONICLE 0x362b6b0
extern _PVFV *__onexitbegin;

/* More CRT internals, named as the PDB names them (the walk found the callees and handlers of the above). */

// LIBRARY: BIONICLE 0x592510
// std::basic_string<char,std::char_traits<char>,std::allocator<char> >::erase

// LIBRARY: BIONICLE 0x592590
// std::basic_string<char,std::char_traits<char>,std::allocator<char> >::_Copy

// LIBRARY: BIONICLE 0x5b4a7f
// std::_String_base::_Xran

// LIBRARY: BIONICLE 0x5b4ad7
// std::_String_base::_Xlen

// LIBRARY: BIONICLE 0x5b5204
// __unwind_handler

// LIBRARY: BIONICLE 0x5b674a
// _flush

// LIBRARY: BIONICLE 0x5b75d5
// siglookup

// LIBRARY: BIONICLE 0x5b7ac2
// _CxxThrowException

// LIBRARY: BIONICLE 0x5b7fb0
// __EH_prolog

// LIBRARY: BIONICLE 0x5b9075
// _lock_file

// LIBRARY: BIONICLE 0x5b9119
// _stbuf

// LIBRARY: BIONICLE 0x5b91a1
// _ftbuf

// LIBRARY: BIONICLE 0x5ba1f0
// _floor_default

// LIBRARY: BIONICLE 0x5bb3a2
// _read

// LIBRARY: BIONICLE 0x5bc640
// _CIpow_pentium4

// LIBRARY: BIONICLE 0x5be999
// _winput

// LIBRARY: BIONICLE 0x5bf85e
// wcslen

// LIBRARY: BIONICLE 0x5bf874
// _raise_exc

// LIBRARY: BIONICLE 0x5bfb19
// _handle_exc

// LIBRARY: BIONICLE 0x5bfd3d
// _set_errno

// LIBRARY: BIONICLE 0x5bfd65
// _errcode

// LIBRARY: BIONICLE 0x5bfd92
// _umatherr

// LIBRARY: BIONICLE 0x5bfe30
// _handle_qnan1

// LIBRARY: BIONICLE 0x5bfe83
// _except1

// LIBRARY: BIONICLE 0x5bff3f
// _set_exp

// LIBRARY: BIONICLE 0x5bff69
// _sptype

// LIBRARY: BIONICLE 0x5bffc4
// _decomp

// LIBRARY: BIONICLE 0x5c0080
// _statfp

// LIBRARY: BIONICLE 0x5c008b
// _clrfp

// LIBRARY: BIONICLE 0x5c0097
// _ctrlfp

// LIBRARY: BIONICLE 0x5c00bb
// _set_statfp

// LIBRARY: BIONICLE 0x5c13dd
// _matherr

// LIBRARY: BIONICLE 0x5c1419
// _frnd

// LIBRARY: BIONICLE 0x5c142a
// __crtInitCritSecNoSpinCount

// LIBRARY: BIONICLE 0x5c1f49
// ungetc

// LIBRARY: BIONICLE 0x5c3416
// iswctype

// LIBRARY: BIONICLE 0x5c3468
// _getwc_lk

// LIBRARY: BIONICLE 0x5c3673
// iswspace

// LIBRARY: BIONICLE 0x5c382b
// wcstombs

// LIBRARY: BIONICLE 0x5c4b30
// _filwbuf

// LIBRARY: BIONICLE 0x5b5d10
// strrchr

/* The data of those routines. */

// GLOBAL: BIONICLE 0x6393a8
extern struct lockentry _locktable[];

// GLOBAL: BIONICLE 0x6394c8
extern struct rterr rterrs[];

// GLOBAL: BIONICLE 0x6395d8
extern int _First_FPE_Indx;

// GLOBAL: BIONICLE 0x6395dc
extern int _Num_FPE;

// GLOBAL: BIONICLE 0x6395e4
extern int _XcptActTabCount;

// GLOBAL: BIONICLE 0x639840
extern struct errentry errtable[];

// GLOBAL: BIONICLE 0x639b10
extern const unsigned short *_pwctype;

// GLOBAL: BIONICLE 0x3544998
extern void (*ctrlc_action)(int);

// GLOBAL: BIONICLE 0x354499c
extern void (*ctrlbreak_action)(int);

// GLOBAL: BIONICLE 0x35449a0
extern void (*abort_action)(int);

// GLOBAL: BIONICLE 0x35449a4
extern void (*term_action)(int);

// GLOBAL: BIONICLE 0x35449ac
extern int (*_pnhHeap)(unsigned int);

// GLOBAL: BIONICLE 0x35449b0
extern void (*user_handler)(int);

// GLOBAL: BIONICLE 0x35449b8
extern void *_stdbuf[2];

// GLOBAL: BIONICLE 0x3544c48
extern int nValidPages;

// GLOBAL: BIONICLE 0x3544c50
extern unsigned int rgValidPages[];

// GLOBAL: BIONICLE 0x3544c90
extern long lModifying;

// GLOBAL: BIONICLE 0x3544c98
extern void *pfnMessageBoxA;

// GLOBAL: BIONICLE 0x3544c9c
extern void *pfnGetActiveWindow;

// GLOBAL: BIONICLE 0x3544ca0
extern void *pfnGetLastActivePopup;

// GLOBAL: BIONICLE 0x3544ca4
extern void *pfnGetProcessWindowStation;

// GLOBAL: BIONICLE 0x3544ca8
extern void *pfnGetUserObjectInformationA;

// GLOBAL: BIONICLE 0x3544cb0
extern void *__crtInitCritSecAndSpinCount;

// GLOBAL: BIONICLE 0x362a680
extern int __use_sse2_mathfcns;

/* Statically linked std code the exe holds twice (our copies are the shader_parser.obj
 * instantiations); named by their decorated symbols, because the overloads share one
 * undecorated name. Where two of ours have identical code the pick follows the caller or the
 * vtable stored. */

// LIBRARY: BIONICLE 0x593040 SYMBOL
// ??1?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@XZ

// LIBRARY: BIONICLE 0x5930b0 SYMBOL
// ??_Elogic_error@std@@UAEPAXI@Z

// LIBRARY: BIONICLE 0x5930d0 SYMBOL
// ??1?$vector@PAUShaderCompilerBufferAllocator@@V?$allocator@PAUShaderCompilerBufferAllocator@@@std@@@std@@QAE@XZ

// LIBRARY: BIONICLE 0x593100 SYMBOL
// ?assign@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV12@ABV12@II@Z

// LIBRARY: BIONICLE 0x5931f0 SYMBOL
// ?assign@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAEAAV12@PBDI@Z

// LIBRARY: BIONICLE 0x593350 SYMBOL
// ??0logic_error@std@@QAE@ABV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@1@@Z

// LIBRARY: BIONICLE 0x5933b0 SYMBOL
// ??1logic_error@std@@UAE@XZ

// LIBRARY: BIONICLE 0x593470 SYMBOL
// ??0?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@PBD@Z

// LIBRARY: BIONICLE 0x593520 SYMBOL
// ??0logic_error@std@@QAE@ABV01@@Z

/* Data _Xlen (0x5934b0) names. */
// STRING: BIONICLE 0x5f0c54
static const char vector_too_long[] = "vector<T> too long";

// VTABLE: BIONICLE 0x5f12c4
namespace std {
struct length_error {
};
}

// VTABLE: BIONICLE 0x5f12b8
namespace std {
struct logic_error {
};
}

/* The CRT's exception class the logic_error functions call. */
// LIBRARY: BIONICLE 0x5b7afc SYMBOL
// ??0exception@@QAE@XZ

// LIBRARY: BIONICLE 0x5b7b55 SYMBOL
// ??0exception@@QAE@ABV0@@Z

// LIBRARY: BIONICLE 0x5b7ba7 SYMBOL
// ??1exception@@UAE@XZ

// VTABLE: BIONICLE 0x5f14e0
struct exception {
};

// LIBRARY: BIONICLE 0x5b7bca SYMBOL
// ??_Eexception@@UAEPAXI@Z

// LIBRARY: BIONICLE 0x5b7bbd SYMBOL
// ?what@exception@@UBEPBDXZ

// STRING: BIONICLE 0x5f14e8
static const char unknown_exception[] = "Unknown exception";

// GLOBAL: BIONICLE 0x5f71f8
// __TI3?AVlength_error@std@@
