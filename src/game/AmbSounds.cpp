#include "levelmgr.h"
#include "lev.h"
#include "gamesys.h"

extern "C" {
#include "nurand.h"
#include "gamelib/audio.h"
}
#include "support.h"

/* game/AmbSounds.cpp (PC 0x401000-0x401f20; PS2: Bionicle.ps2/AmbSounds.cpp). */

extern char *DAT_006509e8;
extern FPSPlayer *DAT_00652cbc;
extern int DAT_005f90d0;
extern float FRAMETIME;
#define LEV ((leveldata_s *)DAT_006509e8)
#define PL_F(off) (*(float *)((char *)DAT_00652cbc + (off)))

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
                        pos.Set(PL_F(0x6e0), PL_F(0x6e4), PL_F(0x6e8));
                        pos.x += NuRandFloat() * LEV->AmbArea[i].radius * 2 - LEV->AmbArea[i].radius;
                        pos.z += NuRandFloat() * LEV->AmbArea[i].radius * 2 - LEV->AmbArea[i].radius;
                    } else {
                        pos.Set(PL_F(0x6e0), PL_F(0x6e4), PL_F(0x6e8));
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
