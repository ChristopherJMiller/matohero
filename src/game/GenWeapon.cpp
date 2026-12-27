#include "gamesys.h"
#include "GenWeapon.h"
#include "WeaponManager.h"
#include "download.h"
#include "scenemgr.h"
#include "support.h"
#include "target.h"
#include <string.h>

extern "C" {
#include "nustring.h"
#include "nuspecial.h"
#include "numtx.h"
#include "nuvec.h"
#include "nurand.h"
#include "nurndr.h"
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
#include "debris.h"
}

/* game/GenWeapon.cpp (PC 0x4527a0-0x454c50; PS2: Bionicle.ps2/GenWeapon.cpp): the player's
 * weapon. The matrix product at 0x452620 and the gamesys.cpp constructor before it are not
 * part of it. */

/* Other files' globals (placeholders in src/stubs/ under their addresses). */
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern char *DAT_0063a2cc;
extern LevelManager *DAT_006517c0;
extern TargetManager *TheTargetManager;
extern int DAT_0064ecb4;
extern int DAT_0064ecb8;

extern int gui_input_blocked_65251c;
extern WeaponManager *TheWeaponManager;
extern VARIPTR *DAT_0064ecd0;
extern bh_uintptr_t DAT_0064eccc;
char *readcfgStringAllocBuff(char *String, VARIPTR *Buff, VARIPTR End);
void NuEmptyFolded();
/* The PS2's xPoiTendril and xPoiMoveMuzzle: the PC's are folded into xPoiSnapBeam and the empty hook at 0x5af030. */
extern "C" int GetSfxId(char *name);
extern "C" void AddFiniteShotDebrisEffect2(int *key, int type, NUVEC *pos, NUVEC *emitmom, NUVEC *ptlmom, int repeats);

/* The weapon code's own debug variables (.data of GenWeapon.o). */
// GLOBAL: BIONICLE 0x601690
int DAT_00601690 = 1;
// GLOBAL: BIONICLE 0x601694
int DAT_00601694 = -1;
// GLOBAL: BIONICLE 0x601698
static float DAT_00601698 = 0.25f;
/* The spinner's speed (clamped to 0x38e-0x1555 in Process). */
// GLOBAL: BIONICLE 0x60169c
int DAT_0060169c = 0x38e;
/* The fire position when the weapon isn't in an animation, and when zoomed. */
// GLOBAL: BIONICLE 0x6016d0
VuVecData FirePosNormal = {0.5f, 0.5f, 0.5f, 1.0f};
// GLOBAL: BIONICLE 0x6016e0
VuVecData FirePosZoom = {0.0f, 0.0f, 0.5f, 1.0f};

// FUNCTION: BIONICLE 0x4527a0
GenWeapon::GenWeapon(int SlotIndx) {
    m_NewFireDelay[0] = 0.1f;
    m_NewFireDelay[1] = 0.1f;
    TargetMagnification = 1.0f;
    TargetTurnScale = 1.0f;
    FireJustPressed = 0;
    Slot = SlotIndx;
    FirePressed = 0;
    WasDead = 0;
    Selected = 0;
    NumWeaponLocatorsFound = 0;
    Holstered = 1;
    NumShotsPerRound = 1;
    AnimNum = 0;
    MuzzlePOI = -1;
    poiElbowLeft = -2;
    poiElbowRight = -2;
    poiSpinner = -2;
    rtlResetEx(&RtlLights, 1);
}

// FUNCTION: BIONICLE 0x452840
void GenWeapon::SetAnim(int Anim, int Flags) {
    if (CharInst != NULL && Anim != -1) {
        charbaseSetAnim(CharInst, Anim, Flags);
    }
}

// FUNCTION: BIONICLE 0x452870
void GenWeapon::Animate() {
    if (CharInst != NULL) {
        if (DAT_00652cbc->DeathTime == 0.0f && DAT_00652cbc->CharacterDeathTime[Slot] == 0.0f) {
            if (Selected != 0) {
                if (Holstered != 0) {
                    if (WasDead != 0) {
                        SetAnim(WeapAttrib->Anim[6], 0);
                    } else {
                        SetAnim(WeapAttrib->Anim[2], 1);
                    }
                    Holstered = 0;
                    WasDead = 0;
                } else {
                    if (FireJustPressed != 0) {
                        SetAnim(WeapAttrib->Anim[1], 4);
                    } else if (DAT_00652cbc->MoveState == 0) {
                        SetAnim(WeapAttrib->Anim[2], 0);
                    } else {
                        SetAnim(WeapAttrib->Anim[4], 0);
                    }
                }
            } else if (Holstered == 0) {
                if (Game.InstantWeaponSwitch != 0) {
                    Holstered = 1;
                } else {
                    SetAnim(WeapAttrib->Anim[5], 0);
                    if (WeapAttrib->Anim[5] == -1 || (CharInst->cur_state.state == WeapAttrib->Anim[5] && CharInst->cur_state.cycle_time >= 0.99f)) {
                        Holstered = 1;
                    }
                }
            }
        } else {
            if (WeapAttrib->Anim[7] != -1) {
                charbaseSetAnim(CharInst, WeapAttrib->Anim[7], 0);
            }
            WasDead = 1;
            if (WeapAttrib->Anim[7] == -1 || (CharInst->cur_state.state == WeapAttrib->Anim[7] && CharInst->cur_state.cycle_time >= 0.99f)) {
                Holstered = 1;
            }
        }
        if (Holstered == 0) {
            charbaseUpdateInst(CharInst, FRAMETIME);
        }
    }
}

// FUNCTION: BIONICLE 0x452a60
int GenWeapon::Attack(int TriggerPressed, int CanIFire) {
    int RetVal = 0;
    BULLETDEF *BulletDef;
    BULLET *Bullet;

    BulletDef = TheWeaponManager->GetBulletDef(WeapAttrib->BulletType);
    if (DAT_00601694 != -1) {
        CanIFire = DAT_00601694;
    }
    if (BulletDef == NULL) {
        return 0;
    }
    FirePressed = TriggerPressed;
    if (WeapAttrib->ControlledDetonate == 0) {
        goto input;
    }
    Bullet = ControlledBullet;
    if (Bullet == NULL || Bullet->Active == 0 || Bullet->BulletIndx != ControlledBulletIndx) {
        ControlledBullet = NULL;
        goto input;
    }
    if (FireHeldTimer != 0.0f) {
        goto input;
    }
    if (TriggerPressed != 0) {
        if (!(Game.GlobalTime > ControlledBulletTime)) {
            goto input;
        }
        TriggerPressed = 0;
        Bullet->DetonateImmediately = 1;
        if (m_NextFireTime < DAT_00601698 + Game.GlobalTime) {
            m_NextFireTime = DAT_00601698 + Game.GlobalTime;
        }
        ControlledBullet = NULL;
    }
offsfx:
    if (FireHeldTimer > 0.0f) {
        PlaySfxById(BulletDef->OffSfx, NULL);
    }
    FireHeldTimer = 0.0f;
fire:
    if (TriggerPressed != 0 && m_NextFireTime < Game.GlobalTime && Overheated == 0 && CanIFire != 0) {
        RetVal = 1;
        if (FireState == 0) {
            FireJustPressed = 1;
            if (CharInst == NULL || BulletDef->InstantFire != 0 || DAT_00601690 != 0) {
                FireState = 2;
            } else {
                FireState = 1;
            }
        }
        if (Temperature >= WeapAttrib->Hot) {
            m_NextFireTime = Game.GlobalTime + m_NewFireDelay[1];
        } else {
            m_NextFireTime = Game.GlobalTime + m_NewFireDelay[0];
        }
    }
    return RetVal;
input:
    if (TriggerPressed != 0) {
        if (FireHeldTimer == 0.0f) {
            PlaySfxById(BulletDef->OnSfx, NULL);
        }
        if (WeapAttrib->DebouncedFire != 0 && FireHeldTimer != 0.0f) {
            TriggerPressed = 0;
        }
        FireHeldTimer = FRAMETIME + FireHeldTimer;
        goto fire;
    }
    goto offsfx;
}

// FUNCTION: BIONICLE 0x452cb0
void GenWeapon::InitWeapon(weapattrib_s *_WeapAttrib) {
    int i;

    WeapAttrib = _WeapAttrib;
    if (_WeapAttrib != NULL) {
        TargetMagnification = WeapAttrib->Magnify;
        NumShotsPerRound = WeapAttrib->ShotsPerRound;
        Spread = WeapAttrib->Spread;
        m_NewFireDelay[0] = WeapAttrib->NewFireDelay[0];
        m_NewFireDelay[1] = WeapAttrib->NewFireDelay[1];
        WeapAttrib->BulletType = TheWeaponManager->FindBulletType(WeapAttrib->BulletTypeName);
        if (NuStrNCmp(WeapAttrib->BulletTypeName, "LEGO", 4) == 0) {
            WeapAttrib->LegoWeapon = 1;
        }
        for (i = 0; i < WeapAttrib->NumMuzzleObj; i++) {
            NuSpecialFind(TheEffectsManager->GeneralScene, &WeapAttrib->MuzzleObj[i], WeapAttrib->MuzzleObjName[i], 0);
        }
        for (i = 0; i < WeapAttrib->NumMuzzleVfx; i++) {
            WeapAttrib->MuzzleVfx[i] = VFX_GetByName(WeapAttrib->MuzzleVfxName[i]);
        }
        for (i = 0; i < WeapAttrib->NumMuzzlePtl; i++) {
            WeapAttrib->MuzzlePtl[i] = LookupDebrisEffect(WeapAttrib->MuzzlePtlName[i]);
        }
        WeapAttrib->MuzzleOffVfx = VFX_GetByName(WeapAttrib->MuzzleOffVfxName);
        TargetRange = TheWeaponManager->GetBulletDef(WeapAttrib->BulletType)->Range;
        for (i = 0; i < 16; i++) {
            poiTrackingFx[i].handle = -1;
        }
        // STRING: BIONICLE 0x5cdbec
        OutOfLegoSfx = GetSfxId("wpn_OutOfAmmo");
    }
}

// FUNCTION: BIONICLE 0x452ea0
int GenWeapon::RemoveDependancies(int DepType, bh_intptr_t Id) {
    if (DepType == 0 && CharInst != NULL && (bh_intptr_t)CharInst->cd == Id) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x452ee0
void GenWeapon::LoadSfxForBullet(BULLETDEF *bullet) {
    if (bullet != NULL) {
        SetSoundBitsBySingleId(bullet->BounceSfx, SetSfxBit_On);
        SetSoundBitsBySingleId(bullet->DetonateSfx, SetSfxBit_On);
        SetSoundBitsBySingleId(bullet->FireSfx, SetSfxBit_On);
        SetSoundBitsBySingleId(bullet->OffSfx, SetSfxBit_On);
        SetSoundBitsBySingleId(bullet->OnSfx, SetSfxBit_On);
        VFX_SetSfxBits(bullet->BeamVfx);
        VFX_SetSfxBits(bullet->DetonateVfx);
        VFX_SetSfxBits(bullet->MuzzleVfx);
        VFX_SetSfxBits(bullet->PlasmaVfx);
    }
}

// FUNCTION: BIONICLE 0x452f70
int GenWeapon::AddPoiTrackingEffect(int fx_id, int type, int poi_id, int looping) {
    int empty_slot = -1;
    int h;
    int i;

    for (i = 0; i < 16; i++) {
        if (poiTrackingFx[i].poi_id == poi_id && poiTrackingFx[i].fx_id == fx_id) {
            if (looping != 0 && 0 <= poiTrackingFx[i].handle) {
                return 0;
            }
            if (poiTrackingFx[i].duration > 0) {
                poiTrackingFx[i].duration = 30;
                return 1;
            }
        }
        if (poiTrackingFx[i].handle < 0 && empty_slot < 0) {
            empty_slot = i;
        }
    }
    if (empty_slot >= 0) {
        poiTrackingFx[empty_slot].fx_id = fx_id;
        poiTrackingFx[empty_slot].poi_id = poi_id;
        poiTrackingFx[empty_slot].type = type;
        poiTrackingFx[empty_slot].looping = looping;
        poiTrackingFx[empty_slot].first_frame = 1;
        poiTrackingFx[empty_slot].duration = 0;
        switch (type) {
        case 1:
            h = VFX_Trigger(fx_id, (NUMTX *)&poiMtx[poi_id]);
            poiTrackingFx[empty_slot].handle = h;
            break;
        case 2:
            if (looping != 0) {
                AddFiniteShotDebrisEffect(&poiTrackingFx[empty_slot].handle, fx_id, (NUVEC *)&poiMtx[poi_id].m[3][0], -1);
                h = poiTrackingFx[empty_slot].handle;
            } else {
                poiTrackingFx[empty_slot].handle = 0;
                poiTrackingFx[empty_slot].duration = 30;
                return 0;
            }
            break;
        default:
            return 0;
        }
        if (h >= 0) {
            return 1;
        }
        poiTrackingFx[empty_slot].poi_id = -1;
        poiTrackingFx[empty_slot].fx_id = -1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4530e0
int GenWeapon::KillPoiTrackingEffect(int fx_id, int type, int poi_id) {
    int i;

    for (i = 0; i < 16; i++) {
        if (poiTrackingFx[i].poi_id == poi_id && poiTrackingFx[i].fx_id == fx_id && poiTrackingFx[i].type == type && poiTrackingFx[i].handle >= 0) {
            switch (poiTrackingFx[i].type) {
            case 1:
                VFX_Release(poiTrackingFx[i].handle);
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4538f0
void GenWeapon::FlushPoiTrackingEffects() {
    int i;

    for (i = 0; i < 16; i++) {
        if (poiTrackingFx[i].handle >= 0) {
            switch (poiTrackingFx[i].type) {
            case 1:
                VFX_Release(poiTrackingFx[i].handle);
                break;
            case 2:
                DebFreeInstantly(&poiTrackingFx[i].handle);
                break;
            }
            poiTrackingFx[i].handle = -1;
        }
    }
}

/* How much of the effect point's movement a debris effect keeps as momentum. */
// GLOBAL: BIONICLE 0x601700
float momentum_scale = 10.0f;

// FUNCTION: BIONICLE 0x453150
void GenWeapon::ProcessPoiTrackingEffects() {
    VuMtx *mtx;
    VuMtx *lastmtx;
    int i;

    for (i = 0; i < 16; i++) {
        if (poiTrackingFx[i].handle >= 0 && poiTrackingFx[i].poi_id < 8) {
            mtx = &poiMtx[poiTrackingFx[i].poi_id];
            switch (poiTrackingFx[i].type) {
            case 1:
                VFX_UpdateMtx(poiTrackingFx[i].handle, (NUMTX *)mtx);
                if (VFX_IsPlaying(poiTrackingFx[i].handle) == 0) {
                    VFX_Release(poiTrackingFx[i].handle);
                    goto clear;
                }
                break;
            case 2:
                if (poiTrackingFx[i].duration != 0) {
                    poiTrackingFx[i].duration--;
                    lastmtx = &poiMtxLastFrame[poiTrackingFx[i].poi_id];
#ifdef _MSC_VER
                    VuVec mom = *(VuVec *)&mtx->m[3] - *(VuVec *)&lastmtx->m[3];
                    mom *= momentum_scale;
                    AddVariableShotDebrisEffectTimed3(poiTrackingFx[i].fx_id, (NUVEC *)&mtx->m[3][0], (NUVEC *)&mom, -1, FRAMETIME, 0, 0);
#else
                    /* The gotos to clear jump past mom's initialisation, which MSVC (and clang-cl)
                     * accept and clang's GNU mode doesn't: mom gets a block of its own, which
                     * it isn't used past. */
                    {
                        VuVec mom = *(VuVec *)&mtx->m[3] - *(VuVec *)&lastmtx->m[3];
                        mom *= momentum_scale;
                        AddVariableShotDebrisEffectTimed3(poiTrackingFx[i].fx_id, (NUVEC *)&mtx->m[3][0], (NUVEC *)&mom, -1, FRAMETIME, 0, 0);
                    }
#endif
                    if (poiTrackingFx[i].duration == 0) {
clear:
                        poiTrackingFx[i].handle = -1;
                        poiTrackingFx[i].poi_id = -1;
                        poiTrackingFx[i].fx_id = -1;
                    }
                } else {
                    DebrisPosOrientationMtx(poiTrackingFx[i].handle, (NUMTX *)mtx);
                    if (poiTrackingFx[i].first_frame == 0 && DebrisGetParticleCount(poiTrackingFx[i].handle) == 0) {
                        DebFreeInstantly(&poiTrackingFx[i].handle);
                        if (poiTrackingFx[i].looping == 0) {
                            goto clear;
                        }
                        poiTrackingFx[i].handle = -1;
                        AddFiniteShotDebrisEffect(&poiTrackingFx[i].handle, poiTrackingFx[i].fx_id, (NUVEC *)&poiMtx[poiTrackingFx[i].poi_id].m[3][0], -1);
                        poiTrackingFx[i].looping = 0;
                    }
                }
                break;
            }
            poiTrackingFx[i].first_frame = 0;
        }
    }
    for (i = 0; i < 8; i++) {
        *(VuVec *)&poiMtxLastFrame[i].m[0] = *(VuVec *)&poiMtx[i].m[0];
        *(VuVec *)&poiMtxLastFrame[i].m[1] = *(VuVec *)&poiMtx[i].m[1];
        *(VuVec *)&poiMtxLastFrame[i].m[2] = *(VuVec *)&poiMtx[i].m[2];
        *(VuVec *)&poiMtxLastFrame[i].m[3] = *(VuVec *)&poiMtx[i].m[3];
    }
}

/* The matrix product at 0x452620 (an inline VuMtx multiply, one copy per file): dst = A * B,
 * rotation and translation only. */
// FUNCTION: BIONICLE 0x452620
static void MtxMul(VuMtx *dst, VuMtx *A, VuMtx *B) {
    VuMtx R;

    R.m[0][3] = 0.0f;
    R.m[1][3] = 0.0f;
    {float x = A->m[0][0] * B->m[0][0]; float y = A->m[0][2] * B->m[2][0]; R.m[0][0] = (x + y) + B->m[1][0] * A->m[0][1];}
    {float x = A->m[0][2] * B->m[2][1]; float y = B->m[1][1] * A->m[0][1]; float z = B->m[0][1] * A->m[0][0]; R.m[0][1] = x + y + z;}
    {float x = B->m[2][2] * A->m[0][2]; float y = B->m[1][2] * A->m[0][1]; float z = A->m[0][0] * B->m[0][2]; R.m[0][2] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][0]; float y = A->m[1][0] * B->m[0][0]; float z = A->m[1][1] * B->m[1][0]; R.m[1][0] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][1]; float y = A->m[1][1] * B->m[1][1]; float z = B->m[0][1] * A->m[1][0]; R.m[1][1] = x + y + z;}
    {float x = A->m[1][1] * B->m[1][2]; float y = A->m[1][0] * B->m[0][2]; float z = A->m[1][2] * B->m[2][2]; R.m[1][2] = x + y + z;}
    {float x = A->m[2][2] * B->m[2][0]; float y = A->m[2][0] * B->m[0][0]; R.m[2][0] = (x + y) + B->m[1][0] * A->m[2][1];}
    {float x = A->m[2][2] * B->m[2][1]; float y = B->m[0][1] * A->m[2][0]; float z = B->m[1][1] * A->m[2][1]; R.m[2][1] = x + y + z;}
    {float x = B->m[1][2] * A->m[2][1]; float y = A->m[2][0] * B->m[0][2]; R.m[2][2] = (x + y) + A->m[2][2] * B->m[2][2];}
    {float x = A->m[3][1] * B->m[1][0]; float y = A->m[3][2] * B->m[2][0]; float z = A->m[3][0] * B->m[0][0]; R.m[3][0] = x + y + z + B->m[3][0];}
    {float x = A->m[3][1] * B->m[1][1]; float y = A->m[3][0] * B->m[0][1]; float z = A->m[3][2] * B->m[2][1]; R.m[3][1] = x + y + z + B->m[3][1];}
    {float x = A->m[3][0] * B->m[0][2]; float y = B->m[2][2] * A->m[3][2]; float z = B->m[1][2] * A->m[3][1]; R.m[3][2] = x + y + z + B->m[3][2];}
    R.m[2][3] = 0.0f;
    R.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)dst, (NUMTX *)&R);
}

/* A jump to NuSpecialDrawAtAlpha, with its one caller (Render). */
// FUNCTION: BIONICLE 0x42b980
__declspec(noinline) int DrawSpecialAlpha(NUHSPECIAL *Gfx, NUMTX *Mtx, float AlphaF) {
    return NuSpecialDrawAtAlpha(Gfx, Mtx, AlphaF);
}

// FUNCTION: BIONICLE 0x454120
void GenWeapon::Render() {
    VuMtx TempMtx;
    VuMtx scale;

    if (MuzzleAlpha != 0.0f && DrawMuzzleIndx != -1 && WeapAttrib != NULL) {
        if (NuSpecialExistsFn(&WeapAttrib->MuzzleObj[DrawMuzzleIndx]) != 0) {
            MtxMul(&TempMtx, (VuMtx *)this, &FirePositionMtx);
            NuMtxCopy((NUMTX *)&scale, &numtx_identity);
            scale.m[0][0] = WeapAttrib->MuzzleObjScale[DrawMuzzleIndx];
            scale.m[1][1] = WeapAttrib->MuzzleObjScale[DrawMuzzleIndx];
            scale.m[2][2] = WeapAttrib->MuzzleObjScale[DrawMuzzleIndx];
            MtxMul(&TempMtx, &scale, &TempMtx);
            DrawSpecialAlpha(&WeapAttrib->MuzzleObj[DrawMuzzleIndx], (NUMTX *)&TempMtx, MuzzleAlpha);
        }
    }
    ProcessPoiTrackingEffects();
    if (gui_input_blocked_65251c != 0 && CharInst != NULL) {
        /* The PS2 lists the NUVEC constructor's vIn, z, y and x here, and the two vectors in this block
         * (they share TempMtx's frame offsets there). */
        VuVec vuTemp((float *)&CharInst->mtx._30);
        VuVec vuCam;
        /* A plain 16-byte copy (the PS2's _VUVEC), not VuVec::operator=: the original loads the source fields through
         * the pointer register (the DAT_0063a2cc copy at 0x454220-0x454257). */
        *(_VUVEC *)&vuCam = *(_VUVEC *)CAM_AT(DAT_0063a2cc, 0x140);
        ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)(&vuTemp, 0.1f, 0x800000ff, 1, 2, 2500.0f);
        ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)(&vuCam, 0.2f, 0x80ff0000, 1, 2, 2500.0f);
    }
}

/* VuVec::Magnitude as an out-of-line function: this file's own copy of player.cpp's (0x48e980, which carries
 * the marker). The exe has one copy, in player.o's range, that every caller shares: the original's /OPT:ICF
 * folded identical copies. Defined here, before ProcessFire, so that MSVC sees which registers it preserves:
 * the original keeps Target in edx across the call. */
static float VuVecMagOut(VuVec *v) {
#ifdef __clang__
    return bh_vu_magnitude(v); /* the asm below in C (VuVec.h) */
#else
    float result;

    __asm {
        mov eax, v
        movaps xmm0, [eax]
        mulps xmm0, xmm0
        movaps xmm1, xmm0
        shufps xmm1, xmm1, 0x55
        addss xmm0, xmm1
        movhlps xmm1, xmm0
        addss xmm0, xmm1
        sqrtss xmm0, xmm0
        movss result, xmm0
    }
    return result;
#endif
}


/* The lego cost multiplier by the target's lego class, and ProcessFire's other tuning values. */
// GLOBAL: BIONICLE 0x6016a4
float FireGravityAim = 0.6f;
// GLOBAL: BIONICLE 0x6016a8
float FireGravityLead = -10.0f;
// GLOBAL: BIONICLE 0x6016ac
float LegoDamageScale[4] = {1.0f, 1.0f, 3.0f, 5.0f};
// GLOBAL: BIONICLE 0x6016bc
float GoldDamageScale = 4.0f;
// GLOBAL: BIONICLE 0x6016c0
float ZoomDamageScale = 4.0f;

// FUNCTION: BIONICLE 0x454390
void GenWeapon::ProcessFire() {
    BULLETDEF *BulletDef;
    float Damage;
    bh_intptr_t TargetId;
    TargetInfo *Target;
    VuVec RayDir;
    VuVec Rel;
    VuVec RelUnit;
    VuVec BaseRayDir;
    VuVec HitPos;
    float ImpactTime;
    float ImpactSpeed;
    float Dist;
    VuMtx *TargetMtx;
    int i;
    int j;

    BulletDef = TheWeaponManager->GetBulletDef(WeapAttrib->BulletType);
    if (BulletDef != NULL) {
        Damage = BulletDef->Damage;
    } else {
        Damage = 0.0f;
    }
    if (DAT_00652cbc->GoldMode != 0) {
        Damage = GoldDamageScale * Damage;
    }
    if (FireState == 2 && (BulletDef->DamageFlags & 0x100000) != 0) {
        if (DAT_00652cbc->LegoTargetId != 0) {
            Damage = Damage * LegoDamageScale[((TargetInfo *)DAT_00652cbc->LegoTargetId)->LegoTarget];
        }
        if (DAT_00652cbc->CurrentLegoCount > 0.0f) {
            if (DAT_00652cbc->CurrentLegoCount < Damage) {
                Damage = DAT_00652cbc->CurrentLegoCount;
            }
            DAT_00652cbc->CurrentLegoCount = DAT_00652cbc->CurrentLegoCount - (float)(int)Damage;
            if (DAT_00652cbc->CurrentLegoCount < 0.0f) {
                DAT_00652cbc->CurrentLegoCount = 0.0f;
            }
        } else {
            FireState = 0;
            PlaySfxById(OutOfLegoSfx, (NUVEC *)&FirePositionMtx.m[3][0]);
        }
    }
    float ToFi;
    if (FireState == 2) {
        if (DAT_00652cbc != NULL) {
            DAT_00652cbc->AddRecoil(WeapAttrib->RecoilType, WeapAttrib->RecoilValue, WeapAttrib->RecoilThresh);
        }
        TargetId = DAT_00652cbc->UseTargetId;
        Target = (TargetInfo *)TargetId;
        Game.NumShotsFired++;
        TargetMtx = &DAT_00652cbc->TargetMtx2;
        FireState = 0;
        if (Temperature >= 1.0f) {
            Overheated = 1;
        }
        if (!(TargetId == 0 && BulletDef->Gravity == 0.0f)) {
            if (BulletDef->Speed != 0.0f && Target != NULL && Target->Velocity != NULL) {
                VuVec *TPos;
                TPos = (VuVec *)&Target->Mtx->m[3];
                Rel.x = TPos->x - TargetMtx->m[3][0];
                Rel.y = TPos->y - TargetMtx->m[3][1];
                Rel.z = TPos->z - TargetMtx->m[3][2];
                Dist = VuVecMagOut(&Rel);
                if (Dist != 0.0f) {
                    float Inv = 1.0f / Dist;
                    RelUnit.x = Rel.x * Inv;
                    RelUnit.y = Inv * Rel.y;
                    RelUnit.z = Rel.z * Inv;
                } else {
                    RelUnit = Rel;
                }
                VuVec *v0 = Target->Velocity;
                ImpactSpeed = BulletDef->Speed - (RelUnit.x * v0->x + RelUnit.z * v0->z + RelUnit.y * v0->y);
                if (ImpactSpeed > 0.0f) {
                    ImpactTime = Dist / ImpactSpeed;
                } else {
                    ImpactTime = 0.0f;
                }
                VuVecScaleAccum(&Rel, v0, ImpactTime);
                if (BulletDef->Gravity != 0.0f) {
                    Rel.y = Rel.y - ((FireGravityLead + Dist) / ImpactSpeed) * BulletDef->Gravity;
                }
                NuVecNorm((NUVEC *)&RayDir, (NUVEC *)&Rel);
                RayDir.w = 1.0f;
            } else if (BulletDef->Speed != 0.0f) {
                ScaleRow3b(&Rel.x, TargetMtx->m[2], BulletDef->Speed);
                if (BulletDef->Gravity != 0.0f) {
                    Rel.y = Rel.y - FireGravityAim * BulletDef->Gravity;
                }
                NuVecNorm((NUVEC *)&RayDir, (NUVEC *)&Rel);
                RayDir.w = 1.0f;
            } else {
                RayDir = *(VuVec *)&TargetMtx->m[2];
            }
        } else {
            ToFi = BulletDef->Range;
            SceneMgr->RayCast(*(VuVec *)&DAT_00652cbc->UseCamMtx.m[3], *(VuVec *)&DAT_00652cbc->UseCamMtx.m[2], ToFi, 6, NULL);
            TheTargetManager->HitTarget(*(VuVec *)&DAT_00652cbc->UseCamMtx.m[3], *(VuVec *)&DAT_00652cbc->UseCamMtx.m[2], ToFi, 0, (TargetInfo *)((char *)DAT_00652cbc + 0x890), NULL);
            VuVecAddScale(&HitPos, (VuVec *)&DAT_00652cbc->UseCamMtx.m[3], (VuVec *)&DAT_00652cbc->UseCamMtx.m[2], ToFi);
            Rel.x = HitPos.x - TargetMtx->m[3][0];
            Rel.y = HitPos.y - TargetMtx->m[3][1];
            Rel.z = HitPos.z - TargetMtx->m[3][2];
            NuVecNorm((NUVEC *)&RayDir, (NUVEC *)&Rel);
            RayDir.w = 1.0f;
        }
        for (i = 0; i < NumShotsPerRound; i++) {
            BaseRayDir = RayDir;
            if (Spread != 0.0f) {
                VuVecScaleAccum(&BaseRayDir, (VuVec *)&TargetMtx->m[0], (NuRandFloatSeeded(&Game.EssentialRandSeed) - 0.5f) * Spread);
                VuVecScaleAccum(&BaseRayDir, (VuVec *)&TargetMtx->m[1], (NuRandFloatSeeded(&Game.EssentialRandSeed) - 0.5f) * Spread * 0.2f);
            }
            NuVecNorm((NUVEC *)&BaseRayDir, (NUVEC *)&BaseRayDir);
            BaseRayDir.w = 1.0f;
            if (WeapAttrib->NumMuzzleObj != 0) {
                DrawMuzzleIndx = (short)MuzzleIndx;
                MuzzleIndx++;
                if (MuzzleIndx >= WeapAttrib->NumMuzzleObj) {
                    MuzzleIndx = 0;
                }
                MuzzleAlpha = 1.0f;
                MuzzleAngZ += (short)(int)((NuRandFloatSeeded(&Game.EssentialRandSeed) - WeapAttrib->MuzzleAngOffset) * WeapAttrib->MuzzleAngDelta);
            }
            if (FirePositionActive != 0 || CharInst == NULL) {
                if (Slot == 3 && DAT_00652cbc->ZoomState != 0) {
                    Damage = ZoomDamageScale * Damage;
                }
                ControlledBullet = TheWeaponManager->FireBullet(WeapAttrib->BulletType, *(VuVec *)&FirePositionMtx.m[3], BaseRayDir, (TargetInfo *)((char *)DAT_00652cbc + 0x890), Target, 0.0f, Damage, 0);
                if (ControlledBullet != NULL) {
                    ControlledBulletTime = Game.GlobalTime + 0.5f;
                    ControlledBulletIndx = ControlledBullet->BulletIndx;
                }
            }
        }
        if (MuzzlePOI >= 0) {
            for (j = 0; j < WeapAttrib->NumMuzzleVfx; j++) {
                AddPoiTrackingEffect(WeapAttrib->MuzzleVfx[j], 1, MuzzlePOI, 1);
            }
            for (j = 0; j < WeapAttrib->NumMuzzlePtl; j++) {
                AddPoiTrackingEffect(WeapAttrib->MuzzlePtl[j], 2, MuzzlePOI, 0);
            }
            WasFiring = 1;
        }
    } else if (WasFiring != 0) {
        if (MuzzlePOI >= 0) {
            for (j = 0; j < WeapAttrib->NumMuzzleVfx; j++) {
                KillPoiTrackingEffect(WeapAttrib->MuzzleVfx[j], 1, MuzzlePOI);
            }
            for (j = 0; j < WeapAttrib->NumMuzzlePtl; j++) {
                KillPoiTrackingEffect(WeapAttrib->MuzzlePtl[j], 2, MuzzlePOI);
            }
            AddPoiTrackingEffect(WeapAttrib->MuzzleOffVfx, 1, MuzzlePOI, 0);
        }
        WasFiring = 0;
    }
    if (WeapAttrib->Cool != 0.0f) {
        Temperature = Temperature - FRAMETIME / WeapAttrib->Cool;
    }
    if (Temperature <= 0.0f) {
        Temperature = 0.0f;
        Overheated = 0;
    }
    if (DrawMuzzleIndx != -1) {
        NuMtxSetRotationZ((NUMTX *)&MuzzleLocalMtx, MuzzleAngZ);
        MuzzleAlpha = MuzzleAlpha - FRAMETIME * WeapAttrib->MuzzleFadeScale;
        if (MuzzleAlpha <= 0.0f) {
            DrawMuzzleIndx = -1;
        }
    }
    FireJustPressed = 0;
    FirePositionActive = 0;
}

/* Whether the weapon sounds are loaded with the bullets (debug variable). */
// GLOBAL: BIONICLE 0x601704
int load_weapon_sfx = 1;

// FUNCTION: BIONICLE 0x453f00
void GenWeapon::ProcessEvenWhenPaused(int Current) {
    BULLETDEF *BulletDef;

    BulletDef = TheWeaponManager->GetBulletDef(WeapAttrib->BulletType);
    if (BulletDef != NULL && load_weapon_sfx != 0) {
        LoadSfxForBullet(BulletDef);
    }
}

// FUNCTION: BIONICLE 0x453f40
void GenWeapon::Reset() {
    int i;

    DrawMuzzleIndx = -1;
    SquiggleIndx = -1;
    m_NextFireTime = 0.0f;
    ControlledBullet = NULL;
    memset(mWpnSlot, 0, sizeof(mWpnSlot));
    for (i = 0; i < 4; i++) {
        mWpnSlot[i].iSquigID = -1;
    }
    Temperature = 0.0f;
    Overheated = 0;
    FireJustPressed = 0;
    FireState = 0;
    FirePositionActive = 0;
    VuMtx *ident = (VuMtx *)&numtx_identity;
    *(VuVec *)&ElbowMtx.m[0] = *(VuVec *)&ident->m[0];
    *(VuVec *)&ElbowMtx.m[1] = *(VuVec *)&ident->m[1];
    *(VuVec *)&ElbowMtx.m[2] = *(VuVec *)&ident->m[2];
    *(VuVec *)&ElbowMtx.m[3] = *(VuVec *)&ident->m[3];
    *(VuVec *)&DrawMtx.m[0] = *(VuVec *)&ident->m[0];
    *(VuVec *)&DrawMtx.m[1] = *(VuVec *)&ident->m[1];
    *(VuVec *)&DrawMtx.m[2] = *(VuVec *)&ident->m[2];
    *(VuVec *)&DrawMtx.m[3] = *(VuVec *)&ident->m[3];
}

// FUNCTION: BIONICLE 0x453940
static void xPoiPlayerFire(NUFPAR *Fp, CHARANIMPOIINFO *PoiInfo) {
    *(float *)&PoiInfo->data = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x453960
void GenWeapon::PoiPlayerFire(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    float Time;
    float AnimTime;
    CHARINST *Inst;

    Time = *(float *)&poi->data;
    Inst = TheDownloadManager->Toy.BodyCharInst[TheDownloadManager->Toy.GetCurrentBody()];
    if (Inst != NULL && WeapAttrib != NULL) {
        if (Inst->next_state.state == WeapAttrib->Anim[1]) {
            AnimTime = Inst->next_state.cycle_time;
        } else {
            AnimTime = Inst->cur_state.cycle_time;
        }
        if (FireState == 1 && AnimTime >= Time) {
            FireState = 2;
        }
    }
}

// FUNCTION: BIONICLE 0x4539e0
static void xPoiSnapBeam(NUFPAR *Fp, CHARANIMPOIINFO *PoiInfo) {
    GENERICPOI *pPoiData;

    pPoiData = (GENERICPOI *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
    PoiInfo->data = pPoiData;
    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    DAT_0064ecd0->intaddr += sizeof(GENERICPOI);
    pPoiData->iSlot = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x453a20
void GenWeapon::PoiSnapBeam(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    CHARINST *Inst;
    VuMtx mtx;
    int i;

    Inst = TheDownloadManager->Toy.BodyCharInst[TheDownloadManager->Toy.GetCurrentBody()];
    if (Inst != NULL && WeapAttrib != NULL && TheEffectsManager != NULL && TheEffectsManager->PlasMgr.Plasma_instances[0].m_PlasmaVfxHandle >= 0) {
        VFX_GetMtx(TheEffectsManager->PlasMgr.Plasma_instances[0].m_PlasmaVfxHandle, (NUMTX *)&mtx);
        VuVec move = *(VuVec *)&FirePositionMtx.m[3] - *(VuVec *)&mtx.m[3];
        for (i = 0; i < 4; i++) {
            VFX_OffsetPos(TheEffectsManager->PlasMgr.Plasma_instances[i].m_PlasmaVfxHandle, (NUVEC *)&move);
        }
    }
}

// FUNCTION: BIONICLE 0x453ac0
static void xPoiDoEffect(NUFPAR *Fp, CHARANIMPOIINFO *PoiInfo) {
    WEAPONFX *fx;

    fx = (WEAPONFX *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    DAT_0064ecd0->intaddr += sizeof(WEAPONFX);
    PoiInfo->data = fx;
    NuFParGetWord(Fp);
    fx->name = readcfgStringAllocBuff(Fp->wbuff, DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    fx->type = 0;
    fx->triggered = 0;
    fx->disconnect = 0;
    fx->looping = 0;
    fx->id = -1;
    fx->triggered_id = -1;
    while (*Fp->wbuff != '\0') {
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5cdc0c
        if (NuStrICmp(Fp->wbuff, "disconnect") == 0) {
            fx->disconnect = 1;
        }
        // STRING: BIONICLE 0x5cdc04
        if (NuStrICmp(Fp->wbuff, "looping") == 0) {
            fx->looping = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x453b80
void GenWeapon::PoiDoEffect(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    WEAPONFX *fx;
    CHARINST *Inst;
    int key;

    fx = (WEAPONFX *)poi->data;
    Inst = TheDownloadManager->Toy.BodyCharInst[TheDownloadManager->Toy.GetCurrentBody()];
    key = -1;
    if (Inst != NULL && WeapAttrib != NULL) {
        if (poi->id != MuzzlePOI) {
            NuMtxMul((NUMTX *)&poiMtx[poi->id], lmtx, (NUMTX *)&TheDownloadManager->Toy.WeaponPositionMtx[0]);
        }
        switch (fx->type) {
        case 1:
            break;
        case 2:
            if (fx->disconnect != 0) {
                AddFiniteShotDebrisEffect2(&key, fx->id, (NUVEC *)&poiMtx[poi->id].m[3][0], NULL, NULL, 1);
                return;
            }
            break;
        default:
            if (MuzzlePOI < 0) {
                MuzzlePOI = poi->id;
            }
            return;
        }
        AddPoiTrackingEffect(fx->id, fx->type, poi->id, fx->looping);
    }
}

// FUNCTION: BIONICLE 0x453c80
void GenWeapon::PoiTendril(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    GENERICPOI *pTendril;
    WEAPATTRIB *pWpnAttr;
    WPNATTACKINFO *pSlot;
    int UniqueId;

    pTendril = (GENERICPOI *)poi->data;
    pWpnAttr = TheDownloadManager->Weapon.PermWeap[Slot].CurrentAttrib;
    pSlot = &mWpnSlot[pTendril->iSlot];
    NuMtxMul((NUMTX *)&poiMtx[poi->id], lmtx, (NUMTX *)TheDownloadManager->Toy.BodyCharInst[0]);
    if (pSlot->MidEffect == 0) {
        pSlot->PosA = (VuVec *)&poiMtx[poi->id].m[3][0];
        pSlot->MidEffect = 1;
        return;
    }
    pSlot->PosB = (VuVec *)&poiMtx[poi->id].m[3][0];
    pSlot->MidEffect = 0;
    // The original calls GetBulletDef before it pushes Add's 0.2f (0x453d09, then 0x453d13): the bullet
    // def is a value local, not a nested argument (which pushes 0.2f first).
    BULLETDEF *Def = TheWeaponManager->GetBulletDef(pWpnAttr->BulletType);
    TheEffectsManager->SquigMgr.Add((bh_intptr_t)pSlot, pSlot->iSquigID, *pSlot->PosA, *pSlot->PosB, Def, 0.2f);
}

// FUNCTION: BIONICLE 0x453d40
void GenWeapon::PoiMoveMuzzle(NUMTX *lmtx, CHARANIMPOIINFO *poi) {
    CHARINST *Inst;

    Inst = TheDownloadManager->Toy.BodyCharInst[TheDownloadManager->Toy.GetCurrentBody()];
    if (Inst != NULL) {
        FirePositionActive = 1;
        NuMtxMul((NUMTX *)&TheDownloadManager->Toy.FirePositionMtx[Slot], lmtx, (NUMTX *)&TheDownloadManager->Toy.WeaponPositionMtx[0]);
        MuzzlePOI = poi->id;
        if (Game.GenFlags[8] != '\0' && Slot == DAT_00652cbc->CurrentCharacterSlot) {
            ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)((VuVec *)&FirePositionMtx.m[3], 0.5f, 0xff, 1, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x453df0
void GenWeapon::PoiPlayerFireCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->Weapon[((int)(bh_intptr_t)Data >> 1) & 7]->PoiPlayerFire(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x453e20
void GenWeapon::PoiSnapBeamCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->Weapon[((int)(bh_intptr_t)Data >> 1) & 7]->PoiSnapBeam(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x453e50
void GenWeapon::PoiDoEffectCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->Weapon[((int)(bh_intptr_t)Data >> 1) & 7]->PoiDoEffect(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x453e80
void GenWeapon::PoiTendrilCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->Weapon[((int)(bh_intptr_t)Data >> 1) & 7]->PoiTendril(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x453eb0
void GenWeapon::PoiMoveMuzzleCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->Weapon[((int)(bh_intptr_t)Data >> 1) & 7]->PoiMoveMuzzle(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x453ee0
void GenWeapon::UpdateLights() {
    rtlResetEx(&RtlLights, 1);
}

// FUNCTION: BIONICLE 0x454be0
void InitCharBaseWeapons() {
    // STRING: BIONICLE 0x5cdc50
    charbaseAddPOIDataHandler("PLAYERFIRE", xPoiPlayerFire, GenWeapon::PoiPlayerFireCallback);
    // STRING: BIONICLE 0x5cdc44
    charbaseAddPOIDataHandler("DOEFFECT", xPoiDoEffect, GenWeapon::PoiDoEffectCallback);
    // STRING: BIONICLE 0x5cdc38
    charbaseAddPOIDataHandler("DOTENDRIL", xPoiSnapBeam, GenWeapon::PoiTendrilCallback);
    // STRING: BIONICLE 0x5cdc2c
    charbaseAddPOIDataHandler("SNAPBEAM", xPoiSnapBeam, GenWeapon::PoiSnapBeamCallback);
    // STRING: BIONICLE 0x5cdc20
    charbaseAddPOIDataHandler("MOVEMUZZLE", (charbasepoidataparsefn *)NuEmptyFolded, GenWeapon::PoiMoveMuzzleCallback);
}

// FUNCTION: BIONICLE 0x4542a0
void GenWeapon::FixUpAnims(CHARDEF *cd) {
    CHARITERATOR i;
    WEAPONFX *fx;

    if (cd != NULL) {
        memset(&i, 0, sizeof(i));
        while (charbaseIteratePOIData(cd, (charpoifn *)PoiDoEffectCallback, &i, (void **)&fx) != 0) {
            fx->type = 0;
            fx->id = VFX_GetByName(fx->name);
            if (fx->id >= 0) {
                fx->type = 1;
            } else {
                fx->id = LookupDebrisEffectPage(fx->name, 0);
                if (fx->id >= 0) {
                    fx->type = 2;
                }
            }
            if (fx->id < 0) {
                NuStrICmp(fx->name, "NONE");
            }
        }
    }
}

// FUNCTION: BIONICLE 0x454c50
void GenWeapon::Process(int Current) {
    CHARINST *TempCharInst;

    Selected = Current;
    if (Current == 0) {
        FireState = 0;
    } else if (DAT_00652cbc->ZoomState == 2) {
        NuMtxCopy((NUMTX *)&FirePositionMtx, &numtx_identity);
        *(VuVec *)&FirePositionMtx.m[3] = *(VuVec *)&FirePosZoom;
        MtxMul(&FirePositionMtx, &FirePositionMtx, &DAT_00652cbc->UseCamMtx);
    } else if (FirePositionActive == 0) {
        NuMtxCopy((NUMTX *)&FirePositionMtx, &numtx_identity);
        *(VuVec *)&FirePositionMtx.m[3] = *(VuVec *)&FirePosNormal;
        MtxMul(&FirePositionMtx, &FirePositionMtx, &DAT_00652cbc->PreZoomCameraMtx);
    } else if (TheDownloadManager != NULL) {
        MtxMul(&FirePositionMtx, &TheDownloadManager->Toy.FirePositionMtx[Slot], &TheDownloadManager->Toy.DrawMtx);
        ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)((VuVec *)&FirePositionMtx, 0.3f, 0xff0000, 0, 2, 2500.0f);
    }
    if (MuzzlePOI >= 0 && MuzzlePOI < 8) {
        NuMtxCopy((NUMTX *)&poiMtx[MuzzlePOI], (NUMTX *)&FirePositionMtx);
    }
    CharInst = NULL;
    if (Game.GenFlags[0x29] == 0 && TheDownloadManager != NULL && (TempCharInst = TheDownloadManager->Toy.BodyCharInst[TheDownloadManager->Toy.GetCurrentBody()]) != NULL) {
        Animate();
        if (poiElbowLeft == -2) {
            // STRING: BIONICLE 0x5cdc74
            poiElbowLeft = charbaseFindJoint(TempCharInst, "ELBOWLEFT");
        }
        if (poiElbowRight == -2) {
            // STRING: BIONICLE 0x5cdc68
            poiElbowRight = charbaseFindJoint(TempCharInst, "ELBOWRIGHT");
        }
        if (poiSpinner == -2) {
            // STRING: BIONICLE 0x5cdc60
            poiSpinner = charbaseFindJoint(TempCharInst, "SPIN");
        }
    } else {
        poiElbowLeft = -2;
        poiElbowRight = -2;
        poiSpinner = -2;
    }
    if (Selected != 0 && poiSpinner >= 0) {
        DAT_0060169c += DAT_0064ecb8;
        if (DAT_0060169c > 0x1555) {
            DAT_0060169c = 0x1555;
        } else if (DAT_0060169c < 0x38e) {
            DAT_0060169c = 0x38e;
        }
        DAT_0064ecb4 += (int)((float)DAT_0060169c * FRAMETIME * -30.0f);
    }
    if (FireState == 1) {
        CHARINST *Inst = CharInst;
        int FireAnim = WeapAttrib->Anim[1];
        if (Inst == NULL || FireAnim == -1 || (Inst->cur_state.state != FireAnim && Inst->next_state.state != FireAnim)) {
            FireState = 0;
        }
    }
    ProcessFire();
    if (DAT_006517c0 != NULL) {
        rtlApplySetScale(DAT_006517c0->rtl, &RtlLights, (NUVEC *)&DAT_00652cbc->GetPos(), NULL, -1, 1.0f);
    }
}
