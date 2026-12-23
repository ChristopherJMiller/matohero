/* ole32, oleaut32, advapi32 and shell32 for the Linux build, stage L0 (docs/linux.md 1.10, 3.1):
 * "not available" answers, logged, and the user folder. COM has only WMI's locator (L5: port/shim/wmi.c, for
 * IsXInputDevice); no Game Explorer (access granted), no registry (the language stays the default). */
#include <windows.h>
#include <shlobj.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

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
    if (bh_wmi_create(clsid, object)) {
        BH_STUB("({%08lx-...}) = S_OK, WMI's locator (port/shim/wmi.c)", clsid->Data1);
        return S_OK;
    }
    BH_STUB("({%08lx-...}) = REGDB_E_CLASSNOTREG", clsid->Data1);
    *object = NULL;
    return REGDB_E_CLASSNOTREG;
}

HRESULT WINAPI CoSetProxyBlanket(IUnknown *proxy, DWORD authn, DWORD authz, OLECHAR *server_name, DWORD authn_level,
                                 DWORD imp_level, void *auth_info, DWORD capabilities) {
    BH_STUB("(%p) = E_FAIL", (void *)proxy);
    return E_FAIL;
}

/* A BSTR: the length in bytes before the characters, and a terminating 0. */
BSTR WINAPI SysAllocString(const OLECHAR *text) {
    size_t n = text != NULL ? wcslen(text) : 0;
    DWORD *b;

    if (text == NULL || (b = malloc(sizeof(DWORD) + (n + 1) * sizeof(OLECHAR))) == NULL) {
        return NULL;
    }
    *b = (DWORD)(n * sizeof(OLECHAR));
    memcpy(b + 1, text, (n + 1) * sizeof(OLECHAR));
    return (BSTR)(b + 1);
}

void WINAPI SysFreeString(BSTR text) {
    if (text != NULL) {
        free((DWORD *)text - 1);
    }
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

/* The user folder (decision 8): BH_USER_DIR, else $XDG_DATA_HOME, else ~/.local/share (the XDG base
 * directory specification's default; a relative XDG_DATA_HOME is ignored, as it says). */
void bh_user_folder(char *path, size_t size) {
    const char *dir = getenv("BH_USER_DIR"), *home;

    if (dir != NULL && *dir != '\0') {
        snprintf(path, size, "%s", dir);
    } else if ((dir = getenv("XDG_DATA_HOME")) != NULL && dir[0] == '/') {
        snprintf(path, size, "%s", dir);
    } else {
        home = getenv("HOME");
        snprintf(path, size, "%s/.local/share", home != NULL ? home : ".");
    }
}

/* CSIDL_LOCAL_APPDATA, %LOCALAPPDATA% on Windows: the user folder. The game adds EIDOS\BIONICLE Heroes\
 * itself (PCSetGameNames' names). */
HRESULT WINAPI SHGetFolderPathA(HWND window, int csidl, HANDLE token, DWORD flags, LPSTR path) {
    bh_user_folder(path, MAX_PATH);
    BH_STUB("(%#x) = S_OK, \"%s\"", csidl, path);
    return S_OK;
}

HINSTANCE WINAPI ShellExecuteA(HWND window, LPCSTR operation, LPCSTR file, LPCSTR parameters, LPCSTR directory,
                               int show) {
    BH_STUB("(\"%s\", \"%s\") = 2 (not found)", operation != NULL ? operation : "", file != NULL ? file : "");
    return (HINSTANCE)2;
}
