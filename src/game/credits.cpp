extern "C" {
#include "nufpar.h"
#include "nustring.h"
#include "numtx.h"
#include "nutrig.h"
#include "nupad.h"
}
#include "credits.h"
#include "gamesys.h"
#include "gui/guimaker/guimaker.h"

/* game/credits.cpp (PS2: Bionicle.ps2/credits.cpp; PC 0x41d370-0x41d750). */

extern int DAT_00648c40;
extern float FRAMETIME;
extern NUPAD *jpad[2];
#define TheCredits ((Credits *)DAT_00648c40)

// SYNTHETIC: BIONICLE 0x41d740
// Credits::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x41d370
Credits::~Credits() {
    if (TheCredits == this) {
        DAT_00648c40 = 0;
    }
    if (theGuiMaker != NULL) {
        theGuiMaker->ActivateWindow("Credits", 0);
        theGuiMaker->SetSuppressControls(0);
    }
}

// FUNCTION: BIONICLE 0x41d3f0
void Credits::Reset() {
    m_ScrollOffset = 480.0f;
    CamRotate = 0;
    if (theGuiMaker != NULL) {
        theGuiMaker->ActivateWindow("Credits", 1);
        theGuiMaker->ActivateWindow("Fadein", 1);
    }
}

// FUNCTION: BIONICLE 0x41d430
void Credits::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    NUFPAR *fp;

    m_CreditStyle = (int *)((Pntr->intaddr + 0xf) & 0xfffffff0);
    Pntr->intaddr = (Pntr->intaddr + 0xf) & 0xfffffff0;
    Pntr->intaddr += MAX_CREDITS * 4;
    m_CreditText = (NUWCHAR **)((Pntr->intaddr + 0xf) & 0xfffffff0);
    Pntr->intaddr = (Pntr->intaddr + 0xf) & 0xfffffff0;
    Pntr->intaddr += MAX_CREDITS * 4;
    m_CreditCount = 0;
    // STRING: BIONICLE 0x5c9310
    fp = NuFParCreate("gui/Bionicle_english_credits.txt");
    if (fp != NULL) {
        while (NuFParGetLine(fp) != 0) {
            m_CreditStyle[m_CreditCount] = NuFParGetInt(fp);
            NuFParGetWord(fp);
            m_CreditText[m_CreditCount] = (NUWCHAR *)((Pntr->intaddr + 0xf) & 0xfffffff0);
            Pntr->intaddr = (Pntr->intaddr + 0xf) & 0xfffffff0;
            Pntr->intaddr += NuStrLen(fp->wbuff) * 2 + 2;
            NuUTF8ToUnicode((NUWCHAR16 *)m_CreditText[m_CreditCount], (NUWCHAR8 *)fp->wbuff);
            m_CreditCount++;
        }
        NuFParDestroy(fp);
    }
    m_ScrollLength = (float)m_CreditCount * 40.0f;
    if (theGuiMaker != NULL) {
        // STRING: BIONICLE 0x5c9304
        theGuiMaker->ActivateWindow("Fadein", 1);
    }
}

// FUNCTION: BIONICLE 0x41d570
void Credits::Process(gamepad_s *GamePad, NUPAD **Pad) {
    VuVec campos;

    if (m_TimePassed < 600.0f) {
        m_TimePassed = FRAMETIME + m_TimePassed;
    }
    m_ScrollOffset = 480.0f - TheCredits->m_ScrollSpeed * TheCredits->m_TimePassed;
    if (m_ScrollOffset < -m_ScrollLength || (Game.GenFlags[0x9e] == 0 && jpad[0]->paddata != 0)) {
        m_FadingOut = 1;
        // STRING: BIONICLE 0x5c9338
        theGuiMaker->ActivateWindow("Fadeout", 1);
    }
    CamRotate += (int)(FRAMETIME * 910.0f);
    NuMtxSetRotationY((NUMTX *)&CameraMtx, CamRotate);
    float cx = -(NU_SIN_LUT(CamRotate) * m_CamDist);
    float cz = -(NU_COS_LUT(CamRotate) * m_CamDist);
    campos.y = CursorPosition.y;
    campos.x = cx + CursorPosition.x;
    campos.z = cz + CursorPosition.z;
    CameraMtx.m[3][0] = campos.x + CameraMtx.m[3][0];
    CameraMtx.m[3][1] = campos.y + CameraMtx.m[3][1];
    CameraMtx.m[3][2] = campos.z + CameraMtx.m[3][2];
}

// FUNCTION: BIONICLE 0x41d690
Credits::Credits(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    Type = TT_CREDITS;
    DAT_00648c40 = (int)this;
    MAX_CREDITS = 1000;
    m_TimePassed = 0.0f;
    m_ScrollSpeed = 50.0f;
    m_ScrollLength = 0.0f;
    m_CamDist = 20.0f;
    m_FadingOut = 0;
    CursorPosition.x = 0.0f;
    CursorPosition.y = 2.0f;
    CursorPosition.z = 0.0f;
    Game.QuitFlag3c8 = 0;
    Game.DemoPan = 0;
    if (theGuiMaker != NULL) {
        theGuiMaker->SetSuppressControls(1);
    }
    CamRotate = 0;
    m_ScrollOffset = 480.0f;
}
