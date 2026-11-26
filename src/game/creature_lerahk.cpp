/* game/creature_lerahk.cpp (PC 0x413180-0x4141a0; PS2: Bionicle.ps2/Creature_Lehrak.cpp): the
 * Lerahk boss fight, run every frame by Creature::LerahkProcess. (The stub names had this one and
 * the Rahkshi one swapped.) */

#include "creatureboss.h"

/* The boss statics (PS2: statics of Creature_Lehrak.cpp). */

// GLOBAL: BIONICLE 0x648870
static AISYS *AiSys;
// GLOBAL: BIONICLE 0x648874
static AIPACKET *AiPacket;
// GLOBAL: BIONICLE 0x648878
static int Phase;
// GLOBAL: BIONICLE 0x64887c
static int SubPhase;
// GLOBAL: BIONICLE 0x648880
static int InDeathThroes;
// GLOBAL: BIONICLE 0x648884
static int CutsceneHold;
// GLOBAL: BIONICLE 0x648890
static VuVec SavedPos;
// GLOBAL: BIONICLE 0x6488a0
static char locator_name[16];
// GLOBAL: BIONICLE 0x6488b0
static int GotLocator;
// GLOBAL: BIONICLE 0x6488b4
static int ShotCount;
// GLOBAL: BIONICLE 0x6488b8
static int FallDown;
// GLOBAL: BIONICLE 0x6488bc
static unsigned int FlagsInitialised;

// GLOBAL: BIONICLE 0x5f9c08
static int Difficulty = -1;
// GLOBAL: BIONICLE 0x5f9c0c
static int BossWave = 1;
// GLOBAL: BIONICLE 0x5f9c10
static int BossWaveCount = -1;
// GLOBAL: BIONICLE 0x5f9c14
static int BossWaveOffset = -1;
// GLOBAL: BIONICLE 0x5f9c18
static int BossFinalWave = -1;
// GLOBAL: BIONICLE 0x5f9c1c
static int ConstractionDmg = -1;
// GLOBAL: BIONICLE 0x5f9c20
static int ShotDmg = -1;
// GLOBAL: BIONICLE 0x5f9c24
static int ToDeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9c28
static int DeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9c2c
static int TauntState = -1;
// GLOBAL: BIONICLE 0x5f9c30
static int HitState = -1;
// GLOBAL: BIONICLE 0x5f9c34
static int BossLocators = -1;
// GLOBAL: BIONICLE 0x5f9c38
static int AttackAnim = -1;
// GLOBAL: BIONICLE 0x5f9c3c
static float Timer = -1.0f;
// GLOBAL: BIONICLE 0x5f9c40
static float WaitTime = 10.0f;
// GLOBAL: BIONICLE 0x5f9c44
static float LongRangeAttackDistance = 14.0f;
// GLOBAL: BIONICLE 0x5f9c48
static float RandomLocatorDistanceForAttack = 5.0f;
// GLOBAL: BIONICLE 0x5f9c4c
static float LocatorDistanceForAttack = 3.5f;
// GLOBAL: BIONICLE 0x5f9c50
static float LocatorDistanceForHide = 5.0f;
// GLOBAL: BIONICLE 0x5f9c54
static float TauntVulnerableTime = 2.5f;

// FUNCTION: BIONICLE 0x413180
void Lerahk_MoveToLocator(AILOCATOR *locator, float range) {
    VuVec locator_pos;

    if (Timer == -1.0f) {
        Timer = 15.0f;
    }
    NUVEC &vIn = locator->pos;
    locator_pos.x = vIn.x;
    locator_pos.y = vIn.y;
    locator_pos.z = vIn.z;
    locator_pos.w = 1.0f;
    if (!(VuVecDistSqr(&locator_pos, &CurrentBoss->GetPos()) < range * range) && ProcessTimer(Timer) == 0) {
        AIMoveInstruction(AiPacket, &vIn, 0.0f, &locator->pathinfo, 1, 0.0f);
        CurrentBoss->ai_facepos = &CurrentBoss->ai_goalp;
        return;
    }
    SubPhase++;
    Timer = -1.0f;
}

// FUNCTION: BIONICLE 0x413250
void Lerahk_MoveToRandomAttackLocator() {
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
    Lerahk_MoveToLocator(locator, range);
    if (current_subphase != SubPhase) {
        GotLocator = 0;
    }
}

// FUNCTION: BIONICLE 0x4132f0
void Lerahk_MoveToAttackLocator() {
    float range;
    AILOCATOR *locator;

    range = LocatorDistanceForAttack;
    locator = AIPathFindLocator(AiSys, "BossAttack");
    Lerahk_MoveToLocator(locator, range);
}

// FUNCTION: BIONICLE 0x413320
void Lerahk_TauntOpponent(float vulnerable_time) {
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

// FUNCTION: BIONICLE 0x4134d0
void Lerahk_AttackOpponent(int shots_requested) {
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

// FUNCTION: BIONICLE 0x413790
void Lerahk_MoveToHideLocator() {
    float range;
    AILOCATOR *locator;

    range = LocatorDistanceForHide;
    // STRING: BIONICLE 0x5c8940
    locator = AIPathFindLocator(AiSys, "BossHide");
    Lerahk_MoveToLocator(locator, range);
}

// FUNCTION: BIONICLE 0x4137c0
void Lerahk_Wait() {
    if (Timer == -1.0f) {
        Timer = WaitTime;
    }
    if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0) {
            SubPhase++;
            Timer = -1.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x413820
void Lerahk_ProcessPreConstraction() {
    int wave;
    float wave_message;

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
    switch (SubPhase) {
    case 0:
        Lerahk_MoveToAttackLocator();
        break;
    case 1:
        Lerahk_AttackOpponent(1);
        break;
    case 2:
        Lerahk_MoveToHideLocator();
        break;
    case 3:
        Lerahk_Wait();
    }
    if (SubPhase == 4) {
        SubPhase = 0;
    }
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 1.0f) {
        Phase++;
        SubPhase = 0;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x4139c0
void Lerahk_ProcessConstraction() {
    AILOCATOR *locator;
    float range;
    int health;

    if ((FlagsInitialised & 1) == 0) {
        FlagsInitialised |= 1;
        // STRING: BIONICLE 0x5c894c
        float do_fall = GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "DoFallDown", NULL);
        FallDown = 1;
        if (1.0f != do_fall) {
            FallDown = 0;
        }
    }
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 2.0f) {
        if (FallDown != 0) {
            charbaseSetAnim(CurrentBoss->CharInst, HitState, 3);
            FallDown = 2;
        }
        if (CurrentBoss->CharInst->cur_state.state != HitState || CurrentBoss->CharInst->cur_state.cycle_time > 0.99f) {
            if (FallDown != 0) {
                HitState = charbaseFindAnimStateByDef(CurrentBoss->cdata->CharDef, "Hit");
            }
            Phase++;
            CurrentBoss->Health = CurrentBoss->Health - ConstractionDmg;
            health = CurrentBoss->Health - ShotDmg;
            SubPhase = 0;
            if (health >= 1) {
                CurrentBoss->MinHealth = health;
                return;
            }
            CurrentBoss->MinHealth = 1;
            Phase = 3;
            CurrentBoss->LastHitBy = NULL;
        }
    } else if (SubPhase == 0) {
        range = LocatorDistanceForAttack;
        locator = AIPathFindLocator(AiSys, "BossAttack");
        Lerahk_MoveToLocator(locator, range);
    }
}

// FUNCTION: BIONICLE 0x413b80
void Lerahk_ProcessPostConstraction() {
    int health;

    CurrentBoss->cdata->EDGECOLLISION = 1;
    TERRCHAR(CurrentBoss).EdgeCollision = 1;
    switch (SubPhase) {
    case 0:
        Lerahk_MoveToRandomAttackLocator();
        break;
    case 1:
        Lerahk_AttackOpponent(4);
        break;
    case 2:
        Lerahk_TauntOpponent(TauntVulnerableTime);
        break;
    }
    if (SubPhase == 3) {
        SubPhase = 0;
    }
    if (CurrentBoss->Health == CurrentBoss->MinHealth) {
        if (CurrentBoss->MinHealth == 1) {
            Phase = 3;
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

// FUNCTION: BIONICLE 0x413c40
void Lerahk_ProcessDeathThroes() {
    if (Timer == -1.0f) {
        Timer = 1.0f;
    } else if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0) {
            SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", -1.0f, NULL);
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
        Phase = 4;
    }
}

// FUNCTION: BIONICLE 0x413d70
int Creature::LerahkProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet) {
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
        ConstractionDmg = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionDmg", NULL);
        ShotDmg = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ShotDmg", NULL);
        BossLocators = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossLocators", NULL);
        InDeathThroes = 0;
        ToDeathThroesState = charbaseFindAnimStateByDef(cdata->CharDef, "To_Death_Throes");
        DeathThroesState = charbaseFindAnimStateByDef(cdata->CharDef, "Death_Throes");
        TauntState = charbaseFindAnimStateByDef(cdata->CharDef, "Taunt");
        if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "DoFallDown", NULL) == 1.0f) {
            HitState = charbaseFindAnimStateByDef(cdata->CharDef, "death");
        } else {
            HitState = charbaseFindAnimStateByDef(CurrentBoss->cdata->CharDef, "Hit");
        }
        Timer = -1.0f;
        CurrentBoss->Health = CurrentBoss->MaxHealth;
        CurrentBoss->MinHealth = CurrentBoss->Health;
        CurrentBoss->IgnoreHitAnim = 1;
        SavedPos = CurrentBoss->GetPos();
        CutsceneHold = 0;
        theCreatureManager->SetBossCreature(CurrentBoss);
    }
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
        Lerahk_ProcessPreConstraction();
        return 0;
    case 1:
        Lerahk_ProcessConstraction();
        return 0;
    case 2:
        Lerahk_ProcessPostConstraction();
        return 0;
    case 3:
        Lerahk_ProcessDeathThroes();
    }
    return 0;
}
