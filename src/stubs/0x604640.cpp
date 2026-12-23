#include "lev.h"

/* The handlers (game/lev.cpp). */
void xPuzzleCutsceneAutomatic_(NUFPAR *Fp);
void xPuzzleCutsceneBecomeShootableType_(NUFPAR *Fp);
void xPuzzleCutsceneCanisterHiddenId_(NUFPAR *Fp);
void xPuzzleCutsceneCanisters(NUFPAR *Fp);
void xPuzzleCutsceneColour(NUFPAR *Fp);
void xPuzzleCutsceneConstractCollision2D_(NUFPAR *Fp);
void xPuzzleCutsceneConstractCollisionSpline(NUFPAR *Fp);
void xPuzzleCutsceneDelayPickups(NUFPAR *Fp);
void xPuzzleCutsceneEnd(NUFPAR *Fp);
void xPuzzleCutsceneExplodePartName_(NUFPAR *Fp);
void xPuzzleCutsceneFailTime(NUFPAR *Fp);
void xPuzzleCutsceneGoldRequired(NUFPAR *Fp);
void xPuzzleCutsceneHaloX_(NUFPAR *Fp);
void xPuzzleCutsceneHiddenByShootableName_(NUFPAR *Fp);
void xPuzzleCutsceneHideEntireCutscene_(NUFPAR *Fp);
void xPuzzleCutsceneHidehotspot(NUFPAR *Fp);
void xPuzzleCutsceneHopScale(NUFPAR *Fp);
void xPuzzleCutsceneIsMagnet(NUFPAR *Fp);
void xPuzzleCutsceneLockCamera(NUFPAR *Fp);
void xPuzzleCutsceneMagnetShake(NUFPAR *Fp);
void xPuzzleCutsceneMask(NUFPAR *Fp);
void xPuzzleCutsceneMessage(NUFPAR *Fp);
void xPuzzleCutsceneMinLegoPickups_(NUFPAR *Fp);
void xPuzzleCutsceneNoHoldButton_(NUFPAR *Fp);
void xPuzzleCutsceneNoLockCamera(NUFPAR *Fp);
void xPuzzleCutsceneNohold(NUFPAR *Fp);
void xPuzzleCutsceneNojiggy(NUFPAR *Fp);
void xPuzzleCutsceneNomagnet(NUFPAR *Fp);
void xPuzzleCutscenePlayRate_(NUFPAR *Fp);
void xPuzzleCutsceneRepeat(NUFPAR *Fp);
void xPuzzleCutsceneResetToFrame(NUFPAR *Fp);
void xPuzzleCutsceneResetToStage(NUFPAR *Fp);
void xPuzzleCutsceneResetfirst(NUFPAR *Fp);
void xPuzzleCutsceneSfx(NUFPAR *Fp);
void xPuzzleCutsceneShockwave(NUFPAR *Fp);
void xPuzzleCutsceneShockwaveVFX(NUFPAR *Fp);
void xPuzzleCutsceneSpawn(NUFPAR *Fp);
void xPuzzleCutsceneStage(NUFPAR *Fp);
void xPuzzleCutsceneTriggerBoundsName_(NUFPAR *Fp);
void xPuzzleCutsceneTriggerRadius_(NUFPAR *Fp);
void xPuzzleCutsceneWaitMessage(NUFPAR *Fp);
void xPuzzleCutsceneYOffset(NUFPAR *Fp);
void xPuzzleCutsceneZamorspheres(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604640
NUFPCOMJMP cfgtab_PuzzleCutscene[46] = {
    {"STAGE", xPuzzleCutsceneStage},
    {"COLOUR", xPuzzleCutsceneColour},
    {"RADIUS", xPuzzleCutsceneTriggerRadius_},
    {"RANGE", xPuzzleCutsceneTriggerRadius_},
    {"RATE", xPuzzleCutscenePlayRate_},
    {"LEGOPICKUP", xPuzzleCutsceneMinLegoPickups_},
    {"LEGOPICKUPS", xPuzzleCutsceneMinLegoPickups_},
    {"SPAWNMASK", xPuzzleCutsceneMask},
    {"ZAMORSPHERES", xPuzzleCutsceneZamorspheres},
    {"CANISTERS", xPuzzleCutsceneCanisters},
    {"HOPSCALE", xPuzzleCutsceneHopScale},
    {"AREA", xPuzzleCutsceneTriggerBoundsName_},
    {"AUTO", xPuzzleCutsceneAutomatic_},
    {"MESSAGE", xPuzzleCutsceneMessage},
    {"SHOCKWAVE", xPuzzleCutsceneShockwave},
    {"SHOCKWAVEVFX", xPuzzleCutsceneShockwaveVFX},
    {"WAITMESSAGE", xPuzzleCutsceneWaitMessage},
    {"SPAWN", xPuzzleCutsceneSpawn},
    {"CANISTERPICKUP", xPuzzleCutsceneCanisterHiddenId_},
    {"EXPLODEME", xPuzzleCutsceneExplodePartName_},
    {"RESETFIRST", xPuzzleCutsceneResetfirst},
    {"FAILTIME", xPuzzleCutsceneFailTime},
    {"HIDEHOTSPOT", xPuzzleCutsceneHidehotspot},
    {"RESETTOFRAME", xPuzzleCutsceneResetToFrame},
    {"NOHOLD", xPuzzleCutsceneNohold},
    {"ISMAGNET", xPuzzleCutsceneIsMagnet},
    {"DELAYPICKUP", xPuzzleCutsceneDelayPickups},
    {"NOMAGNET", xPuzzleCutsceneNomagnet},
    {"NOLOCKCAMERA", xPuzzleCutsceneNoLockCamera},
    {"LOCKCAMERA", xPuzzleCutsceneLockCamera},
    {"NOBUTTON", xPuzzleCutsceneNoHoldButton_},
    {"SFX", xPuzzleCutsceneSfx},
    {"HIDDEN", xPuzzleCutsceneHiddenByShootableName_},
    {"HIDDENALL", xPuzzleCutsceneHideEntireCutscene_},
    {"HALO", xPuzzleCutsceneHaloX_},
    {"REPEAT", xPuzzleCutsceneRepeat},
    {"NOJIGGY", xPuzzleCutsceneNojiggy},
    {"YOFFSET", xPuzzleCutsceneYOffset},
    {"BECOMESHOOTABLE", xPuzzleCutsceneBecomeShootableType_},
    {"CONSTRACTCOLLISION", xPuzzleCutsceneConstractCollision2D_},
    {"CONSTRACTCOLLISIONSPLINE", xPuzzleCutsceneConstractCollisionSpline},
    {"MAGNETSHAKE", xPuzzleCutsceneMagnetShake},
    {"END", xPuzzleCutsceneEnd},
    {"RESETTOSTAGE", xPuzzleCutsceneResetToStage},
    {"GOLD", xPuzzleCutsceneGoldRequired},
    {0, 0},
};
