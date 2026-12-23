/* kernel32 and winmm for the Linux build, stage L0 (docs/linux.md 7): every call the game makes
 * (build/obj's imports), logged. Time, sleeping, the module's name and the memory figures answer
 * for real (a few lines each, and the start-up divides by the clock's frequency); threads, files
 * and libraries fail; synchronisation objects are dummies that never block (one thread). L1 makes
 * them real (port/shim on SDL3). */
#include <windows.h>
#include <mmsystem.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "shim.h"

static DWORD last_error;
/* What the dummy handles point at: one per kind, so a log line says which it is. */
static char dummy_event, dummy_mutex, dummy_module;
#define PSEUDO_PROCESS ((HANDLE)(LONG_PTR)-1)
#define PSEUDO_THREAD ((HANDLE)(LONG_PTR)-2)

static unsigned long long now_ns(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
}

/* Threads */

HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES attributes, SIZE_T stack_size, LPTHREAD_START_ROUTINE start,
                           LPVOID parameter, DWORD flags, LPDWORD thread_id) {
    BH_STUB("(stack %lu, start %p, parameter %p, flags %#lx) = NULL (L0: no threads)", stack_size, (void *)start,
            parameter, flags);
    if (thread_id != NULL) {
        *thread_id = 0;
    }
    last_error = ERROR_ACCESS_DENIED;
    return NULL;
}

DWORD WINAPI ResumeThread(HANDLE thread) {
    BH_STUB("(%p) = -1", thread);
    return (DWORD)-1;
}

BOOL WINAPI SetThreadPriority(HANDLE thread, int priority) {
    BH_STUB("(%p, %d) = TRUE", thread, priority);
    return TRUE;
}

HANDLE WINAPI GetCurrentThread(void) {
    BH_STUB("() = %p", PSEUDO_THREAD);
    return PSEUDO_THREAD;
}

HANDLE WINAPI GetCurrentProcess(void) {
    BH_STUB("() = %p", PSEUDO_PROCESS);
    return PSEUDO_PROCESS;
}

BOOL WINAPI SetPriorityClass(HANDLE process, DWORD priority_class) {
    BH_STUB("(%p, %#lx) = TRUE", process, priority_class);
    return TRUE;
}

BOOL WINAPI GetProcessAffinityMask(HANDLE process, PDWORD_PTR process_mask, PDWORD_PTR system_mask) {
    BH_STUB("(%p) = TRUE, masks 1, 1", process);
    *process_mask = 1;
    *system_mask = 1;
    return TRUE;
}

BOOL WINAPI SetProcessAffinityMask(HANDLE process, DWORD_PTR mask) {
    BH_STUB("(%p, %#lx) = TRUE", process, mask);
    return TRUE;
}

/* Synchronisation: dummies (one thread in L0) */

HANDLE WINAPI CreateEventA(LPSECURITY_ATTRIBUTES attributes, BOOL manual_reset, BOOL initial_state, LPCSTR name) {
    BH_STUB("(manual %d, initial %d, \"%s\") = event", manual_reset, initial_state, name != NULL ? name : "");
    return &dummy_event;
}

BOOL WINAPI SetEvent(HANDLE event) {
    BH_STUB("(%p) = TRUE", event);
    return TRUE;
}

BOOL WINAPI ResetEvent(HANDLE event) {
    BH_STUB("(%p) = TRUE", event);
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

DWORD WINAPI WaitForSingleObject(HANDLE handle, DWORD milliseconds) {
    BH_STUB("(%p, %lu) = WAIT_OBJECT_0", handle, milliseconds);
    return WAIT_OBJECT_0;
}

DWORD WINAPI WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL wait_all, DWORD milliseconds) {
    BH_STUB("(%lu, all %d, %lu) = WAIT_OBJECT_0", count, wait_all, milliseconds);
    return WAIT_OBJECT_0;
}

BOOL WINAPI CloseHandle(HANDLE handle) {
    BH_STUB("(%p) = TRUE", handle);
    return TRUE;
}

void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION section) {
    BH_STUB("(%p)", (void *)section);
    memset(section, 0, sizeof(*section));
}

void WINAPI DeleteCriticalSection(LPCRITICAL_SECTION section) {
    BH_STUB("(%p)", (void *)section);
}

void WINAPI EnterCriticalSection(LPCRITICAL_SECTION section) {
    BH_STUB("(%p)", (void *)section);
    section->RecursionCount++;
}

void WINAPI LeaveCriticalSection(LPCRITICAL_SECTION section) {
    BH_STUB("(%p)", (void *)section);
    section->RecursionCount--;
}

/* Time */

void WINAPI Sleep(DWORD milliseconds) {
    struct timespec ts;

    BH_STUB("(%lu)", milliseconds);
    ts.tv_sec = milliseconds / 1000;
    ts.tv_nsec = (long)(milliseconds % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
    }
}

DWORD WINAPI GetTickCount(void) {
    DWORD t = (DWORD)(now_ns() / 1000000ull);

    BH_STUB("() = %lu", t);
    return t;
}

DWORD WINAPI timeGetTime(void) {
    DWORD t = (DWORD)(now_ns() / 1000000ull);

    BH_STUB("() = %lu", t);
    return t;
}

/* The performance counter in microseconds. */
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *count) {
    count->QuadPart = (LONGLONG)(now_ns() / 1000ull);
    BH_STUB("() = TRUE, %lld", count->QuadPart);
    return TRUE;
}

BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *frequency) {
    frequency->QuadPart = 1000000;
    BH_STUB("() = TRUE, 1000000");
    return TRUE;
}

DWORD WINAPI GetLastError(void) {
    BH_STUB("() = %lu", last_error);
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

/* Files: Win32 file handles fail in L0 (the game's own files go through the CRT and bh_fopen) */

HANDLE WINAPI CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES attributes, DWORD disposition,
                          DWORD flags, HANDLE template_file) {
    BH_STUB("(\"%s\", %#lx, %lu) = INVALID_HANDLE_VALUE", name, access, disposition);
    last_error = ERROR_FILE_NOT_FOUND;
    return INVALID_HANDLE_VALUE;
}

BOOL WINAPI ReadFile(HANDLE file, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED overlapped) {
    BH_STUB("(%p, %lu) = FALSE", file, size);
    if (read != NULL) {
        *read = 0;
    }
    last_error = ERROR_INVALID_HANDLE;
    return FALSE;
}

DWORD WINAPI SetFilePointer(HANDLE file, LONG distance, PLONG distance_high, DWORD method) {
    BH_STUB("(%p, %ld, %lu) = INVALID_SET_FILE_POINTER", file, distance, method);
    last_error = ERROR_INVALID_HANDLE;
    return INVALID_SET_FILE_POINTER;
}

DWORD WINAPI GetFileAttributesA(LPCSTR name) {
    BH_STUB("(\"%s\") = INVALID_FILE_ATTRIBUTES", name);
    last_error = ERROR_FILE_NOT_FOUND;
    return INVALID_FILE_ATTRIBUTES;
}

BOOL WINAPI CreateDirectoryA(LPCSTR name, LPSECURITY_ATTRIBUTES attributes) {
    BH_STUB("(\"%s\") = FALSE", name);
    last_error = ERROR_ACCESS_DENIED;
    return FALSE;
}

BOOL WINAPI MoveFileA(LPCSTR from, LPCSTR to) {
    BH_STUB("(\"%s\", \"%s\") = FALSE", from, to);
    last_error = ERROR_ACCESS_DENIED;
    return FALSE;
}

BOOL WINAPI DeleteFileA(LPCSTR name) {
    BH_STUB("(\"%s\") = FALSE", name);
    last_error = ERROR_ACCESS_DENIED;
    return FALSE;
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
