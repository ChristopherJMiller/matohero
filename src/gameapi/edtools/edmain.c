#include "edmain.h"

#include "edui.h"
#include "nucamera.h"
#include "nuqfnt.h"
#include "nuvec.h"
#include "gamelib/edptl.h"

/* The editor shell (PS2: edtools/edmain.c). Names are the PS2 prototype's. */

// GLOBAL: BIONICLE 0x6c9710
static int ed_init;

// GLOBAL: BIONICLE 0x6c9714
static EDREG *ed_list;

// GLOBAL: BIONICLE 0x6c9718
static EDREG *ed_curr;

// GLOBAL: BIONICLE 0x6c971c
static int ed_module_active;

// GLOBAL: BIONICLE 0x6c9720
static EDUIMENU *ed_main_menu;

// GLOBAL: BIONICLE 0x6c9724
static EDUIMENU *ed_cfg_menu;

// GLOBAL: BIONICLE 0x6c9728
static NUCAMERA *edinternalcam;

// GLOBAL: BIONICLE 0x6c972c
static NUCAMERA *edmaincam;

// GLOBAL: BIONICLE 0x6c9730
static NUVEC *ed_loc;

// GLOBAL: BIONICLE 0x609ec0
static float edmain_menu_scale = 1.0f;

// GLOBAL: BIONICLE 0x6c9608
static int editor_return;

// FUNCTION: BIONICLE 0x525d20
void edmainSetCamera(NUMTX *mtx) {
    edmaincam->mtx = *mtx;
    NuCameraSet(edmaincam);
}

// FUNCTION: BIONICLE 0x525d40
NUCAMERA *edmainGetCamera(void) {
    return edmaincam;
}

// FUNCTION: BIONICLE 0x525d50
void edmainExtCamera(NUCAMERA *cam) {
    if (cam == NULL) {
        cam = edinternalcam;
    }
    edmaincam = cam;
}

// FUNCTION: BIONICLE 0x525d70
void edmainClose(void) {
    if (ed_init) {
        NuCameraDestroy(edinternalcam);
        while (ed_list != NULL) {
            if (ed_list->Close != NULL) {
                ed_list->Close();
            }
            ed_list = ed_list->succ;
        }
        if (ed_main_menu != NULL) {
            eduiMenuDestroy(ed_main_menu);
            ed_main_menu = NULL;
        }
        if (ed_cfg_menu != NULL) {
            eduiMenuDestroy(ed_cfg_menu);
            ed_cfg_menu = NULL;
        }
        ed_list = NULL;
        ed_curr = NULL;
        ed_init = 0;
    }
}

// FUNCTION: BIONICLE 0x525df0
static void edmainMainMenuProc(float frametime, NUPAD *ctlpad) {
    EDUIITEM *i;

    if (ed_main_menu != NULL) {
        for (i = ed_main_menu->items; i != NULL; i = i->succ) {
            if (i->uval != 0) {
                i->disabled = ((EDREG *)i->uval)->disabled;
            }
        }
        eduiMenuProcess(ed_main_menu, frametime, ctlpad);
    }
}

// FUNCTION: BIONICLE 0x525e40
static void edmainMainMenuRender(void) {
    if (ed_main_menu != NULL) {
        NuQFntPushPrintMode(2);
        NuQFntPushCoordinateSystem(1);
        NuQFntSet(system_qfont);
        NuQFntSetScale(system_qfont, edmain_menu_scale, edmain_menu_scale);
        eduiMenuRender(ed_main_menu);
        NuQFntPopCoordinateSystem();
        NuQFntPopPrintMode();
    }
}

// FUNCTION: BIONICLE 0x525e90
NUVEC *edmainQueryLocVec(void) {
    return ed_loc;
}

// FUNCTION: BIONICLE 0x525ea0
int edmainProcess(float frametime, NUPAD *ctlpad) {
    int rv;

    editor_return = 0;
    if (ed_module_active) {
        if (ed_curr != NULL) {
            if (ed_curr->Proc == NULL) {
                ed_module_active = 0;
                return 0;
            }
            rv = ed_curr->Proc(frametime, ctlpad);
            if (rv != 0) {
                if (ed_curr->Leave != NULL) {
                    ed_curr->Leave();
                }
                ed_module_active = 0;
                if (rv == 2) {
                    editor_return = 1;
                    return 1;
                }
            }
            return editor_return;
        }
        ed_curr = ed_list;
    } else if (ed_curr == NULL) {
        ed_curr = ed_list;
    }
    edmainMainMenuProc(frametime, ctlpad);
    return editor_return;
}

// FUNCTION: BIONICLE 0x525f40
void edmainRender(void) {
    if (ed_module_active && ed_curr != NULL) {
        if (ed_curr->Render != NULL) {
            ed_curr->Render();
        }
        return;
    }
    edmainMainMenuRender();
}
