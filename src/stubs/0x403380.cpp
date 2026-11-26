extern "C" {
#include "nucamera.h"
#include "nuvport.h"
}

/* camera.cpp's BaseCamera (main.h has the part the game files see). A bare copy, so that the
 * stub doesn't emit the vtable and need every virtual; the name mangles the same. */
struct BaseCamera {
    BaseCamera(NUCAMERA *cam, NUVIEWPORT2 *vp);
};

// STUB: BIONICLE 0x403380
BaseCamera::BaseCamera(NUCAMERA *cam, NUVIEWPORT2 *vp) {
}
