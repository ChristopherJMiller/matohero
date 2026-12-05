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
// strrchr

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

// LIBRARY: BIONICLE 0x5b52d2
// operator delete(void *)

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
