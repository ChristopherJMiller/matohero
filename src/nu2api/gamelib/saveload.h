#ifndef SAVELOAD_H
#define SAVELOAD_H

#include "nutypes.h"

/* Save slots. The PS2 version (gamelib/ps2/saveload.c) drives the memory card; the PC
 * version keeps each slot in its own folder. The game uses the AS ("asynchronous")
 * calls and polls saveload_status. */

extern int saveload_status;
extern int saveload_autosave;
extern int saveload_savepresent;
extern int saveload_error;
extern int saveload_saveinprogress;
extern int saveload_slotid;
extern int saveload_slotused[6];
extern unsigned int saveload_slotcode[6];

void saveloadInit(VARIPTR *buff, VARIPTR buffend, int maxsavegamesize, char *prodcode, char *iconname, char *unicodename, unsigned short namelinefeedpos);
void saveloadASLoad(int slotid, void *data, int size);
void saveloadASSave(int slotid, void *data, int size, unsigned int code);
void saveloadASDelete(int slotid);
void saveloadASCallEachFrame(void);

#endif
