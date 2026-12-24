#ifndef TARGET_H
#define TARGET_H

extern "C" {
#include "nutypes.h"
#include "numtl.h"
}
#include "DynoSDK/VuVec.h"
#include "things.h"
#include "shootable.h"

/* game/target.cpp (PC 0x4a5b30-0x4a8e80; PS2: Bionicle.ps2/target.cpp): the auto-aim targets.
 * Names and layouts are the PS2 prototype's (orig/ps2proto/stdump/types.h); the PC's
 * TargetManager has the vtable first (Thing is 8 bytes there) and is 0x6a0 bytes. */

class GUIWindow;
class GUIMaker;
struct BIOSPLINE;
struct Geom;

/* One floating health bar over a target (PS2: HealthBar, 0x40). */
struct HealthBar {
    /* 0x00 */ TargetInfo *Target;
    /* 0x04 */ GUIWindow *window;
    /* 0x08 */ int numeric;
    /* 0x0c */ float newHealth;
    /* 0x10 */ float animHealth;
    /* 0x14 */ char pad_14[0xc];
    /* 0x20 */ VuVec LastPosition;
    /* 0x30 */ float timer;
    /* 0x34 */ char pad_34[0xc];
};

// VTABLE: BIONICLE 0x5d8858
struct TargetManager : Thing {
    /* 0x008 */ TargetInfo *Targets[2][128];
    /* 0x408 */ int NumTargets[2];
    /* 0x410 */ int CurrentTargetList;
    /* 0x414 */ char pad_414[0xc];
    /* 0x420 */ HealthBar TargetHealthBars[10];

    TargetManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~TargetManager();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual int RemoveDependancies(int DepType, bh_intptr_t Id);
    virtual void Reset();
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Flags);
    void RegisterTarget(TargetInfo *Target);
    void RemoveTarget(TargetInfo *target);
    void RemoveTargetDamage(GUIWindow *window);
    void RemoveTargetDamage(TargetInfo *target);
    void GetName(char *targetName, TargetInfo *Target);
    int TargetValid(bh_intptr_t TargetId);
    int NumTargetsWithinBounds(BIOSPLINE *Bounds, int CreaturesOnly);
    float FindTargetVal(bh_intptr_t TargetId, VuMtx *Mtx);
    void GenerateTargetScreenCoordsFromLoc(VuVec *Pos, VuMtx *CamMtx, float *XPos, float *YPos);
    void GenerateTargetMtx(VuMtx *MtxPtr, VuVec *TPos, VuMtx *CamMtxPtr);
    void GenerateTargetMtx(VuMtx *MtxPtr, bh_intptr_t TargetId, VuMtx *CamMtxPtr);
    int CollideContactDamageTargets(VuMtx &Mtx, VuVec &_Radius);
    void RegisterTargetDamage(TargetInfo *Target, float OldValue, float NewValue, int Numeric);
    void ProcessTargetDamage();
    TargetInfo *GetTargetFromGeom(Geom *C);
    TargetInfo *HitTarget(VuVec &Start, VuVec &Dir, float &ToFi, int FavouredTargetId, TargetInfo *Self, int *SubTargetId);
    TargetInfo *HitTargetElectric(VuVec &Start, VuVec &Dir, float &ToFi, float fWidth, TargetInfo *Self);
    bh_intptr_t FindBestTarget(VuMtx &PlayerMtx, VuMtx &Mtx, bh_intptr_t TargetId, int SearchMode, float WidthCheck, float Range, float *Priority);
    void SplashDamage(VuVec &Start, float InnerRadius, float OuterRadius, float RadiusA, float RadiusB, float BaseDamage, int DamageFlags, TargetInfo *Owner);
};


int TargetMightBeTargetable(TargetInfo *Target);
VuVec *GetTargetPos(bh_intptr_t TargetId);

#endif
