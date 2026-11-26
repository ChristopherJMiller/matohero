/* game/creature_brutaka.cpp (PC 0x40fc70-0x410896; PS2: Bionicle.ps2/Creature_Brutaka.cpp): the
 * Brutaka boss fight, run every frame by Creature::BrutakaProcess. */

#include "creatureboss.h"

/* The boss statics (PS2: statics of Creature_Brutaka.cpp). */

// GLOBAL: BIONICLE 0x648720
static AISYS *AiSys;
// GLOBAL: BIONICLE 0x648724
static AIPACKET *AiPacket;
// GLOBAL: BIONICLE 0x648728
static int Phase;
// GLOBAL: BIONICLE 0x64872c
static int SubPhase;
// GLOBAL: BIONICLE 0x648734
static int Unused734;
// GLOBAL: BIONICLE 0x648740
static VuVec SavedPos;
// GLOBAL: BIONICLE 0x648750
static char locator_name[16];
// GLOBAL: BIONICLE 0x648760
static int GotLocator;
// GLOBAL: BIONICLE 0x648764
static int PhaseAcquired;
// GLOBAL: BIONICLE 0x648768
static int ShotCount;

// GLOBAL: BIONICLE 0x5f9adc
static int Difficulty = -1;
// GLOBAL: BIONICLE 0x5f9ae0
static int BossWave = 1;
// GLOBAL: BIONICLE 0x5f9ae8
static int BossWaveOffset = -1;
// GLOBAL: BIONICLE 0x5f9af0
static int ConstractionDmg = -1;
// GLOBAL: BIONICLE 0x5f9af4
static int ShotDmg = -1;
// GLOBAL: BIONICLE 0x5f9afc
static int DeathState = -1;
// GLOBAL: BIONICLE 0x5f9b00
static int GroundSmashState = -1;
// GLOBAL: BIONICLE 0x5f9b04
static int KnockDownState = -1;
// GLOBAL: BIONICLE 0x5f9b08
static int BossLocators = -1;
// GLOBAL: BIONICLE 0x5f9b0c
static int AttackAnim = -1;
// GLOBAL: BIONICLE 0x5f9b10
static float Timer = -1.0f;
// GLOBAL: BIONICLE 0x5f9b14
static float RandomLocatorDistanceForAttack = 5.0f;
// GLOBAL: BIONICLE 0x5f9b18
static float HideTime = 10.0f;
// GLOBAL: BIONICLE 0x5f9b1c
static char *locator_names[3] = {"Bridge1", "Bridge2", "Bridge3"};
// GLOBAL: BIONICLE 0x5f9b28
static char *hit_locator_names[3] = {"Bridge1_2", "Bridge2_3", "Bridge3_1"};

// FUNCTION: BIONICLE 0x40fc70
void Brutaka_MoveToLocator(AILOCATOR *locator, float range, int teleport) {
    VuVec locator_pos;
    NUVEC &vIn = locator->pos;
    int id;
    int key;

    locator_pos.x = vIn.x;
    locator_pos.y = vIn.y;
    locator_pos.z = vIn.z;
    locator_pos.w = 1.0f;
    if (teleport != 0) {
        range = 1.0f;
        locator_pos.y = TERRCHAR(CurrentBoss).ScaleY * TERRCHAR(CurrentBoss).Radius + locator_pos.y;
    }
    if (VuVecDistSqr(&locator_pos, &CurrentBoss->GetPos()) < range * range) {
        if (teleport != 0) {
            // STRING: BIONICLE 0x5c8774
            id = LookupDebrisEffectPage("BrutakaVanish", 0);
            if (id != -1) {
                key = -1;
                AddFiniteShotDebrisEffect(&key, id, &CurrentBoss->ApiPos, 1);
            }
        }
        SubPhase++;
        return;
    }
    if (teleport != 0) {
        id = LookupDebrisEffectPage("BrutakaVanish", 0);
        if (id != -1) {
            key = -1;
            AddFiniteShotDebrisEffect(&key, id, &CurrentBoss->ApiPos, 1);
        }
        CurrentBoss->GetPos() = locator_pos;
        return;
    }
    AIMoveInstruction(AiPacket, &vIn, 0.0f, &locator->pathinfo, 1, 0.0f);
}

// FUNCTION: BIONICLE 0x40fdc0
void Brutaka_MoveToRandomAttackLocator(char *name, int teleport) {
    int current_subphase;
    float range;
    AILOCATOR *locator;

    if (PhaseAcquired != Phase) {
        GotLocator = 0;
    }
    if (GotLocator == 0) {
        // STRING: BIONICLE 0x5c8784
        sprintf(locator_name, "%s_%i", name, (int)(NuRandFloat() * BossLocators));
        PhaseAcquired = Phase;
        GotLocator = 1;
    }
    range = RandomLocatorDistanceForAttack;
    current_subphase = SubPhase;
    locator = AIPathFindLocator(AiSys, locator_name);
    Brutaka_MoveToLocator(locator, range, teleport);
    if (current_subphase != SubPhase) {
        GotLocator = 0;
    }
}

// FUNCTION: BIONICLE 0x40fe70
void Brutaka_AttackOpponent(int shots_requested) {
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
        CurrentBoss->AttackMode = 1;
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

// FUNCTION: BIONICLE 0x4100d0
void Brutaka_Summon() {
    if (Timer == -1.0f) {
        CurrentBoss->AllowedToTurnWhilstAnimLocked = 1;
        charbaseSetAnim(CurrentBoss->CharInst, GroundSmashState, 3);
        Timer = 0.0f;
    }
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f) {
        Timer = -1.0f;
        SubPhase++;
        CurrentBoss->AllowedToTurnWhilstAnimLocked = 0;
        return;
    }
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.5f) {
        // STRING: BIONICLE 0x5c8790
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", (float)(Phase / 2) + 1.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x4101b0
void Brutaka_Hide() {
    CurrentBoss->AllowedToTurnWhilstAnimLocked = 1;
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    if (Timer == -1.0f) {
        Timer = HideTime;
    }
    if (!(Timer > 0.0f) || ProcessTimer(Timer) == 0 || *(int *)((char *)DAT_00652cbc + 0x1164) != 0 || *(int *)((char *)DAT_00652cbc + 0x1168) != 0) {
        if (theCreatureManager->CreatureSet_NumActive(BossWaveOffset + 1) >= 2) {
            return;
        }
        if (theCreatureManager->CreatureSet_NumActive(BossWaveOffset + 2) >= 2) {
            return;
        }
        if (theCreatureManager->CreatureSet_NumActive(BossWaveOffset + 3) >= 2) {
            return;
        }
    }
    CurrentBoss->AllowedToTurnWhilstAnimLocked = 0;
    SubPhase++;
    Timer = -1.0f;
}

// FUNCTION: BIONICLE 0x4102e0
void Brutaka_ProcessPreConstraction() {
    AILOCATOR *locator;

    CurrentBoss->Invulnerable = 1;
    CurrentBoss->AnimSet = 0;
    switch (SubPhase) {
    case 0:
        Brutaka_MoveToRandomAttackLocator(locator_names[Phase / 2], 1);
        break;
    case 1:
        Brutaka_Summon();
        break;
    case 2:
    case 3:
        CurrentBoss->AnimSet = 1;
        Brutaka_MoveToRandomAttackLocator(locator_names[Phase / 2], 0);
        break;
    case 4:
        Brutaka_AttackOpponent(4);
        break;
    case 5:
        // STRING: BIONICLE 0x5c87c8
        locator = AIPathFindLocator(AiSys, "Test");
        Brutaka_MoveToLocator(locator, 5.0f, 1);
        break;
    case 6:
        Brutaka_Hide();
    }
    if (SubPhase == 7) {
        SubPhase = 0;
    }
    // STRING: BIONICLE 0x5c87b4
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 1.0f) {
        Phase++;
        SubPhase = 0;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x410430
void Brutaka_ProcessConstraction() {
    int health;
    int shot_damage;
    AILOCATOR *locator;
    char *name;

    name = hit_locator_names[(Phase - 1) / 2];
    locator = AIPathFindLocator(AiSys, name);
    Brutaka_MoveToLocator(locator, 5.0f, 1);
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 2.0f) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionAllowed", 0.0f, NULL);
        BossDamageMessage();
        shot_damage = ShotDmg;
        Phase++;
        CurrentBoss->Health = CurrentBoss->Health - ConstractionDmg;
        health = CurrentBoss->Health - shot_damage;
        SubPhase = 1;
        if (health < 1) {
            CurrentBoss->MinHealth = 1;
            Timer = -1.0f;
            Phase = 6;
            CurrentBoss->LastHitBy = NULL;
        } else {
            CurrentBoss->MinHealth = health;
        }
    }
}

// FUNCTION: BIONICLE 0x410530
void Brutaka_ProcessDeathThroes() {
    AILOCATOR *locator;

    if (Timer == -1.0f) {
        Timer = 0.1f;
        locator = AIPathFindLocator(AiSys, "Test");
        Brutaka_MoveToLocator(locator, 1.0f, 1);
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", -1.0f, NULL);
    } else if (Timer > 0.0f) {
        if (ProcessTimer(Timer) != 0) {
            CurrentBoss->LastHitBy = NULL;
            CurrentBoss->Invulnerable = 0;
        }
    }
    charbaseSetAnim(CurrentBoss->CharInst, DeathState, 1);
    if (Timer == 0.0f && CurrentBoss->LastHitBy != NULL) {
        BossDamageMessage();
        Phase = 7;
    }
}

// FUNCTION: BIONICLE 0x410630
int Creature::BrutakaProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet) {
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
        // STRING: BIONICLE 0x5c8854
        BossWaveOffset = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWaveOffset", NULL);
        // STRING: BIONICLE 0x5c8844
        BossLocators = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossLocators", NULL);
        DeathState = charbaseFindAnimStateByDef(cdata->CharDef, "death");
        // STRING: BIONICLE 0x5c882c
        GroundSmashState = charbaseFindAnimStateByDef(cdata->CharDef, "ground_smash");
        // STRING: BIONICLE 0x5c8820
        KnockDownState = charbaseFindAnimStateByDef(cdata->CharDef, "Knock_Down");
        Timer = -1.0f;
        CurrentBoss->Health = CurrentBoss->MaxHealth;
        CurrentBoss->MinHealth = CurrentBoss->Health;
        CurrentBoss->IgnoreHitAnim = 1;
        SavedPos = CurrentBoss->GetPos();
        Unused734 = 0;
        theCreatureManager->SetBossCreature(CurrentBoss);
    }
    CurrentBoss->Opponent = (Creature *)(DAT_00652cbc != NULL ? (char *)DAT_00652cbc + 0x10 : NULL);
    CurrentBoss->CPad.strafe = 1;
    // STRING: BIONICLE 0x5c8810
    ConstractionDmg = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ConstractionDmg", NULL);
    // STRING: BIONICLE 0x5c8808
    ShotDmg = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "ShotDmg", NULL);
    CurrentBoss->ai_facepos = (NUVEC *)((char *)CurrentBoss->Opponent + 0x3c);
    switch (Phase) {
    case 0:
    case 2:
    case 4:
        Brutaka_ProcessPreConstraction();
        return 0;
    case 1:
    case 3:
    case 5:
        Brutaka_ProcessConstraction();
        return 0;
    case 6:
        Brutaka_ProcessDeathThroes();
    }
    return 0;
}
