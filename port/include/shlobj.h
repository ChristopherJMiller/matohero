/* <shlobj.h> for the Linux build: the user folder and its creation (pcapi.cpp). */
#ifndef BH_PORT_SHLOBJ_H
#define BH_PORT_SHLOBJ_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CSIDL_APPDATA 0x001a
#define CSIDL_LOCAL_APPDATA 0x001c
#define CSIDL_PERSONAL 0x0005
#define CSIDL_FLAG_CREATE 0x8000
#define SHGFP_TYPE_CURRENT 0
HRESULT WINAPI SHGetFolderPathA(HWND window, int csidl, HANDLE token, DWORD flags, LPSTR path);
int WINAPI SHCreateDirectoryExA(HWND window, LPCSTR path, const SECURITY_ATTRIBUTES *attributes);

#ifdef __cplusplus
}
#endif

#endif
