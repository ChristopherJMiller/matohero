/* game/creature_vorahk.cpp (PC 0x4156b0-0x416540; PS2: Bionicle.ps2/Creature_Vorahk.cpp): the
 * Vorahk boss fight, run every frame by Creature::VorahkProcess. */

#include "creatureboss.h"
#include <math.h>

/* The boss statics (PS2: statics of Creature_Vorahk.cpp). */

// GLOBAL: BIONICLE 0x648920
static AISYS *AiSys;
// GLOBAL: BIONICLE 0x648924
static AIPACKET *AiPacket;
// GLOBAL: BIONICLE 0x648928
static int Phase;
// GLOBAL: BIONICLE 0x64892c
static int SubPhase;
// GLOBAL: BIONICLE 0x648930
static int InDeathThroes;
// GLOBAL: BIONICLE 0x648934
static int CutsceneHold;
// GLOBAL: BIONICLE 0x648940
static VuVec SavedPos;
// GLOBAL: BIONICLE 0x648950
static char locator_name[16];
// GLOBAL: BIONICLE 0x648960
static int GotLocator;
// GLOBAL: BIONICLE 0x648964
static int ShotCount;

// GLOBAL: BIONICLE 0x5f9cbc
static int Difficulty = -1;
// GLOBAL: BIONICLE 0x5f9cc0
static int BossWave = 1;
// GLOBAL: BIONICLE 0x5f9cc4
static int BossWaveCount = -1;
// GLOBAL: BIONICLE 0x5f9cc8
static int BossWaveOffset = -1;
// GLOBAL: BIONICLE 0x5f9ccc
static int BossFinalWave = -1;
// GLOBAL: BIONICLE 0x5f9cd0
static int ConstractionDmg = -1;
// GLOBAL: BIONICLE 0x5f9cd4
static int ShotDmg = -1;
// GLOBAL: BIONICLE 0x5f9cd8
static int ToDeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9cdc
static int DeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9ce0
static int TauntState = -1;
// GLOBAL: BIONICLE 0x5f9ce4
static int HitState = -1;
// GLOBAL: BIONICLE 0x5f9ce8
static int BossLocators = -1;
// GLOBAL: BIONICLE 0x5f9cec
static int AttackAnim = -1;
// GLOBAL: BIONICLE 0x5f9cf0
static float Timer = -1.0f;
// GLOBAL: BIONICLE 0x5f9cf4
static float LongRangeAttackDistance = 14.0f;
// GLOBAL: BIONICLE 0x5f9cf8
static float RandomLocatorDistanceForAttack = 5.0f;
// GLOBAL: BIONICLE 0x5f9cfc
static float LocatorDistanceForAttack = 5.0f;
// GLOBAL: BIONICLE 0x5f9d00
static float TauntVulnerableTime = 2.5f;

// FUNCTION: BIONICLE 0x4156b0
void Vorahk_MoveToLocator(AILOCATOR *locator, float range) {
    VuVec locator_pos;
    NUVEC &vIn = locator->pos;

    locator_pos.x = vIn.x;
    locator_pos.y = vIn.y;
    locator_pos.z = vIn.z;
    locator_pos.w = 1.0f;
    if (5.0f < fabsf(locator_pos.y - CurrentBoss->GetPos().y)) {
        CurrentBoss->GetPos().x = locator_pos.x;
        CurrentBoss->GetPos().y = locator_pos.y;
        CurrentBoss->GetPos().z = locator_pos.z;
        CurrentBoss->GetPos().w = 1.0f;
    }
    if (VuVecDistSqr(&locator_pos, &CurrentBoss->GetPos()) < range * range) {
        SubPhase++;
        return;
    }
    AIMoveInstruction(AiPacket, &vIn, 0.0f, &locator->pathinfo, 1, 0.0f);
    CurrentBoss->ai_facepos = &CurrentBoss->ai_goalp;
}

// FUNCTION: BIONICLE 0x4157a0
void Vorahk_MoveToRandomAttackLocator() {
    int current_subphase;
    float range;
    AILOCATOR *locator;
    int locator_num;

    if (GotLocator == 0) {
        locator_num = (int)(NuRandFloat() * BossLocators);
        if (locator_num == 0) {
            sprintf(locator_name, "BossAttack");
        } else {
            sprintf(locator_name, "BossAttack_%i", locator_num);
        }
        GotLocator = 1;
    }
    range = RandomLocatorDistanceForAttack;
    current_subphase = SubPhase;
    locator = AIPathFindLocator(AiSys, locator_name);
    Vorahk_MoveToLocator(locator, range);
    if (current_subphase != SubPhase) {
        GotLocator = 0;
    }
}

// FUNCTION: BIONICLE 0x415840
void Vorahk_MoveToAttackLocator(char *name) {
    float range;
    AILOCATOR *locator;

    range = LocatorDistanceForAttack;
    locator = AIPathFindLocator(AiSys, name);
    Vorahk_MoveToLocator(locator, range);
}

// FUNCTION: BIONICLE 0x415870
void Vorahk_TauntOpponent(float vulnerable_time) {
    int anim;

    if (Timer == -1.0f) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", (float)BossFinalWave, NULL);
        Timer = vulnerable_time;
        CurrentBoss->Invulnerable = 0;
        CurrentBoss->LastHitBy = NULL;
        charbaseSetAnim(CurrentBoss->CharInst, TauntState, 3);
    } else if (Timer > 0.0f && ProcessTimer(Timer) != 0) {
        CurrentBoss->Invulnerable = 1;
    }
    if (CurrentBoss->LastHitBy != NULL && CurrentBoss->Invulnerable == 0) {
        CurrentBoss->LastHitBy = NULL;
        CurrentBoss->Invulnerable = 1;
        charbaseSetAnim(CurrentBoss->CharInst, HitState, 3);
    }
    if (CurrentBoss->Invulnerable != 0) {
        anim = HitState;
    } else {
        anim = TauntState;
    }
    charbaseSetAnim(CurrentBoss->CharInst, anim, 1);
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f && (Timer == 0.0f || CurrentBoss->CharInst->cur_state.state == HitState)) {
        SubPhase++;
        Timer = -1.0f;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
        CurrentBoss->Invulnerable = 1;
    }
}

// FUNCTION: BIONICLE 0x415a20
void Vorahk_AttackOpponent(int shots_requested) {
    VuVec facing;
    VuVec to_opp;
    float fMag;
    float fDot;

    if (Timer == -1.0f) {
        Timer = 0.0f;
    }
    if (AttackAnim != -1) {
        int anim = CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Anim;
        if (CurrentBoss->CharInst->cur_state.state == anim) {
            return;
        }
        if (CurrentBoss->CharInst->next_state.state == anim) {
            return;
        }
        AttackAnim = -1;
    }
    CurrentBoss->ai_facepos = (NUVEC *)((char *)CurrentBoss->Opponent + 0x3c);
    facing = *(VuVec *)&TERRCHAR(CurrentBoss).Mtx.m[2][0];
    to_opp.x = CurrentBoss->GetPos().x - CurrentBoss->Opponent->GetPos().x;
    to_opp.y = CurrentBoss->GetPos().y - CurrentBoss->Opponent->GetPos().y;
    to_opp.z = CurrentBoss->GetPos().z - CurrentBoss->Opponent->GetPos().z;
    VU_MAGNITUDE(to_opp, fMag)
    NuVecNorm((NUVEC *)&facing, (NUVEC *)&facing);
    facing.w = 1.0f;
    NuVecNorm((NUVEC *)&to_opp, (NUVEC *)&to_opp);
    to_opp.w = 1.0f;
    if (Timer > 0.0f) {
        ProcessTimer(Timer);
    }
    fDot = facing.x * to_opp.x + facing.y * to_opp.y + facing.z * to_opp.z;
    if (!(fDot < 0.9f) && Timer == 0.0f) {
        if (fMag >= LongRangeAttackDistance) {
            if (Difficulty < 2) {
                CurrentBoss->AttackMode = 3;
                shots_requested = (int)((float)shots_requested * 1.5f);
            } else {
                CurrentBoss->AttackMode = 2;
            }
        } else if (Difficulty == 0 || Difficulty == 2) {
            CurrentBoss->AttackMode = 1;
        } else {
            CurrentBoss->AttackMode = 0;
        }
        if (ShotCount >= shots_requested) {
            CurrentBoss->AllowedToTurnWhilstAnimLocked = 0;
            ShotCount = 0;
            SubPhase++;
            Timer = -1.0f;
            return;
        }
        AttackAnim = CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Anim;
        Timer = CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Cycle;
        ShotCount++;
        CurrentBoss->AllowedToTurnWhilstAnimLocked = 1;
        *(int *)((char *)CurrentBoss + 0x5b4) = 1 << (CurrentBoss->AttackMode & 31);
    }
}

// FUNCTION: BIONICLE 0x415ce0
void Vorahk_ProcessPreConstraction() {
    char *name;
    int wave;

    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", NULL) == 0.0f) {
        wave = BossWave + BossWaveOffset;
        if (!(wave > 0 && wave < 33 && theCreatureManager->CreatureSet_NumActive(wave) >= 2)) {
            if (DAT_00652cbc->CanGoGold == 0 && DAT_00652cbc->GoldMode == 0) {
                BossWave++;
                if (BossWave > BossWaveCount) {
                    BossWave = 1;
                }
                SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", (float)BossWave, NULL);
                goto next;
            }
        }
    }
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
next:
    CurrentBoss->Invulnerable = 1;
    if (SubPhase == 0) {
        if (Phase == 0) {
            // STRING: BIONICLE 0x5c89cc
            name = "WindowLeft";
        } else if (Phase == 2) {
            // STRING: BIONICLE 0x5c89d8
            name = "WindowRight";
        } else if (Phase == 4) {
            // STRING: BIONICLE 0x5c89e4
            name = "WindowMiddle";
        } else {
            goto after;
        }
        Vorahk_MoveToAttackLocator(name);
    } else if (SubPhase == 1) {
        Vorahk_AttackOpponent(1);
    }
    if (SubPhase == 2) {
        SubPhase = 0;
    }
after:
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 1.0f) {
        Phase++;
        SubPhase = 0;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x415e80
void Vorahk_ProcessConstraction() {
    int shot_damage;
    int health;

    Vorahk_AttackOpponent(1);
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 2.0f) {
        BossDamageMessage();
        shot_damage = ShotDmg;
        Phase++;
        CurrentBoss->Health = CurrentBoss->Health - ConstractionDmg;
        health = CurrentBoss->Health - shot_damage;
        SubPhase = 0;
        if (health >= 1) {
            CurrentBoss->MinHealth = health;
            return;
        }
        CurrentBoss->MinHealth = 1;
        Phase = 8;
        CurrentBoss->LastHitBy = NULL;
    }
}

// FUNCTION: BIONICLE 0x415f30
void Vorahk_ProcessStairs() {
    AILOCATOR *locator;
    char *name;

    if (SubPhase == 0) {
        // STRING: BIONICLE 0x5c89f4
        name = "Upstairs";
    } else {
        if (SubPhase != 1) {
            goto done;
        }
        // STRING: BIONICLE 0x5c8a00
        name = "Downstairs";
    }
    locator = AIPathFindLocator(AiSys, name);
    Vorahk_MoveToLocator(locator, 5.0f);
done:
    if (SubPhase == 2) {
        Phase++;
        SubPhase = 0;
    }
}

// FUNCTION: BIONICLE 0x415f90
void Vorahk_ProcessPostConstraction() {
    int health;

    CurrentBoss->cdata->EDGECOLLISION = 1;
    TERRCHAR(CurrentBoss).EdgeCollision = 1;
    switch (SubPhase) {
    case 0:
        Vorahk_MoveToRandomAttackLocator();
        break;
    case 1:
        Vorahk_AttackOpponent(4);
        break;
    case 2:
        Vorahk_TauntOpponent(TauntVulnerableTime);
        break;
    }
    if (SubPhase == 3) {
        SubPhase = 0;
    }
    if (CurrentBoss->Health == CurrentBoss->MinHealth) {
        if (CurrentBoss->MinHealth == 1) {
            Phase = 8;
            CurrentBoss->LastHitBy = NULL;
            return;
        }
        health = CurrentBoss->Health - ShotDmg;
        if (health < 1) {
            CurrentBoss->MinHealth = 1;
            return;
        }
        CurrentBoss->MinHealth = health;
    }
}

// FUNCTION: BIONICLE 0x416050
void Vorahk_ProcessDeathThroes() {
    if (Timer == -1.0f) {
        Timer = 1.0f;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", -1.0f, NULL);
    } else if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0) {
            CurrentBoss->LastHitBy = NULL;
            CurrentBoss->Invulnerable = 0;
        }
    }
    if (InDeathThroes == 0) {
        charbaseSetAnim(CurrentBoss->CharInst, ToDeathThroesState, 1);
        if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f) {
            InDeathThroes = 1;
        }
    } else {
        charbaseSetAnim(CurrentBoss->CharInst, DeathThroesState, 1);
    }
    if (Timer == 0.0f && CurrentBoss->LastHitBy != NULL) {
        BossDamageMessage();
        Phase = 9;
    }
}


// FUNCTION: BIONICLE 0x416180
int Creature::VorahkProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet) {
    Creature *opponent = NULL;

    if (CurrentBoss != this) {
        AiSys = ai_system;
        AiPacket = ai_packet;
        Difficulty = TheProfile.LevelsCompleted[1] + TheProfile.LevelsCompleted[5] + TheProfile.LevelsCompleted[9] + TheProfile.LevelsCompleted[13] + TheProfile.LevelsCompleted[17] + TheProfile.LevelsCompleted[21];
        Phase = 0;
        SubPhase = 0;
        BossWave = 1;
        CurrentBoss = this;
        BossWaveOffset = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWaveOffset", NULL);
        BossWaveCount = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWaveCount", NULL);
        BossFinalWave = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossFinalWave", NULL);
        BossLocators = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossLocators", NULL);
        InDeathThroes = 0;
        ToDeathThroesState = charbaseFindAnimStateByDef(cdata->CharDef, "To_Death_Throes");
        DeathThroesState = charbaseFindAnimStateByDef(cdata->CharDef, "Death_Throes");
        TauntState = charbaseFindAnimStateByDef(cdata->CharDef, "Taunt");
        HitState = charbaseFindAnimStateByDef(cdata->CharDef, "Hit");
        CutsceneHold = 0;
        Timer = -1.0f;
        CurrentBoss->Health = CurrentBoss->MaxHealth;
        CurrentBoss->MinHealth = CurrentBoss->Health;
        CurrentBoss->IgnoreHitAnim = 1;
        SavedPos = CurrentBoss->GetPos();
        theCreatureManager->SetBossCreature(CurrentBoss);
    }
    ConstractionDmg = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionDmg", NULL);
    ShotDmg = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ShotDmg", NULL);
    if (BOSS_CINEMATIC(theCutSceneManager)) {
        CutsceneHold = 1;
        return 0;
    }
    if (CutsceneHold != 0) {
        float fMag;

        VU_MAGNITUDE_STATIC(SavedPos, fMag)
        if (fMag > 0.0f) {
            GetPos() = SavedPos;
            CutsceneHold = 0;
        }
    }
    SavedPos = CurrentBoss->GetPos();
    if (DAT_00652cbc != NULL) {
        opponent = (Creature *)((char *)DAT_00652cbc + 0x10);
    }
    Opponent = opponent;
    CurrentBoss->ai_facepos = (NUVEC *)((char *)CurrentBoss->Opponent + 0x3c);
    switch (Phase) {
    case 0:
    case 2:
    case 4:
        Vorahk_ProcessPreConstraction();
        return 0;
    case 1:
    case 3:
    case 5:
        Vorahk_ProcessConstraction();
        return 0;
    case 6:
        Vorahk_ProcessStairs();
        return 0;
    case 7:
        Vorahk_ProcessPostConstraction();
        return 0;
    case 8:
        Vorahk_ProcessDeathThroes();
    }
    return 0;
}
