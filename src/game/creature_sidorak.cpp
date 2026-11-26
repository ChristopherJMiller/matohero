/* game/creature_sidorak.cpp (PC 0x414650-0x4153e0; PS2: Bionicle.ps2/Creature_Sidorak.cpp): the
 * Sidorak boss fight, run every frame by Creature::SidorakProcess. */

#include "creatureboss.h"

/* The boss statics (PS2: statics of Creature_Sidorak.cpp). */

// GLOBAL: BIONICLE 0x6488d0
static AISYS *AiSys;
// GLOBAL: BIONICLE 0x6488d4
static AIPACKET *AiPacket;
// GLOBAL: BIONICLE 0x6488d8
static int Phase;
// GLOBAL: BIONICLE 0x6488dc
static int SubPhase;
// GLOBAL: BIONICLE 0x6488e0
static int Unused6488e0;
// GLOBAL: BIONICLE 0x6488e4
static int CutsceneHold;
// GLOBAL: BIONICLE 0x6488f0
static VuVec SavedPos;
// GLOBAL: BIONICLE 0x648900
static char locator_name[16];
// GLOBAL: BIONICLE 0x648910
static int GotLocator;
// GLOBAL: BIONICLE 0x648914
static int ShotCount;
// GLOBAL: BIONICLE 0x648918
static int BeckonMode;

// GLOBAL: BIONICLE 0x5f9c58
static int Difficulty = -1;
// GLOBAL: BIONICLE 0x5f9c5c
static int BossWave = 1;
// GLOBAL: BIONICLE 0x5f9c60
static int BossWaveCount = -1;
// GLOBAL: BIONICLE 0x5f9c64
static int BossWaveOffset = -1;
// GLOBAL: BIONICLE 0x5f9c68
static int BossFinalWave = -1;
// GLOBAL: BIONICLE 0x5f9c6c
static int ConstractionDmg = -1;
// GLOBAL: BIONICLE 0x5f9c70
static int ShotDmg = -1;
// GLOBAL: BIONICLE 0x5f9c74
static int CoverIdleState = -1;
// GLOBAL: BIONICLE 0x5f9c78
static int DeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9c7c
static int BeckonState = -1;
// GLOBAL: BIONICLE 0x5f9c80
static int HitState = -1;
// GLOBAL: BIONICLE 0x5f9c84
static int BossLocators = -1;
// GLOBAL: BIONICLE 0x5f9c88
static int AttackAnim = -1;
// GLOBAL: BIONICLE 0x5f9c8c
static float Timer = -1.0f;
// GLOBAL: BIONICLE 0x5f9c90
static float RandomLocatorDistanceForAttack = 5.0f;
// GLOBAL: BIONICLE 0x5f9c94
static float LocatorDistanceForAttack = 3.5f;
// GLOBAL: BIONICLE 0x5f9c98
static int LeftArmDamageState = -1;
// GLOBAL: BIONICLE 0x5f9c9c
static float HideTime = 10.0f;
// GLOBAL: BIONICLE 0x5f9ca0
static char *hide_locator_names[3] = {"SidHideLeft", "SidHideRight", "SidHideMiddle"};
// GLOBAL: BIONICLE 0x5f9cac
static char *constract_locator_names[3] = {"SidHideLeft", "SidHideRight", "SidHideMiddle"};
// GLOBAL: BIONICLE 0x5f9cb8
static float TauntVulnerableTime = 2.5f;

// FUNCTION: BIONICLE 0x414650
void Sidorak_MoveToLocator(AILOCATOR *locator, float range) {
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

// FUNCTION: BIONICLE 0x4146f0
void Sidorak_MoveToRandomAttackLocator() {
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
    Sidorak_MoveToLocator(locator, range);
    if (current_subphase != SubPhase) {
        GotLocator = 0;
    }
}

// FUNCTION: BIONICLE 0x414790
void Sidorak_MoveToAttackLocator(char *name) {
    float range;
    AILOCATOR *locator;

    range = LocatorDistanceForAttack;
    locator = AIPathFindLocator(AiSys, name);
    Sidorak_MoveToLocator(locator, range);
}

// FUNCTION: BIONICLE 0x4147c0
void Sidorak_TauntOpponent(float vulnerable_time) {
    int anim;

    if (Timer == -1.0f) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", (float)BossFinalWave, NULL);
        Timer = vulnerable_time;
        CurrentBoss->Invulnerable = 0;
        CurrentBoss->LastHitBy = NULL;
        charbaseSetAnim(CurrentBoss->CharInst, BeckonState, 3);
    } else if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0) {
            CurrentBoss->Invulnerable = 1;
        }
    }
    if (CurrentBoss->LastHitBy != NULL && CurrentBoss->Invulnerable == 0) {
        CurrentBoss->LastHitBy = NULL;
        CurrentBoss->Invulnerable = 1;
        charbaseSetAnim(CurrentBoss->CharInst, HitState, 3);
    }
    if (CurrentBoss->Invulnerable != 0 && Timer > 0.0f) {
        anim = HitState;
    } else {
        anim = BeckonState;
    }
    charbaseSetAnim(CurrentBoss->CharInst, anim, 1);
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f && (Timer == 0.0f || CurrentBoss->CharInst->cur_state.state == BeckonState)) {
        SubPhase++;
        Timer = -1.0f;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
        CurrentBoss->Invulnerable = 1;
    }
}

// FUNCTION: BIONICLE 0x414990
void Sidorak_AttackOpponent(int shots_requested) {
    VuVec facing;
    VuVec to_opp;
    float fDot;
    float rnd;
    int health;
    CHARINST *inst;
    int anim;

    if (Timer == -1.0f) {
        Timer = 0.0f;
    }
    if (BeckonMode == 2) {
        if (LeftArmDamageState == -1) {
            // STRING: BIONICLE 0x5c896c
            LeftArmDamageState = charbaseFindAnimStateByDef(CurrentBoss->cdata->CharDef, "Left_Arm_Damage");
        }
        charbaseSetAnim(CurrentBoss->CharInst, LeftArmDamageState, 3);
        if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f) {
            BossDamageMessage();
            Phase++;
            Timer = -1.0f;
            CurrentBoss->Health = CurrentBoss->Health - ShotDmg;
            health = CurrentBoss->Health - ShotDmg;
            SubPhase = 0;
            if (health < 1) {
                CurrentBoss->MinHealth = 1;
                Phase = 7;
                CurrentBoss->LastHitBy = NULL;
            } else {
                CurrentBoss->MinHealth = health;
            }
        }
    }
    if (AttackAnim != -1) {
        charbaseSetAnim(CurrentBoss->CharInst, CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Anim, 1);
        inst = CurrentBoss->CharInst;
        anim = CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Anim;
        if ((inst->cur_state.state == anim && inst->cur_state.cycle_time < 0.99f) || inst->next_state.state == anim) {
            if (BeckonMode != 0) {
                return;
            }
            if (CurrentBoss->Health > 2) {
                return;
            }
            if (AttackAnim != CurrentBoss->cdata->Attacks[2].Anim) {
                return;
            }
            if (NuRandFloat() < 0.4f) {
                BeckonMode = 2;
                return;
            }
            BeckonMode = 1;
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
        if (BeckonMode == 1) {
            BeckonMode = 0;
        }
        rnd = NuRandFloat();
        if (BeckonMode == 3) {
            rnd = rnd + rnd;
        } else {
            rnd = rnd * 3.0f;
        }
        if (rnd <= 1.0f) {
            CurrentBoss->AttackMode = 0;
        } else {
            CurrentBoss->AttackMode = 1;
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
    }
}

// FUNCTION: BIONICLE 0x414da0
void Sidorak_Hide() {
    CurrentBoss->AllowedToTurnWhilstAnimLocked = 1;
    // STRING: BIONICLE 0x5c87f4
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionAllowed", 1.0f, NULL);
    if (Timer == -1.0f) {
        Timer = HideTime;
    }
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f) {
        charbaseSetAnim(CurrentBoss->CharInst, CoverIdleState, 1);
    }
    if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0 && DAT_00652cbc->GoldMode == 0 && DAT_00652cbc->CanGoGold == 0) {
            CurrentBoss->AllowedToTurnWhilstAnimLocked = 0;
            SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionAllowed", 0.0f, NULL);
            SubPhase++;
            Timer = -1.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x414eb0
void Sidorak_ProcessPreConstraction() {
    AILOCATOR *locator;
    char *name;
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
        // STRING: BIONICLE 0x5c89a8
        Sidorak_MoveToAttackLocator("SidBeckonPos");
        break;
    case 1:
        Sidorak_AttackOpponent(4);
        break;
    case 2:
        name = hide_locator_names[Phase / 2];
        locator = AIPathFindLocator(AiSys, name);
        Sidorak_MoveToLocator(locator, 5.0f);
        break;
    case 3:
        Sidorak_Hide();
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

// FUNCTION: BIONICLE 0x415060
void Sidorak_ProcessConstraction() {
    AILOCATOR *locator;
    char *name;
    int health;

    name = constract_locator_names[(Phase - 1) / 2];
    locator = AIPathFindLocator(AiSys, name);
    Sidorak_MoveToLocator(locator, 5.0f);
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 2.0f) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionAllowed", 0.0f, NULL);
        BossDamageMessage();
        Phase++;
        CurrentBoss->Health = CurrentBoss->Health - ConstractionDmg;
        health = CurrentBoss->Health - ShotDmg;
        SubPhase = 0;
        if (health < 1) {
            CurrentBoss->MinHealth = 1;
            Phase = 7;
            CurrentBoss->LastHitBy = NULL;
        } else {
            CurrentBoss->MinHealth = health;
        }
    }
}

// FUNCTION: BIONICLE 0x415160
void Sidorak_ProcessPostConstraction() {
    int health;

    CurrentBoss->cdata->EDGECOLLISION = 1;
    TERRCHAR(CurrentBoss).EdgeCollision = 1;
    switch (SubPhase) {
    case 0:
        Sidorak_MoveToRandomAttackLocator();
        break;
    case 1:
        Sidorak_AttackOpponent(4);
        break;
    case 2:
        Sidorak_TauntOpponent(TauntVulnerableTime);
        break;
    }
    if (SubPhase == 3) {
        SubPhase = 0;
    }
    if (CurrentBoss->Health == CurrentBoss->MinHealth) {
        if (CurrentBoss->MinHealth == 1) {
            BossDamageMessage();
            Phase = 7;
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

// FUNCTION: BIONICLE 0x415220
void Sidorak_ProcessDeathThroes() {
    if (Timer == -1.0f) {
        Timer = 1.0f;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", -1.0f, NULL);
    } else if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0) {
            CurrentBoss->LastHitBy = NULL;
            CurrentBoss->Invulnerable = 0;
        }
    }
    charbaseSetAnim(CurrentBoss->CharInst, DeathThroesState, 1);
    if (Timer == 0.0f && CurrentBoss->LastHitBy != NULL) {
        BossDamageMessage();
        Phase = 8;
    }
}

// FUNCTION: BIONICLE 0x415300
int Creature::SidorakProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet) {
    Game.ForcePlayerOpponent = 1;
    if (DAT_00652cbc != NULL) {
        Opponent = (Creature *)((char *)DAT_00652cbc + 0x10);
    }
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
        Unused6488e0 = 0;
        // STRING: BIONICLE 0x5c89c0
        CoverIdleState = charbaseFindAnimStateByDef(cdata->CharDef, "Cover_Idle");
        DeathThroesState = charbaseFindAnimStateByDef(cdata->CharDef, "Death_Throes");
        // STRING: BIONICLE 0x5c89b8
        BeckonState = charbaseFindAnimStateByDef(cdata->CharDef, "Beckon");
        HitState = charbaseFindAnimStateByDef(cdata->CharDef, "Idle");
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
    CurrentBoss->ai_facepos = (NUVEC *)((char *)CurrentBoss->Opponent + 0x3c);
    switch (Phase) {
    case 0:
    case 2:
    case 4:
        Sidorak_ProcessPreConstraction();
        return 0;
    case 1:
    case 3:
    case 5:
        Sidorak_ProcessConstraction();
        return 0;
    case 6:
        Sidorak_ProcessPostConstraction();
        return 0;
    case 7:
        Sidorak_ProcessDeathThroes();
    }
    return 0;
}
