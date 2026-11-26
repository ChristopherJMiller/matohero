/* game/creature_panrahk.cpp (PC 0x412280-0x413148; PS2: Bionicle.ps2/Creature_Panrahk.cpp): the
 * Panrahk boss fight, run every frame by Creature::PanrahkProcess. */

#include "creatureboss.h"

/* The boss statics (PS2: statics of Creature_Panrahk.cpp). */

// GLOBAL: BIONICLE 0x648810
static instNUGCUTSCENE *LiftDownCut;
// GLOBAL: BIONICLE 0x648818
static instNUGCUTSCENE *LiftUpCut;
// GLOBAL: BIONICLE 0x648820
static AISYS *AiSys;
// GLOBAL: BIONICLE 0x648824
static AIPACKET *AiPacket;
// GLOBAL: BIONICLE 0x648828
static int Phase;
// GLOBAL: BIONICLE 0x64882c
static int SubPhase;
// GLOBAL: BIONICLE 0x648830
static int InDeathThroes;
// GLOBAL: BIONICLE 0x648834
static int CutsceneHold;
// GLOBAL: BIONICLE 0x648840
static VuVec SavedPos;
// GLOBAL: BIONICLE 0x648850
static char locator_name[16];
// GLOBAL: BIONICLE 0x648860
static int GotLocator;
// GLOBAL: BIONICLE 0x648864
static int ShotCount;

// GLOBAL: BIONICLE 0x5f9bb8
static int Difficulty = -1;
// GLOBAL: BIONICLE 0x5f9bbc
static int BossWave = 1;
// GLOBAL: BIONICLE 0x5f9bc0
static int BossWaveCount = -1;
// GLOBAL: BIONICLE 0x5f9bc4
static int BossWaveOffset = -1;
// GLOBAL: BIONICLE 0x5f9bc8
static int BossFinalWave = -1;
// GLOBAL: BIONICLE 0x5f9bcc
static int ConstractionDmg = -1;
// GLOBAL: BIONICLE 0x5f9bd0
static int ShotDmg = -1;
// GLOBAL: BIONICLE 0x5f9bd4
static int ToDeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9bd8
static int DeathThroesState = -1;
// GLOBAL: BIONICLE 0x5f9bdc
static int TriumphState = -1;
// GLOBAL: BIONICLE 0x5f9be0
static int HitState = -1;
// GLOBAL: BIONICLE 0x5f9be4
static int BossLocators = -1;
// GLOBAL: BIONICLE 0x5f9be8
static int AttackAnim = -1;
// GLOBAL: BIONICLE 0x5f9bec
static float Timer = -1.0f;
// GLOBAL: BIONICLE 0x5f9bf0
static float MoveTimeout = 10.0f;
// GLOBAL: BIONICLE 0x5f9bf4
static float LongRangeAttackDistance = 14.0f;
// GLOBAL: BIONICLE 0x5f9bf8
static float RandomLocatorDistanceForAttack = 5.0f;
// GLOBAL: BIONICLE 0x5f9bfc
static int LowerLiftState = 2;
// GLOBAL: BIONICLE 0x5f9c00
static int RaiseLiftState = 2;
// GLOBAL: BIONICLE 0x5f9c04
static float TauntVulnerableTime = 2.5f;

// FUNCTION: BIONICLE 0x412280
void Panrahk_MoveToLocator(AILOCATOR *locator, float range) {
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
    Timer = -1.0f;
    SubPhase++;
}

// FUNCTION: BIONICLE 0x412350
void Panrahk_MoveToRandomAttackLocator() {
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
    Panrahk_MoveToLocator(locator, range);
    if (current_subphase != SubPhase) {
        GotLocator = 0;
    }
}

// FUNCTION: BIONICLE 0x4123f0
void Panrahk_TauntOpponent(float vulnerable_time) {
    int anim;

    if (Timer == -1.0f) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", (float)BossFinalWave, NULL);
        Timer = vulnerable_time;
        CurrentBoss->Invulnerable = 0;
        CurrentBoss->LastHitBy = NULL;
        charbaseSetAnim(CurrentBoss->CharInst, TriumphState, 3);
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
        anim = TriumphState;
    }
    charbaseSetAnim(CurrentBoss->CharInst, anim, 1);
    if (CurrentBoss->CharInst->cur_state.cycle_time > 0.99f && (Timer == 0.0f || CurrentBoss->CharInst->cur_state.state == HitState)) {
        SubPhase++;
        Timer = -1.0f;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
        CurrentBoss->Invulnerable = 1;
    }
}

// FUNCTION: BIONICLE 0x4125a0
void Panrahk_AttackOpponent(int shots_requested) {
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
        if (ShotCount >= shots_requested && DAT_00652cbc->CanGoGold == 0 && DAT_00652cbc->GoldMode == 0) {
            CurrentBoss->AllowedToTurnWhilstAnimLocked = 0;
            ShotCount = 0;
            Timer = -1.0f;
            SubPhase++;
            return;
        }
        AttackAnim = CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Anim;
        Timer = CurrentBoss->cdata->Attacks[CurrentBoss->AttackMode].Cycle;
        ShotCount++;
        CurrentBoss->AllowedToTurnWhilstAnimLocked = 1;
        *(int *)((char *)CurrentBoss + 0x5b4) = 1 << (CurrentBoss->AttackMode & 31);
    }
}

// FUNCTION: BIONICLE 0x412870
void Panrahk_LowerLift() {
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 1.0f, NULL);
    // STRING: BIONICLE 0x5c8910
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "LiftState", NULL) == 0.0f && LowerLiftState != 1) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "LiftState", -1.0f, NULL);
        LowerLiftState = 0;
    }
    switch (LowerLiftState) {
    case 0:
        if (LiftDownCut->is_playing != 0) {
            LowerLiftState = 1;
        }
        return;
    case 1:
        if (LiftDownCut->is_playing != 0) {
            return;
        }
        LowerLiftState = 2;
        break;
    }
    // STRING: BIONICLE 0x5c8904
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "liftDown", 1.0f, NULL);
    Timer = -1.0f;
    SubPhase++;
}

// FUNCTION: BIONICLE 0x412970
void Panrahk_RaiseLift() {
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "liftDown", 0.0f, NULL);
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "LiftState", NULL) == 0.0f && RaiseLiftState != 1) {
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "LiftState", 1.0f, NULL);
        RaiseLiftState = 0;
    }
    switch (RaiseLiftState) {
    case 0:
        if (LiftUpCut->is_playing != 0) {
            RaiseLiftState = 1;
        }
        return;
    case 1:
        if (LiftUpCut->is_playing != 0) {
            return;
        }
        RaiseLiftState = 2;
        break;
    }
    Timer = -1.0f;
    SubPhase++;
}

// FUNCTION: BIONICLE 0x412a40
void Panrahk_ProcessPreConstraction() {
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    CurrentBoss->Invulnerable = 1;
    switch (SubPhase) {
    case 0:
        Panrahk_LowerLift();
        break;
    case 1:
        Panrahk_AttackOpponent(2);
        break;
    case 2:
        Panrahk_RaiseLift();
        break;
    }
    if (SubPhase == 3) {
        SubPhase = 0;
    }
    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 1.0f) {
        Phase++;
        SubPhase = 0;
        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossWave", 0.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x412b10
void Panrahk_ProcessConstraction() {
    int shot_damage;

    if (GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossConstraction", NULL) == 2.0f) {
        shot_damage = ShotDmg;
        Phase++;
        SubPhase = (Phase == 2);
        CurrentBoss->Health = CurrentBoss->Health - ConstractionDmg;
        CurrentBoss->MinHealth = CurrentBoss->Health - shot_damage;
        if (CurrentBoss->MinHealth < 1) {
            CurrentBoss->MinHealth = 1;
            Phase = 5;
            CurrentBoss->LastHitBy = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x412bc0
void Panrahk_ProcessPostConstraction() {
    CurrentBoss->cdata->EDGECOLLISION = 1;
    TERRCHAR(CurrentBoss).EdgeCollision = 1;
    switch (SubPhase) {
    case 0:
        Panrahk_MoveToRandomAttackLocator();
        break;
    case 1:
        Panrahk_AttackOpponent(4);
        break;
    case 2:
        Panrahk_TauntOpponent(TauntVulnerableTime);
        break;
    }
    if (SubPhase == 3) {
        SubPhase = 0;
    }
    if (CurrentBoss->Health == CurrentBoss->MinHealth) {
        if (CurrentBoss->MinHealth == 1) {
            Phase = 5;
            CurrentBoss->LastHitBy = NULL;
            return;
        }
        CurrentBoss->MinHealth = CurrentBoss->Health - ShotDmg;
        if (CurrentBoss->MinHealth < 1) {
            CurrentBoss->MinHealth = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x412c80
void Panrahk_ProcessDeathThroes() {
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
        Phase = 6;
    }
}

// FUNCTION: BIONICLE 0x412db0
int Creature::PanrahkProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet) {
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
        // STRING: BIONICLE 0x5c8938
        TriumphState = charbaseFindAnimStateByDef(cdata->CharDef, "Triumph");
        HitState = charbaseFindAnimStateByDef(cdata->CharDef, "Hit");
        Timer = -1.0f;
        CurrentBoss->Health = CurrentBoss->MaxHealth;
        CurrentBoss->MinHealth = CurrentBoss->Health;
        CurrentBoss->IgnoreHitAnim = 1;
        CutsceneHold = 0;
        // STRING: BIONICLE 0x5c8928
        LiftDownCut = theCutSceneManager->FindCutSceneInst("LiftMovesDown");
        // STRING: BIONICLE 0x5c891c
        LiftUpCut = theCutSceneManager->FindCutSceneInst("LiftMovesUp");
        SavedPos = CurrentBoss->GetPos();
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
    case 2:
        Panrahk_ProcessPreConstraction();
        return 0;
    case 1:
    case 3:
        Panrahk_ProcessConstraction();
        return 0;
    case 4:
        Panrahk_ProcessPostConstraction();
        return 0;
    case 5:
        Panrahk_ProcessDeathThroes();
    }
    return 0;
}
