/* kernel32 and winmm for the Linux build (docs/linux.md 1.4-1.6): what isn't threads,
 * synchronisation (sync.c) or files (file.c). Time, the module's name and the memory figures answer
 * for real; priorities and affinity are accepted and ignored; libraries fail to load (nvcpl.cpp's
 * NVCPL.dll). Calls are logged (shim.h) unless they are made every frame. */
#include <windows.h>
#include <mmsystem.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "shim.h"

#define last_error bh_last_error
static char dummy_module;
/* The single-instance mutex (CreateGameWindow): no other process has it. */
static struct bh_handle dummy_mutex = {BH_MUTEX_MAGIC};

static unsigned long long now_ns(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
}

/* The process: priorities and affinity are ignored (nutime_pc.c pins itself to CPU 0 around each
 * clock read, which a monotonic clock doesn't need). */

HANDLE WINAPI GetCurrentProcess(void) {
    return BH_PSEUDO_PROCESS;
}

BOOL WINAPI SetPriorityClass(HANDLE process, DWORD priority_class) {
    BH_STUB("(%p, %#lx) = TRUE", process, priority_class);
    return TRUE;
}

BOOL WINAPI GetProcessAffinityMask(HANDLE process, PDWORD_PTR process_mask, PDWORD_PTR system_mask) {
    *process_mask = 1;
    *system_mask = 1;
    return TRUE;
}

BOOL WINAPI SetProcessAffinityMask(HANDLE process, DWORD_PTR mask) {
    return TRUE;
}

HANDLE WINAPI CreateMutexA(LPSECURITY_ATTRIBUTES attributes, BOOL initial_owner, LPCSTR name) {
    BH_STUB("(owner %d, \"%s\") = mutex (not already existing)", initial_owner, name != NULL ? name : "");
    last_error = ERROR_SUCCESS;
    return &dummy_mutex;
}

BOOL WINAPI ReleaseMutex(HANDLE mutex) {
    BH_STUB("(%p) = TRUE", mutex);
    return TRUE;
}

/* Time */

DWORD WINAPI GetTickCount(void) {
    return (DWORD)(now_ns() / 1000000ull);
}

DWORD WINAPI timeGetTime(void) {
    return (DWORD)(now_ns() / 1000000ull);
}

/* The performance counter in microseconds. */
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *count) {
    count->QuadPart = (LONGLONG)(now_ns() / 1000ull);
    return TRUE;
}

BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *frequency) {
    frequency->QuadPart = 1000000;
    return TRUE;
}

DWORD WINAPI GetLastError(void) {
    return last_error;
}

void WINAPI GlobalMemoryStatus(LPMEMORYSTATUS buffer) {
    long pages = sysconf(_SC_PHYS_PAGES), avail = sysconf(_SC_AVPHYS_PAGES), page = sysconf(_SC_PAGESIZE);
    unsigned long long total = (unsigned long long)pages * (unsigned long long)page;
    unsigned long long free_bytes = (unsigned long long)avail * (unsigned long long)page;

    /* As Windows does on machines with more than 4 GB: capped at 2 GB (a 32-bit SIZE_T). */
    if (total > 0x7fffffffull) {
        total = 0x7fffffffull;
    }
    if (free_bytes > total) {
        free_bytes = total;
    }
    buffer->dwLength = sizeof(*buffer);
    buffer->dwMemoryLoad = total != 0 ? (DWORD)(100 - free_bytes * 100 / total) : 0;
    buffer->dwTotalPhys = (SIZE_T)total;
    buffer->dwAvailPhys = (SIZE_T)free_bytes;
    buffer->dwTotalPageFile = (SIZE_T)total;
    buffer->dwAvailPageFile = (SIZE_T)free_bytes;
    buffer->dwTotalVirtual = 0x7ffe0000;
    buffer->dwAvailVirtual = 0x7ffe0000;
    BH_STUB("() total %lu, available %lu", buffer->dwTotalPhys, buffer->dwAvailPhys);
}

DWORD WINAPI ExpandEnvironmentStringsA(LPCSTR src, LPSTR dst, DWORD size) {
    DWORD n = (DWORD)strlen(src) + 1;

    BH_STUB("(\"%s\") = %lu, unexpanded", src, n);
    if (dst != NULL && size >= n) {
        memcpy(dst, src, n);
    }
    return n;
}

/* Modules */

HMODULE WINAPI GetModuleHandleA(LPCSTR name) {
    HMODULE module = name == NULL ? (HMODULE)&dummy_module : NULL;

    BH_STUB("(\"%s\") = %p", name != NULL ? name : "(null)", (void *)module);
    return module;
}

/* The game's folder with the original's file name: what the game takes its own path to be. */
DWORD WINAPI GetModuleFileNameA(HMODULE module, LPSTR name, DWORD size) {
    const char *dir = getenv("BH_GAME_DIR");
    char path[MAX_PATH];
    DWORD n;

    snprintf(path, sizeof(path), "%s/Bionicle.exe", dir != NULL ? dir : ".");
    n = (DWORD)strlen(path);
    if (size == 0) {
        return 0;
    }
    if (n >= size) {
        n = size - 1;
    }
    memcpy(name, path, n);
    name[n] = '\0';
    BH_STUB("(%p) = %lu, \"%s\"", (void *)module, n, name);
    return n;
}

HMODULE WINAPI LoadLibraryA(LPCSTR name) {
    BH_STUB("(\"%s\") = NULL", name);
    last_error = ERROR_FILE_NOT_FOUND;
    return NULL;
}

FARPROC WINAPI GetProcAddress(HMODULE module, LPCSTR name) {
    BH_STUB("(%p, \"%s\") = NULL", (void *)module, name);
    return NULL;
}

BOOL WINAPI FreeLibrary(HMODULE module) {
    BH_STUB("(%p) = FALSE", (void *)module);
    return FALSE;
}

void WINAPI OutputDebugStringA(LPCSTR text) {
    BH_STUB("(\"%s\")", text);
}

void WINAPI DebugBreak(void) {
    BH_STUB("(): abort");
    abort();
}

/* ASCII only (the game's text is its own NUWCHAR). */
int WINAPI MultiByteToWideChar(UINT code_page, DWORD flags, LPCSTR src, int src_size, LPWSTR dst, int dst_size) {
    int n = src_size < 0 ? (int)strlen(src) + 1 : src_size, i;

    BH_STUB("(%u, \"%.*s\") = %d", code_page, n, src, n);
    if (dst_size == 0) {
        return n;
    }
    if (n > dst_size) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        dst[i] = (WCHAR)(unsigned char)src[i];
    }
    return n;
}

/* Versions: not Windows Vista, so no Game Explorer check. */
BOOL WINAPI VerifyVersionInfoA(LPOSVERSIONINFOEXA info, DWORD type_mask, DWORDLONG condition_mask) {
    BH_STUB("(%lu.%lu) = FALSE", info->dwMajorVersion, info->dwMinorVersion);
    return FALSE;
}

ULONGLONG WINAPI VerSetConditionMask(ULONGLONG condition_mask, DWORD type_mask, BYTE condition) {
    int bit;

    for (bit = 0; bit < 8; bit++) {
        if (type_mask & (1ul << bit)) {
            condition_mask |= (ULONGLONG)(condition & 7) << (bit * 3);
        }
    }
    BH_STUB("(%#lx, %u) = %#llx", type_mask, condition, condition_mask);
    return condition_mask;
}
