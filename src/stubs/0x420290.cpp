#include "gamesys.h"
struct CUTSCENE;
struct CutSceneManager {
    CUTSCENE *Find(unsigned int Node);
    void Play(CUTSCENE *Cs, int a, int b, int c, int d, int e, int f, int g, int h, int i);
};

// STUB: BIONICLE 0x420290
void CutSceneManager::Play(CUTSCENE *Cs, int a, int b, int c, int d, int e, int f, int g, int h, int i) {
}
