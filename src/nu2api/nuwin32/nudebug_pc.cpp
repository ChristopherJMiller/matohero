/* The PC's debug and warning box and the fatal error, error and warning printers.
 * Follows opensagadev/saga-pc's nudebug_pc.cpp (GPL-3.0), the same file in LEGO Star Wars
 * II, where the code corresponds; this game's printers use the game window and report a
 * missing log through NuPCEmptyFolded. */

#include <windows.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nudebug_pc.h"

extern "C" {
#include "nufile.h"
void NuPCEmptyFolded(...);
}

extern HWND pc_hwnd;

/* The line the printers write out, and the formatted message. */
// GLOBAL: BIONICLE 0x351e788
char PCNativeDebugOutputBuffer[2048];

// GLOBAL: BIONICLE 0x351ef88
char PCNativeDebugFormatBuffer[2048];

// FUNCTION: BIONICLE 0x5858d0
PC_NATIVE_DEBUG_STATE::PC_NATIVE_DEBUG_STATE(void) {
    enabled = 1;
    write_log = 0;
    unknown_004 = 0;
    unknown_008 = 0;
    unknown_00c = 0;
    log_file = 0;
}

/* The vertices' constructor, which the constructor's vector constructor iterator calls. */
// SYNTHETIC: BIONICLE 0x585940
// PC_NATIVE_DEBUG_VERTEX::PC_NATIVE_DEBUG_VERTEX

/* The compiler's own helper, not project code: a library entry, left out of the count. */
// LIBRARY: BIONICLE 0x401090
// `vector constructor iterator'

// FUNCTION: BIONICLE 0x585970
PC_NATIVE_DEBUG_STATE::~PC_NATIVE_DEBUG_STATE(void) {
    Shutdown();
}

// FUNCTION: BIONICLE 0x585990
void PC_NATIVE_DEBUG_STATE::Shutdown(void) {
    if (!initialised) {
        return;
    }
    initialised = 0;
    if (write_log) {
        NuFileClose(log_file);
    }
}

/* Places the box, builds its geometry and opens Log.txt if logging. */
// FUNCTION: BIONICLE 0x5859d0
void PC_NATIVE_DEBUG_STATE::Initialize(void) {
    char path[1024];

    initialised = 1;
    left = top = 100.0f;
    right = 600.0f;
    bottom = 500.0f;
    InitializeHeader();
    current_header = &header;
    UpdateGeometry();
    if (write_log) {
        // STRING: BIONICLE 0x5ea760
        sprintf(path, "Log.txt");
        log_file = NuFileOpen(path, NUFILE_WRITE);
        if (log_file == 0) {
            // STRING: BIONICLE 0x5ea744
            NuPCEmptyFolded("failed to create log file!!");
        }
        if (log_file != 0) {
            // STRING: BIONICLE 0x5ea730
            NuFileWriteString(log_file, "-- Log Started --\n\n");
        }
    }
}

// FUNCTION: BIONICLE 0x585b00
void PC_NATIVE_DEBUG_STATE::InitializeHeader(void) {
    header.third = header.first = header.second = -1;
    header.font_size = 12;
    strcat(header.label, "Arial");
    header.unknown_colour = 0xff;
    header.face_colour = 0xff4c5844;
    header.high_colour = 0xff889180;
    header.low_colour = 0xff2d3128;
    header.inner_colour = 0xff3e4637;
}

/* Shows the message in a box and quits. */
// FUNCTION: BIONICLE 0x585b90
extern "C" void PCGraphicsFatalDiagnostic(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list args;

    if (format != NULL) {
        va_start(args, format);
        vsprintf(PCNativeDebugFormatBuffer, format, args);
        va_end(args);
    }
    // STRING: BIONICLE 0x5ea77c
    sprintf(PCNativeDebugOutputBuffer, "\n%s\n", PCNativeDebugFormatBuffer);
    // STRING: BIONICLE 0x5ea76c
    MessageBoxA(pc_hwnd, PCNativeDebugOutputBuffer, "Fatal Error!", MB_ICONERROR);
    raise(SIGABRT);
    _exit(3);
}

/* Shows the message with Abort (quit), Retry (break into the debugger) and Ignore, then
 * sends it to the debugger and the log. */
// FUNCTION: BIONICLE 0x585c00
extern "C" void PCNativeErrorPrint(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list args;

    if (format != NULL) {
        va_start(args, format);
        vsprintf(PCNativeDebugFormatBuffer, format, args);
        va_end(args);
    }
    sprintf(PCNativeDebugOutputBuffer,
            // STRING: BIONICLE 0x5ea7b0
            "Important. Do not ignore!\n\n%s\n\n(Your application has generated an error message)\n\n",
            PCNativeDebugFormatBuffer);
    NuPCEmptyFolded("%s", PCNativeDebugOutputBuffer);
    // STRING: BIONICLE 0x5ea794
    switch (MessageBoxA(pc_hwnd, PCNativeDebugOutputBuffer, "Nu2Api Runtime Error!", MB_ABORTRETRYIGNORE | MB_ICONERROR)) {
    case IDABORT:
        raise(SIGABRT);
        _exit(3);
    case IDRETRY:
        DebugBreak();
        break;
    }
    // STRING: BIONICLE 0x5ea784
    sprintf(PCNativeDebugOutputBuffer, "NUERROR: %s\r\n", PCNativeDebugFormatBuffer);
    OutputDebugStringA(PCNativeDebugOutputBuffer);
    if (state->write_log && state->log_file != 0) {
        NuFileWriteString(state->log_file, PCNativeDebugOutputBuffer);
    }
}

// FUNCTION: BIONICLE 0x585cf0
extern "C" void PCNativeWarningPrint(PC_NATIVE_DEBUG_STATE *state, const char *format, ...) {
    va_list args;

    if (format != NULL) {
        va_start(args, format);
        vsprintf(PCNativeDebugFormatBuffer, format, args);
        va_end(args);
    }
    // STRING: BIONICLE 0x5ea804
    sprintf(PCNativeDebugOutputBuffer, "NUWARNING: %s\r\n", PCNativeDebugFormatBuffer);
    OutputDebugStringA(PCNativeDebugOutputBuffer);
    if (state->write_log && state->log_file != 0) {
        NuFileWriteString(state->log_file, PCNativeDebugOutputBuffer);
    }
}

/* One corner (z 0.5, rhw 1), built in a D3DXVECTOR4 temporary; then the next vertex. */
#define PC_DEBUG_POINT(px, py)                                    \
    vertices[v].position = D3DXVECTOR4(px, py, 0.5f, 1.0f); \
    v++

/* A rectangle as two triangles. */
#define PC_DEBUG_RECT(l, t, r, b) \
    PC_DEBUG_POINT(l, t);         \
    PC_DEBUG_POINT(r, t);         \
    PC_DEBUG_POINT(r, b);         \
    PC_DEBUG_POINT(l, t);         \
    PC_DEBUG_POINT(r, b);         \
    PC_DEBUG_POINT(l, b)

/* The box: a bevelled frame (shadow, highlight, face), then the bevelled text area and the
 * bevelled button bar inside it. */
// FUNCTION: BIONICLE 0x585d80
void PC_NATIVE_DEBUG_STATE::UpdateGeometry(void) {
    int v;
    int i;

    v = 0;
    PC_DEBUG_RECT(left + 1, top + 1, right, bottom);
    PC_DEBUG_RECT(left, top, right - 1, bottom - 1);
    PC_DEBUG_RECT(left + 1, top + 1, right - 1, bottom - 1);
    for (i = 0; i < 6; i++) {
        vertices[i].colour = current_header->low_colour;
    }
    for (i = 6; i < 12; i++) {
        vertices[i].colour = current_header->high_colour;
    }
    for (i = 12; i < 18; i++) {
        vertices[i].colour = current_header->face_colour;
    }
    PC_DEBUG_RECT(left + 5, top + 15, (right - 5) - 1, (bottom - 40) - 1);
    PC_DEBUG_RECT((left + 5) + 1, (top + 15) + 1, right - 5, bottom - 40);
    PC_DEBUG_RECT((left + 5) + 1, (top + 15) + 1, (right - 5) - 1, (bottom - 40) - 1);
    for (i = 18; i < 24; i++) {
        vertices[i].colour = current_header->low_colour;
    }
    for (i = 24; i < 30; i++) {
        vertices[i].colour = current_header->high_colour;
    }
    for (i = 30; i < 36; i++) {
        vertices[i].colour = current_header->inner_colour;
    }
    PC_DEBUG_RECT((left + 5) + 1, (bottom - 35) + 1, right - 5, bottom - 5);
    PC_DEBUG_RECT(left + 5, bottom - 35, (right - 5) - 1, (bottom - 5) - 1);
    PC_DEBUG_RECT((left + 5) + 1, (bottom - 35) + 1, (right - 5) - 1, (bottom - 5) - 1);
    for (i = 36; i < 42; i++) {
        vertices[i].colour = current_header->high_colour;
    }
    for (i = 42; i < 48; i++) {
        vertices[i].colour = current_header->low_colour;
    }
    for (i = 48; i < 54; i++) {
        vertices[i].colour = current_header->inner_colour;
    }
}
