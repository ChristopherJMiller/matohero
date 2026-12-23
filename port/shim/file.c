/* kernel32's files for the Linux build (docs/linux.md 1.6): Win32 file handles on POSIX file
 * descriptors, through bh_path_native (path.c), so names are Windows-style, matched
 * case-insensitively, read from BH_GAME_DIR when the current directory hasn't got them, and never
 * written there. nusound.cpp reads samples (inside bionicle.dat, at an offset, or loose) and the
 * streams' RIFF/WAVE files this way (a .wgt that isn't there comes from its .ogg: port/mixer/ogg.c);
 * nufile_pc.c and pcapi.cpp make folders, rename and delete. */
#include <windows.h>
#include <shlobj.h>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../mixer/ogg.h"
#include "shim.h"

#define FILE_MAGIC 0x46494c45u

typedef struct {
    struct bh_handle h;
    int fd;
} bh_file;

static DWORD error_from_errno(int err) {
    switch (err) {
    case ENOENT:
        return ERROR_FILE_NOT_FOUND;
    case ENOTDIR:
        return ERROR_PATH_NOT_FOUND;
    case EEXIST:
        return ERROR_ALREADY_EXISTS;
    case ENOMEM:
        return ERROR_NOT_ENOUGH_MEMORY;
    default:
        return ERROR_ACCESS_DENIED;
    }
}

HANDLE WINAPI CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES attributes, DWORD disposition,
                          DWORD flags, HANDLE template_file) {
    char native[PATH_MAX];
    int oflags, writes = (access & GENERIC_WRITE) != 0, existed, fd;
    struct stat st;
    bh_file *f;

    switch (access & (GENERIC_READ | GENERIC_WRITE)) {
    case GENERIC_WRITE:
        oflags = O_WRONLY;
        break;
    case GENERIC_READ | GENERIC_WRITE:
        oflags = O_RDWR;
        break;
    default:
        oflags = O_RDONLY;
        break;
    }
    switch (disposition) {
    case CREATE_NEW:
        oflags |= O_CREAT | O_EXCL;
        break;
    case CREATE_ALWAYS:
        oflags |= O_CREAT | O_TRUNC;
        break;
    case OPEN_ALWAYS:
        oflags |= O_CREAT;
        break;
    case TRUNCATE_EXISTING:
        oflags |= O_TRUNC;
        break;
    default:
        break;
    }
    if (oflags & (O_CREAT | O_TRUNC)) {
        writes = 1;
    }
    if (bh_path_native(name, writes, native, sizeof(native)) == NULL) {
        bh_last_error = ERROR_ACCESS_DENIED;
        return INVALID_HANDLE_VALUE;
    }
    existed = stat(native, &st) == 0;
    if (existed && S_ISDIR(st.st_mode)) {
        bh_last_error = ERROR_ACCESS_DENIED;
        return INVALID_HANDLE_VALUE;
    }
    fd = open(native, oflags | O_CLOEXEC, 0644);
    if (fd < 0 && errno == ENOENT && !writes) {
        /* A stream's .wgt from its .ogg (the music path, port/mixer/ogg.c). */
        void *ogg = bh_ogg_open(name);

        if (ogg != NULL) {
            bh_last_error = ERROR_SUCCESS;
            return ogg;
        }
        errno = ENOENT;
    }
    if (fd < 0) {
        bh_last_error = error_from_errno(errno);
        bh_port_log("CreateFileA(\"%s\", %#lx, %lu) -> \"%s\": %s", name, access, disposition, native,
                    strerror(errno));
        return INVALID_HANDLE_VALUE;
    }
    f = malloc(sizeof(*f));
    if (f == NULL) {
        close(fd);
        bh_last_error = ERROR_NOT_ENOUGH_MEMORY;
        return INVALID_HANDLE_VALUE;
    }
    f->h.kind = FILE_MAGIC;
    f->fd = fd;
    /* As Windows: success, with ERROR_ALREADY_EXISTS when CREATE_ALWAYS or OPEN_ALWAYS found it. */
    bh_last_error = existed && (disposition == CREATE_ALWAYS || disposition == OPEN_ALWAYS) ? ERROR_ALREADY_EXISTS
                                                                                            : ERROR_SUCCESS;
    BH_STUB("(\"%s\", %#lx, %lu) -> \"%s\" = %p", name, access, disposition, native, (void *)f);
    return &f->h;
}

static bh_file *as_file(HANDLE handle) {
    struct bh_handle *h = handle;

    return h != NULL && h != INVALID_HANDLE_VALUE && h->kind == FILE_MAGIC ? (bh_file *)h : NULL;
}

/* All of size unless the file ends first (then TRUE with fewer bytes; 0 at the end). */
BOOL WINAPI ReadFile(HANDLE handle, LPVOID buffer, DWORD size, LPDWORD read_bytes, LPOVERLAPPED overlapped) {
    bh_file *f = as_file(handle);
    DWORD got = 0;

    if (read_bytes != NULL) {
        *read_bytes = 0;
    }
    if (f == NULL && handle != NULL && handle != INVALID_HANDLE_VALUE &&
        ((struct bh_handle *)handle)->kind == BH_OGG_MAGIC) {
        unsigned n = 0;
        int ok = bh_ogg_read(handle, buffer, size, &n);

        if (read_bytes != NULL) {
            *read_bytes = n;
        }
        return ok;
    }
    if (f == NULL) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return FALSE;
    }
    while (got < size) {
        ssize_t n = read(f->fd, (char *)buffer + got, size - got);

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            bh_last_error = error_from_errno(errno);
            if (read_bytes != NULL) {
                *read_bytes = got;
            }
            return FALSE;
        }
        if (n == 0) {
            break;
        }
        got += (DWORD)n;
    }
    if (read_bytes != NULL) {
        *read_bytes = got;
    }
    return TRUE;
}

BOOL WINAPI WriteFile(HANDLE handle, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped) {
    bh_file *f = as_file(handle);
    DWORD put = 0;

    if (written != NULL) {
        *written = 0;
    }
    if (f == NULL) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return FALSE;
    }
    while (put < size) {
        ssize_t n = write(f->fd, (const char *)buffer + put, size - put);

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            bh_last_error = error_from_errno(errno);
            break;
        }
        put += (DWORD)n;
    }
    if (written != NULL) {
        *written = put;
    }
    return put == size;
}

/* The new position's low 32 bits (and its high ones in distance_high, when given); a position
 * before the start fails, one past the end doesn't. */
DWORD WINAPI SetFilePointer(HANDLE handle, LONG distance, PLONG distance_high, DWORD method) {
    bh_file *f = as_file(handle);
    long long offset = distance_high != NULL ? ((long long)*distance_high << 32) | (unsigned long)distance : distance;
    int whence = method == FILE_CURRENT ? SEEK_CUR : method == FILE_END ? SEEK_END : SEEK_SET;
    off_t pos;

    if (f == NULL && handle != NULL && handle != INVALID_HANDLE_VALUE &&
        ((struct bh_handle *)handle)->kind == BH_OGG_MAGIC) {
        long long p = bh_ogg_seek(handle, offset, method == FILE_CURRENT ? 1 : method == FILE_END ? 2 : 0);

        if (p < 0) {
            bh_last_error = ERROR_NEGATIVE_SEEK;
            return INVALID_SET_FILE_POINTER;
        }
        if (distance_high != NULL) {
            *distance_high = (LONG)(p >> 32);
        }
        bh_last_error = ERROR_SUCCESS;
        return (DWORD)p;
    }
    if (f == NULL) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return INVALID_SET_FILE_POINTER;
    }
    pos = lseek(f->fd, (off_t)offset, whence);
    if (pos < 0) {
        bh_last_error = errno == EINVAL ? ERROR_NEGATIVE_SEEK : error_from_errno(errno);
        return INVALID_SET_FILE_POINTER;
    }
    if (distance_high != NULL) {
        *distance_high = (LONG)((long long)pos >> 32);
    }
    bh_last_error = ERROR_SUCCESS;
    return (DWORD)pos;
}

BOOL WINAPI CloseHandle(HANDLE handle) {
    struct bh_handle *h = handle;
    bh_file *f = as_file(handle);

    if (f != NULL) {
        close(f->fd);
        f->h.kind = 0;
        free(f);
        return TRUE;
    }
    if (h == NULL || h == INVALID_HANDLE_VALUE) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return FALSE;
    }
    if (h != BH_PSEUDO_PROCESS && h != BH_PSEUDO_THREAD && h->kind == BH_OGG_MAGIC) {
        bh_ogg_close(h);
        return TRUE;
    }
    if (h == BH_PSEUDO_PROCESS || h == BH_PSEUDO_THREAD || h->kind == BH_MUTEX_MAGIC) {
        return TRUE;
    }
    if (bh_close_sync(handle)) {
        return TRUE;
    }
    bh_last_error = ERROR_INVALID_HANDLE;
    return FALSE;
}

/* A folder, or a file (FILE_ATTRIBUTE_ARCHIVE, as Windows marks new files; read-only where it
 * can't be written). */
DWORD WINAPI GetFileAttributesA(LPCSTR name) {
    char native[PATH_MAX];
    struct stat st;
    DWORD attributes;

    if (bh_path_native(name, 0, native, sizeof(native)) == NULL || stat(native, &st) != 0) {
        bh_last_error = ERROR_FILE_NOT_FOUND;
        BH_STUB("(\"%s\") = INVALID_FILE_ATTRIBUTES", name);
        return INVALID_FILE_ATTRIBUTES;
    }
    attributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE;
    if (access(native, W_OK) != 0) {
        attributes |= FILE_ATTRIBUTE_READONLY;
    }
    BH_STUB("(\"%s\") -> \"%s\" = %#lx", name, native, attributes);
    return attributes;
}

/* One folder; its parent must exist (ERROR_PATH_NOT_FOUND otherwise), and an existing one fails
 * with ERROR_ALREADY_EXISTS. */
BOOL WINAPI CreateDirectoryA(LPCSTR name, LPSECURITY_ATTRIBUTES attributes) {
    char native[PATH_MAX];

    if (bh_path_native(name, 1, native, sizeof(native)) == NULL) {
        bh_last_error = ERROR_ACCESS_DENIED;
        return FALSE;
    }
    if (mkdir(native, 0755) != 0) {
        bh_last_error = errno == ENOENT ? ERROR_PATH_NOT_FOUND : error_from_errno(errno);
        BH_STUB("(\"%s\") -> \"%s\" = FALSE (%s)", name, native, strerror(errno));
        return FALSE;
    }
    BH_STUB("(\"%s\") -> \"%s\" = TRUE", name, native);
    return TRUE;
}

/* Every missing folder of the path (shell32; a trailing separator is allowed). */
int WINAPI SHCreateDirectoryExA(HWND window, LPCSTR path, const SECURITY_ATTRIBUTES *attributes) {
    char native[PATH_MAX];
    size_t i, n;

    if (bh_path_native(path, 1, native, sizeof(native)) == NULL) {
        return ERROR_ACCESS_DENIED;
    }
    n = strlen(native);
    for (i = 1; i <= n; i++) {
        if (native[i] == '/' || native[i] == '\0') {
            char c = native[i];

            native[i] = '\0';
            if (mkdir(native, 0755) != 0 && errno != EEXIST) {
                BH_STUB("(\"%s\") = %d (%s)", path, errno, strerror(errno));
                return (int)error_from_errno(errno);
            }
            native[i] = c;
        }
    }
    BH_STUB("(\"%s\") -> \"%s\" = ERROR_SUCCESS", path, native);
    return ERROR_SUCCESS;
}

/* Fails if the target exists (MoveFileA doesn't replace). */
BOOL WINAPI MoveFileA(LPCSTR from, LPCSTR to) {
    char native_from[PATH_MAX], native_to[PATH_MAX];
    struct stat st;

    if (bh_path_native(from, 1, native_from, sizeof(native_from)) == NULL ||
        bh_path_native(to, 1, native_to, sizeof(native_to)) == NULL) {
        bh_last_error = ERROR_ACCESS_DENIED;
        return FALSE;
    }
    if (stat(native_to, &st) == 0) {
        bh_last_error = ERROR_ALREADY_EXISTS;
        return FALSE;
    }
    if (rename(native_from, native_to) != 0) {
        bh_last_error = error_from_errno(errno);
        BH_STUB("(\"%s\", \"%s\") = FALSE (%s)", from, to, strerror(errno));
        return FALSE;
    }
    BH_STUB("(\"%s\", \"%s\") = TRUE", from, to);
    return TRUE;
}

BOOL WINAPI DeleteFileA(LPCSTR name) {
    char native[PATH_MAX];

    if (bh_path_native(name, 1, native, sizeof(native)) == NULL) {
        bh_last_error = ERROR_ACCESS_DENIED;
        return FALSE;
    }
    if (unlink(native) != 0) {
        bh_last_error = error_from_errno(errno);
        BH_STUB("(\"%s\") = FALSE (%s)", name, strerror(errno));
        return FALSE;
    }
    BH_STUB("(\"%s\") = TRUE", name);
    return TRUE;
}
