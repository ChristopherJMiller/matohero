#include "debug.h"

extern "C" {
#include "numath.h"
#include "numtx.h"
#include "nucamera.h"
#include "nurndr.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nufloat.h"
}
#include "gamesys.h"
#include "player.h"
#include "support.h"
#include "folded.h"
extern "C" {
#include "edtools/edcam.h"
}

/* game/debug.cpp (PS2: Bionicle.ps2/debug.cpp; PC 0x421910-0x423b20). */

/* Other files' data. */
extern char *DAT_0063a2cc;
extern FPSPlayer *DAT_00652cbc;
extern int gui_input_blocked_65251c;

/* The debug draw buffer: Initialise takes a block of the level buffer (DebDrawData); the
 * draw list (DebDrawMemLeft, DebDrawPntr) is reset every frame. */
// GLOBAL: BIONICLE 0x64ce48
char *DebDrawData;

/* The draw list: bytes left (the PS2 counts down from the buffer's end; zero stops drawing,
 * -8 is a fresh frame) and the write pointer. */
// GLOBAL: BIONICLE 0x64ce68
int DebDrawMemLeft;

// GLOBAL: BIONICLE 0x64ce6c
char *DebDrawPntr;

/* Set by Process when the frame number reaches ResetAtFrame (never read in the PC build). */
// GLOBAL: BIONICLE 0x64ce70
int DebugResetNow;

// GLOBAL: BIONICLE 0x64ce4c
BaseCamera *DebugCam;

// GLOBAL: BIONICLE 0x64cdc8
DebugSupport GameDebug;

// FUNCTION: BIONICLE 0x421910
void DebugSupport::Reset() {
    int _Enabled = Enabled;
    int _DrawEnabled = DrawEnabled;
    int _StepAtFrame = StepAtFrame;
    int _ResetAtFrame = ResetAtFrame;
    int _CameraEnabled = CameraEnabled;
    int _DebugDisplay = DebugDisplay;
    int _DebugHud = DebugHud;
    int _FinalMenus = FinalMenus;
    int _Gui_NoBGLoad = Gui_NoBGLoad;
    int _Gui_NoGfx = Gui_NoGfx;
    int _MenuTrack = MenuTrack;
    int _FullScreenEffect = FullScreenEffect;
    int _DisableFog = DisableFog;
    int _MaxRalliesInChamp = MaxRalliesInChamp;
    int _StartChampAtRally = StartChampAtRally;
    int _AutoChamp = AutoChamp;
    int _Cam2 = Cam2;
    int _DisableWeather = DisableWeather;
    int _DisableRain = DisableRain;
    int _ForceRain = ForceRain;

    memset(this, 0, sizeof(DebugSupport));
    ResetAtFrame = _ResetAtFrame;
    CameraEnabled = _CameraEnabled;
    DebugDisplay = _DebugDisplay;
    DebugHud = _DebugHud;
    FinalMenus = _FinalMenus;
    Gui_NoBGLoad = _Gui_NoBGLoad;
    Gui_NoGfx = _Gui_NoGfx;
    MenuTrack = _MenuTrack;
    FullScreenEffect = _FullScreenEffect;
    DisableFog = _DisableFog;
    MaxRalliesInChamp = _MaxRalliesInChamp;
    StartChampAtRally = _StartChampAtRally;
    AutoChamp = _AutoChamp;
    Cam2 = _Cam2;
    Enabled = _Enabled;
    DrawEnabled = _DrawEnabled;
    StepAtFrame = _StepAtFrame;
    DisableWeather = _DisableWeather;
    DisableRain = _DisableRain;
    ForceRain = _ForceRain;
}

// FUNCTION: BIONICLE 0x421a30
void DebugSupport::Initialise(VARIPTR *Pntr, VARIPTR End) {
    DebDrawData = (char *)((Pntr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
    Pntr->intaddr = ((Pntr->intaddr + 0xf) & ~(bh_uintptr_t)0xf) + 4;
}

// FUNCTION: BIONICLE 0x421a60
void DebugSupport::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    Reset();
}

/* The 2D debug view (the editor's top-down minimap): the line is drawn at X * VIEW2DSCALEX +
 * VIEW2DOFFX, VIEW2DOFFY - Z * VIEW2DSCALEZ, in 1/16 pixels, clipped to the view box. */
// GLOBAL: BIONICLE 0x5fa490
static float VIEW2DSCALEX = 512.0f;
// GLOBAL: BIONICLE 0x5fa494
static float VIEW2DSCALEZ = 256.0f;
// GLOBAL: BIONICLE 0x5fa498
static float VIEW2DOFFX = 8000.0f;
// GLOBAL: BIONICLE 0x5fa49c
static float VIEW2DOFFY = 1920.0f;
// GLOBAL: BIONICLE 0x5fa4a0
static float VIEW2DCLIPMINX = 5760.0f;
// GLOBAL: BIONICLE 0x5fa4a4
static float VIEW2DCLIPMAXX = 10240.0f;
// GLOBAL: BIONICLE 0x64ce78
static float VIEW2DCLIPMINY = 0.0f;
// GLOBAL: BIONICLE 0x5fa4a8
static float VIEW2DCLIPMAXY = 3840.0f;
// GLOBAL: BIONICLE 0x5fa4ac
static float DEBUGCAMSHOLDERSCALE = 0.5f;
// GLOBAL: BIONICLE 0x5fa4b0
static float DEBUGCAMMOVESCALE = 16.0f;

/* A debug line, in the world (View & 2) and/or the 2D view (View & 1); not drawn when both
 * ends are further than DrawDistSqr from the camera (register arguments: P1 comes in edi). */
// FUNCTION: BIONICLE 0x421a70
static void DrawLine_Now(VuVec *P0, VuVec *P1, int Colour, int DrawRegardless, int View, float DrawDistSqr) {
    if (GameDebug.DrawEnabled != 0 || DrawRegardless != 0) {
        {
            VuVec CamPos;

            *(NUVEC *)&CamPos = *(NUVEC *)&global_camera.mtx._30;
            if (!(VuVecDistSqr(&CamPos, P0) < DrawDistSqr) && !(VuVecDistSqr(&CamPos, P1) < DrawDistSqr)) {
                return;
            }
        }
        if ((View & 2) != 0) {
            NuRndr3dLine(P0->x, P0->y, P0->z, P1->x, P1->y, P1->z, Colour);
        }
        if ((View & 1) != 0 && DAT_0063a2cc != NULL) {
            NUMTX *CamMtx = (NUMTX *)&((Camera *)DAT_0063a2cc)->InterestMtx2D;
            if (CamMtx != NULL) {
                NUVEC A;
                NUVEC B;

                NuVecInvMtxTransform(&A, (NUVEC *)P0, CamMtx);
                NuVecInvMtxTransform(&B, (NUVEC *)P1, CamMtx);
                A.x = VIEW2DSCALEX * A.x + VIEW2DOFFX;
                A.z = VIEW2DOFFY - VIEW2DSCALEZ * A.z;
                B.x = VIEW2DSCALEX * B.x + VIEW2DOFFX;
                B.z = VIEW2DOFFY - VIEW2DSCALEZ * B.z;
                if ((A.x >= VIEW2DCLIPMINX && A.x <= VIEW2DCLIPMAXX && A.z >= VIEW2DCLIPMINY && A.z <= VIEW2DCLIPMAXY) ||
                    (B.x >= VIEW2DCLIPMINX && B.x <= VIEW2DCLIPMAXX && B.z >= VIEW2DCLIPMINY && B.z <= VIEW2DCLIPMAXY)) {
                    NuRndrLine2di((int)A.x, (int)A.z, (int)B.x, (int)B.z, Colour, NULL);
                }
            }
        }
    }
}

/* A debug sphere: rings of lines (register arguments: pos comes in esi). */
// FUNCTION: BIONICLE 0x421c60
static void DrawSphere_Now(VuVec *pos, float radius, float y_scale, int Colour, int DrawRegardless, int View, float DrawDistSqr) {
    float tr;
    float tr2;
    float ty;
    int xrot;
    int i;
    int j;
    float ty2;
    float CosXRot;
    float SinXRot;
    VuVec P0;
    VuVec P1;

    xrot = 0;
    i = 0x7000;
    do {
        if (i > 0x3000) {
            tr = radius * NU_SIN_LUT(xrot);
        } else {
            tr = radius * NU_SIN_LUT(i + 0x1000);
        }
        if (i > 0x4000) {
            tr2 = radius * NU_SIN_LUT(xrot + 0x1000);
        } else {
            tr2 = radius * NU_SIN_LUT(i);
        }
        ty = NuFsqrt(radius * radius - tr * tr) * y_scale;
        ty2 = NuFsqrt(radius * radius - tr2 * tr2) * y_scale;
        if (i < 0x3000) {
            ty = -ty;
        }
        if (i < 0x4000) {
            ty2 = -ty2;
        }
        ty = ty + pos->y;
        ty2 = ty2 + pos->y;
        for (j = 0; j < 0x10000; j += 0x2000) {
            CosXRot = NU_COS_LUT(j);
            SinXRot = NU_SIN_LUT(j);
            P0.y = ty;
            P0.z = tr * SinXRot + pos->z;
            P0.x = tr * CosXRot + pos->x;
            P0.w = 1.0f;
            P1.x = tr2 * CosXRot + pos->x;
            P1.y = ty2;
            P1.z = tr2 * SinXRot + pos->z;
            P1.w = 1.0f;
            DrawLine_Now(&P0, &P1, Colour, DrawRegardless, View, DrawDistSqr);
            if (i != 0x7000) {
                P1.x = tr * NU_COS_LUT(j + 0x2000) + pos->x;
                P1.y = ty;
                P1.z = tr * NU_SIN_LUT(j + 0x2000) + pos->z;
                P1.w = 1.0f;
                DrawLine_Now(&P0, &P1, Colour, DrawRegardless, View, DrawDistSqr);
            }
        }
        xrot += 0x1000;
        i -= 0x1000;
    } while (i > -0x1000);
}

// FUNCTION: BIONICLE 0x4237e0
void DbugCamera::GrabCameraPosition() {
    VuVec *vIn = (VuVec *)&((Camera *)DAT_0063a2cc)->CamDrawMtx.m[3][0];
    float z = vIn->z;
    float y = vIn->y;
    float x = vIn->x;

    CamPos.x = x;
    CamPos.y = y;
    CamPos.z = z;
    CamPos.w = 1.0f;
}

// FUNCTION: BIONICLE 0x423820
DbugCamera2::DbugCamera2() : BaseCamera(NULL, NULL) {
    Type = TT_DBUGCAM2;
    DebugCam = this;
}

// FUNCTION: BIONICLE 0x423850
void DbugCamera2::GrabCameraPosition() {
    edCamPos = *(NUVEC *)&((Camera *)DAT_0063a2cc)->CamDrawMtx.m[3][0];
    edcamSetPos(&edCamPos);
}

// FUNCTION: BIONICLE 0x423880
void DbugCamera2::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **CtrlPads) {
    if (GameDebug.CameraEnabled != 0) {
        edcamMove(CtrlPads[1]);
        NuMtxSetTranslation(&NuCam->mtx, edcamGetPosPointer());
    }
}

// FUNCTION: BIONICLE 0x4238b0
void DbugCamera2::Display() {
    if (GameDebug.CameraEnabled != 0) {
        edcamGetPosAng(&edCamPos, &edCamAx, &edCamAy);
    }
}

void DbugCamera2::Set(int editor_active) {
}

// FUNCTION: BIONICLE 0x4238e0
int DebugSupport::Process(int Paused, NUPAD *PadA, NUPAD *PadB) {
    Frame = Game.RecIndx;
    if (StepAtFrame != 0 && Frame == StepAtFrame) {
        SingleStepEnabled = 1;
    }
    if (ResetAtFrame != 0 && Frame == ResetAtFrame) {
        DebugResetNow = 1;
    }
    if (gui_input_blocked_65251c == 0 && Game.Paused() == 0) {
        if (PadA != NULL && (PadA->paddata_db & 2) != 0) {
            DebugDisplay++;
        }
        if (PadB != NULL && Enabled != 0 && (PadB->paddata_db & 0x800) != 0) {
            DebugDisplay++;
        }
        if ((Enabled != 0 && DebugDisplay >= 5) || (Enabled == 0 && DebugDisplay >= 2)) {
            DebugDisplay = 0;
        }
        if (PadB != NULL && Enabled != 0) {
            LatchData = InvOldPadData & PadB->paddata;
            if ((LatchData & 0x100) != 0) {
                DrawEnabled = (DrawEnabled == 0);
            }
            if ((LatchData & 0x10) != 0 && DebugCam != NULL) {
                CameraEnabled++;
                if (CameraEnabled >= 3) {
                    CameraEnabled = 0;
                }
                if (CameraEnabled == 1) {
                    if (DebugCam->Type == TT_DBUGCAM1) {
                        ((DbugCamera *)DebugCam)->GrabCameraPosition();
                    }
                    if (DebugCam->Type == TT_DBUGCAM2) {
                        ((DbugCamera2 *)DebugCam)->GrabCameraPosition();
                    }
                }
            }
            if (CameraEnabled == 2) {
                if (DebugCam->Type == TT_DBUGCAM1) {
                    ((DbugCamera *)DebugCam)->GrabCameraPosition();
                }
                if (DebugCam->Type == TT_DBUGCAM2) {
                    ((DbugCamera2 *)DebugCam)->GrabCameraPosition();
                }
            }
            if ((LatchData & 0x20) != 0 && DebugCam != NULL && DAT_00652cbc != NULL && Game.RecMode == 0) {
                VuVec vuCamPos((float *)edcamGetPosPointer());
                *(V128 *)&DAT_00652cbc->GetPos() = *(V128 *)&vuCamPos;
                DAT_00652cbc->GetPos().w = 1.0f;
                DAT_00652cbc->ResetToMtx((numtx_s *)FPSPLAYER_TERRMTX(DAT_00652cbc));
            }
            InvOldPadData = ~PadB->paddata;
        }
    }
    Paused |= (GameDebug.SingleStepEnabled != 0 && GameDebug.SingleStepNow == 0);
    if (Paused != 0) {
        DebDrawMemLeft = 0;
    } else {
        DebDrawPntr = DebDrawData;
        DebDrawMemLeft = -8;
        *(int *)DebDrawData = 0;
    }
    return Paused;
}

// FUNCTION: BIONICLE 0x423b10
void DebugSupport::Draw() {
    if (GameDebug.DrawEnabled != 0) {
        DrawDebugDraw();
    }
}

/* The queued debug draw records (PS2 DEBUGDRAW; the PC record layouts: header 0x0-0x8, the
 * shape's own fields, then the position/matrix at 0x20 (0x0c words for segments)). */
enum DEBTYPES {
    DEBTYPE_TERMINATOR = 0,
    DEBTYPE_CROSS = 1,
    DEBTYPE_QUAD = 2,
    DEBTYPE_LINE = 3,
    DEBTYPE_BOX = 4,
    DEBTYPE_CIRCLE = 5,
    DEBTYPE_SEGMENT = 6,
    DEBTYPE_SPHERE = 7
};

struct DEBIDENT {
    /* 0x00 */ int Type;
    /* 0x04 */ int View;
    /* 0x08 */ float DrawDistSqr;
};

struct DEBCROSS { /* also DEBCIRCLE */
    /* 0x00 */ int Type;
    /* 0x04 */ int View;
    /* 0x08 */ float DrawDistSqr;
    /* 0x0c */ float Radius;
    /* 0x10 */ int Colour;
    /* 0x14 */ int pad[3];
    /* 0x20 */ VuVec Pos;
};

struct DEBLINE {
    /* 0x00 */ int Type;
    /* 0x04 */ int View;
    /* 0x08 */ float DrawDistSqr;
    /* 0x0c */ int Colour;
    /* 0x10 */ int pad[4];
    /* 0x20 */ VuVec Start;
    /* 0x30 */ VuVec Stop;
};

struct DEBBOX {
    /* 0x00 */ int Type;
    /* 0x04 */ int View;
    /* 0x08 */ float DrawDistSqr;
    /* 0x0c */ int Colour;
    /* 0x10 */ int pad[4];
    /* 0x20 */ NUMTX Mtx;
    /* 0x60 */ VuVec RadiusVec;
};

struct DEBSEGMENT {
    /* 0x00 */ int Type;
    /* 0x04 */ int View;
    /* 0x08 */ float DrawDistSqr;
    /* 0x0c */ float Radius;
    /* 0x10 */ int Ay;
    /* 0x14 */ int Ang;
    /* 0x18 */ int Colour;
    /* 0x1c */ int pad[5];
    /* 0x30 */ VuVec Pos;
};

struct DEBSPHERE {
    /* 0x00 */ int Type;
    /* 0x04 */ int View;
    /* 0x08 */ float DrawDistSqr;
    /* 0x0c */ float Radius;
    /* 0x10 */ float ScaleY;
    /* 0x14 */ int Colour;
    /* 0x18 */ int pad[6];
    /* 0x30 */ VuVec Pos;
};

typedef DEBIDENT DEBUGDRAW; /* the records are cast to their shape struct */

/* DrawLine_Now with DrawRegardless folded to 0 (the walk inlines it everywhere). */
static __forceinline void DrawLineI(VuVec *P0, VuVec *P1, int Colour, int View, float DrawDistSqr) {
    if (GameDebug.DrawEnabled != 0) {
        {
            VuVec CamPos;

            *(NUVEC *)&CamPos = *(NUVEC *)&global_camera.mtx._30;
            if (!(VuVecDistSqr(&CamPos, P0) < DrawDistSqr) && !(VuVecDistSqr(&CamPos, P1) < DrawDistSqr)) {
                return;
            }
        }
        if ((View & 2) != 0) {
            NuRndr3dLine(P0->x, P0->y, P0->z, P1->x, P1->y, P1->z, Colour);
        }
        if ((View & 1) != 0 && DAT_0063a2cc != NULL) {
            NUMTX *CamMtx = (NUMTX *)&((Camera *)DAT_0063a2cc)->InterestMtx2D;
            if (CamMtx != NULL) {
                NUVEC A;
                NUVEC B;

                NuVecInvMtxTransform(&A, (NUVEC *)P0, CamMtx);
                NuVecInvMtxTransform(&B, (NUVEC *)P1, CamMtx);
                A.x = VIEW2DSCALEX * A.x + VIEW2DOFFX;
                A.z = VIEW2DOFFY - VIEW2DSCALEZ * A.z;
                B.x = VIEW2DSCALEX * B.x + VIEW2DOFFX;
                B.z = VIEW2DOFFY - VIEW2DSCALEZ * B.z;
                if ((A.x >= VIEW2DCLIPMINX && A.x <= VIEW2DCLIPMAXX && A.z >= VIEW2DCLIPMINY && A.z <= VIEW2DCLIPMAXY) ||
                    (B.x >= VIEW2DCLIPMINX && B.x <= VIEW2DCLIPMAXX && B.z >= VIEW2DCLIPMINY && B.z <= VIEW2DCLIPMAXY)) {
                    NuRndrLine2di((int)A.x, (int)A.z, (int)B.x, (int)B.z, Colour, NULL);
                }
            }
        }
    }
}

// GLOBAL: BIONICLE 0x5fa4b8
static int Lines[24] = {0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7};

/* A debug box: the 8 corners of the radius box through the matrix, then its 12 edges. */
static __forceinline void DrawRect_Now(NUMTX *Mtx, VuVec *RadiusVec, int Colour, int DrawRegardless, int View, float DrawDistSqr) {
    VuVec P[8];
    int i;

    if (GameDebug.DrawEnabled != 0 || DrawRegardless != 0) {
        P[0].x = -RadiusVec->x;
        P[0].y = -RadiusVec->y;
        P[0].z = -RadiusVec->z;
        P[1].x = RadiusVec->x;
        P[1].y = -RadiusVec->y;
        P[1].z = -RadiusVec->z;
        P[2].x = RadiusVec->x;
        P[2].y = -RadiusVec->y;
        P[2].z = RadiusVec->z;
        P[3].x = -RadiusVec->x;
        P[3].y = -RadiusVec->y;
        P[3].z = RadiusVec->z;
        P[4].x = -RadiusVec->x;
        P[4].y = RadiusVec->y;
        P[4].z = -RadiusVec->z;
        P[5].x = RadiusVec->x;
        P[5].y = RadiusVec->y;
        P[5].z = -RadiusVec->z;
        P[6].x = RadiusVec->x;
        P[6].y = RadiusVec->y;
        P[6].z = RadiusVec->z;
        P[7].x = -RadiusVec->x;
        P[7].y = RadiusVec->y;
        P[7].z = RadiusVec->z;
        for (i = 0; i < 8; i++) {
            NuVecMtxTransform((NUVEC *)&P[i], (NUVEC *)&P[i], Mtx);
        }
        for (i = 0; i < 24; i += 2) {
            DrawLineI(&P[Lines[i]], &P[Lines[i + 1]], Colour, View, DrawDistSqr);
        }
    }
}

// FUNCTION: BIONICLE 0x421ec0
void DrawDebugDraw() {
    DEBUGDRAW *Draw;
    int Size;

    Draw = (DEBUGDRAW *)DebDrawData;
    while (1) {
        switch (Draw->Type) {
        case DEBTYPE_CROSS: {
            float DrawDistSqr = ((DEBCROSS *)Draw)->DrawDistSqr;
            int Colour = ((DEBCROSS *)Draw)->Colour;
            float Radius = ((DEBCROSS *)Draw)->Radius;
            int View = ((DEBCROSS *)Draw)->View;
            VuVec *Pos = &((DEBCROSS *)Draw)->Pos;

            if (GameDebug.DrawEnabled != 0) {
                VuVec A;
                VuVec B;

                A.y = B.y = Pos->y;
                A.z = B.z = Pos->z;
                A.x = Pos->x - Radius;
                B.x = Radius + Pos->x;
                DrawLineI(&A, &B, Colour, View, DrawDistSqr);
                A.x = B.x = Pos->x;
                A.y = Pos->y - Radius;
                B.y = Radius + Pos->y;
                DrawLineI(&A, &B, Colour, View, DrawDistSqr);
                A.y = B.y = Pos->y;
                A.z = Pos->z - Radius;
                B.z = Radius + Pos->z;
                DrawLineI(&A, &B, Colour, View, DrawDistSqr);
            }
            Size = 0x30;
            break;
        }
        case DEBTYPE_LINE:
            DrawLineI(&((DEBLINE *)Draw)->Start, &((DEBLINE *)Draw)->Stop, ((DEBLINE *)Draw)->Colour, ((DEBLINE *)Draw)->View, ((DEBLINE *)Draw)->DrawDistSqr);
            Size = 0x40;
            break;
        case DEBTYPE_QUAD:
            Size = 0x60;
            break;
        case DEBTYPE_BOX: {
            float DrawDistSqr = ((DEBBOX *)Draw)->DrawDistSqr;
            int View = ((DEBBOX *)Draw)->View;
            int Colour = ((DEBBOX *)Draw)->Colour;

            if (GameDebug.DrawEnabled != 0) {
                DrawRect_Now(&((DEBBOX *)Draw)->Mtx, &((DEBBOX *)Draw)->RadiusVec, Colour, 0, View, DrawDistSqr);
            }
            Size = 0x70;
            break;
        }
        case DEBTYPE_CIRCLE: {
            float DrawDistSqr = ((DEBCROSS *)Draw)->DrawDistSqr;
            int View = ((DEBCROSS *)Draw)->View;
            int Colour = ((DEBCROSS *)Draw)->Colour;
            VuVec *Pos = &((DEBCROSS *)Draw)->Pos;

            if (GameDebug.DrawEnabled != 0) {
                VuVec p0;
                VuVec p1;
                VuVec p2;
                int i;

                p2.x = 0.0f;
                p2.y = 0.0f;
                p2.z = ((DEBCROSS *)Draw)->Radius;
                NuVecAdd((NUVEC *)&p1, (NUVEC *)&p2, (NUVEC *)Pos);
                for (i = 0x1000; i < 0x11000; i += 0x1000) {
                    p0 = p1;
                    NuVecRotateY((NUVEC *)&p1, (NUVEC *)&p2, i);
                    NuVecAdd((NUVEC *)&p1, (NUVEC *)&p1, (NUVEC *)Pos);
                    DrawLineI(&p0, &p1, Colour, View, DrawDistSqr);
                }
            }
            Size = 0x30;
            break;
        }
        case DEBTYPE_SEGMENT: {
            float DrawDistSqr = ((DEBSEGMENT *)Draw)->DrawDistSqr;
            int View = ((DEBSEGMENT *)Draw)->View;
            int Colour = ((DEBSEGMENT *)Draw)->Colour;
            int Ang = ((DEBSEGMENT *)Draw)->Ang;
            int Ay = ((DEBSEGMENT *)Draw)->Ay;

            if (GameDebug.DrawEnabled != 0) {
                VuVec p0;
                VuVec p1;
                VuVec p2;
                int i;
                int Step;
                int a;

                p2.x = 0.0f;
                p2.y = 0.0f;
                int Half = Ang >> 1;

                p2.z = ((DEBSEGMENT *)Draw)->Radius;
                NuVecRotateY((NUVEC *)&p1, (NUVEC *)&p2, Ay - Half);
                NuVecAdd((NUVEC *)&p1, (NUVEC *)&p1, (NUVEC *)&((DEBSEGMENT *)Draw)->Pos);
                DrawLineI(&((DEBSEGMENT *)Draw)->Pos, &p1, Colour, View, DrawDistSqr);
                Step = Ang / 8;
                a = Step - Half + Ay;
                for (i = 8; i != 0; i--) {
                    p0 = p1;
                    NuVecRotateY((NUVEC *)&p1, (NUVEC *)&p2, a);
                    NuVecAdd((NUVEC *)&p1, (NUVEC *)&p1, (NUVEC *)&((DEBSEGMENT *)Draw)->Pos);
                    DrawLineI(&p0, &p1, Colour, View, DrawDistSqr);
                    a += Step;
                }
                DrawLineI(&((DEBSEGMENT *)Draw)->Pos, &p1, Colour, View, DrawDistSqr);
            }
            Size = 0x40;
            break;
        }
        case DEBTYPE_SPHERE:
            DrawSphere_Now(&((DEBSPHERE *)Draw)->Pos, ((DEBSPHERE *)Draw)->Radius, ((DEBSPHERE *)Draw)->ScaleY, ((DEBSPHERE *)Draw)->Colour, 0, ((DEBSPHERE *)Draw)->View,
                           ((DEBSPHERE *)Draw)->DrawDistSqr);
            Size = 0x40;
            break;
        default:
            return;
        }
        Draw = (DEBUGDRAW *)((char *)Draw + Size);
    }
}
