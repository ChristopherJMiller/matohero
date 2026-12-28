#include "levelmgr.h"
#include "lev.h"
#include "gamesys.h"

extern "C" {
#include <stdio.h>
#include "nurand.h"
#include "nuqfnt.h"
#include "gamelib/audio.h"
}
#include "support.h"
#include "folded.h"
#include "player.h"

/* game/AmbSounds.cpp (PC 0x401000-0x401f20; PS2: Bionicle.ps2/AmbSounds.cpp). */

extern char *DAT_006509e8;
extern FPSPlayer *DAT_00652cbc;
extern int DAT_005f90d0;
extern float FRAMETIME;
#define LEV ((leveldata_s *)DAT_006509e8)
#define GF(off) (Game.GenFlags[off])

// FUNCTION: BIONICLE 0x4010c0
void AmbSfxMgr::Display() {
    char Text[64];

    /* The PS2's scopes: each loop has its own i (and j), and each print inside a loop its own Text. */
    if (GF(0x56) != 0) {
        // STRING: BIONICLE 0x5c7310
        sprintf(Text, "Active Areas: ");
        NuQFntPushPrintMode(2);
        NuQFntPushCoordinateSystem((NUQFNT_CSMODE)3);
        NuQFntSet(NULL);
        NuQFntSetScale(NULL, 1.0f, 1.0f);
        NuQFntSetColour(NULL, 0x80008000);
        NuQFntMove(NULL, -0.8f, 0.85f, 0.0f);
        NuQFntPrintU(NULL, Text);
        NuQFntPopCoordinateSystem();
        NuQFntPopPrintMode();
        for (int i = 0; i < 7; i++) {
            if (LEV->AmbArea[i].Active) {
                char Text[64];
                // STRING: BIONICLE 0x5c7300
                sprintf(Text, "Area %i:- %s", i, LEV->AmbArea[i].Name);
                NuQFntPushPrintMode(2);
                NuQFntPushCoordinateSystem((NUQFNT_CSMODE)3);
                NuQFntSet(NULL);
                NuQFntSetScale(NULL, 1.0f, 1.0f);
                NuQFntSetColour(NULL, 0x80808080);
                NuQFntMove(NULL, -0.8f, 0.8f - (float)i * 0.08f, 0.0f);
                NuQFntPrintU(NULL, Text);
                NuQFntPopCoordinateSystem();
                NuQFntPopPrintMode();
            }
        }
        // STRING: BIONICLE 0x5c72e8
        sprintf(Text, "Now Playing: ");
        NuQFntPushPrintMode(2);
        NuQFntPushCoordinateSystem((NUQFNT_CSMODE)3);
        NuQFntSet(NULL);
        NuQFntSetScale(NULL, 1.0f, 1.0f);
        NuQFntSetColour(NULL, 0x80000080);
        NuQFntMove(NULL, -0.3f, 0.85f, 0.0f);
        NuQFntPrintU(NULL, Text);
        NuQFntPopCoordinateSystem();
        NuQFntPopPrintMode();
        for (int i = 0; i < 7; i++) {
            if (LEV->AmbArea[i].Active) {
                for (int j = 0; j < 4; j++) {
                    if (LEV->AmbArea[i].Sfx[j] != NULL && LEV->AmbArea[i].Sfx[j]->Playing != -1.0f) {
                        char Text[64];
                        sprintf(Text, "%s", LEV->AmbArea[i].Sfx[j]->Name);
                        NuQFntPushPrintMode(2);
                        NuQFntPushCoordinateSystem((NUQFNT_CSMODE)3);
                        NuQFntSet(NULL);
                        NuQFntSetScale(NULL, 1.0f, 1.0f);
                        NuQFntSetColour(NULL, 0x80808080);
                        NuQFntMove(NULL, (float)j * 0.25f - 0.3f, 0.8f - (float)i * 0.08f, 0.0f);
                        NuQFntPrintU(NULL, Text);
                        NuQFntPopCoordinateSystem();
                        NuQFntPopPrintMode();
                    }
                }
            }
        }
    }
}

/* The debug sphere (the empty function folded into 0x5af030) and VuVec::operator- inlined. */
#define DrawDebugSphere ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
static __forceinline VuVec VecSub(VuVec &a, VuVec &b) {
    VuVec r;

    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x4013a0
void AmbSfxMgr::FindSplines(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    int i;
    char name[32];
    char *dead;

    for (i = 1; i < 7; i++) {
        if (LEV->AmbArea[i].Name != NULL) {
            /* Never read: it stands in for a dead use of the pointer in the original's source (round 64). The
             * store leaves no code, but it gives the pointer's common subexpression a third use before the
             * next call, so MSVC loads it into ecx and copies it to eax (mov eax,ecx at 0x4013c5), as the original
             * does. The PS2 lists no such local. */
            dead = LEV->AmbArea[i].Name;
            // STRING: BIONICLE 0x5c732c
            sprintf(name, "AMB_%s_IN", LEV->AmbArea[i].Name);
            if (GenSplineFind(LEV->Scene, name, &Spline) != 0) {
                LEV->AmbArea[i].InSpline = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
            }
            // STRING: BIONICLE 0x5c7320
            sprintf(name, "AMB_%s_OUT", LEV->AmbArea[i].Name);
            if (GenSplineFind(LEV->Scene, name, &Spline) != 0) {
                LEV->AmbArea[i].OutSpline = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
            }
        }
    }
}

/* VuVec::Magnitude expanded in place (the SSE code with a pointer local). */
#ifdef __clang__
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); } /* the asm below in C (VuVec.h) */
#else
#define VU_MAGNITUDE(vec, result) \
    { \
        VuVec *vp_ = &(vec); \
        __asm mov eax, vp_ \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#endif

// FUNCTION: BIONICLE 0x4014a0
void AmbSfxMgr::CheckSplines() {
    VuVec DistApart;
    int insideNumOutSplines;
    VuVec Vec;
    VuVec DistFromInPoint;
    float KOut;
    float KIn;
    float fMag;
    float MagApart;
    float MagFromIn;

    VuVec InSplinePos;
    int i;
    if (DAT_00652cbc == NULL) {
        return;
    }
    insideNumOutSplines = 0;
    if (NULL != LEV->AmbArea[0].Name) {
        LEV->AmbArea[0].Active = 1;
        LEV->AmbArea[0].Transition = 1.0f;
    }
    LEV->AmbArea[1].Transition = 0.0f;
    LEV->AmbArea[2].Transition = 0.0f;
    LEV->AmbArea[3].Transition = 0.0f;
    LEV->AmbArea[4].Transition = 0.0f;
    LEV->AmbArea[5].Transition = 0.0f;
    LEV->AmbArea[6].Transition = 0.0f;
    i = 1;
    VuVec OutSplinePos;
    if (i < 7) {
        do {
            Vec = VuVec(DAT_00652cbc->GetPos().x, DAT_00652cbc->GetPos().y, DAT_00652cbc->GetPos().z, DAT_00652cbc->GetPos().w);
            Vec.y = 0.0f;
            if (LEV->AmbArea[i].InSpline != NULL && NULL != LEV->AmbArea[i].OutSpline) {
                if (InsideSpline(LEV->AmbArea[i].InSpline, &Vec) != 0) {
                    LEV->AmbArea[i].Active = 1;
                    if (LEV->AmbArea[i].Type == 0) {
                        LEV->AmbArea[0].Active = 0;
                        LEV->AmbArea[0].Transition = 0.0f;
                    } else {
                        LEV->AmbArea[0].Active = 1;
                    }
                    LEV->AmbArea[i].Transition = 1.0f;
                } else {
                    if (InsideSpline(LEV->AmbArea[i].OutSpline, &Vec) != 0) {
                        insideNumOutSplines++;
                        KOut = FindBestSplineKVal(LEV->AmbArea[i].OutSpline, &Vec, 1);
                        KIn = FindBestSplineKVal(LEV->AmbArea[i].InSpline, &Vec, 1);
                        FindBestSplinePoint(LEV->AmbArea[i].OutSpline, KOut, &OutSplinePos, 1);
                        FindBestSplinePoint(LEV->AmbArea[i].InSpline, KIn, &InSplinePos, 1);
                        if (GF(0x56) != 0) {
                            DrawDebugSphere(&OutSplinePos, 0.1f, 0xff0000ff, 1, 3, 2500.0f);
                            DrawDebugSphere(&Vec, 0.1f, 0xff00ff00, 1, 3, 2500.0f);
                            DrawDebugSphere(&InSplinePos, 0.1f, 0xff00ff00, 1, 3, 2500.0f);
                            DrawSpline(LEV->AmbArea[i].InSpline, 0.2f, 0xff8080, 0xff8080, 1, 2, 2500.0f);
                            DrawSpline(LEV->AmbArea[i].OutSpline, 0.2f, 0xff8080, 0xff8080, 1, 2, 2500.0f);
                        }
                        OutSplinePos.y = 0.0f;
                        InSplinePos.y = 0.0f;
                        DistApart = VecSub(InSplinePos, OutSplinePos);
                        DistFromInPoint = VecSub(Vec, InSplinePos);
                        LEV->AmbArea[i].Active = 1;
                        VU_MAGNITUDE(DistApart, MagApart)
                        VU_MAGNITUDE(DistFromInPoint, MagFromIn)
                        fMag = MagFromIn != 0.0f && MagApart != 0.0f ? MagFromIn / MagApart : 0.0f;
                        LEV->AmbArea[i].Transition = 1.0f - fMag;
                        if (LEV->AmbArea[i].Transition > 1.0f) {
                            LEV->AmbArea[i].Transition = 1.0f;
                        }
                        if (LEV->AmbArea[i].Transition < 0.0f) {
                            LEV->AmbArea[i].Transition = 0.0f;
                        }
                        LEV->AmbArea[0].Transition = 1.0f - LEV->AmbArea[i].Transition;
                    } else {
                        LEV->AmbArea[i].Active = 0;
                    }
                }
                if (insideNumOutSplines >= 2) {
                    LEV->AmbArea[0].Active = 0;
                }
            }
            i++;
        } while (i < 7);
    }
}

// FUNCTION: BIONICLE 0x4019f0
void AmbSfxMgr::DetachSound(int soundId) {
    int i;

    for (i = 0; i < 10; i++) {
        if (m_iSounds[i] == soundId) {
            m_iSounds[i] = -1;
            m_NumSoundsUsed--;
        }
    }
}

// FUNCTION: BIONICLE 0x401a70
void AmbSfxMgr::Init(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int j;
    float min;
    float difference;
    float result;

    FindSplines(Buffer, BufferEnd);
    Disable = 0;
    LEV->AmbArea[0].Transition = 0.0f;
    LEV->AmbArea[1].Transition = 0.0f;
    LEV->AmbArea[2].Transition = 0.0f;
    LEV->AmbArea[3].Transition = 0.0f;
    LEV->AmbArea[4].Transition = 0.0f;
    LEV->AmbArea[5].Transition = 0.0f;
    LEV->AmbArea[6].Transition = 0.0f;
    for (j = 0; j < 10; j++) {
        /* PS2: AmbSfxMgr::NewTime, inlined. */
        min = (float)LEV->AmbSfx[j].MinTime;
        difference = (float)LEV->AmbSfx[j].MaxTime - min;
        result = NuRandFloat() * difference + min;
        LEV->AmbSfx[j].Timer = NuRandFloat() * result;
        LEV->AmbSfx[j].Playing = -1.0f;
        LEV->AmbSfx[j].id = GetSfxId(LEV->AmbSfx[j].Sample);
        if (LEV->AmbSfx[j].id == -1) {
            Disable = 1;
            return;
        }
    }
    m_NumSoundsUsed = 0;
}

// FUNCTION: BIONICLE 0x401b90
void AmbSfxMgr::ProcessEvenWhenPaused() {
    int i;
    int j;
    int k;

    if (Disable == 0) {
        CheckSplines();
        for (i = 0; i < 7; i++) {
            if (!LEV->AmbArea[i].Active) {
                for (j = 0; j < 4; j++) {
                    if (LEV->AmbArea[i].Sfx[j] == NULL) {
                        break;
                    }
                    DetachSound(LEV->AmbArea[i].Sfx[j]->id);
                }
            }
        }
        for (i = 0; i < 7; i++) {
            if (LEV->AmbArea[i].Active) {
                for (j = 0; j < 4; j++) {
                    if (LEV->AmbArea[i].Sfx[j] == NULL) {
                        break;
                    }
                    int id = LEV->AmbArea[i].Sfx[j]->id;
                    for (k = 0; k < 10; k++) {
                        if (m_iSounds[k] == id) {
                            goto next;
                        }
                    }
                    if (m_NumSoundsUsed < 10) {
                        m_iSounds[m_NumSoundsUsed] = id;
                        m_NumSoundsUsed++;
                    }
                next:;
                }
            }
        }
        if (DAT_005f90d0 != 0) {
            for (i = 0; i < 10; i++) {
                if (m_iSounds[i] != -1) {
                    SetSoundBitsBySingleId(m_iSounds[i], SetSfxBit_On);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x401ca0
void AmbSfxMgr::Process() {
    int i;
    int j;
    float volume;
    AMB_SFX **psfx;
    VuVec pos;

    if (Disable == 0) {
        for (i = 0; i < 7; i++) {
            for (j = 0; j < 4; j++) {
                if (LEV->AmbArea[i].Sfx[j] != NULL) {
                    if (LEV->AmbArea[i].positioned != 0) {
                        pos.Set(DAT_00652cbc->GetPos().x, DAT_00652cbc->GetPos().y, DAT_00652cbc->GetPos().z);
                        pos.x += NuRandFloat() * LEV->AmbArea[i].radius * 2 - LEV->AmbArea[i].radius;
                        pos.z += NuRandFloat() * LEV->AmbArea[i].radius * 2 - LEV->AmbArea[i].radius;
                    } else {
                        pos.Set(DAT_00652cbc->GetPos().x, DAT_00652cbc->GetPos().y, DAT_00652cbc->GetPos().z);
                        pos.x += NuRandFloat() * 200.0f - 100.0f;
                        pos.z += NuRandFloat() * 200.0f - 100.0f;
                    }
                    psfx = &LEV->AmbArea[i].Sfx[j];
                    AMB_SFX *sfx = *psfx;
                    volume = GetSoundVolume() * LEV->AmbArea[i].Vol * LEV->AmbArea[i].Transition * sfx->Vol;
                    if (sfx->Looping) {
                        if (LEV->AmbArea[i].Active) {
                            sfx->Playing = 1.0f;
                            PlaySfxByIdAndSetVolume(LEV->AmbArea[i].Sfx[j]->id, NULL, volume);
                        } else {
                            sfx->Playing = -1.0f;
                        }
                    } else if (sfx->Playing != -1.0f) {
                        if (sfx->Playing > 0.0f) {
                            (*psfx)->Playing -= FRAMETIME;
                        } else {
                            sfx->Playing = -1.0f;
                            float mn = (float)LEV->AmbArea[i].Sfx[j]->MinTime;
                            float range = (float)LEV->AmbArea[i].Sfx[j]->MaxTime - mn;
                            LEV->AmbArea[i].Sfx[j]->Timer = NuRandFloat() * range + mn;
                        }
                    } else if (ProcessTimer(sfx->Timer) && LEV->AmbArea[i].Active) {
                        LEV->AmbArea[i].Sfx[j]->Playing = 1.0f;
                        PlaySfxByIdAndSetVolume(LEV->AmbArea[i].Sfx[j]->id, (NUVEC *)&pos, volume);
                    }
                }
            }
        }
        Display();
    }
}
