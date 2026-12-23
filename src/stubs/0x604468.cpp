#include "lev.h"

/* The handlers (game/lev.cpp), and the empty function folded into 0x5af030. */
void NuEmptyFolded();
void xEndShootable(NUFPAR *Fp);
void xShootableAddMessage(NUFPAR *Fp);
void xShootableBlastDamage(NUFPAR *Fp);
void xShootableBlastRadius(NUFPAR *Fp);
void xShootableCamRel(NUFPAR *Fp);
void xShootableCanisters(NUFPAR *Fp);
void xShootableCollRadius(NUFPAR *Fp);
void xShootableCollRadiusVec(NUFPAR *Fp);
void xShootableContactDamage(NUFPAR *Fp);
void xShootableCritProgress(NUFPAR *Fp);
void xShootableCutscene(NUFPAR *Fp);
void xShootableDetonatePart(NUFPAR *Fp);
void xShootableDetonateParticle(NUFPAR *Fp);
void xShootableDetonateSFX(NUFPAR *Fp);
void xShootableDynoMass(NUFPAR *Fp);
void xShootableEffect(NUFPAR *Fp);
void xShootableForceField(NUFPAR *Fp);
void xShootableHealthPickupChance_(NUFPAR *Fp);
void xShootableHiddenByPuzzle(NUFPAR *Fp);
void xShootableHiddenByShootableName_(NUFPAR *Fp);
void xShootableHighPriority(NUFPAR *Fp);
void xShootableInitialHits_(NUFPAR *Fp);
void xShootableInvMessageName_(NUFPAR *Fp);
void xShootableLegoPickups(NUFPAR *Fp);
void xShootableLegoTarget(NUFPAR *Fp);
void xShootableMask(NUFPAR *Fp);
void xShootableMaxTargetRange(NUFPAR *Fp);
void xShootableNoRayCast(NUFPAR *Fp);
void xShootableNotLockable(NUFPAR *Fp);
void xShootableNotVulnerable(NUFPAR *Fp);
void xShootableObj(NUFPAR *Fp);
void xShootableRandomTimeMin_(NUFPAR *Fp);
void xShootableReallyNotTargetable(NUFPAR *Fp);
void xShootableRebuild(NUFPAR *Fp);
void xShootableRefOnly(NUFPAR *Fp);
void xShootableRespawnGoldPuzzle(NUFPAR *Fp);
void xShootableS2CLoop(NUFPAR *Fp);
void xShootableSetMessage(NUFPAR *Fp);
void xShootableSpawn(NUFPAR *Fp);
void xShootableSpawnDelay(NUFPAR *Fp);
void xShootableSpawnPuzzle(NUFPAR *Fp);
void xShootableSpline(NUFPAR *Fp);
void xShootableStopOnPuzzle(NUFPAR *Fp);
void xShootableTargetHiddenByShootableName_(NUFPAR *Fp);
void xShootableTargetable_(NUFPAR *Fp);
void xShootableVortex(NUFPAR *Fp);
void xShootableVulnerable(NUFPAR *Fp);
void xShootableWobbleScale(NUFPAR *Fp);
void xShootableZamorspheres(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604468
NUFPCOMJMP cfgtab_Shootable[52] = {
    {"END", xEndShootable},
    {"OBJ", xShootableObj},
    {"DYNOMASS", xShootableDynoMass},
    {"HITS", xShootableInitialHits_},
    {"MAXTARGETRANGE", xShootableMaxTargetRange},
    {"SETMESSAGE", xShootableSetMessage},
    {"ADDMESSAGE", xShootableAddMessage},
    {"EFFECT", xShootableEffect},
    {"DETONATEPART", xShootableDetonatePart},
    {"DETONATEPARTICLE", xShootableDetonateParticle},
    {"DETONATESFX", xShootableDetonateSFX},
    {"SPAWN", xShootableSpawn},
    {"BECOMEPUZZLE", xShootableSpawnPuzzle},
    {"CUTSCENE", xShootableCutscene},
    {"REBUILD", xShootableRebuild},
    {"STOPONPUZZLE", xShootableStopOnPuzzle},
    {"SNIPE", (nufpcomfn *)NuEmptyFolded}, /* the PS2's empty xShootableSnipeOnly */
    {"NOTTARGETABLE", xShootableTargetable_},
    {"REALLYNOTTARGETABLE", xShootableReallyNotTargetable},
    {"NOTLOCKABLE", xShootableNotLockable},
    {"HIGHPRIORITY", xShootableHighPriority},
    {"BLASTRADIUS", xShootableBlastRadius},
    {"BLASTDAMAGE", xShootableBlastDamage},
    {"LEGOPICKUPS", xShootableLegoPickups},
    {"ZAMORSPHERES", xShootableZamorspheres},
    {"CANISTERS", xShootableCanisters},
    {"SPAWNMASK", xShootableMask},
    {"INVUNTIL", xShootableInvMessageName_},
    {"HIDDEN", xShootableHiddenByShootableName_},
    {"HIDDENBYPUZZLE", xShootableHiddenByPuzzle},
    {"TARGETHIDDEN", xShootableTargetHiddenByShootableName_},
    {"CAMREL", xShootableCamRel},
    {"COLLRADIUS", xShootableCollRadius},
    {"COLLRADIUSVEC", xShootableCollRadiusVec},
    {"VULNERABLE", xShootableVulnerable},
    {"NOTVULNERABLE", xShootableNotVulnerable},
    {"VORTEX", xShootableVortex},
    {"BOSSVORTEX", xShootableVortex},
    {"FORCEFIELD", xShootableForceField},
    {"SPLINE", xShootableSpline},
    {"NORAYCAST", xShootableNoRayCast},
    {"RESPAWNTIME", xShootableRandomTimeMin_},
    {"SPAWNDELAY", xShootableSpawnDelay},
    {"LEGOTARGET", xShootableLegoTarget},
    {"WOBBLESCALE", xShootableWobbleScale},
    {"HEALTHPICKUP", xShootableHealthPickupChance_},
    {"PROGRESS", xShootableCritProgress},
    {"REFONLY", xShootableRefOnly},
    {"S2CLOOP", xShootableS2CLoop},
    {"ContactDamage", xShootableContactDamage},
    {"RESPAWNGOLDPUZZLE", xShootableRespawnGoldPuzzle},
    {0, 0},
};
