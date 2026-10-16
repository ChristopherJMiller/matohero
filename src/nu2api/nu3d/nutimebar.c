#include "nutimebar.h"

#include "numem.h"
#include "nuqfnt.h"

#include <string.h>

/* Profiling time bars (PS2: nu3d/nutimebar.c), in PC order. The PC keeps only part of
 * the PS2 file: the sets, the slot timing and the renderer. */

// STRING: BIONICLE 0x5e02ac
// __FILE__, passed to NuMemAlloc: ".\\nutimebar.c"

// GLOBAL: BIONICLE 0x348f788
static NUTIMEBARSET *NuTimeBar_SetList[16];

// GLOBAL: BIONICLE 0x348f7c8
static int NuTimeBar_Initialised;

/* Whether the engine's set (handle -1) is drawn. */
// GLOBAL: BIONICLE 0x348f7cc
int NuTimeBar_EngineEnabled;

/* Set to clear every slot's peak at the next render. */
// GLOBAL: BIONICLE 0x348f7d8
int NuTimeBar_PeakReset;

/* Renders between clears of the bars' heights (tmppeak). */
// GLOBAL: BIONICLE 0x616ddc
int NuTimeBar_PeakResetTime = 30;

// GLOBAL: BIONICLE 0x616de0
static NUCOLOUR32 NuTimeBar_EngineColours[7] = {
    0x00007f7f, 0x7f00007f, 0x007f7f7f, 0x3f3f007f, 0x007f007f, 0x0000007f, 0x00000000,
};

// GLOBAL: BIONICLE 0x616e00
static NUCOLOUR32 NuTimeBar_DefaultColours[16] = {
    0x40000000, 0x40222222, 0x40440000, 0x40880000, 0x40000044, 0x40000088, 0x40440044, 0x40880088,
    0x40004400, 0x40008800, 0x40444400, 0x40888800, 0x40004444, 0x40008888, 0x40444444, 0x40888888,
};

/* Empty in the PC build. */
static void NuError(char *msg) {
}

/* Makes a set of maxslots slots, in buff or allocated, and gives it the first free
 * handle (slot index - 1, so the first set is -1). */
// FUNCTION: BIONICLE 0x54fed0
static int CreateTimeBar(VARIPTR *buff, VARIPTR buffend, NUCOLOUR32 *colours, int maxslots) {
    NUTIMEBARSET *tbset;
    int tbh;
    int i;

    if (buff != NULL) {
        tbset = (NUTIMEBARSET *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + sizeof(NUTIMEBARSET);
        memset(tbset, 0, sizeof(NUTIMEBARSET));
        tbset->time[0] = (unsigned int *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->time[1] = (unsigned int *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->start = (NUTIME *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(NUTIME);
        tbset->peak = (unsigned int *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->tmppeak = (unsigned int *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->colours = (NUCOLOUR32 *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->buf = (int *)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->txt = (char **)((buff->intaddr + 3) & ~3);
        buff->intaddr = ((buff->intaddr + 3) & ~3) + maxslots * sizeof(unsigned int);
        tbset->bufferalloc = 1;
    } else {
        tbset = NuMemAllocAt(sizeof(NUTIMEBARSET), 196);
        memset(tbset, 0, sizeof(NUTIMEBARSET));
        tbset->time[0] = NuMemAllocAt(maxslots * sizeof(unsigned int), 199);
        tbset->time[1] = NuMemAllocAt(maxslots * sizeof(unsigned int), 200);
        tbset->start = NuMemAllocAt(maxslots * sizeof(NUTIME), 201);
        tbset->peak = NuMemAllocAt(maxslots * sizeof(unsigned int), 202);
        tbset->tmppeak = NuMemAllocAt(maxslots * sizeof(unsigned int), 203);
        tbset->colours = NuMemAllocAt(maxslots * sizeof(unsigned int), 204);
        tbset->buf = NuMemAllocAt(maxslots * sizeof(unsigned int), 205);
        tbset->txt = NuMemAllocAt(maxslots * sizeof(unsigned int), 206);
        tbset->bufferalloc = 0;
    }
    memset(tbset->time[0], 0, maxslots * sizeof(unsigned int));
    memset(tbset->time[1], 0, maxslots * sizeof(unsigned int));
    memset(tbset->start, 0, maxslots * sizeof(unsigned int));
    memset(tbset->peak, 0, maxslots * sizeof(unsigned int));
    memset(tbset->tmppeak, 0, maxslots * sizeof(unsigned int));
    memset(tbset->colours, 0, maxslots * sizeof(unsigned int));
    memset(tbset->buf, 0, maxslots * sizeof(unsigned int));
    memset(tbset->txt, 0, maxslots * sizeof(unsigned int));
    for (i = 0; i < 16; i++) {
        if (NuTimeBar_SetList[i] == NULL) {
            NuTimeBar_SetList[i] = tbset;
            tbh = i - 1;
            goto found;
        }
    }
    tbh = 0;
    NuError("NuTimeBar : Too many time bar sets");
found:
    if (colours != NULL) {
        memcpy(tbset->colours, colours, maxslots * sizeof(unsigned int));
    } else if (tbh == -1) {
        memcpy(tbset->colours, NuTimeBar_EngineColours, maxslots * sizeof(unsigned int));
    } else {
        memcpy(tbset->colours, NuTimeBar_DefaultColours, maxslots * sizeof(unsigned int));
    }
    tbset->maxslots = maxslots;
    tbset->renderreset = tbh > 0;
    return tbh;
}

// FUNCTION: BIONICLE 0x550190
int NuTimeBarCreateSet(NUCOLOUR32 *colours) {
    VARIPTR end;

    end.voidptr = NULL;
    return CreateTimeBar(NULL, end, colours, 16);
}

/* Switches a slot (or with -1, 0 every slot of the engine's set) to its other time
 * buffer and clears it. */
// FUNCTION: BIONICLE 0x5501b0
void NuTimeBarSlotReset(int tbh, int slotix) {
    NUTIMEBARSET *tbset;
    int i;

    if (NuTimeBar_Initialised) {
        if (tbh == -1 && slotix == 0) {
            tbset = NuTimeBar_SetList[tbh + 1];
            for (i = 0; i < tbset->maxslots; i++) {
                tbset->buf[i] ^= 1;
                tbset->time[tbset->buf[i] == 0][i] = 0;
            }
        } else {
            tbset = NuTimeBar_SetList[tbh + 1];
            tbset->buf[slotix] ^= 1;
            tbset->time[tbset->buf[slotix] == 0][slotix] = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x550250
void _NuTimeBarSlotBegin(int tbh, int slotix, char *txt) {
    NUTIMEBARSET *tbset;

    if (NuTimeBar_Initialised) {
        tbset = NuTimeBar_SetList[tbh + 1];
        NuTimeGet(&tbset->start[slotix]);
        tbset->txt[slotix] = txt;
    }
}

/* Adds the time since the slot's begin to its current buffer and returns the total. */
// FUNCTION: BIONICLE 0x550290
int _NuTimeBarSlotEnd(int tbh, int slotix) {
    NUTIMEBARSET *tbset;
    NUTIME time;
    NUTIME delta;

    if (!NuTimeBar_Initialised) {
        return 0;
    }
    tbset = NuTimeBar_SetList[tbh + 1];
    NuTimeGet(&time);
    NuTimeSub(&delta, &time, &tbset->start[slotix]);
    tbset->time[1 - tbset->buf[slotix]][slotix] += delta.low;
    return tbset->time[1 - tbset->buf[slotix]][slotix];
}

/* Draws a set's slots as bars (the slot's highest time since the last peak reset) with
 * the time in digits stacked above each bar, its peak and its label below. Handle -1 is
 * drawn only when the engine's bars are enabled. */
// FUNCTION: BIONICLE 0x550310
void NuTimeBarSetRender(int tbh) {
    // GLOBAL: BIONICLE 0x616e40
    static int tmppeak_reset = 1;
    NUTIMEBARSET *tbset;
    int n;
    int x;
    int y;
    float top;
    float x1;
    float x2;
    float y2;
    float h;
    int time_v;
    unsigned int microsecs;

    if (tbh == -1 && !NuTimeBar_EngineEnabled) {
        return;
    }
    h = 120.0f / PS2_VREZ_H;
    tbset = NuTimeBar_SetList[tbh + 1];
    for (n = 0; n < tbset->maxslots; n++) {
        if (tbset->time[tbset->buf[n]][n] > tbset->peak[n]) {
            tbset->peak[n] = tbset->time[tbset->buf[n]][n];
        }
        if (tmppeak_reset == 0) {
            tbset->tmppeak[n] = 0;
        }
        if (tbset->time[tbset->buf[n]][n] > tbset->tmppeak[n]) {
            tbset->tmppeak[n] = tbset->time[tbset->buf[n]][n];
        }
        if (tbset->tmppeak[n] != 0) {
            x1 = (n + 1) * 0.075f;
            x2 = x1 + 0.025f;
            top = 0.05f;
            y2 = top + tbset->tmppeak[n] * h * 6e-5f;
            NuRndrRect2di((PS2_VREZ_W << 4) * x1, (PS2_VREZ_H << 4) * top, (PS2_VREZ_W << 4) * (x2 - x1),
                          (PS2_VREZ_H << 4) * (y2 - top), tbset->colours[n], NULL);
            NuQFntPushPrintMode(2);
            NuQFntPushCoordinateSystem(1);
            NuQFntSet(system_qfont);
            NuQFntSetColour(system_qfont, 0xe0e0e0e0);
            NuQFntSetScale(system_qfont, 1.0f, 1.0f);
            x = (int)(PS2_VREZ_W * 0.025f) * (n + 1) * 3 + PS2_VREZ_W * 0.0125f;
            NuQFntBaseline(system_qfont);
            if (tbset->tmppeak[n] != 0) {
                time_v = tbset->tmppeak[n] * 0.015734f;
                if (time_v >= 10000) {
                    time_v = 9999;
                }
                y = (int)(PS2_VREZ_H * 0.05f) << 4;
                if (time_v >= 1000) {
                    y += (int)NuQFntHeight(system_qfont) * 5;
                } else {
                    y += (int)NuQFntHeight(system_qfont) * 4;
                }
                y -= (int)NuQFntHeight(system_qfont);
                // STRING: BIONICLE 0x5c9204
                NuQFntPrintEx(system_qfont, x << 4, y, 2, "%d", time_v % 10);
                time_v /= 10;
                y -= (int)NuQFntHeight(system_qfont);
                NuQFntPrintEx(system_qfont, x << 4, y, 2, "%d", time_v % 10);
                time_v /= 10;
                y -= (int)NuQFntHeight(system_qfont);
                NuQFntPrintEx(system_qfont, x << 4, y, 2, "%d", time_v % 10);
                time_v /= 10;
                y -= (int)NuQFntHeight(system_qfont);
                if (time_v != 0) {
                    NuQFntPrintEx(system_qfont, x << 4, y, 2, "%d", time_v % 10);
                }
            }
            if (tbset->peak[n] != 0) {
                x = (int)(PS2_VREZ_W * 0.025f) * (n + 1) * 3 + PS2_VREZ_W * 0.0125f;
                y = (PS2_VREZ_H << 4) - ((int)NuQFntHeight(system_qfont) << 1);
                y += (int)NuQFntBaseline(system_qfont);
                if (n % 2) {
                    y -= 320;
                }
                microsecs = tbset->peak[n];
                NuQFntPrintEx(system_qfont, x << 4, y, 2, "%d", (int)(microsecs * 0.015734f));
            }
            if (tbset->txt[n] != NULL) {
                x = (int)(PS2_VREZ_W * 0.025f) * (n + 1) * 3 + PS2_VREZ_W * 0.0125f;
                y = (PS2_VREZ_H << 4) - (int)NuQFntHeight(system_qfont);
                y += (int)NuQFntBaseline(system_qfont);
                if (n % 2) {
                    y -= 320;
                }
                NuQFntPrintEx(system_qfont, x << 4, y, 2, tbset->txt[n]);
            }
            NuQFntPopPrintMode();
            NuQFntPopCoordinateSystem();
        }
        if (tbset->renderreset) {
            NuTimeBarSlotReset(tbh, n);
        }
        if (NuTimeBar_PeakReset) {
            tbset->peak[n] = 0;
        }
    }
    NuTimeBar_PeakReset = 0;
    tmppeak_reset--;
    if (tmppeak_reset < 0) {
        tmppeak_reset = NuTimeBar_PeakResetTime;
    }
}

/* Makes the engine's set (handle -1, 7 slots) and the default one (handle 0). */
// FUNCTION: BIONICLE 0x550830
void NuTimeBarInit(void) {
    VARIPTR end;

    end.voidptr = NULL;
    memset(NuTimeBar_SetList, 0, sizeof(NuTimeBar_SetList));
    CreateTimeBar(NULL, end, NULL, 7);
    CreateTimeBar(NULL, end, NULL, 16);
    NuTimeBar_Initialised = 1;
}
