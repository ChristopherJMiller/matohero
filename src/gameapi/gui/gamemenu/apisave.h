#ifndef APISAVE_H
#define APISAVE_H

/* gameapi/gui/gamemenu/apisave.c: the save slots (the PS2's memory card handling; on the PC
 * a thin layer over saveload). Names are the PS2 prototype's. */

extern int SAVESLOTS;

void SaveSystemInitialiseEx(int numslots, unsigned int (*hashfn)(void), void *data, int size, int autosave, void (*autosavefn)(void));
int TriggerAutoSave(void);
void loadsaveCallEachFrame(void);

#endif
