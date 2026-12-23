/* user32 and gdi32 for the Linux build, stage L0 (docs/linux.md 7): logged. The window is a dummy
 * that CreateGameWindow (pcapi.cpp) accepts, so start-up carries on to PCInitGraphicsCaps; there are
 * no messages. L1 puts the window on SDL3 (port/sdl). */
#include <windows.h>

#include <stdio.h>

#include "shim.h"

static struct HWND__ dummy_window;

ATOM WINAPI RegisterClassExA(const WNDCLASSEXA *wc) {
    BH_STUB("(\"%s\") = 1", wc->lpszClassName != NULL ? wc->lpszClassName : "");
    return 1;
}

HWND WINAPI CreateWindowExA(DWORD ex_style, LPCSTR class_name, LPCSTR title, DWORD style, int x, int y, int width,
                            int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID param) {
    BH_STUB("(\"%s\", \"%s\", %#lx, %d, %d, %dx%d) = window", class_name, title, style, x, y, width, height);
    return &dummy_window;
}

BOOL WINAPI DestroyWindow(HWND window) {
    BH_STUB("(%p) = TRUE", (void *)window);
    return TRUE;
}

BOOL WINAPI ShowWindow(HWND window, int show) {
    BH_STUB("(%p, %d) = FALSE", (void *)window, show);
    return FALSE;
}

BOOL WINAPI UpdateWindow(HWND window) {
    BH_STUB("(%p) = TRUE", (void *)window);
    return TRUE;
}

BOOL WINAPI SetForegroundWindow(HWND window) {
    BH_STUB("(%p) = TRUE", (void *)window);
    return TRUE;
}

BOOL WINAPI IsIconic(HWND window) {
    BH_STUB("(%p) = FALSE", (void *)window);
    return FALSE;
}

BOOL WINAPI MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint) {
    BH_STUB("(%p, %d, %d, %dx%d) = TRUE", (void *)window, x, y, width, height);
    return TRUE;
}

/* No frame: the client area is the window. */
BOOL WINAPI AdjustWindowRect(LPRECT rect, DWORD style, BOOL menu) {
    BH_STUB("((%ld, %ld, %ld, %ld), %#lx) = TRUE, unchanged", rect->left, rect->top, rect->right, rect->bottom, style);
    return TRUE;
}

HICON WINAPI LoadIconA(HINSTANCE instance, LPCSTR name) {
    BH_STUB("(%p) = NULL", (void *)instance);
    return NULL;
}

HCURSOR WINAPI LoadCursorA(HINSTANCE instance, LPCSTR name) {
    BH_STUB("(%p) = NULL", (void *)instance);
    return NULL;
}

HCURSOR WINAPI SetCursor(HCURSOR cursor) {
    BH_STUB("(%p) = NULL", (void *)cursor);
    return NULL;
}

LRESULT WINAPI DefWindowProcA(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    BH_STUB("(%p, %#x) = 0", (void *)window, message);
    return 0;
}

BOOL WINAPI PeekMessageA(LPMSG msg, HWND window, UINT first, UINT last, UINT remove) {
    BH_STUB("() = FALSE");
    return FALSE;
}

BOOL WINAPI TranslateMessage(const MSG *msg) {
    BH_STUB("(%#x) = FALSE", msg->message);
    return FALSE;
}

LRESULT WINAPI DispatchMessageA(const MSG *msg) {
    BH_STUB("(%#x) = 0", msg->message);
    return 0;
}

LRESULT WINAPI SendMessageA(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    BH_STUB("(%p, %#x) = 0", (void *)window, message);
    return 0;
}

void WINAPI PostQuitMessage(int exit_code) {
    BH_STUB("(%d)", exit_code);
}

/* The text on stderr; OK, or Abort for an assertion's Abort/Retry/Ignore. */
int WINAPI MessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type) {
    int answer = (type & 0xf) == MB_ABORTRETRYIGNORE ? IDABORT : IDOK;

    BH_STUB("(\"%s\", \"%s\", %#x) = %d", text != NULL ? text : "", caption != NULL ? caption : "", type, answer);
    return answer;
}

int WINAPI GetSystemMetrics(int index) {
    int value = index == SM_CXSCREEN ? 1024 : index == SM_CYSCREEN ? 768 : 0;

    BH_STUB("(%d) = %d", index, value);
    return value;
}

/* Nothing to save or switch off: the accessibility keys, screen saver and power settings. */
BOOL WINAPI SystemParametersInfoA(UINT action, UINT param, PVOID pv_param, UINT win_ini) {
    BH_STUB("(%#x, %u) = FALSE", action, param);
    return FALSE;
}

BOOL WINAPI DeleteObject(HGDIOBJ object) {
    BH_STUB("(%p) = FALSE", object);
    return FALSE;
}
