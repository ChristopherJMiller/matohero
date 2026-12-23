/* bhdx9 (docs/linux.md 2.2): a stand-in for Wine's wine/debug.h, for the d3dx9 files ported from Wine
 * (port/bhdx9/wine). Our own code, not Wine's: the same macro names, printed to stderr by
 * port/bhdx9/debug.c when BHDX9_DEBUG asks for them (1: ERR and FIXME, 2: and WARN, 3: and TRACE). */
#ifndef __WINE_WINE_DEBUG_H
#define __WINE_WINE_DEBUG_H

#include <windows.h>

int bhdx9_debug_level(void);
void bhdx9_debug_printf(const char *cls, const char *func, const char *format, ...);

#define WINE_DEFAULT_DEBUG_CHANNEL(ch)
#define WINE_DECLARE_DEBUG_CHANNEL(ch)

#define BHDX9_DPRINTF(level, cls, ...) \
    do { \
        if (bhdx9_debug_level() >= (level)) \
            bhdx9_debug_printf(cls, __func__, __VA_ARGS__); \
    } while (0)

#define TRACE(...) BHDX9_DPRINTF(3, "trace", __VA_ARGS__)
#define WARN(...) BHDX9_DPRINTF(2, "warn", __VA_ARGS__)
#define FIXME(...) BHDX9_DPRINTF(1, "fixme", __VA_ARGS__)
#define ERR(...) BHDX9_DPRINTF(1, "err", __VA_ARGS__)
#define TRACE_ON(ch) (bhdx9_debug_level() >= 3)
#define WARN_ON(ch) (bhdx9_debug_level() >= 2)
#define FIXME_ON(ch) (bhdx9_debug_level() >= 1)
#define ERR_ON(ch) (bhdx9_debug_level() >= 1)

const char *wine_dbg_sprintf(const char *format, ...);
const char *debugstr_an(const char *s, int n);
const char *debugstr_wn(const WCHAR *s, int n);
const char *debugstr_guid(const GUID *id);

static inline const char *debugstr_a(const char *s)
{
    return debugstr_an(s, -1);
}

static inline const char *debugstr_w(const WCHAR *s)
{
    return debugstr_wn(s, -1);
}

#endif
