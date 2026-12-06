/* game/creature_roodaka.cpp (PC 0x414200; PS2: Bionicle.ps2/creature_roodaka.cpp): Roodaka's move
 * function, a spline-following jump around the arena's centre spline. (with RoodakaMoveAnim, 0x4141a0.) */

#include "creatureboss.h"
#include "gameai.h"
#include "target.h"
#include "Entities/RigidBody.h"
#include "Engine/RigidMass.h"

extern float FRAMETIME;

/* PS2: statics of RoodakaMove. */
// GLOBAL: BIONICLE 0x6488c0
static float fJumpTime;
// GLOBAL: BIONICLE 0x6488c4
static float fJumpStart;
// GLOBAL: BIONICLE 0x6488c8
static float fJumpEnd;

// FUNCTION: BIONICLE 0x4141a0
int Creature::RoodakaMoveAnim() {
    VuVec vDir;
    VuMtx &m = *(VuMtx *)&TERRCHAR(this).Mtx;

    if (CPad.strafe != 0) {
        float fx = CPad.movedir.x;
        float fz = CPad.movedir.z;
        vDir.x = fx;
        vDir.y = 0.0f;
        vDir.z = fz;
        float fDot = m.m[0][0] * vDir.x + m.m[0][1] * vDir.y + m.m[0][2] * vDir.z;
        if (fDot > 0.0f) {
            return 6;
        }
        return 7;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x414200
void Creature::RoodakaMove() {
    VuMtx NewMtx;
    VuVec vSplinePos;
    VuVec vSource;

    DropLegoOnDamage = Invulnerable == 0;
    ((TargetInfo *)Target)->ForceWeaponReflect = Invulnerable;
    if (TERRCHAR(this).CanWalkOnWalls != 0) {
        if (*(float *)((char *)this + 0x120) != 0.0f) {
            fJumpStart = *(float *)((char *)this + 0x120);
        }
        if (*(float *)((char *)this + 0x128) != 0.0f) {
            fJumpEnd = *(float *)((char *)this + 0x128);
        }
        float fStart = fJumpStart;
        float fJumpDelay = *(float *)((char *)this + 0x124);
        float fEnd = fJumpEnd;
        AimUp.x = 0.0f;
        AimUp.y = 1.0f;
        AimUp.z = 0.0f;
        AimUp.w = 1.0f;
        vSource = GetFootPos();
        if (fJumpDelay > 0.0f) {
            *(VuVec *)&NewMtx.m[3][0] = TERRCHAR(this).OldPos;
            fJumpTime = 0.0f;
        } else if (fEnd - fStart <= fJumpTime) {
            AIGravityAccel = -19.6f;
            *(VuVec *)&NewMtx.m[3][0] = TERRCHAR(this).OldPos;
            TERRCHAR(this).Velocity.x = 0.0f;
            TERRCHAR(this).Velocity.y = 0.0f;
            TERRCHAR(this).Velocity.z = 0.0f;
            TERRCHAR(this).Velocity.w = 1.0f;
        } else {
            fJumpTime = fJumpTime + FRAMETIME;
            TERRCHAR(this).Velocity += ((*(VuVec *)&v010) * AIGravityAccel) * FRAMETIME;
            *(VuVec *)&NewMtx.m[3][0] = TERRCHAR(this).OldPos + TERRCHAR(this).Velocity * FRAMETIME;
        }
        BIOSPLINE *pCentre;
        pCentre = NULL;
        // STRING: BIONICLE 0x5c8958
        ((GameAI *)DAT_0064dc80)->GetAllSplinePaths("spathRoodakaCentre", &pCentre, 1);
        if (pCentre != NULL) {
            float fKVal;
            fKVal = FindBestSplineKVal3d(pCentre, &vSource);
            FindBestSplinePoint(pCentre, fKVal, &vSplinePos, 0);
            *(VuVec *)&NewMtx.m[2][0] = vSource - vSplinePos;
            NuVecNorm((NUVEC *)&NewMtx.m[2][0], (NUVEC *)&NewMtx.m[2][0]);
        } else {
            NewMtx.m[2][0] = 1.0f;
            NewMtx.m[2][1] = 0.0f;
            NewMtx.m[2][2] = 0.0f;
        }
        NewMtx.m[2][3] = 1.0f;
        NewMtx.m[1][0] = 0.0f;
        NewMtx.m[1][1] = 1.0f;
        NewMtx.m[1][2] = 0.0f;
        NewMtx.m[1][3] = 1.0f;
        NuVecCross((NUVEC *)&NewMtx.m[0][0], (NUVEC *)&NewMtx.m[1][0], (NUVEC *)&NewMtx.m[2][0]);
        NuVecNorm((NUVEC *)&NewMtx.m[0][0], (NUVEC *)&NewMtx.m[0][0]);
        NewMtx.m[0][3] = 1.0f;
        NuVecCross((NUVEC *)&NewMtx.m[2][0], (NUVEC *)&NewMtx.m[0][0], (NUVEC *)&NewMtx.m[1][0]);
        TERRCHAR(this).SetMtx(NewMtx, 1);
        TERRCHAR(this).OldPos = *(VuVec *)&NewMtx.m[3][0];
        if (TERRCHAR(this).Body != NULL) {
            NuMtxCopy((NUMTX *)&TERRCHAR(this).Body->GetTransform(), (NUMTX *)&TERRCHAR(this).Mtx);
            TERRCHAR(this).InputVelocity = TERRCHAR(this).Body->MyRigidMass->GetLinearVelocity();
        }
    } else {
        NewDefaultMove();
    }
}
