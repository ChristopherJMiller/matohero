#ifndef NUTIMEBAR_H
#define NUTIMEBAR_H

#include "nurndr.h"
#include "nutime.h"

/* Profiling time bars: sets of slots timed between _NuTimeBarSlotBegin and
 * _NuTimeBarSlotEnd and drawn as bars (PS2 layout). Handle -1 is the engine's set. */
typedef struct nutimebarset_s {
    int bufferalloc;
    int maxslots;
    unsigned int *time[2];
    NUTIME *start;
    unsigned int *peak;
    unsigned int *tmppeak;
    NUCOLOUR32 *colours;
    int *buf;
    char **txt;
    int renderreset;
} NUTIMEBARSET;

int NuTimeBarCreateSet(NUCOLOUR32 *colours);
void NuTimeBarSlotReset(int tbh, int slotix);
void _NuTimeBarSlotBegin(int tbh, int slotix, char *txt);
int _NuTimeBarSlotEnd(int tbh, int slotix);
void NuTimeBarSetRender(int tbh);
void NuTimeBarInit(void);

#endif
