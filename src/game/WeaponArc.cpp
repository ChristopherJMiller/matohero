#include "WeaponArc.h"
#include "WeaponManager.h"
#include "gamesys.h"
#include "scenemgr.h"
#include "support.h"
#include "target.h"

extern "C" {
#include "numemblk.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nupad.h"
#include "nurndr.h"
#include "debris.h"
#include "gamelib/audio.h"
}

/* game/WeaponArc.cpp (PC 0x4ad8e0-0x4afea5; PS2: Bionicle.ps2/WeaponArc.cpp). WeaponManager.o
 * starts at 0x4afeb0 with its RotateYStatic and RotateZStatic. */

/* Other files' globals (placeholders in src/stubs/ under their addresses). */
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern TargetManager *TheTargetManager;
extern NUPAD *jpad[2];
extern float CALCPOW_0_01f;
extern float CALCPOW_0_02f;
extern float CALCPOW_0_03f;
extern float CALCPOW_0_04f;
extern float CALCPOW_0_05f;
void NuEmptyFolded();
extern VuVecData v010;
#define V010 (*(VuVec *)&v010)
/* The debug draw calls (empty on PC, folded into 0x5af030). */
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#define DrawDebugSphere ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)

/* VuVec::Magnitude, inlined (SSE inline assembly on PC; support.cpp has the same). */
__inline float VuVecLength(VuVec *v) {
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

/* The arc targets' block allocator (created in the constructor), and the arcs' debug mode. */
// GLOBAL: BIONICLE 0x69b2d8
NUMEMBLK *ArcTarget::memblk;

// GLOBAL: BIONICLE 0x69b2dc
int WaterArcDebug;

// FUNCTION: BIONICLE 0x4ae0d0
void ArcTargetList::FreeAll() {
    ArcTarget *link;
    ArcTarget *prev;

    link = head;
    while (link != NULL) {
        prev = link;
        link = link->next;
        NuMemBlkFree(ArcTarget::memblk, prev);
    }
    m_count = 0;
    head = NULL;
    tail = NULL;
}

// FUNCTION: BIONICLE 0x4ad8e0
inline int WaterArc::SetArcPos(VuVec &src, VuVec &trg) {
    m_Source = src;
    m_Target = trg;
    m_Timeout = 1.0f;
    m_PointSpacing = m_Bullet->Range * 0.04f;
    m_Speed = m_Bullet->BeamSpeed;
    m_Spacing = m_Bullet->BeamSpacing;
    return 1;
}

// FUNCTION: BIONICLE 0x4adfd0
int WaterArc::RemoveDependancies(int DepType, bh_intptr_t Id) {
    int i;
    int j;

    if (DepType == 1 && Id != 0) {
        for (i = m_TargetCount - 1; i >= 0; i--) {
            if ((bh_intptr_t)m_TargetArray[i] == Id) {
                m_TargetArray[i] = NULL;
                for (j = i; j < m_TargetCount - 1; j++) {
                    m_TargetArray[j] = m_TargetArray[j + 1];
                }
                m_TargetCount--;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4ae040
void WaterWeaponArc::Render() {
    int i;

    for (i = 0; i < 8; i++) {
        if (m_Arc[i].m_Timeout > 0.0f) {
            m_Arc[i].Render();
        }
    }
}

// FUNCTION: BIONICLE 0x4ae080
int WaterWeaponArc::RemoveDependancies(int DepType, bh_intptr_t Id) {
    int i;

    if (DepType == 1 && Id != 0) {
        for (i = 0; i < 8; i++) {
            m_Arc[i].RemoveDependancies(DepType, Id);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4ae110
void WaterArc::Init(VuVec &src, VuVec &trg) {
    float dist_covered;
    float fMag;

    m_BackEdge = 0.0f;
    m_FrontEdge = 0.0f;
    m_PointSpacing = m_Bullet->Range * 0.04f;
    m_Speed = m_Bullet->BeamSpeed;
    m_Spacing = m_Bullet->BeamSpacing;
    m_Locked = 0;
    VuVec ray = trg - src;
    fMag = VuVecLength(&ray);
    if (fMag > 0.0f) {
        float f = 1.0f / fMag;
        m_VisibleCount = 0;
        ray *= f;
        dist_covered = 0.0f;
        do {
            m_VisiblePoints[m_VisibleCount++] = src + ray * dist_covered;
            dist_covered += m_PointSpacing;
            if (dist_covered > fMag) {
                dist_covered = fMag;
            }
        } while (m_VisibleCount < 25);
    }
    SetArcPos(src, trg);
}

// FUNCTION: BIONICLE 0x4ad960
void WaterArc::Render() {
    int i;
    VuMtx mtx;
    float traverse_beam;
    int segment;
    int seg_changed;
    VuVec seg;
    VuVec pos;
    float seg_length;
    float offset;
    float f;
    // GLOBAL: BIONICLE 0x607880
    static int particle_density = 3;
    int particle_step;

    seg_changed = 1;
    if (WaterArcDebug == 1) {
        for (i = 0; i < m_ReferenceCount - 1; i++) {
            DrawDebugLine(&m_ReferencePoints[i], &m_ReferencePoints[i + 1], 0xffff0000, 1, 2, 2500.0f);
            DrawDebugSphere(&m_ReferencePoints[i + 1], 0.5f, 0xff0000ff, 1, 2, 2500.0f);
        }
        DrawDebugSphere(&m_Source, 1.0f, 0xff00ff00, 1, 2, 2500.0f);
        return;
    }
    if (WaterArcDebug == 2) {
        for (i = 0; i < m_VisibleCount - 1; i++) {
            if ((float)i * m_PointSpacing >= m_BackEdge && (float)(i + 1) * m_PointSpacing <= m_FrontEdge) {
                DrawDebugLine(&m_VisiblePoints[i], &m_VisiblePoints[i + 1], 0xffff0000, 1, 2, 2500.0f);
                DrawDebugSphere(&m_VisiblePoints[i + 1], 0.5f, 0xffffff00, 1, 2, 2500.0f);
            }
        }
        return;
    }
    mtx.m[3][0] = m_VisiblePoints[0].x;
    mtx.m[3][1] = m_VisiblePoints[0].y;
    mtx.m[3][2] = m_VisiblePoints[0].z;
    mtx.m[0][0] = 1.0f;
    mtx.m[0][1] = 0.0f;
    mtx.m[0][2] = 0.0f;
    mtx.m[0][3] = 0.0f;
    mtx.m[1][0] = 0.0f;
    mtx.m[1][1] = 1.0f;
    mtx.m[1][2] = 0.0f;
    mtx.m[1][3] = 0.0f;
    mtx.m[2][0] = 0.0f;
    mtx.m[2][1] = 0.0f;
    mtx.m[2][2] = 1.0f;
    mtx.m[2][3] = 0.0f;
    mtx.m[3][3] = 1.0f;
    VuVec look = m_VisiblePoints[m_VisibleCount - 1] - m_VisiblePoints[0];
    NuVecNorm((NUVEC *)&look, (NUVEC *)&look);
    look.w = 1.0f;
    *(V128 *)&mtx.m[2][0] = *(V128 *)&look;
    *(VuVec *)&mtx.m[1][0] = V010;
    NuVecCross((NUVEC *)&mtx.m[0][0], (NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[2][0]);
    NuVecNorm((NUVEC *)&mtx.m[0][0], (NUVEC *)&mtx.m[0][0]);
    mtx.m[0][3] = 1.0f;
    NuVecCross((NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[2][0], (NUVEC *)&mtx.m[0][0]);
    NuVecNorm((NUVEC *)&mtx.m[1][0], (NUVEC *)&mtx.m[1][0]);
    mtx.m[0][3] = 0.0f;
    mtx.m[1][3] = 0.0f;
    mtx.m[2][3] = 0.0f;
    mtx.m[3][3] = 1.0f;
    if (m_Timeout > 1.0f) {
        m_Timeout = 1.0f;
    }
    traverse_beam = m_BackEdge;
    offset = 0.0f;
    seg_length = 0.0f;
    particle_step = 0;
    if (0.0f < m_FrontEdge) {
        segment = 1;
        do {
            if (seg_changed) {
                if (segment >= m_VisibleCount) {
                    return;
                }
                seg = m_VisiblePoints[segment] - m_VisiblePoints[segment - 1];
                seg_length = VuVecLength(&seg);
                if (seg_length == 0.0f) {
                    seg_length = 0.01f;
                }
                seg_changed = 0;
                f = 1.0f / seg_length;
                seg *= f;
            }
            pos = m_VisiblePoints[segment - 1] + seg * traverse_beam;
            /* All four words of pos as ints (pos.w too, 0x4adee7), then w = 1 (0x4adeff). */
            *(V128 *)&mtx.m[3][0] = *(V128 *)&pos;
            mtx.m[3][3] = 1.0f;
            NuSpecialDrawAtAlpha(&m_Bullet->Object, (NUMTX *)&mtx, m_Timeout);
            if (Game.Field3c0 == 0 && particle_step == 0) {
                AddVariableShotDebrisEffectTimed1(m_Bullet->TrailParticle[0], (NUVEC *)&pos, 30, FRAMETIME, 0, 0, NULL);
            }
            particle_step++;
            if (particle_step > particle_density) {
                particle_step = 0;
            }
            offset += m_Spacing;
            traverse_beam += m_Spacing;
            if (traverse_beam > seg_length) {
                traverse_beam -= seg_length;
                segment++;
                seg_changed = 1;
            }
        } while (offset < m_FrontEdge);
    }
}

// FUNCTION: BIONICLE 0x4aeab0
int WaterArc::Process() {
    int i;
    int j;
    int active;
    // GLOBAL: BIONICLE 0x607888
    static float water_damage_min = 8.0f;
    // GLOBAL: BIONICLE 0x60788c
    static int water_fix = 1;
    // GLOBAL: BIONICLE 0x607890
    static int water_arc_insert = 1;
    VuVec tempvec[25];
    VuVec sideways;
    float ray_length;

    if (m_Timeout == 1.0f) {
        active = 1;
    } else {
        active = 0;
        m_Decaying = 1;
    }
    FindTargets();
    m_Timeout = m_Timeout - FRAMETIME * 0.5f;
    if (m_Timeout <= 0.0f) {
        m_Timeout = 0.0f;
        m_Locked = 0;
        m_Decaying = 0;
        m_Owner = NULL;
        m_DamageTime = 0.0f;
        m_TargetList.FreeAll();
    }
    if (m_Timein < 1.0f) {
        m_Timein = FRAMETIME + m_Timein;
    }
    m_DamageTime = FRAMETIME + m_DamageTime;
    if (m_FrontEdge < m_Bullet->Range) {
        m_FrontEdge = FRAMETIME * m_Speed + m_FrontEdge;
    }
    if (m_BackEdge < m_Bullet->Range) {
        m_BackEdge = FRAMETIME * m_Speed + m_BackEdge;
    }
    if (active) {
        while (m_BackEdge > m_Spacing) {
            m_BackEdge -= m_Spacing;
        }
    }
    if (water_arc_insert) {
        short tempcount;
        float length;
        short to_insert;
        short n;
        short max_insert;

        tempcount = 0;
        max_insert = 25 - m_ReferenceCount;
        for (i = 0; i < m_ReferenceCount - 1; i++) {
            VuVec ray;

            tempvec[tempcount++] = m_ReferencePoints[i];
            ray = m_ReferencePoints[i + 1] - m_ReferencePoints[i];
            length = VuVecLength(&ray);
            if (length == 0.0f) {
                length = 0.01f;
            }
            ray *= 1.0f / length;
            to_insert = (short)(length / m_PointSpacing);
            if (tempcount + to_insert > max_insert) {
                to_insert = max_insert - tempcount;
            }
            for (n = 0; n < to_insert; n++) {
                tempvec[tempcount++] = m_ReferencePoints[i] + ray * ((float)(n + 1) * length / (float)(to_insert + 1));
            }
        }
        if (tempcount < 2) {
            tempvec[tempcount++] = m_ReferencePoints[i];
        }
        VuVec ray = tempvec[tempcount - 1] - tempvec[0];
        for (i = 0; i < tempcount; i++) {
            m_ReferencePoints[i] = tempvec[i];
        }
        for (i = tempcount; i < 25; i++) {
            m_ReferencePoints[i] = tempvec[tempcount - 1] + ray * ((float)(i - tempcount + 1) * m_PointSpacing);
        }
        m_ReferenceCount = (char)tempcount;
    }
    m_VisiblePoints[0] = m_ReferencePoints[0];
    m_VisibleCount = m_ReferenceCount;
    VuVec look = m_VisiblePoints[m_VisibleCount - 1] - m_VisiblePoints[0];
    ray_length = VuVecLength(&look);
    if (ray_length == 0.0f) {
        ray_length = 0.01f;
    }
    look *= 1.0f / ray_length;
    NuVecCross((NUVEC *)&sideways, (NUVEC *)&V010, (NUVEC *)&look);
    NuVecNorm((NUVEC *)&sideways, (NUVEC *)&sideways);
    sideways.w = 1.0f;
    for (i = 1; i < 25; i++) {
        NewSeekHalfLife(&m_VisiblePoints[i], &m_ReferencePoints[i], m_Parent->m_JointMoveSpeed[i]);
        if (active) {
            m_VisiblePoints[i].y = m_Parent->m_SineWobble[i & 7] * m_Bullet->BeamAmp + m_VisiblePoints[i].y;
            m_VisiblePoints[i] += sideways * m_Parent->m_SineWobble[(i + 3) % 8] * m_Bullet->BeamAmp;
        }
    }
    if (!water_fix || m_DamageTime > 0.15f) {
        VuVec ray;
        VuVec pos;
        VuVec rel;
        float fMagSqr;
        float fMin;
        float fDist;

        m_DamageTime = 0.0f;
        for (i = 0; i < m_TargetCount; i++) {
            pos = *(VuVec *)m_TargetArray[i]->Mtx->m[3];
            ray = pos - m_ReferencePoints[0];
            fMagSqr = (ray.x * ray.x + ray.z * ray.z) + ray.y * ray.y;
            if (fMagSqr < m_FrontEdge * m_FrontEdge && fMagSqr > m_BackEdge * m_BackEdge - water_damage_min) {
                fMin = fMagSqr;
                for (j = 0; j < m_VisibleCount; j++) {
                    rel = pos - m_VisiblePoints[j];
                    fDist = (rel.x * rel.x + rel.z * rel.z) + rel.y * rel.y;
                    if (fDist < fMin) {
                        fMin = fDist;
                    }
                }
                if (fMin < fMagSqr + 4.0f) {
                    TheWeaponManager->DamageTarget(m_TargetArray[i], m_Owner, 0, 0, -1, m_Bullet, ray, pos, m_ReferencePoints[0], m_Bullet->Damage * 3.0f, m_Bullet->DamageFlags);
                    AddVariableShotDebrisEffectTimed1(m_Bullet->HitParticle, (NUVEC *)&pos, 300, FRAMETIME, 0, 0, NULL);
                }
            }
        }
        if (m_FrontEdge > ray_length && m_BackEdge < ray_length) {
            AddVariableShotDebrisEffectTimed1(m_Bullet->HitParticle, (NUVEC *)&m_VisiblePoints[m_VisibleCount - 1], 300, FRAMETIME, 0, 0, NULL);
        }
    }
    return active;
}

// FUNCTION: BIONICLE 0x4ae5a0
int WaterArc::FindTargets() {
    float Time;
    float OldTime;
    TargetInfo *Target;
    int i;
    int nMax;
    Geom *C;
    TargetInfo *Hit;
    // GLOBAL: BIONICLE 0x607884
    static float fRayCheckWidthG = 1.5f;

    VuVec RayDir = m_Target - m_Source;
    m_TargetCount = 0;
    VuVec NewStart = m_Source;
    Time = m_Bullet->Range;
    if (m_Locked) {
        VuVec (VuVec::*pSub)(const VuVec &) const = &VuVec::operator-;
        RayDir = (m_Target.*pSub)(m_Source);
        VuVecLength(&RayDir);
        NuVecNorm((NUVEC *)&RayDir, (NUVEC *)&RayDir);
        RayDir.w = 1.0f;
    }
    C = SceneMgr->RayCast(m_Source, RayDir, Time, 6, 0);
    if (Time <= 0.0f) {
        Time = 0.01f;
    }
    VuVec HitPos;
    HitPos = m_Source + RayDir * Time;
    if (m_NewArc) {
        Init(m_Source, HitPos);
        m_NewArc = 0;
    }
    Target = TheTargetManager->GetTargetFromGeom(C);
    if (Target) {
        HitPos = *(VuVec *)Target->Mtx->m[3];
    }
    i = 0;
    nMax = 3 - (0 != Target);
    for (; i < nMax; i++) {
        OldTime = Time;
        Hit = TheTargetManager->HitTargetElectric(NewStart, RayDir, Time, fRayCheckWidthG, m_Owner);
        if (Hit == NULL) {
            break;
        }
        m_TargetArray[m_TargetCount++] = Hit;
        NewStart = *(VuVec *)Hit->Mtx->m[3];
        RayDir = HitPos - NewStart;
        NuVecNorm((NUVEC *)&RayDir, (NUVEC *)&RayDir);
        RayDir.w = 1.0f;
        NewStart += RayDir * (Hit->Radius + 0.1f);
        Time = OldTime - Time - (Hit->Radius + Hit->Radius + 0.1f);
    }
    if (Target) {
        m_TargetArray[m_TargetCount++] = Target;
    }
    m_ReferencePoints[0] = m_Source;
    m_ReferenceCount = 1;
    for (i = 0; i < m_TargetCount; i++) {
        m_ReferencePoints[i + 1] = *(VuVec *)m_TargetArray[i]->Mtx->m[3];
        m_ReferenceCount++;
    }
    if (Target == NULL) {
        m_ReferencePoints[m_ReferenceCount] = HitPos;
        m_ReferenceCount++;
    }
    if (m_TargetCount) {
        m_Locked = 1;
        HitPos = *(VuVec *)m_TargetArray[m_TargetCount - 1]->Mtx->m[3];
    } else {
        m_Locked = 0;
    }
    PlaySfxById(m_Bullet->DetonateSfx, (NUVEC *)&HitPos);
    return 1;
}

// FUNCTION: BIONICLE 0x4ae310
void WaterWeaponArc::Trigger(VuVec &rSource, VuVec &rDir, bulletdef_s *bullet, TargetInfo *Owner) {
    int i;
    int iArc;
    int iOldest;
    int bFound;
    float fOldest;
    VuVec rTarget;

    iArc = -1;
    bFound = 0;
    rTarget = rDir + rSource;
    if (bullet == NULL) {
        return;
    }
    if (Owner == CREATURE_TARGET(DAT_00652cbc)) {
        ((void (*)(NUPAD *, int, int, float, int))NuEmptyFolded)(jpad[0], 0, (int)(DAT_00652cbc->RecoilScale * 96.0f), 0.05f, 0);
    }
    for (i = 0; i < 8; i++) {
        if (m_Arc[i].m_Owner == Owner && m_Arc[i].m_Decaying == 0) {
            iArc = i;
            break;
        }
    }
    if (iArc < 0) {
        iOldest = -1;
        fOldest = 99999.9f;
        for (i = 0; i < 8; i++) {
            if (m_Arc[i].m_Timeout == 0.0f) {
                iArc = i;
                bFound = 1;
                break;
            }
            if (m_Arc[i].m_Timeout < fOldest) {
                fOldest = m_Arc[i].m_Timeout;
                iOldest = i;
            }
        }
        if (iArc < 0) {
            m_Arc[iOldest].Flush();
            iArc = iOldest;
            if (iArc < 0) {
                return;
            }
        } else if (!bFound) {
            goto set;
        }
        if (Owner == CREATURE_TARGET(DAT_00652cbc)) {
            ((void (*)(NUPAD *, float, int, int, int))NuEmptyFolded)(jpad[0], 0.1f, 0, 0, 0);
        }
        m_Arc[iArc].m_NewArc = 1;
    }
set:
    m_Arc[iArc].m_Bullet = bullet;
    m_Arc[iArc].m_Owner = Owner;
    m_Arc[iArc].SetArcPos(rSource, rTarget);
}

/* The pool's element is sizeof(ArcTarget): cl's 0x10; larger where pointers are 8 bytes (docs/64bit.md step 10). */
typedef char check_ArcTarget_pool_size[BH_LAYOUT32(sizeof(ArcTarget) == 0x10) ? 1 : -1];

// FUNCTION: BIONICLE 0x4afb20
WaterWeaponArc::WaterWeaponArc(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    int size;

    m_BulletDef = NULL;
    m_SineAngle = 0;
    size = NuMemBlkSize(sizeof(ArcTarget), 0x40, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    ArcTarget::memblk = NuMemBlkCreateEx(sizeof(ArcTarget), 0x40, 0xf, Buffer->voidptr);
    Buffer->intaddr += size;
    for (i = 0; i < 8; i++) {
        m_Arc[i].m_Parent = this;
    }
    m_JointMoveSpeed[0] = CALCPOW_0_02f;
    m_JointMoveSpeed[1] = CALCPOW_0_02f;
    m_JointMoveSpeed[2] = CALCPOW_0_02f;
    m_JointMoveSpeed[3] = CALCPOW_0_01f;
    m_JointMoveSpeed[4] = CALCPOW_0_01f;
    m_JointMoveSpeed[5] = CALCPOW_0_01f;
    m_JointMoveSpeed[6] = CALCPOW_0_03f;
    m_JointMoveSpeed[7] = CALCPOW_0_03f;
    m_JointMoveSpeed[8] = CALCPOW_0_03f;
    m_JointMoveSpeed[9] = CALCPOW_0_04f;
    m_JointMoveSpeed[10] = CALCPOW_0_04f;
    m_JointMoveSpeed[11] = CALCPOW_0_04f;
    for (i = 12; i < 25; i++) {
        m_JointMoveSpeed[i] = CALCPOW_0_05f;
    }
}

// FUNCTION: BIONICLE 0x4afd20
void WaterWeaponArc::Process(gamepad_s *GamePad, NUPAD **Pad) {
    int i;

    if (Game.Field3c0 == 0) {
        m_SineAngle += (int)(FRAMETIME * -32768.0f);
        for (i = 0; i < 8; i++) {
            m_SineWobble[i] = NU_SIN_LUT(m_SineAngle + (short)(i * 0x2000)) - 0.5f;
        }
        for (i = 0; i < 8; i++) {
            if (m_Arc[i].m_Timeout > 0.0f) {
                m_Arc[i].Process();
            }
        }
    }
}
