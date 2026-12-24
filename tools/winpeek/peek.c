/* peek.exe PID [-n COUNT -i MS] TOKEN...  (wine1, 2026-12-24; docs/running.md "Known: a black screen")
   Reads another Wine process's memory with ReadProcessMemory through the same wineserver (run it with the
   game's WINEPREFIX), without attaching a debugger: winedbg's attach kills the game under Wine 11's wow64.
   PID (the Windows one: winedbg, "info process") and addresses in hex. TOKEN is ADDR[:LEN] or
   *PTRADDR+OFF[:LEN] (the LEN bytes at the pointer read from PTRADDR, plus OFF). Without -n: a hex dump
   per token; with -n: COUNT lines, MS apart, "t=TICK" then each token's bytes in hex ("?" unreadable).
   Build: tools/winpeek/build.sh (no CRT, no SDK). */
typedef unsigned long DWORD;
typedef int BOOL;
typedef void *HANDLE;
typedef unsigned long SIZE_T;
__declspec(dllimport) HANDLE __stdcall OpenProcess(DWORD, BOOL, DWORD);
__declspec(dllimport) BOOL __stdcall ReadProcessMemory(HANDLE, const void *, void *, SIZE_T, SIZE_T *);
__declspec(dllimport) HANDLE __stdcall GetStdHandle(DWORD);
__declspec(dllimport) BOOL __stdcall WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned);
__declspec(dllimport) DWORD __stdcall GetLastError(void);
__declspec(dllimport) DWORD __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(DWORD);

static HANDLE out;
static char buf[65536];
static int n;
static void flush(void) { DWORD w; WriteFile(out, buf, n, &w, 0); n = 0; }
static void put(const char *s) { while (*s) { if (n == sizeof buf) flush(); buf[n++] = *s++; } }
static void hex(unsigned long v, int digits) {
    char t[9]; int i;
    for (i = digits - 1; i >= 0; i--) { t[i] = "0123456789abcdef"[v & 15]; v >>= 4; }
    t[digits] = 0; put(t);
}
static const char *num(const char *p, unsigned long *v) {
    *v = 0;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    for (;; p++) {
        int c = *p, d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return p;
        *v = *v * 16 + d;
    }
}
static unsigned char mem[4096];

static HANDLE proc;

static void token(const char *p, const char **end, int line) {
    unsigned long addr, off = 0, len = 4, ptr = 0;
    int deref = 0;
    SIZE_T got = 0;
    unsigned long i;
    if (*p == '*') { deref = 1; p++; }
    p = num(p, &addr);
    if (*p == '+') p = num(p + 1, &off);
    if (*p == ':') p = num(p + 1, &len);
    *end = p;
    if (len > sizeof mem) len = sizeof mem;
    if (deref) {
        if (!ReadProcessMemory(proc, (const void *)addr, &ptr, 4, &got) || !ptr) { put(line ? " ?" : "?\n"); return; }
        addr = ptr + off;
    }
    if (!ReadProcessMemory(proc, (const void *)addr, mem, len, &got)) { put(line ? " ?" : "read failed\n"); return; }
    if (line) {
        put(" ");
        for (i = 0; i < got; i++) hex(mem[i], 2);
        return;
    }
    for (i = 0; i < got; i++) {
        if (i % 16 == 0) { if (i) put("\n"); put("@"); hex(addr + i, 8); put(":"); }
        put(" "); hex(mem[i], 2);
    }
    put("\n");
}

void __stdcall start(void) {
    const char *p = GetCommandLineA(), *toks, *e;
    unsigned long pid, count = 0, ms = 1000, k;
    out = GetStdHandle((DWORD)-11);
    if (*p == '"') { p++; while (*p && *p != '"') p++; if (*p) p++; } else { while (*p && *p != ' ') p++; }
    while (*p == ' ') p++;
    p = num(p, &pid);
    for (;;) {
        while (*p == ' ') p++;
        if (p[0] == '-' && p[1] == 'n') p = num(p + 3, &count);
        else if (p[0] == '-' && p[1] == 'i') p = num(p + 3, &ms);
        else break;
    }
    proc = OpenProcess(0x0010 | 0x0400, 0, pid);
    if (!proc) { put("OpenProcess failed "); hex(GetLastError(), 8); put("\n"); flush(); ExitProcess(1); }
    toks = p;
    for (k = 0; k < (count ? count : 1); k++) {
        if (count) { put("t="); hex(GetTickCount(), 8); }
        p = toks;
        for (;;) {
            while (*p == ' ') p++;
            if (!*p) break;
            token(p, &e, count != 0);
            if (e == p) break;
            p = e;
        }
        if (count) put("\n");
        flush();
        if (count && k + 1 < count) Sleep(ms);
    }
    ExitProcess(0);
}
