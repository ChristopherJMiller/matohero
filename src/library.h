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

/* d3dx9_30.dll's import thunk (the D3DX headers don't declare dllimport, so calls go
 * through a jmp to the import). */
// LIBRARY: BIONICLE 0x587dce
// _D3DXMatrixOrthoLH@20

// LIBRARY: BIONICLE 0x5b5be0
// strncpy
