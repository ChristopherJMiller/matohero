#ifndef SOUNDMGR_H
#define SOUNDMGR_H

/* game/soundmgr.cpp: the game's sound manager (PS2: Bionicle.ps2/soundmgr.cpp). Only the
 * members other game files call are declared so far. */
struct SoundManager {
    int FindStreamByName(char *name);
};

extern SoundManager *theSoundManager;

#endif
