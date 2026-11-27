#include "levelmgr.h"
#include "edshootable.h"
#include "gamesys.h"
#include "lev.h"
#include "profile.h"
#include "download.h"
#include "jiggy.h"
#include "creaturemgr.h"
#include "gui/guimaker/guimaker.h"
#include "cutscn.h"
#include "scenemgr.h"
#include "target.h"
#include "creature.h"
#include "pickup.h"
#include "terrchar.h"
#include "WeaponManager.h"
#include "camera.h"
#include "frontend.h"
#include "support.h"
#include "Geoms/Geom.h"
#include "Entities/RigidBody.h"
#include "Engine/DynoScene.h"
#include "Engine/RigidMass.h"
#include "Entities/SpecialObj.h"
#include "edlevel/edobject.h"
#include "edlevel/edspecialobj.h"
#include "Editor/DynoEditor.h"
#include "Geoms/BoxGeom.h"
#include "Geoms/SphereGeom.h"
extern "C" {
#include <stdio.h>
#include <string.h>
#include "numtx.h"
#include "nuvu0.h"
#include "nuportal.h"
#include "folded.h"
#include "numem.h"
#include "numemblk.h"
#include "debris.h"
#include "nustring.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nufloat.h"
#include "gcutscn.h"
#include "rtl/rtl.h"
#include "vfx/vfx_sys.h"
#include "gamelib/audio.h"
#include "effects/objects/part.h"
float instCutSceneTimeElapsed(struct instNUGCUTSCENE_s *icutscene);
}

extern char *DAT_006509e8;
#define LEV ((leveldata_s *)DAT_006509e8)

// FUNCTION: BIONICLE 0x47e240
PUZZLE *LevelManager::CreateInstPuzzleByName(char *szPuzzleName, VuVec *pos, SHOOTABLE *shoot, VARIPTR *buff, VARIPTR *buffend, SHOOTABLE *data) {
    PUZZLE *puzz;
    PUZZLE *refPuzz;
    PUZZLESEGMENT *seg;
    PUZZLESEGMENT *oldnewSeg;
    PUZZLESEGMENT *newSeg;
    SHOOTABLEINIT *init;
    VuVec vec;
    VuVec *v1;
    int i;

    oldnewSeg = NULL;
    if (LEV->LevelControl.PuzzleRef == NULL) {
        return NULL;
    }
    refPuzz = FindRefPuzzleByName(szPuzzleName);
    if (refPuzz == NULL) {
        return NULL;
    }
    seg = refPuzz->PuzzleSegment;
    v1 = (VuVec *)&seg->TriggerMtx.m[3][0];
    vec.x = pos->x - v1->x;
    vec.y = pos->y - v1->y;
    vec.z = pos->z - v1->z;
    puzz = (PUZZLE *)((buff->intaddr + 15) & ~15);
    buff->intaddr = ((buff->intaddr + 15) & ~15) + sizeof(PUZZLE);
    NuMemMove(puzz, refPuzz, sizeof(PUZZLE));
    puzz->HiddenByShootable = shoot;
    puzz->Ref = 0;
    puzz->FromRef = 1;
    puzz->Pos = *pos;
    if (shoot != NULL) {
        puzz->Pos.y = shoot->Init->PuzzYOff + puzz->Pos.y;
        puzz->RoomId = shoot->RoomId;
    }
    for (seg = refPuzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
        newSeg = (PUZZLESEGMENT *)((buff->intaddr + 15) & ~15);
        buff->intaddr = ((buff->intaddr + 15) & ~15) + sizeof(PUZZLESEGMENT);
        NuMemMove(newSeg, seg, sizeof(PUZZLESEGMENT));
        newSeg->Parent = puzz;
        if (oldnewSeg != NULL) {
            oldnewSeg->Next = seg;
            newSeg->Prev = oldnewSeg;
        } else {
            puzz->PuzzleSegment = newSeg;
            newSeg->Prev = NULL;
        }
        newSeg->Next = NULL;
        if (newSeg->BecomeShootableType != NULL && (init = FindNamedShootableInit(newSeg->BecomeShootableType)) != NULL) {
            newSeg->BecomeShootable = data;
            RegisterShootableSingle(init, newSeg->BecomeShootableName, newSeg, buff, buffend, data, NULL);
            *(VuVec *)&newSeg->BecomeShootable->Mtx.m[3][0] = *(VuVec *)&shoot->Mtx.m[3][0];
            newSeg->BecomeShootable->SpecialCase = 1;
            newSeg->BecomeShootable->RoomId = shoot->RoomId;
        }
        *(VuVec *)&newSeg->MagnetMtx.m[3][0] = VuVec(vec.x, vec.y, vec.z);
        newSeg->TriggerMtx.m[3][0] = vec.x + newSeg->TriggerMtx.m[3][0];
        newSeg->TriggerMtx.m[3][1] = vec.y + newSeg->TriggerMtx.m[3][1];
        newSeg->TriggerMtx.m[3][2] = vec.z + newSeg->TriggerMtx.m[3][2];
        newSeg->CritterPos.x = vec.x + newSeg->CritterPos.x;
        newSeg->CritterPos.y = vec.y + newSeg->CritterPos.y;
        newSeg->CritterPos.z = vec.z + newSeg->CritterPos.z;
        newSeg->HaloPos.x = vec.x + newSeg->HaloPos.x;
        newSeg->HaloPos.y = vec.y + newSeg->HaloPos.y;
        newSeg->HaloPos.z = vec.z + newSeg->HaloPos.z;
        puzz->MovedToRoot = 0;
        newSeg->Trigger.Mtx = &newSeg->TriggerMtx;
        newSeg->ICut = newSeg->InstCutScenes->RefCuts[0];
        instNuGCutSceneReset(newSeg->ICut);
        oldnewSeg = newSeg;
    }
    puzz->Prev = LEV->LevelControl.PuzzleRef->Prev;
    puzz->Prev->Next = puzz;
    LEV->LevelControl.PuzzleRef->Prev = puzz;
    for (i = 0; i < 50; i++) {
        if (refPuzz->Child->child[i] == NULL) {
            refPuzz->Child->child[i] = puzz;
            return puzz;
        }
    }
    return puzz;
}
