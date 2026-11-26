#include "DynoSDK/VuVec.h"

/* LoadingScreen.cpp's matrix with a constructor: kept out of that file because a call to an
 * empty function in the same file is deleted (its vector constructor iterator calls it; the
 * linker folds it with VuVec's empty constructor, 0x48b330). */
struct LoadMtx : VuMtx {
    LoadMtx();
};

LoadMtx::LoadMtx() {
}
