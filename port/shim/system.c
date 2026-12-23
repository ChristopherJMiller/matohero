/* ole32, oleaut32, advapi32 and shell32 for the Linux build, stage L0 (docs/linux.md 1.10, 3.1):
 * "not available" answers, logged, and the user folder. No COM (no WMI pads, no Game Explorer:
 * access granted), no registry (the language stays the default). */
#include <windows.h>
#include <shlobj.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shim.h"

HRESULT WINAPI CoInitialize(LPVOID reserved) {
    BH_STUB("() = S_OK");
    return S_OK;
}

HRESULT WINAPI CoInitializeEx(LPVOID reserved, DWORD co_init) {
    BH_STUB("(%#lx) = S_OK", co_init);
    return S_OK;
}

void WINAPI CoUninitialize(void) {
    BH_STUB("()");
}

HRESULT WINAPI CoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID *object) {
    BH_STUB("({%08lx-...}) = REGDB_E_CLASSNOTREG", clsid->Data1);
    *object = NULL;
    return REGDB_E_CLASSNOTREG;
}

HRESULT WINAPI CoSetProxyBlanket(IUnknown *proxy, DWORD authn, DWORD authz, OLECHAR *server_name, DWORD authn_level,
                                 DWORD imp_level, void *auth_info, DWORD capabilities) {
    BH_STUB("(%p) = E_FAIL", (void *)proxy);
    return E_FAIL;
}

BSTR WINAPI SysAllocString(const OLECHAR *text) {
    BH_STUB("() = NULL");
    return NULL;
}

void WINAPI SysFreeString(BSTR text) {
    BH_STUB("(%p)", (void *)text);
}

LSTATUS WINAPI RegOpenKeyExA(HKEY key, LPCSTR sub_key, DWORD options, REGSAM desired, PHKEY result) {
    BH_STUB("(%p, \"%s\") = ERROR_FILE_NOT_FOUND", (void *)key, sub_key != NULL ? sub_key : "");
    *result = NULL;
    return ERROR_FILE_NOT_FOUND;
}

LSTATUS WINAPI RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size) {
    BH_STUB("(%p, \"%s\") = ERROR_FILE_NOT_FOUND", (void *)key, name != NULL ? name : "");
    return ERROR_FILE_NOT_FOUND;
}

LSTATUS WINAPI RegCloseKey(HKEY key) {
    BH_STUB("(%p) = ERROR_SUCCESS", (void *)key);
    return ERROR_SUCCESS;
}

/* The user folder (decision 8): BH_USER_DIR, else $XDG_DATA_HOME, else ~/.local/share. The game
 * adds TTales\<title>\ itself. */
HRESULT WINAPI SHGetFolderPathA(HWND window, int csidl, HANDLE token, DWORD flags, LPSTR path) {
    const char *dir = getenv("BH_USER_DIR"), *home;

    if (dir != NULL) {
        snprintf(path, MAX_PATH, "%s", dir);
    } else if ((dir = getenv("XDG_DATA_HOME")) != NULL && *dir != '\0') {
        snprintf(path, MAX_PATH, "%s", dir);
    } else {
        home = getenv("HOME");
        snprintf(path, MAX_PATH, "%s/.local/share", home != NULL ? home : ".");
    }
    BH_STUB("(%#x) = S_OK, \"%s\"", csidl, path);
    return S_OK;
}

int WINAPI SHCreateDirectoryExA(HWND window, LPCSTR path, const SECURITY_ATTRIBUTES *attributes) {
    BH_STUB("(\"%s\") = ERROR_ACCESS_DENIED", path);
    return ERROR_ACCESS_DENIED;
}

HINSTANCE WINAPI ShellExecuteA(HWND window, LPCSTR operation, LPCSTR file, LPCSTR parameters, LPCSTR directory,
                               int show) {
    BH_STUB("(\"%s\", \"%s\") = 2 (not found)", operation != NULL ? operation : "", file != NULL ? file : "");
    return (HINSTANCE)2;
}
