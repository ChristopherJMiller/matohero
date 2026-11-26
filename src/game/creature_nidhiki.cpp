/* game/creature_nidhiki.cpp (PC 0x4116b0-0x41227c; PS2: Bionicle.ps2/Creature_Nidhiki.cpp): the
 * Nidhiki boss fight, run every frame by Creature::NidhikiProcess. */

#include "creatureboss.h"

/* The boss statics (PS2: statics of Creature_Nidhiki.cpp). */

// GLOBAL: BIONICLE 0x6487c0
static AISYS *AiSys;
// GLOBAL: BIONICLE 0x6487c4
static AIPACKET *AiPacket;
// GLOBAL: BIONICLE 0x6487c8
static int Phase;
// GLOBAL: BIONICLE 0x6487cc
static int SubPhase;
// GLOBAL: BIONICLE 0x6487d0
static int Unused6487d0;
// GLOBAL: BIONICLE 0x6487d4
static int CutsceneHold;
// GLOBAL: BIONICLE 0x6487e0
static VuVec SavedPos;
// GLOBAL: BIONICLE 0x6487f0
static char locator_name[16];
// GLOBAL: BIONICLE 0x648800
static int GotLocator;
// GLOBAL: BIONICLE 0x648804
static int ShotCount;
// GLOBAL: BIONICLE 0x648808
static int Summoned;

// GLOBAL: BIONICLE 0x5f9b7c
static int Difficulty = -1;
// GLOBAL: BIONICLE 0x5f9b80
static int BossWave = 1;
// GLOBAL: BIONICLE 0x5f9b84
static int BossWaveCount = -1;
// GLOBAL: BIONICLE 0x5f9b88
static int BossWaveOffset = -1;
// GLOBAL: BIONICLE 0x5f9b8c
static int BossFinalWave = -1;
// GLOBAL: BIONICLE 0x5f9b90
static int ConstractionDmg = -1;
// GLOBAL: BIONICLE 0x5f9b94
static int ShotDmg = -1;
// GLOBAL: BIONICLE 0x5f9b9c
static int DeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9ba0
static int RearUpState = -1;
// GLOBAL: BIONICLE 0x5f9ba4
static int KnockDownState = -1;
// GLOBAL: BIONICLE 0x5f9ba8
static int BossLocators = -1;
// GLOBAL: BIONICLE 0x5f9bac
static int AttackAnim = -1;
// GLOBAL: BIONICLE 0x5f9bb0
static float Timer = -1.0f;
// GLOBAL: BIONICLE 0x5f9bb4
static float RandomLocatorDistanceForAttack = 5.0f;

// FUNCTION: BIONICLE 0x4116b0
void Nidhiki_MoveToLocator(AILOCATOR *locator, float range) {
    VuVec locator_pos;
    NUVEC &vIn = locator->pos;

    locator_pos.x = vIn.x;
    locator_pos.y = vIn.y;
    locator_pos.z = vIn.z;
    locator_pos.w = 1.0f;
    if (VuVecDistSqr(&locator_pos, &CurrentBoss->GetPos()) < range * range) {
        SubPhase++;
        return;
    }
    AIMoveInstruction(AiPacket, &vIn, 0.0f, &locator->pathinfo, 1, 0.0f);
    CurrentBoss->ai_facepos = &CurrentBoss->ai_goalp;
}

// FUNCTION: BIONICLE 0x411750
void Nidhiki_MoveToRandomAttackLocator() {
    int current_subphase;
    float range;
    AILOCATOR *locator;

    if (GotLocator == 0) {
        // STRING: BIONICLE 0x5c88d0
        sprintf(locator_name, "NidAttack_%i", (int)(NuRandFloat() * BossLocators));
        GotLocator = 1;
    }
    range = RandomLocatorDistanceForAttack;
    current_subphase = SubPhase;
    locator = AIPathFindLocator(AiSys, locator_name);
    Nidhiki_MoveToLocator(locator, range);
    if (current_subphase != SubPhase) {
        GotLocator = 0;
    }
}

// FUNCTION: BIONICLE 0x4117d0
void Nidhiki_AttackOpponent(int shots_requested) {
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
    NuVecNorm((NUVEC *)&facing, (NUVEC *)&facing);
    facing.w = 1.0f;
    NuVecNorm((NUVEC *)&to_opp, (NUVEC *)&to_opp);
    to_opp.w = 1.0f;
    if (Timer > 0.0f) {
        ProcessTimer(Timer);
    }
    fDot = facing.x * to_opp.x + facing.y * to_opp.y + facing.z * to_opp.z;
    if (!(fDot < 0.9f) && Timer == 0.0f) {
        CurrentBoss->AttackMode = (NuRandFloat() >= 0.5f);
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

// FUNCTION: BIONICLE 0x411a40
int Nidhiki_Summon() {
    if (Timer == -1.0f) {
        CurrentBoss->AllowedToTurnWhilstAnimLocked = 1;
        charbaseSetAnim(CurrentBoss->CharInst, RearUpState, 3);
        Timer = 0.0f;
    }
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f) {
        SubPhase++;
        Timer = -1.0f;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
        CurrentBoss->Invulnerable = 1;
        CurrentBoss->AllowedToTurnWhilstAnimLocked = 0;
        return 1;
    }
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.5f) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", (float)BossWave, NULL);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x411b40
void Nidhiki_ProcessPreConstraction() {
    int wave;

    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", NULL) == 0.0f) {
        wave = BossWave + BossWaveOffset;
        if (!(wave > 0 && wave < 33 && theCreatureManager->CreatureSet_NumActive(wave) >= 2)) {
            if (DAT_00652cbc->CanGoGold == 0 && DAT_00652cbc->GoldMode == 0 && CurrentBoss->LastHitBy != NULL) {
                BossWave++;
                if (BossWave > BossWaveCount) {
                    BossWave = 1;
                }
                SubPhase = 2;
                Summoned = 1;
                Timer = -1.0f;
                goto next;
            }
        }
    }
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    CurrentBoss->LastHitBy = NULL;
next:
    CurrentBoss->Invulnerable = 1;
    switch (SubPhase) {
    case 0:
        Nidhiki_MoveToRandomAttackLocator();
        break;
    case 1:
        Nidhiki_AttackOpponent(3);
        break;
    case 2:
        if (Nidhiki_Summon() != 0) {
            Summoned = 0;
        }
        break;
    }
    if (SubPhase == 2) {
        if (Summoned != 0) {
            goto after;
        }
    } else if (SubPhase != 3) {
        goto after;
    }
    SubPhase = 0;
after:
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 1.0f) {
        Phase++;
        SubPhase = 0;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x411cf0
void Nidhiki_ProcessConstraction() {
    AILOCATOR *locator;
    int health;

    // STRING: BIONICLE 0x5c88e0
    locator = AIPathFindLocator(AiSys, "NidHitPos");
    Nidhiki_MoveToLocator(locator, 5.0f);
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 2.0f) {
        BossDamageMessage();
        Phase++;
        CurrentBoss->Health = CurrentBoss->Health - ConstractionDmg;
        health = CurrentBoss->Health - ShotDmg;
        SubPhase = 0;
        if (health < 3) {
            CurrentBoss->MinHealth = 2;
            CurrentBoss->LastHitBy = NULL;
            Phase = 6;
            Timer = -1.0f;
        } else {
            CurrentBoss->MinHealth = health;
        }
    }
}

// FUNCTION: BIONICLE 0x411db0
void Nidhiki_ProcessDeathThroes() {
    if (Timer == -1.0f) {
        Timer = 0.0f;
        CurrentBoss->LastHitBy = NULL;
        CurrentBoss->Invulnerable = 0;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", -1.0f, NULL);
        CurrentBoss->cdata->TARGETHEIGHT = CurrentBoss->cdata->TARGETHEIGHT - 5.0f;
    }
    charbaseSetAnim(CurrentBoss->CharInst, DeathThroesState, 1);
    if (Timer == 0.0f && CurrentBoss->LastHitBy != NULL) {
        BossDamageMessage();
        Phase = 7;
    }
}

// FUNCTION: BIONICLE 0x411e90
int Creature::NidhikiProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet) {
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
        Unused6487d0 = 0;
        // STRING: BIONICLE 0x5c88f4
        DeathThroesState = charbaseFindAnimStateByDef(cdata->CharDef, "Death_Throws");
        // STRING: BIONICLE 0x5c88ec
        RearUpState = charbaseFindAnimStateByDef(cdata->CharDef, "Rear_up");
        KnockDownState = charbaseFindAnimStateByDef(cdata->CharDef, "Knock_Down");
        Timer = -1.0f;
        CurrentBoss->Health = CurrentBoss->MaxHealth;
        CutsceneHold = 0;
        CurrentBoss->MinHealth = CurrentBoss->Health;
        CurrentBoss->IgnoreHitAnim = 1;
        SavedPos = CurrentBoss->GetPos();
        theCreatureManager->SetBossCreature(CurrentBoss);
        CurrentBoss->cdata->TARGETHEIGHT = 1.3f;
        CurrentBoss->LastHitBy = CurrentBoss;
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
    Game.ForcePlayerOpponent = 1;
    if (DAT_00652cbc != NULL) {
        Opponent = (Creature *)((char *)DAT_00652cbc + 0x10);
    }
    CurrentBoss->ai_facepos = (NUVEC *)((char *)CurrentBoss->Opponent + 0x3c);
    switch (Phase) {
    case 0:
    case 2:
    case 4:
        Nidhiki_ProcessPreConstraction();
        return 0;
    case 1:
    case 3:
    case 5:
        Nidhiki_ProcessConstraction();
        return 0;
    case 6:
        Nidhiki_ProcessDeathThroes();
    }
    return 0;
}
