/* user32 and gdi32 for the Linux build (docs/linux.md 1.3): logged. The game window is an SDL
 * window (port/sdl/window.c: pc_hwnd is its SDL_Window *), which MoveWindow, ShowWindow and the rest
 * act on; the window class and message calls are only reached by Windows code (pcapi.cpp's
 * CreateGameWindow and PCProcessMessages are port/sdl's on Linux), and stay stubs. */
#include <SDL3/SDL.h>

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
    SDL_Window *w = (SDL_Window *)window;
    BOOL was_visible = w != NULL && (SDL_GetWindowFlags(w) & SDL_WINDOW_HIDDEN) == 0;

    BH_STUB("(%p, %d) = %d", (void *)window, show, was_visible);
    if (w != NULL) {
        if (show == SW_HIDE) {
            SDL_HideWindow(w);
        } else {
            SDL_ShowWindow(w);
            if (show == SW_RESTORE) {
                SDL_RestoreWindow(w);
            }
        }
    }
    return was_visible;
}

BOOL WINAPI UpdateWindow(HWND window) {
    BH_STUB("(%p) = TRUE", (void *)window);
    return TRUE;
}

BOOL WINAPI SetForegroundWindow(HWND window) {
    BH_STUB("(%p) = TRUE", (void *)window);
    if (window != NULL) {
        SDL_RaiseWindow((SDL_Window *)window);
    }
    return TRUE;
}

BOOL WINAPI IsIconic(HWND window) {
    BOOL iconic = window != NULL && (SDL_GetWindowFlags((SDL_Window *)window) & SDL_WINDOW_MINIMIZED) != 0;

    BH_STUB("(%p) = %d", (void *)window, iconic);
    return iconic;
}

/* d3dCalls.cpp sizes the window to a windowed mode before the device takes the client size from it
 * (a zero back buffer size): applied at once (SDL_SyncWindow), so DXVK sees the new size. */
BOOL WINAPI MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint) {
    SDL_Window *w = (SDL_Window *)window;

    BH_STUB("(%p, %d, %d, %dx%d) = TRUE", (void *)window, x, y, width, height);
    if (w == NULL) {
        return FALSE;
    }
    SDL_SetWindowPosition(w, x, y);
    SDL_SetWindowSize(w, width, height);
    SDL_SyncWindow(w);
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

/* The screen's size from SDL's desktop mode (1024x768 before SDL's video starts); 0 for the rest
 * (SM_MEDIACENTER among them). */
int WINAPI GetSystemMetrics(int index) {
    const SDL_DisplayMode *mode = SDL_WasInit(SDL_INIT_VIDEO) ? SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()) : NULL;
    int value = index == SM_CXSCREEN ? (mode != NULL ? mode->w : 1024) : index == SM_CYSCREEN ? (mode != NULL ? mode->h : 768) : 0;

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
