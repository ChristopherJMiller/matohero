#ifndef HELP_H
#define HELP_H

#include "things.h"
#include "DynoSDK/VuVec.h"
extern "C" {
#include "nutypes.h"
}

/* game/help.cpp (PS2: Bionicle.ps2/help.cpp): the in-game hint system (prompts that tell
 * the player which Toa to switch to, where to use an ability...). Names and layouts are the
 * PS2's (orig/ps2proto/stdump/types.h); the PC's offsets are the same (its vtable pointer
 * comes first, as the PS2 dump shows it). */

class GUIWindow;
struct BIOSPLINE;
struct AIMESSAGE;

/* One hint area of the level (a spline, and what it hints at: a nameid of HelpTypeList). */
struct hint_s {
    /* 0x0 */ BIOSPLINE *Bounds;
    /* 0x4 */ int Type;
};
typedef hint_s HINT;

// VTABLE: BIONICLE 0x5d26a8
struct Help : Thing {
    /* 0x008 */ hint_s Hints[16];
    /* 0x088 */ HINT *CurrentHelpArea;
    /* 0x08c */ short NumHintAreas;
    /* 0x08e */ short CurrentHelpAreaId;
    /* 0x090 */ short NextCheckHelpAreaId;
    /* 0x094 */ int GenAbilityToggle[6];
    /* 0x0ac */ int ConstractAbilityToggle;
    /* 0x0b0 */ short IdealToa;
    /* 0x0b2 */ short SuggestedToa;
    /* 0x0b4 */ short SuggestedConstractToa;
    /* 0x0b8 */ GUIWindow *Prompt_ChangeToa;
    /* 0x0bc */ GUIWindow *Prompt_SuggestedToa;
    /* 0x0c0 */ GUIWindow *Prompt_SuggestedToa_Upgrade;
    /* 0x0c4 */ GUIWindow *Prompt_Fire;
    /* 0x0c8 */ GUIWindow *Prompt_Lego;
    /* 0x0cc */ GUIWindow *Prompt_Ability;
    /* 0x0d0 */ GUIWindow *Prompt_AbilityZoom;
    /* 0x0d4 */ GUIWindow *Prompt_ConstractAbility;
    /* 0x0d8 */ GUIWindow *Prompt_ConstractToa;
    /* 0x0dc */ GUIWindow *Prompt_ConstractToa_Upgrade;
    /* 0x0e0 */ GUIWindow *Prompt_ConstractChange;
    /* 0x0e4 */ GUIWindow *Prompt_GenAbility[6];
    /* 0x0fc */ GUIWindow *Prompt_GenToa[6];
    /* 0x114 */ GUIWindow *Prompt_GenChange[6];
    /* 0x12c */ GUIWindow *Prompt_GoldAbility;
    /* 0x130 */ GUIWindow *Prompt_GoldAbilityChange;
    /* 0x134 */ GUIWindow *Prompt_GenHint1;
    /* 0x138 */ int GenPromptLocationActive[6];
    /* 0x150 */ int ForceConstractionHint[16];
    /* 0x190 */ AIMESSAGE *BossIntroMsg;
    /* 0x194 */ int PickedMask;
    /* 0x198 */ int LostMask;
    /* 0x19c */ int ConstractPromptLocationActive;
    /* 0x1a0 */ char *CurrentHintText;
    char pad_1a4[0x1b0 - 0x1a4];
    /* 0x1b0 */ VuVec GenPromptLocation[6];
    /* 0x210 */ VuVec ConstractPromptLocation;

    Help(void *LevData, int Param, VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~Help();
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Flags);
    virtual void Reset();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessHints();
    void GenAbility(VuVec *TargetPos, int Colour, int CorrectType, int InRange);
};

typedef char check_help_hints[BH_LAYOUT32((int)&((Help *)0)->Hints == 0x8) ? 1 : -1];
typedef char check_help_cur[BH_LAYOUT32((int)&((Help *)0)->CurrentHintText == 0x1a0) ? 1 : -1];
typedef char check_help_gpl[BH_LAYOUT32((int)&((Help *)0)->GenPromptLocation == 0x1b0) ? 1 : -1];
typedef char check_help_cpl[BH_LAYOUT32((int)&((Help *)0)->ConstractPromptLocation == 0x210) ? 1 : -1];

extern Help *TheHelp;

#endif
