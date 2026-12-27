#include "lev.h"

extern "C" {
#include <string.h>
}

extern "C" {
#include "nustring.h"
#include "nufpar.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nuspecial.h"
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
}

#include "charsys/charbase.h"
#include "gamesys.h"
#include "support.h"
#include "scenemgr.h"
#include "WeaponManager.h"

extern "C" int sprintf(char *buffer, const char *format, ...);

/* game/creaturedata.cpp (PC 0x416540-0x419ac2; PS2: Bionicle.ps2/creaturedata.cpp): the creature
 * definitions. The config reader's callbacks fill a creaturedata_s from a creature's .txt;
 * CData is the table of them. The attack, move and move-animation function tables hold member
 * function pointers of Creature, formed while it is incomplete (16 bytes each, set by dynamic
 * initialisers), so they are defined after creature.h is included. */

/* player.h (through lev.h) now makes Creature complete first; keep the 16-byte form. */
#pragma pointers_to_members(full_generality, virtual_inheritance)
struct Creature;
struct ATTACKINFO;
typedef void (Creature::*AttackFn)(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags);
typedef void (Creature::*MovmentFn)();
typedef int (Creature::*MovmentAnimationFn)();

/* A config keyword's callbacks, with the function the creature gets (the PS2's
 * ATTACKFUNCNAMETOFUNC, MOVEFUNCNAMETOFUNC, MOVEANIMFUNCNAMETOFUNC). */
struct ATTACKFUNCNAMETOFUNC {
    char *name;
    AttackFn func;
};

struct MOVEFUNCNAMETOFUNC {
    char *name;
    MovmentFn func;
};

struct MOVEANIMFUNCNAMETOFUNC {
    char *name;
    MovmentAnimationFn func;
};

#include "creature.h"

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern float CALCPOW_0_1f;
extern NAMEID ColourList[18];
extern VARIPTR *ParseBufferPtr;
extern VARIPTR ParseBufferEnd;
void NuEmptyFolded();

#define LEV ((leveldata_s *)DAT_006509e8)

/* A copy of a member function pointer. */
struct MEMFN16 {
    int w[4];
};

/* Copies the member function pointer SRC into the int[4] field DST. cl's pointers to member of a
 * class not yet defined are 16 bytes, and the original copies them as such. The Itanium C++ ABI's
 * (Linux) are 8 bytes in a 0xc-byte table entry, so a 16-byte copy would read the next entry's
 * first bytes, or past a table's end: on Linux only the pointer is copied, and the rest of the
 * field is left as it was (the calls read the first 8 bytes; docs/linux.md 1.12). */
#ifdef _MSC_VER
#define MEMFN_COPY(dst, src) (*(MEMFN16 *)(dst) = *(MEMFN16 *)&(src))
#else
#define MEMFN_COPY(dst, src) memcpy((dst), &(src), sizeof(src))
#endif

struct INVULNERABLEDATA {
    float MaxAlpha;
    int PoiChannel;
};

typedef char SizeCheck_creaturedata[BH_LAYOUT32(sizeof(creaturedata_s) == 0x7a0) ? 1 : -1];
typedef char SizeCheck_attackdata[BH_LAYOUT32(sizeof(CREATUREATTACKDATA) == 0x38) ? 1 : -1];
typedef char SizeCheck_lookjoint[BH_LAYOUT32(sizeof(LOOKJOINTDATA) == 0x28) ? 1 : -1];
typedef char SizeCheck_subtarget[BH_LAYOUT32(sizeof(SUBTARGET) == 0x48) ? 1 : -1];
typedef char SizeCheck_collider[BH_LAYOUT32(sizeof(COLLIDERDATA) == 0x20) ? 1 : -1];
#ifdef _MSC_VER
typedef char SizeCheck_funcnametofunc[sizeof(ATTACKFUNCNAMETOFUNC) == 0x18 ? 1 : -1];
#else
/* The Itanium C++ ABI (Linux) has 8-byte pointers to member (cl's, for a class not yet
 * defined, make the entry 0x18). The tables are code, not file data or saves (docs/linux.md
 * 1.11). */
typedef char SizeCheck_funcnametofunc[BH_LAYOUT32(sizeof(ATTACKFUNCNAMETOFUNC) == 0xc) ? 1 : -1];
#endif
typedef char SizeCheck_creaturedatatab[BH_LAYOUT32(sizeof(CreatureData) == 0x190) ? 1 : -1];
typedef char check_Walk[BH_LAYOUT32((int)&((creaturedata_s *)0)->WALKSPEED == 0x18) ? 1 : -1];
typedef char check_Flags[BH_LAYOUT32((int)&((creaturedata_s *)0)->IsBoss == 0x2a8) ? 1 : -1];
typedef char check_Friendly[BH_LAYOUT32((int)&((creaturedata_s *)0)->IsFriendly == 0x2b0) ? 1 : -1];
typedef char check_Rigid[BH_LAYOUT32((int)&((creaturedata_s *)0)->RigidExplosionName == 0x2b8) ? 1 : -1];
typedef char check_Shield[BH_LAYOUT32((int)&((creaturedata_s *)0)->ShieldVFX == 0x2d0) ? 1 : -1];
typedef char check_Anims[BH_LAYOUT32((int)&((creaturedata_s *)0)->Anims == 0x30c) ? 1 : -1];
typedef char check_Jumps[BH_LAYOUT32((int)&((creaturedata_s *)0)->Jumps == 0x474) ? 1 : -1];
typedef char check_Attacks[BH_LAYOUT32((int)&((creaturedata_s *)0)->Attacks == 0x570) ? 1 : -1];
typedef char check_Charge[BH_LAYOUT32((int)&((creaturedata_s *)0)->ChargeAttack == 0x730) ? 1 : -1];
typedef char check_Glass[BH_LAYOUT32((int)&((creaturedata_s *)0)->GlassFadeTime == 0x750) ? 1 : -1];
typedef char check_MoveFn[BH_LAYOUT32((int)&((creaturedata_s *)0)->MoveFn == 0x760) ? 1 : -1];
typedef char check_Remap[BH_LAYOUT32((int)&((creaturedata_s *)0)->DiffRemapIndxA == 0x788) ? 1 : -1];
typedef char check_BossContact[BH_LAYOUT32((int)&((creaturedata_s *)0)->BossContactDamage == 0x798) ? 1 : -1];

// GLOBAL: BIONICLE 0x5f9d08
int CreatureConsoleId = -1;

// GLOBAL: BIONICLE 0x5f9d10
CREATUREANIMINFO CreatureData::m_Anims[21] = {
    {"none", 0},
    {"idle", 0},
    // STRING: BIONICLE 0x5c8138
    {"walk", 0},
    // STRING: BIONICLE 0x5c8fd8
    {"walk_backwards", 0},
    // STRING: BIONICLE 0x5c8580
    {"run", 0},
    // STRING: BIONICLE 0x5c8fc8
    {"run_backwards", 0},
    // STRING: BIONICLE 0x5c8034
    {"strafe_left", 0},
    // STRING: BIONICLE 0x5c7f98
    {"strafe_right", 0},
    // STRING: BIONICLE 0x5c8fc0
    {"defend", 3},
    // STRING: BIONICLE 0x5c8fbc
    {"hit", 2},
    // STRING: BIONICLE 0x5c883c
    {"death", 4},
    {"attack", 1},
    // STRING: BIONICLE 0x5c7ef8
    {"climb", 1},
    // STRING: BIONICLE 0x5c8fb4
    {"fall", 1},
    // STRING: BIONICLE 0x5c8fa8
    {"turn_right", 0},
    // STRING: BIONICLE 0x5c8f9c
    {"turn_left", 0},
    // STRING: BIONICLE 0x5c8f8c
    {"jump_forward", 1},
    // STRING: BIONICLE 0x5c8f80
    {"jump_back", 1},
    // STRING: BIONICLE 0x5c8f74
    {"jump_left", 1},
    // STRING: BIONICLE 0x5c8f68
    {"jump_right", 1},
    // STRING: BIONICLE 0x5c8f58
    {"constraction", 4},
};

// GLOBAL: BIONICLE 0x5f9db8
static char *m_PoiNames[3] = {
    "none",
    // STRING: BIONICLE 0x5c8f50
    "weapon1",
    // STRING: BIONICLE 0x5c8f48
    "head",
};

// GLOBAL: BIONICLE 0x5f9dc4
static char *m_JointNames[3] = {
    "none",
    // STRING: BIONICLE 0x5c8f40
    "chest",
    "head",
};

static void xInclude(NUFPAR *Fp);
static void xCharacter(NUFPAR *Fp);
static void xWalkSpeed(NUFPAR *Fp);
static void xRunSpeed(NUFPAR *Fp);
static void xChargeSpeed(NUFPAR *Fp);
static void xFlyingSpeed(NUFPAR *Fp);
static void xTurnSpeed(NUFPAR *Fp);
static void xViewAngle(NUFPAR *Fp);
static void xViewRange(NUFPAR *Fp);
static void xHearDistance(NUFPAR *Fp);
static void xMaxViewheight(NUFPAR *Fp);
static void xMinViewheight(NUFPAR *Fp);
static void xMinRange(NUFPAR *Fp);
static void xMaxRange(NUFPAR *Fp);
static void xShortRange(NUFPAR *Fp);
static void xLongRange(NUFPAR *Fp);
static void xRadius(NUFPAR *Fp);
static void xPushPriority(NUFPAR *Fp);
static void xMass(NUFPAR *Fp);
static void xScale(NUFPAR *Fp);
static void xYOffset(NUFPAR *Fp);
static void xVengeance(NUFPAR *Fp);
static void xSubTargetName(NUFPAR *Fp);
static void xSubTargetRadius(NUFPAR *Fp);
static void xSubTargetYScale(NUFPAR *Fp);
static void xSubTargetHealth(NUFPAR *Fp);
static void xSubTargetMaxShotDamage(NUFPAR *Fp);
static void xSubTargetMtlId(NUFPAR *Fp);
static void xSubTargetSetMessage(NUFPAR *Fp);
static void xSubTargetIncMessage(NUFPAR *Fp);
static void xSubTargetDecMessage(NUFPAR *Fp);
static void xSubTargetScriptState(NUFPAR *Fp);
static void xSubTargetDamageMul(NUFPAR *Fp);
static void xSubTargetHitAnim(NUFPAR *Fp);
static void xSubTargetDeathAnim(NUFPAR *Fp);
static void xSubTarget(NUFPAR *Fp);
static void xColliderName(NUFPAR *Fp);
static void xColliderRadius(NUFPAR *Fp);
static void xColliderYScale(NUFPAR *Fp);
static void xColliderContactDamage(NUFPAR *Fp);
static void xCollider(NUFPAR *Fp);
static void xLookJointName(NUFPAR *Fp);
static void xLookJointLookX(NUFPAR *Fp);
static void xLookJointLookY(NUFPAR *Fp);
static void xLookJointSeekX(NUFPAR *Fp);
static void xLookJointSeekY(NUFPAR *Fp);
static void xLookJointBaseX(NUFPAR *Fp);
static void xLookJointBaseY(NUFPAR *Fp);
static void xLookJointType(NUFPAR *Fp);
static void xLookJointAnimFlag(NUFPAR *Fp);
static void xLookJointAng(NUFPAR *Fp);
static void xLookJoint(NUFPAR *Fp);
static void xHealth(NUFPAR *Fp);
static void xInvulnerability(NUFPAR *Fp);
static void xDieWait(NUFPAR *Fp);
static void xResurection(NUFPAR *Fp);
static void xVsElemental(NUFPAR *Fp);
static void xCharWallStuff(NUFPAR *Fp);
static void xEdgeCollision(NUFPAR *Fp);
static void xTargetHeight(NUFPAR *Fp);
static void xTerrainMode(NUFPAR *Fp);
static void xSuspendDist(NUFPAR *Fp);
static void xNoShockwaveImpulse(NUFPAR *Fp);
static void xAbilityTarget(NUFPAR *Fp);
static void xAutoConstractOffPath(NUFPAR *Fp);
static void xGoldFreeze(NUFPAR *Fp);
static void xGoldDamage(NUFPAR *Fp);
static void xFxBright(NUFPAR *Fp);
static void xPriority(NUFPAR *Fp);
static void xFriendly(NUFPAR *Fp);
static void xBossMask(NUFPAR *Fp);
static void xHitDelay(NUFPAR *Fp);
static void xEndCreature(NUFPAR *Fp);
static void xFootstepSFX(NUFPAR *Fp);
static void xAttack(NUFPAR *Fp);
static void xAttackFunc(NUFPAR *Fp);
static void xAttackAnim(NUFPAR *Fp);
static void xAttackAnimSet(NUFPAR *Fp);
static void xAttackBullet(NUFPAR *Fp);
static void xAttackAccuracy(NUFPAR *Fp);
static void xAttackCycle(NUFPAR *Fp);
static void xAttackReload(NUFPAR *Fp);
static void xAttackDuration(NUFPAR *Fp);
static void xAttackNumShots(NUFPAR *Fp);
static void xChargeAttack(NUFPAR *Fp);
static void xChargeAttackAnim(NUFPAR *Fp);
static void xChargeAttackRange(NUFPAR *Fp);
static void xChargeAttackPauseTime(NUFPAR *Fp);
static void xChargeAttackScaleAnim(NUFPAR *Fp);
static void xChargeAttackDamage(NUFPAR *Fp);
static void xChargeAttackShake(NUFPAR *Fp);
static void xGlass(NUFPAR *Fp);
static void xJumpAnim(NUFPAR *Fp);
static void xHitAnim(NUFPAR *Fp);
static void xHitAnimState(NUFPAR *Fp);
static void xHitAnimSet(NUFPAR *Fp);
static void xHitWeight(NUFPAR *Fp);
static void xHitDamage(NUFPAR *Fp);
static void xDeathAnim(NUFPAR *Fp);
static void xDeathAnimState(NUFPAR *Fp);
static void xDeathFallAnim(NUFPAR *Fp);
static void xDeathAnimSet(NUFPAR *Fp);
static void xDeathWeight(NUFPAR *Fp);
static void xDeathStart(NUFPAR *Fp);
static void xDeathEnd(NUFPAR *Fp);
static void xDeathDamage(NUFPAR *Fp);
static void xMove(NUFPAR *Fp);
static void xMoveAnim(NUFPAR *Fp);
static void xHealthPickup(NUFPAR *Fp);
static void xLegoPickups(NUFPAR *Fp);
static void xLegoRigidParts(NUFPAR *Fp);
static void xZamorspheres(NUFPAR *Fp);
static void xBossKamikazee(NUFPAR *Fp);
static void xMask(NUFPAR *Fp);
static void xBossIcon(NUFPAR *Fp);
static void xNoShadow(NUFPAR *Fp);
static void xBossContactDamage(NUFPAR *Fp);
static void xLegoParts(NUFPAR *Fp);
static void xShieldVFX(NUFPAR *Fp);
static void xShieldHitVFX(NUFPAR *Fp);
static void xDeathVFX(NUFPAR *Fp);
static void xDeathSFX(NUFPAR *Fp);
static void xHitSFX(NUFPAR *Fp);
static void xMutterSFX(NUFPAR *Fp);
static void xBounceSFX(NUFPAR *Fp);
static void xNumCutscene(NUFPAR *Fp);
static void xCutScene(NUFPAR *Fp);
static void xEndAppData(NUFPAR *Fp, void *ctx);
static void xAttachSound(NUFPAR *Fp, void *ctx);

/* The parser's state: the cutscene being read, the sounds the character attaches, and what
 * the section being read is filling in. */
// GLOBAL: BIONICLE 0x648968
static int parCDataCS;

// GLOBAL: BIONICLE 0x648970
static short CreatureSFX[32];

// GLOBAL: BIONICLE 0x6489b0
CreatureData *CreatureData::m_ParThis;

// GLOBAL: BIONICLE 0x6489b4
static int NumCreatureSFX;

// GLOBAL: BIONICLE 0x6489b8
int CreatureData::ms_iQuitParser;

// GLOBAL: BIONICLE 0x6489bc
static creaturedata_s *parCData;

// GLOBAL: BIONICLE 0x6489c0
static SUBTARGET *parSubTarget;

// GLOBAL: BIONICLE 0x6489c4
static COLLIDERDATA *parCollider;

// GLOBAL: BIONICLE 0x6489c8
static CREATUREATTACKDATA *parAttack;

// GLOBAL: BIONICLE 0x6489cc
static CHARGEATTACKDATA *parChargeAttack;

// GLOBAL: BIONICLE 0x6489d0
static LOOKJOINTDATA *parLookJoint;

// GLOBAL: BIONICLE 0x6489d4
static HITANIM *parHitAnim;

// GLOBAL: BIONICLE 0x6489d8
static DEATHANIM *parDeathAnim;

// GLOBAL: BIONICLE 0x6489e0
CreatureData CData;

// GLOBAL: BIONICLE 0x5f9dd0
static NUFPCOMJMP char_tab[3] = {
    {"INCLUDE", xInclude},
    // STRING: BIONICLE 0x5c8f34
    {"CREATURE", CreatureData::xCreature},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5f9de8
static NUFPCOMJMP creat_tab[75] = {
    {"INCLUDE", readcfgInclude},
    // STRING: BIONICLE 0x5c7a54
    {"CHARACTER", xCharacter},
    // STRING: BIONICLE 0x5c8f28
    {"WALKSPEED", xWalkSpeed},
    // STRING: BIONICLE 0x5c8f1c
    {"RUNSPEED", xRunSpeed},
    // STRING: BIONICLE 0x5c8f10
    {"CHARGESPEED", xChargeSpeed},
    // STRING: BIONICLE 0x5c8f04
    {"FLYINGSPEED", xFlyingSpeed},
    // STRING: BIONICLE 0x5c8ef8
    {"TURNSPEED", xTurnSpeed},
    // STRING: BIONICLE 0x5c8eec
    {"VIEWANGLE", xViewAngle},
    // STRING: BIONICLE 0x5c8ee0
    {"VIEWRANGE", xViewRange},
    // STRING: BIONICLE 0x5c8ed0
    {"HEARDISTANCE", xHearDistance},
    // STRING: BIONICLE 0x5c8ec0
    {"MAXVIEWHEIGHT", xMaxViewheight},
    // STRING: BIONICLE 0x5c8eb0
    {"MINVIEWHEIGHT", xMinViewheight},
    // STRING: BIONICLE 0x5c8ea4
    {"MINRANGE", xMinRange},
    // STRING: BIONICLE 0x5c8e98
    {"MAXRANGE", xMaxRange},
    // STRING: BIONICLE 0x5c8e8c
    {"SHORTRANGE", xShortRange},
    // STRING: BIONICLE 0x5c8e80
    {"LONGRANGE", xLongRange},
    // STRING: BIONICLE 0x5c8e78
    {"RADIUS", xRadius},
    // STRING: BIONICLE 0x5c8e68
    {"PUSHPRIORITY", xPushPriority},
    // STRING: BIONICLE 0x5c8e60
    {"MASS", xMass},
    {"SCALE", xScale},
    // STRING: BIONICLE 0x5c8e4c
    {"FOOTSTEPSFX", xFootstepSFX},
    // STRING: BIONICLE 0x5c8e40
    {"VENGEANCE", xVengeance},
    // STRING: BIONICLE 0x5c8e34
    {"SUBTARGET", xSubTarget},
    // STRING: BIONICLE 0x5c8e28
    {"COLLIDER", xCollider},
    // STRING: BIONICLE 0x5c8e1c
    {"LOOKJOINT", xLookJoint},
    // STRING: BIONICLE 0x5c8e14
    {"YOFFSET", xYOffset},
    {"HEALTH", xHealth},
    // STRING: BIONICLE 0x5c8dfc
    {"INVULNERABILITY", xInvulnerability},
    // STRING: BIONICLE 0x5c8df4
    {"DIEWAIT", xDieWait},
    // STRING: BIONICLE 0x5c8de8
    {"RESURECTION", xResurection},
    // STRING: BIONICLE 0x5c8dd8
    {"VS_ELEMENTAL", xVsElemental},
    // STRING: BIONICLE 0x5c8dc8
    {"CHARWALLSTUFF", xCharWallStuff},
    // STRING: BIONICLE 0x5c8dbc
    {"LEGOPARTS", xLegoParts},
    // STRING: BIONICLE 0x5c8db0
    {"LEGOPICKUPS", xLegoPickups},
    // STRING: BIONICLE 0x5c8da0
    {"HEALTHPICKUP", xHealthPickup},
    // STRING: BIONICLE 0x5c8d90
    {"LEGORIGIDPARTS", xLegoRigidParts},
    // STRING: BIONICLE 0x5c8d80
    {"ZAMORSPHERES", xZamorspheres},
    // STRING: BIONICLE 0x5c8d74
    {"SPAWNMASK", xMask},
    // STRING: BIONICLE 0x5c8d64
    {"BOSSKAMIKAZEE", xBossKamikazee},
    // STRING: BIONICLE 0x5c8d58
    {"SHIELDVFX", xShieldVFX},
    // STRING: BIONICLE 0x5c8d48
    {"SHIELDHITVFX", xShieldHitVFX},
    // STRING: BIONICLE 0x5c8d3c
    {"DEATHVFX", xDeathVFX},
    // STRING: BIONICLE 0x5c8d30
    {"DEATHSFX", xDeathSFX},
    // STRING: BIONICLE 0x5c8d28
    {"HITSFX", xHitSFX},
    // STRING: BIONICLE 0x5c8d1c
    {"MUTTERSFX", xMutterSFX},
    {"BOUNCESFX", xBounceSFX},
    // STRING: BIONICLE 0x5c7788
    {"NUMCUTSCENES", xNumCutscene},
    // STRING: BIONICLE 0x5c777c
    {"CUTSCENE", xCutScene},
    // STRING: BIONICLE 0x5c8d08
    {"ATTACK", xAttack},
    // STRING: BIONICLE 0x5c8cf8
    {"CHARGEATTACK", xChargeAttack},
    // STRING: BIONICLE 0x5c8cf0
    {"GLASS", xGlass},
    // STRING: BIONICLE 0x5c8ce4
    {"JUMPANIM", xJumpAnim},
    // STRING: BIONICLE 0x5c8cdc
    {"HITANIM", xHitAnim},
    // STRING: BIONICLE 0x5c8cd0
    {"DEATHANIM", xDeathAnim},
    // STRING: BIONICLE 0x5c8cc8
    {"MOVE", xMove},
    // STRING: BIONICLE 0x5c8cbc
    {"MOVEANIM", xMoveAnim},
    // STRING: BIONICLE 0x5c8cac
    {"EDGECOLLISION", xEdgeCollision},
    // STRING: BIONICLE 0x5c8c9c
    {"TARGETHEIGHT", xTargetHeight},
    // STRING: BIONICLE 0x5c8c90
    {"TERRAINMODE", xTerrainMode},
    // STRING: BIONICLE 0x5c8c84
    {"SUSPENDDIST", xSuspendDist},
    // STRING: BIONICLE 0x5c8c70
    {"NOSHOCKWAVEIMPULSE", xNoShockwaveImpulse},
    // STRING: BIONICLE 0x5c8c60
    {"ABILITYTARGET", xAbilityTarget},
    // STRING: BIONICLE 0x5c8c48
    {"AUTOCONSTRACTOFFPATH", xAutoConstractOffPath},
    // STRING: BIONICLE 0x5c8c3c
    {"GOLDFREEZE", xGoldFreeze},
    // STRING: BIONICLE 0x5c8c30
    {"GOLDDAMAGE", xGoldDamage},
    // STRING: BIONICLE 0x5c8c24
    {"FxBright", xFxBright},
    // STRING: BIONICLE 0x5c8c18
    {"Priority", xPriority},
    // STRING: BIONICLE 0x5c8c0c
    {"HitDelay", xHitDelay},
    // STRING: BIONICLE 0x5c8c00
    {"BossIcon", xBossIcon},
    // STRING: BIONICLE 0x5c8bf4
    {"NoShadow", xNoShadow},
    // STRING: BIONICLE 0x5c8be0
    {"BossContactDamage", xBossContactDamage},
    // STRING: BIONICLE 0x5c8bd4
    {"BossMask", xBossMask},
    // STRING: BIONICLE 0x5c8bc8
    {"Friendly", xFriendly},
    // STRING: BIONICLE 0x5c8bbc
    {"ENDCREATURE", xEndCreature},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa040
static int ATTACKFUNCNAMETOFUNCSIZE = 3;

// GLOBAL: BIONICLE 0x5fa044
static int MOVEFUNCNAMETOFUNCSIZE = 4;

// GLOBAL: BIONICLE 0x5fa048
static int MOVEANIMFUNCNAMETOFUNCSIZE = 3;

// GLOBAL: BIONICLE 0x5fa050
static NUFPCOMJMP subtarget_tab[14] = {
    {"NAME", xSubTargetName},
    {"RADIUS", xSubTargetRadius},
    // STRING: BIONICLE 0x5c8b80
    {"YSCALE", xSubTargetYScale},
    {"HEALTH", xSubTargetHealth},
    // STRING: BIONICLE 0x5c8b70
    {"MAXSHOTDAMAGE", xSubTargetMaxShotDamage},
    // STRING: BIONICLE 0x5c8b68
    {"MTLID", xSubTargetMtlId},
    // STRING: BIONICLE 0x5c8b5c
    {"SETMESSAGE", xSubTargetSetMessage},
    // STRING: BIONICLE 0x5c8b50
    {"INCMESSAGE", xSubTargetIncMessage},
    // STRING: BIONICLE 0x5c8b44
    {"DECMESSAGE", xSubTargetDecMessage},
    // STRING: BIONICLE 0x5c8b3c
    {"SCRIPT", xSubTargetScriptState},
    // STRING: BIONICLE 0x5c8b30
    {"DAMAGEMUL", xSubTargetDamageMul},
    {"HITANIM", xSubTargetHitAnim},
    {"DEATHANIM", xSubTargetDeathAnim},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa0c0
static NUFPCOMJMP colliderdata_tab[5] = {
    {"NAME", xColliderName},
    {"RADIUS", xColliderRadius},
    {"YSCALE", xColliderYScale},
    // STRING: BIONICLE 0x5c8b20
    {"CONTACTDAMAGE", xColliderContactDamage},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa0e8
static NUFPCOMJMP lookjoint_tab[11] = {
    // STRING: BIONICLE 0x5c8b18
    {"JOINT", xLookJointName},
    // STRING: BIONICLE 0x5c8b10
    {"LOOKX", xLookJointLookX},
    // STRING: BIONICLE 0x5c8b08
    {"LOOKY", xLookJointLookY},
    // STRING: BIONICLE 0x5c8b00
    {"SEEKX", xLookJointSeekX},
    // STRING: BIONICLE 0x5c8af8
    {"SEEKY", xLookJointSeekY},
    // STRING: BIONICLE 0x5c8af0
    {"BASEX", xLookJointBaseX},
    // STRING: BIONICLE 0x5c8ae8
    {"BASEY", xLookJointBaseY},
    {"TYPE", xLookJointType},
    // STRING: BIONICLE 0x5c8ad4
    {"ANIMFLAG", xLookJointAnimFlag},
    // STRING: BIONICLE 0x5c8ad0
    {"ANG", xLookJointAng},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa140
static NUFPCOMJMP attack_tab[11] = {
    // STRING: BIONICLE 0x5c8ac8
    {"FUNC", xAttackFunc},
    {"ANIM", xAttackAnim},
    // STRING: BIONICLE 0x5c8ab8
    {"ANIMSET", xAttackAnimSet},
    {"BULLET", xAttackBullet},
    // STRING: BIONICLE 0x5c8aa4
    {"ACCURACY", xAttackAccuracy},
    {"RATE", xAttackCycle},
    // STRING: BIONICLE 0x5c8a94
    {"CYCLE", xAttackCycle},
    // STRING: BIONICLE 0x5c8a8c
    {"RELOAD", xAttackReload},
    // STRING: BIONICLE 0x5c8a80
    {"DURATION", xAttackDuration},
    // STRING: BIONICLE 0x5c8a74
    {"NUMSHOTS", xAttackNumShots},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa198
static NUFPCOMJMP chargeattack_tab[7] = {
    {"ANIM", xChargeAttackAnim},
    {"RANGE", xChargeAttackRange},
    // STRING: BIONICLE 0x5c8a60
    {"PAUSETIME", xChargeAttackPauseTime},
    // STRING: BIONICLE 0x5c8a54
    {"SCALEANIM", xChargeAttackScaleAnim},
    {"DAMAGE", xChargeAttackDamage},
    // STRING: BIONICLE 0x5c8a44
    {"SHAKE", xChargeAttackShake},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa1d0
static NUFPCOMJMP hit_tab[5] = {
    {"ANIM", xHitAnimState},
    // STRING: BIONICLE 0x5c8a40
    {"SET", xHitAnimSet},
    // STRING: BIONICLE 0x5c8a38
    {"WEIGHT", xHitWeight},
    {"DAMAGE", xHitDamage},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa1f8
static NUFPCOMJMP death_tab[8] = {
    {"ANIM", xDeathAnimState},
    // STRING: BIONICLE 0x5c8a2c
    {"FALLANIM", xDeathFallAnim},
    {"SET", xDeathAnimSet},
    {"WEIGHT", xDeathWeight},
    {"MIN", xDeathStart},
    // STRING: BIONICLE 0x5c8a24
    {"MAX", xDeathEnd},
    {"DAMAGE", xDeathDamage},
    {0, 0},
};

// GLOBAL: BIONICLE 0x5fa238
static NUFPCOMJMPCTX appdata_jmptab[3] = {
    // STRING: BIONICLE 0x5c8a18
    {"ENDAPPDATA", xEndAppData},
    // STRING: BIONICLE 0x5c8a0c
    {"ATTACHSOUND", xAttachSound},
    {0, 0},
};

/* The functions the config can pick for an attack, a move and a move animation (the unnamed
 * members are the PC's names for the PS2's DefaultMove and friends). */
// GLOBAL: BIONICLE 0x5fa250
static MOVEANIMFUNCNAMETOFUNC MoveAnimFuncs[3] = {
    // STRING: BIONICLE 0x5c8b90
    {"DefaultMoveAnim", &Creature::DefaultMoveAnim},
    // STRING: BIONICLE 0x5c91e4
    {"NidhikiMoveAnim", &Creature::NidhikiMoveAnim},
    // STRING: BIONICLE 0x5c91d4
    {"RoodakaMoveAnim", &Creature::RoodakaMoveAnim},
};

// GLOBAL: BIONICLE 0x5fa298
static ATTACKFUNCNAMETOFUNC attackFuncs[3] = {
    // STRING: BIONICLE 0x5c8bac
    {"DefaultAttack", &Creature::DefaultAttack},
    // STRING: BIONICLE 0x5c91a8
    {"SweapAttack", &Creature::SweepAttack},
    // STRING: BIONICLE 0x5c919c
    {"SweepAttack", &Creature::SweepAttack},
};

// GLOBAL: BIONICLE 0x5fa2e0
static MOVEFUNCNAMETOFUNC MoveFuncs[4] = {
    // STRING: BIONICLE 0x5c8ba0
    {"DefaultMove", &Creature::NewDefaultMove},
    // STRING: BIONICLE 0x5c91cc
    {"NewMove", &Creature::NewDefaultMove},
    // STRING: BIONICLE 0x5c91c0
    {"NidhikiMove", &Creature::NidhikiMove},
    {"RoodakaMove", &Creature::RoodakaMove},
};

/* The point-of-interest channels: each hands its data to the creature (Data). */
// FUNCTION: BIONICLE 0x416540
void Creature::PoiAttackCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiAttack(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416560
void Creature::PoiAttackMidPtCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiAttackMidPt(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416580
void Creature::PoiAttackSrcCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiAttackSrc(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x4165a0
void Creature::PoiTargetCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiTarget(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x4165c0
void Creature::PoiColliderCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiCollider(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x4165e0
void Creature::PoiTurnCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiTurn(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416600
void Creature::PoiObjectCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiObject(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416620
void Creature::PoiIncMessageCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiIncMessage(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416640
void Creature::PoiAbilityHaloCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiAbilityHalo(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416660
void Creature::PoiCameraShakeCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiCameraShake(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x416680
void Creature::PoiAttachmentCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->PoiAttachment(lmtx, poi);
    }
}

// FUNCTION: BIONICLE 0x4166a0
void Creature::SetInvulnerabilityCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->SetInvulnerability(poi, lmtx);
    }
}

// FUNCTION: BIONICLE 0x4166c0
void Creature::SetShieldEffectCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->SetShieldEffect(poi, lmtx);
    }
}

// FUNCTION: BIONICLE 0x4166e0
void Creature::SetDoDamageCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi) {
    if (Data != NULL) {
        ((Creature *)Data)->ContactDamage = (POIDODAMAGEDATA *)poi->data;
    }
}

// FUNCTION: BIONICLE 0x416700
int CreatureData::ReadCData(char *name) {
    NUFPAR *fp;

    m_ParThis = this;
    fp = NuFParCreate(name);
    if (fp != NULL) {
        NuFParPushCom(fp, char_tab);
        while (NuFParGetLine(fp) != 0) {
            NuFParGetWord(fp);
            NuFParInterpretWord(fp);
        }
        NuFParDestroy(fp);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x416770
static void xInclude(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    NuFParSuspend(Fp);
    CreatureData::m_ParThis->ReadCData(Fp->wbuff);
    NuFParResume(Fp);
}

// FUNCTION: BIONICLE 0x4167b0
void CreatureData::xCreature(NUFPAR *Fp) {
    creaturedata_s *cd;

    parCDataCS = 0;
    if (0 > CreatureConsoleId) {
        CreatureConsoleId = -1;
    }
    cd = (creaturedata_s *)AllocMem16(sizeof(creaturedata_s));
    memset(cd, 0, sizeof(creaturedata_s));
    CreatureData::m_ParThis->m_CData[CreatureData::m_ParThis->m_NumCData] = cd;
    CreatureData::m_ParThis->m_CData[CreatureData::m_ParThis->m_NumCData]->id = CreatureData::m_ParThis->m_NumCData;
    CreatureData::m_ParThis->m_NumCData++;
    cd->name = "default";
    cd->CharDef = NULL;
    cd->DiffRemapIndxA = -1;
    cd->DiffRemapIndxB = -1;
    cd->WALKSPEED = 2.0f;
    cd->RUNSPEED = 4.0f;
    cd->CHARGESPEED = 12.0f;
    cd->FLYINGSPEED = 8.0f;
    cd->TURNSPEED = 32768.0f;
    cd->VIEWANGLE = 0x8000;
    cd->COSVIEWANGLE = NU_COS_LUT(0x8000);
    cd->VIEWDISTANCE2 = 10000.0f;
    cd->HEARDISTANCE = 50.0f;
    cd->MIN_VIEWHEIGHT = -10.0f;
    cd->MINRANGE = 5.0f;
    cd->LONGRANGE = 25.0f;
    cd->PUSHPRIORITY = 0;
    cd->MASS = 40.0f;
    cd->VENGEANCE = 0.5f;
    cd->HEALTH = 100;
    cd->INVULNERABILITY = 0;
    cd->RigidExplosionId = -1;
    cd->SUSPENDDIST = 50.0f;
    cd->SUSPENDDIST2SQR = 10000.0f;
    cd->RESUMEDIST = 45.0f;
    cd->RESUMEDIST2SQR = 8100.0f;
    cd->TERRAINMODE = 1;
    cd->HITDELAYTIME = 2.0f;
    cd->MAX_VIEWHEIGHT = 10.0f;
    cd->SHORTRANGE = 10.0f;
    cd->DIEWAIT[0] = 10.0f;
    cd->MAXRANGE = 100.0f;
    cd->DIEWAIT[1] = 10.0f;
    cd->VIEWDISTANCE = 100.0f;
    cd->RADIUS = 1.0f;
    cd->SCALE = 1.0f;
    cd->FXBRIGHT = 1.0f;
    cd->HEARDISTANCE2 = 2500.0f;
    cd->SUSPENDDISTSQR = 2500.0f;
    int i;
    for (i = 0; i < 4; i++) {
        cd->LookJoints[i].InitialSeekY = &CALCPOW_0_1f;
        cd->LookJoints[i].InitialSeekX = &CALCPOW_0_1f;
    }
    parCData = cd;
    for (i = 0; i < 11; i++) {
        cd->SfxIdFootSteps[i] = -1;
    }
    for (i = 0; i < 16; i++) {
        cd->VS_ELEMENTAL[i] = 1.0f;
    }
    cd->ChargeAttack.Anim1 = -1;
    cd->ChargeAttack.Anim2 = -1;
    MEMFN_COPY(cd->MoveFn, MoveFuncs[0].func);
    MEMFN_COPY(cd->MoveAnimFn, MoveAnimFuncs[0].func);
    cd->ShieldPoi = -1;
    NuFParPushCom(Fp, creat_tab);
    NumCreatureSFX = 0;
}

// FUNCTION: BIONICLE 0x416a80
static void xCharacter(NUFPAR *Fp) {
    CHARDEF *cd;
    VARIPTR *ptr;
    VARIPTR end;

    ptr = NULL;
    end.intaddr = 0;
    NuFParGetWord(Fp);
    cd = charbaseDefineCharacterByName(Fp, Fp->wbuff, ptr, end);
    parCData->name = cd->text_base + cd->name;
    parCData->CharDef = cd;
}

// FUNCTION: BIONICLE 0x416ac0
static void xWalkSpeed(NUFPAR *Fp) {
    parCData->WALKSPEED = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416ae0
static void xRunSpeed(NUFPAR *Fp) {
    parCData->RUNSPEED = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416b00
static void xChargeSpeed(NUFPAR *Fp) {
    parCData->CHARGESPEED = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416b20
static void xFlyingSpeed(NUFPAR *Fp) {
    parCData->FLYINGSPEED = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416b40
static void xTurnSpeed(NUFPAR *Fp) {
    parCData->TURNSPEED = (float)(int)(NuFParGetFloat(Fp) * 182.04445f);
}

// FUNCTION: BIONICLE 0x416b70
static void xViewAngle(NUFPAR *Fp) {
    parCData->VIEWANGLE = (int)(NuFParGetFloat(Fp) * 182.04445f);
    parCData->COSVIEWANGLE = NU_COS_LUT(parCData->VIEWANGLE);
}

// FUNCTION: BIONICLE 0x416bb0
static void xViewRange(NUFPAR *Fp) {
    float f;

    f = NuFParGetFloat(Fp);
    parCData->VIEWDISTANCE = f;
    parCData->VIEWDISTANCE2 = f * f;
}

// FUNCTION: BIONICLE 0x416be0
static void xHearDistance(NUFPAR *Fp) {
    float f;

    f = NuFParGetFloat(Fp);
    parCData->HEARDISTANCE = f;
    parCData->HEARDISTANCE2 = f * f;
}

// FUNCTION: BIONICLE 0x416c10
static void xMaxViewheight(NUFPAR *Fp) {
    parCData->MAX_VIEWHEIGHT = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416c30
static void xMinViewheight(NUFPAR *Fp) {
    parCData->MIN_VIEWHEIGHT = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416c50
static void xMinRange(NUFPAR *Fp) {
    parCData->MINRANGE = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416c70
static void xMaxRange(NUFPAR *Fp) {
    parCData->MAXRANGE = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416c90
static void xShortRange(NUFPAR *Fp) {
    parCData->SHORTRANGE = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416cb0
static void xLongRange(NUFPAR *Fp) {
    parCData->LONGRANGE = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416cd0
static void xRadius(NUFPAR *Fp) {
    parCData->RADIUS = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416cf0
static void xPushPriority(NUFPAR *Fp) {
    parCData->PUSHPRIORITY = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x416d10
static void xMass(NUFPAR *Fp) {
    parCData->MASS = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416d30
static void xScale(NUFPAR *Fp) {
    parCData->SCALE = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416d50
static void xYOffset(NUFPAR *Fp) {
    parCData->YOFFSET = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416d70
static void xVengeance(NUFPAR *Fp) {
    parCData->VENGEANCE = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416d90
static void xSubTargetName(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x416dd0
static void xSubTargetRadius(NUFPAR *Fp) {
    parSubTarget->Radius = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416df0
static void xSubTargetYScale(NUFPAR *Fp) {
    parSubTarget->YScale = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416e10
static void xSubTargetHealth(NUFPAR *Fp) {
    parSubTarget->InitialHealth = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x416e30
static void xSubTargetMaxShotDamage(NUFPAR *Fp) {
    parSubTarget->MaxShotDamage = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x416e50
static void xSubTargetMtlId(NUFPAR *Fp) {
    int *n;

    n = &parSubTarget->NumMtlIds;
    parSubTarget->MtlIds[*n] = NuFParGetInt(Fp);
    (*n)++;
}

// FUNCTION: BIONICLE 0x416e80
static void xSubTargetSetMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    parSubTarget->MessageMode = 0;
    parSubTarget->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416ed0
static void xSubTargetIncMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    parSubTarget->MessageMode = 1;
    parSubTarget->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416f20
static void xSubTargetDecMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    parSubTarget->MessageMode = -1;
    parSubTarget->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416f70
static void xSubTargetScriptState(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->ScriptState = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    parSubTarget->ScriptHealthDrop = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x416fc0
static void xSubTargetDamageMul(NUFPAR *Fp) {
    parSubTarget->DamageMultiplyer = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x416fe0
static void xSubTargetHitAnim(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->HitAnim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x417020
static void xSubTargetDeathAnim(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSubTarget->DeathAnim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x417060
static void xSubTarget(NUFPAR *Fp) {
    if (parCData->SubTargets == NULL) {
        parCData->SubTargets = (SUBTARGET *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
        ParseBufferPtr->intaddr += 10 * sizeof(SUBTARGET);
        memset(parCData->SubTargets, 0, 10 * sizeof(SUBTARGET));
    }
    parSubTarget = &parCData->SubTargets[parCData->NumSubTargets++];
    parSubTarget->Radius = 1.0f;
    parSubTarget->YScale = 1.0f;
    parSubTarget->DamageMultiplyer = 1.0f;
    parSubTarget->Name = "none";
    parSubTarget->HitAnim = -1;
    parSubTarget->DeathAnim = -1;
    parSubTarget->ScriptState = NULL;
    NuFParPushCom(Fp, subtarget_tab);
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        NuFParInterpretWord(Fp);
        NuFParGetWord(Fp);
    }
    NuFParPopCom(Fp);
    parSubTarget = NULL;
}

// FUNCTION: BIONICLE 0x417150
static void xColliderName(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCollider->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x417190
static void xColliderRadius(NUFPAR *Fp) {
    parCollider->Radius = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4171b0
static void xColliderYScale(NUFPAR *Fp) {
    parCollider->YScale = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4171d0
static void xColliderContactDamage(NUFPAR *Fp) {
    parCollider->Damage.DamageAmount = NuFParGetInt(Fp);
    parCollider->Damage.DamageHits = NuFParGetInt(Fp);
    parCollider->Damage.DamageDelay = NuFParGetFloat(Fp);
    parCollider->Damage.CameraShake = NuFParGetFloat(Fp);
    parCollider->Damage.DamageType = GetDamageType(Fp);
}

// FUNCTION: BIONICLE 0x417230
static void xCollider(NUFPAR *Fp) {
    if (parCData->ColliderData == NULL) {
        parCData->ColliderData = (COLLIDERDATA *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
        ParseBufferPtr->intaddr += 8 * sizeof(COLLIDERDATA);
        memset(parCData->ColliderData, 0, 8 * sizeof(COLLIDERDATA));
    }
    parCollider = &parCData->ColliderData[parCData->NumColliderData++];
    parCollider->Radius = 1.0f;
    parCollider->YScale = 1.0f;
    parCollider->Name = "none";
    parCollider->Damage.DamageAmount = 0;
    parCollider->Damage.DamageType = 0;
    parCollider->Damage.DamageHits = 0;
    parCollider->Damage.DamageDelay = 0.0f;
    parCollider->Damage.CameraShake = 0.0f;
    NuFParPushCom(Fp, colliderdata_tab);
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        NuFParInterpretWord(Fp);
        NuFParGetWord(Fp);
    }
    NuFParPopCom(Fp);
    parCollider = NULL;
}

// FUNCTION: BIONICLE 0x417320
static void xLookJointName(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parLookJoint->JointId = charbaseFindJointByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x417360
static void xLookJointLookX(NUFPAR *Fp) {
    parLookJoint->InitialLookX = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417380
static void xLookJointLookY(NUFPAR *Fp) {
    parLookJoint->InitialLookY = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4173a0
static void xLookJointSeekX(NUFPAR *Fp) {
    parLookJoint->InitialSeekX = GetLiveCalcPowAddress(Fp->wbuff);
    if (parLookJoint->InitialSeekX == NULL) {
        parLookJoint->InitialSeekX = &CALCPOW_0_1f;
    }
}

// FUNCTION: BIONICLE 0x4173d0
static void xLookJointSeekY(NUFPAR *Fp) {
    parLookJoint->InitialSeekY = GetLiveCalcPowAddress(Fp->wbuff);
    if (parLookJoint->InitialSeekY == NULL) {
        parLookJoint->InitialSeekY = &CALCPOW_0_1f;
    }
}

// FUNCTION: BIONICLE 0x417400
static void xLookJointBaseX(NUFPAR *Fp) {
    parLookJoint->BaseAngX = (int)(NuFParGetFloat(Fp) * 182.04445f);
}

// FUNCTION: BIONICLE 0x417430
static void xLookJointBaseY(NUFPAR *Fp) {
    parLookJoint->BaseAngY = (int)(NuFParGetFloat(Fp) * 182.04445f);
}

// FUNCTION: BIONICLE 0x417460
static void xLookJointType(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5c900c
    if (NuStrICmp(Fp->wbuff, "Y_UP") == 0) {
        parLookJoint->Type = 0;
    }
    // STRING: BIONICLE 0x5c9004
    if (NuStrICmp(Fp->wbuff, "X_UP") == 0) {
        parLookJoint->Type = 1;
    }
    // STRING: BIONICLE 0x5c8ffc
    if (NuStrICmp(Fp->wbuff, "Z_UP") == 0) {
        parLookJoint->Type = 2;
    }
}

// FUNCTION: BIONICLE 0x4174e0
static void xLookJointAnimFlag(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parLookJoint->AnimFlag = charbaseAddAnimFlag(Fp->wbuff);
}

// FUNCTION: BIONICLE 0x417510
static void xLookJointAng(NUFPAR *Fp) {
    parLookJoint->Ang = (int)(NuFParGetFloat(Fp) * 182.04445f);
}

// FUNCTION: BIONICLE 0x417540
static void xLookJoint(NUFPAR *Fp) {
    if (parCData->NumLookJoints < 4 && parCData->CharDef != NULL) {
        parLookJoint = &parCData->LookJoints[parCData->NumLookJoints++];
        parLookJoint->AnimFlag = -1;
        parLookJoint->Ang = 0x2aaa;
        NuFParPushCom(Fp, lookjoint_tab);
        NuFParGetWord(Fp);
        while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
            NuFParInterpretWord(Fp);
            NuFParGetWord(Fp);
        }
        NuFParPopCom(Fp);
        parLookJoint = NULL;
    }
}

// FUNCTION: BIONICLE 0x4175f0
static void xHealth(NUFPAR *Fp) {
    parCData->HEALTH = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x417610
static void xInvulnerability(NUFPAR *Fp) {
    parCData->INVULNERABILITY = NuFParGetInt(Fp);
    parCData->ShieldPoi = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x417640
static void xDieWait(NUFPAR *Fp) {
    parCData->DIEWAIT[0] = NuFParGetFloat(Fp);
    parCData->DIEWAIT[1] = NuFParGetFloat(Fp);
    if (parCData->DIEWAIT[1] < parCData->DIEWAIT[0]) {
        parCData->DIEWAIT[1] = parCData->DIEWAIT[0];
    }
}

// FUNCTION: BIONICLE 0x417690
static void xResurection(NUFPAR *Fp) {
    parCData->RESURECTION = NuFParGetFloat(Fp);
    parCData->RESURECTIONHEALTH = NuFParGetFloat(Fp);
    if (parCData->RESURECTIONHEALTH < 1.0f) {
        parCData->RESURECTIONHEALTH = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x4176e0
static void xVsElemental(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 16; i++) {
        parCData->VS_ELEMENTAL[i] = NuFParGetFloat(Fp);
        if (Fp->wbuff[0] == '\0') {
            parCData->VS_ELEMENTAL[i] = 1.0f;
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x417730
static void xCharWallStuff(NUFPAR *Fp) {
    parCData->CharWallViewType = NuFParGetInt(Fp);
    parCData->CharWallCamDist = NuFParGetFloat(Fp);
    parCData->CharWallHeightOffset = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417770
static void xEdgeCollision(NUFPAR *Fp) {
    parCData->EDGECOLLISION = 1;
}

// FUNCTION: BIONICLE 0x417780
static void xTargetHeight(NUFPAR *Fp) {
    parCData->TARGETHEIGHT = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4177a0
static void xTerrainMode(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5c9024
    if (NuStrICmp("LIGHT", Fp->wbuff) == 0) {
        parCData->TERRAINMODE = 2;
    }
    // STRING: BIONICLE 0x5c901c
    if (NuStrICmp("MEDIUM", Fp->wbuff) == 0) {
        parCData->TERRAINMODE = 1;
    }
    // STRING: BIONICLE 0x5c9014
    if (NuStrICmp("FULL", Fp->wbuff) == 0) {
        parCData->TERRAINMODE = 0;
    }
}

// FUNCTION: BIONICLE 0x417820
static void xSuspendDist(NUFPAR *Fp) {
    float d;

    parCData->SUSPENDDIST = NuFParGetFloat(Fp);
    parCData->RESUMEDIST = NuFParGetFloat(Fp);
    if (parCData->RESUMEDIST == 0.0f) {
        parCData->RESUMEDIST = parCData->SUSPENDDIST - parCData->SUSPENDDIST * 0.1f;
    }
    d = parCData->SUSPENDDIST;
    parCData->SUSPENDDISTSQR = d * d;
    d = parCData->SUSPENDDIST * 2.0f;
    parCData->SUSPENDDIST2SQR = d * d;
    d = parCData->RESUMEDIST * 2.0f;
    parCData->RESUMEDIST2SQR = d * d;
}

// FUNCTION: BIONICLE 0x4178b0
static void xNoShockwaveImpulse(NUFPAR *Fp) {
    parCData->NoShockwaveImpulse = 1;
}

// FUNCTION: BIONICLE 0x4178c0
static void xAbilityTarget(NUFPAR *Fp) {
    parCData->AbilityTarget = 1;
}

// FUNCTION: BIONICLE 0x4178d0
static void xAutoConstractOffPath(NUFPAR *Fp) {
    parCData->AutoConstractOffPath = 1;
    parCData->AutoConstractTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417900
static void xGoldFreeze(NUFPAR *Fp) {
    parCData->GOLDFREEZE = 1;
}

// FUNCTION: BIONICLE 0x417910
static void xGoldDamage(NUFPAR *Fp) {
    parCData->GOLDDAMAGE = 1;
}

// FUNCTION: BIONICLE 0x417920
static void xFxBright(NUFPAR *Fp) {
    parCData->FXBRIGHT = 1.0f;
}

// FUNCTION: BIONICLE 0x417930
static void xPriority(NUFPAR *Fp) {
    parCData->PRIORITY = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417950
static void xFriendly(NUFPAR *Fp) {
    parCData->IsFriendly = 1;
}

// FUNCTION: BIONICLE 0x417960
static void xBossMask(NUFPAR *Fp) {
    parCData->IsBossMask = 1;
}

// FUNCTION: BIONICLE 0x417970
static void xHitDelay(NUFPAR *Fp) {
    parCData->HITDELAYTIME = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417990
static void xEndCreature(NUFPAR *Fp) {
    CHARDEF *cd;
    POITARGET *poitarget;
    POICOLLIDER *poicollider;
    int i;
    int j;
    int s;
    char state_name[128];
    int id;
    CHARITERATOR iterator;
    CHARANIMENTRY *entry;

    cd = parCData->CharDef;
    if (cd != NULL) {
        for (j = 0; j < 4; j++) {
            for (i = 0; i < 21; i++) {
                if (j == 0) {
                    parCData->Anims[j][i] = charbaseFindAnimStateByDef(cd, i >= 0 ? CreatureData::m_Anims[i].name : NULL);
                } else {
                    // STRING: BIONICLE 0x5c902c
                    sprintf(state_name, "%s_set%d", i >= 0 ? CreatureData::m_Anims[i].name : NULL, j);
                    id = charbaseFindAnimStateByDef(cd, state_name);
                    parCData->Anims[j][i] = id;
                    if (id == -1) {
                        parCData->Anims[j][i] = parCData->Anims[0][i];
                    }
                }
            }
        }
        for (i = 0; i < 3; i++) {
            parCData->Pois[i] = charbaseFindPOIByDef(cd, i >= 0 ? m_PoiNames[i] : NULL);
        }
        for (i = 0; i < 3; i++) {
            parCData->Joints[i] = charbaseFindJointByDef(cd, 0 <= i ? m_JointNames[i] : NULL);
        }
        cd->terr_r = parCData->SCALE * cd->terr_r;
        cd->terr_off.y = parCData->SCALE * cd->terr_off.y;
        memset(&iterator, 0, sizeof(iterator));
        while (charbaseIterateAnimEntries(cd, &iterator, &entry) != 0) {
            if (entry->speedrate_cycle) {
                entry->speedrate *= parCData->SCALE;
            }
        }
        memset(&iterator, 0, sizeof(iterator));
        while (charbaseIteratePOIData(cd, Creature::PoiTargetCallback, &iterator, (void **)&poitarget) != 0) {
            for (s = 0; s < parCData->NumSubTargets; s++) {
                if (NuStrICmp(poitarget->name, parCData->SubTargets[s].Name) == 0) {
                    poitarget->ix = s;
                    break;
                }
            }
        }
        memset(&iterator, 0, sizeof(iterator));
        while (charbaseIteratePOIData(cd, Creature::PoiColliderCallback, &iterator, (void **)&poicollider) != 0) {
            for (s = 0; s < parCData->NumColliderData; s++) {
                if (NuStrICmp(poicollider->name, parCData->ColliderData[s].Name) == 0) {
                    poicollider->ix = s;
                    break;
                }
            }
        }
    }
    NuFParPopCom(Fp);
    parCData = NULL;
}

// FUNCTION: BIONICLE 0x417cb0
static void xPoiObject(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    POIOBJECT *poiobject;

    poiobject = (POIOBJECT *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(POIOBJECT);
    poiinfo->data = poiobject;
    NuFParGetWord(Fp);
    poiobject->name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    poiobject->start = NuFParGetFloat(Fp);
    poiobject->end = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417d20
static void xPoiIncMessage(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    POIINCMESSAGE *msg;

    msg = (POIINCMESSAGE *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(POIINCMESSAGE);
    poiinfo->data = msg;
    NuFParGetWord(Fp);
    msg->name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    msg->value = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x417d80
static void xFootstepSFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5c9064
    if (NuStrICmp(Fp->wbuff, "DEFAULT") == 0) {
        NuFParGetWord(Fp);
        parCData->SfxIdFootSteps[0] = GetSfxId(Fp->wbuff);
    }
    // STRING: BIONICLE 0x5c905c
    if (NuStrICmp(Fp->wbuff, "GRASS") == 0) {
        NuFParGetWord(Fp);
        parCData->SfxIdFootSteps[1] = GetSfxId(Fp->wbuff);
    }
    // STRING: BIONICLE 0x5c9054
    if (NuStrICmp(Fp->wbuff, "WATER") == 0) {
        NuFParGetWord(Fp);
        parCData->SfxIdFootSteps[2] = GetSfxId(Fp->wbuff);
    }
    // STRING: BIONICLE 0x5c9048
    if (NuStrICmp(Fp->wbuff, "DIRT_TRACK") == 0) {
        NuFParGetWord(Fp);
        parCData->SfxIdFootSteps[4] = GetSfxId(Fp->wbuff);
    }
    // STRING: BIONICLE 0x5c9040
    if (NuStrICmp(Fp->wbuff, "GRAVEL") == 0) {
        NuFParGetWord(Fp);
        parCData->SfxIdFootSteps[5] = GetSfxId(Fp->wbuff);
    }
    // STRING: BIONICLE 0x5c9038
    if (NuStrICmp(Fp->wbuff, "ROCKY") == 0) {
        NuFParGetWord(Fp);
        parCData->SfxIdFootSteps[6] = GetSfxId(Fp->wbuff);
    }
}

/* TARGET and COLLIDER share it: the exe folded the two. */
// FUNCTION: BIONICLE 0x417ef0
static void xPoiTarget(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    POITARGET *poitarget;

    poitarget = (POITARGET *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(POITARGET);
    poiinfo->data = poitarget;
    NuFParGetWord(Fp);
    poitarget->name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x417f50
static void xPoiTurn(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    poiinfo->datatype = (short)(int)(NuFParGetFloat(Fp) * 182.04445f);
}

// FUNCTION: BIONICLE 0x417f80
void CreatureData::ReadPoiAttackList(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo, int slot) {
    POIATTACK *attack;

    attack = (POIATTACK *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(POIATTACK);
    poiinfo->data = attack;
    attack->slot = slot;
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    attack->list = (float *)ParseBufferPtr->intaddr;
    *(float *)ParseBufferPtr->intaddr = NuFParGetFloat(Fp);
    while (Fp->wbuff[0] != '\0') {
        ParseBufferPtr->intaddr += 4;
        *(float *)ParseBufferPtr->intaddr = NuFParGetFloat(Fp);
    }
    *(float *)ParseBufferPtr->intaddr = -1.0f;
    ParseBufferPtr->intaddr += 4;
}

// FUNCTION: BIONICLE 0x418040
static void xPoiAttackList(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    int slot;

    slot = NuFParGetInt(Fp);
    CreatureData::ReadPoiAttackList(Fp, poiinfo, slot);
}

// FUNCTION: BIONICLE 0x418060
static void xPoiAttackSlot(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    poiinfo->datatype = NuFParGetInt(Fp);
    NuFParGetWord(Fp);
    if (NuStrICmp(Fp->wbuff, "CONTINUE") == 0) {
        poiinfo->data = (void *)1;
    }
}

// FUNCTION: BIONICLE 0x4180a0
static void xPoiDoDamage(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    POIDODAMAGEDATA *dmg;

    dmg = (POIDODAMAGEDATA *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(POIDODAMAGEDATA);
    poiinfo->data = dmg;
    if (dmg != NULL) {
        dmg->DamageAmount = NuFParGetInt(Fp);
        dmg->DamageType = NuFParGetInt(Fp);
        dmg->DamageHits = NuFParGetInt(Fp);
        dmg->DamageDelay = NuFParGetFloat(Fp);
        dmg->CameraShake = NuFParGetFloat(Fp);
    }
}

/* INVULNERABLE and SHIELDEFFECT share it. */
// FUNCTION: BIONICLE 0x418110
static void xFuncInvulnerable(NUFPAR *Fp, CHARANIMPOIINFO *poiinfo) {
    INVULNERABLEDATA *inv;

    inv = (INVULNERABLEDATA *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(INVULNERABLEDATA);
    poiinfo->data = inv;
    inv->MaxAlpha = NuFParGetFloat(Fp);
    inv->PoiChannel = NuFParGetInt(Fp);
    poiinfo->data = inv;
}

// FUNCTION: BIONICLE 0x418160
static void xAttackFunc(NUFPAR *Fp) {
    int i;

    NuFParGetWord(Fp);
    for (i = 0; i < ATTACKFUNCNAMETOFUNCSIZE; i++) {
        if (NuStrICmp(Fp->wbuff, attackFuncs[i].name) == 0) {
            MEMFN_COPY(parAttack->Fn, attackFuncs[i].func);
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x4181e0
static void xAttackAnim(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parAttack->Anim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x418220
static void xAttackAnimSet(NUFPAR *Fp) {
    parAttack->AnimSet = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x418240
static void xAttackBullet(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parAttack->BulletName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x418280
static void xAttackAccuracy(NUFPAR *Fp) {
    parAttack->Accuracy = NuFParGetFloat(Fp);
}

/* RATE and CYCLE share it. */
// FUNCTION: BIONICLE 0x4182a0
static void xAttackCycle(NUFPAR *Fp) {
    parAttack->Cycle = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4182c0
static void xAttackReload(NUFPAR *Fp) {
    parAttack->Reload = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4182e0
static void xAttackDuration(NUFPAR *Fp) {
    parAttack->Duration = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x418300
static void xAttackNumShots(NUFPAR *Fp) {
    parAttack->NumShots = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x418320
static void xAttack(NUFPAR *Fp) {
    int slot;

    slot = NuFParGetInt(Fp);
    parAttack = &parCData->Attacks[slot];
    MEMFN_COPY(parAttack->Fn, attackFuncs[0].func);
    parAttack->Anim = -1;
    parAttack->AnimSet = -1;
    parAttack->BulletName = NULL;
    parAttack->BulletType = 0;
    parAttack->Accuracy = 1.0f;
    parAttack->Duration = 1.0f;
    parAttack->Cycle = 1.0f;
    parAttack->Reload = 0.0f;
    parAttack->NumShots = 0;
    NuFParPushCom(Fp, attack_tab);
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        NuFParInterpretWord(Fp);
        NuFParGetWord(Fp);
    }
    NuFParPopCom(Fp);
    parAttack = NULL;
}

// FUNCTION: BIONICLE 0x4183f0
static void xChargeAttackAnim(NUFPAR *Fp) {
    int anim;

    NuFParGetWord(Fp);
    anim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
    if (anim >= 0) {
        if (parChargeAttack->Anim1 < 0) {
            parChargeAttack->Anim1 = anim;
        } else {
            parChargeAttack->Anim2 = anim;
        }
    }
}

// FUNCTION: BIONICLE 0x418430
static void xChargeAttackRange(NUFPAR *Fp) {
    parChargeAttack->Range = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x418450
static void xChargeAttackPauseTime(NUFPAR *Fp) {
    parChargeAttack->PauseTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x418470
static void xChargeAttackScaleAnim(NUFPAR *Fp) {
    parChargeAttack->ScaleAnim = 1;
}

// FUNCTION: BIONICLE 0x418480
static void xChargeAttackDamage(NUFPAR *Fp) {
    parChargeAttack->Damage = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x4184a0
static void xChargeAttackShake(NUFPAR *Fp) {
    parChargeAttack->Shake = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4184c0
static void xChargeAttack(NUFPAR *Fp) {
    parChargeAttack = &parCData->ChargeAttack;
    parChargeAttack->Anim1 = -1;
    parChargeAttack->Anim2 = -1;
    parChargeAttack->PauseTime = 5.0f;
    parChargeAttack->Range = 10.0f;
    parChargeAttack->ScaleAnim = 0;
    parChargeAttack->Damage = 0;
    parChargeAttack->Shake = 0.0f;
    NuFParPushCom(Fp, chargeattack_tab);
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        NuFParInterpretWord(Fp);
        NuFParGetWord(Fp);
    }
    NuFParPopCom(Fp);
    parChargeAttack = NULL;
}

// FUNCTION: BIONICLE 0x418560
static void xGlass(NUFPAR *Fp) {
    parCData->GlassFadeTime = NuFParGetFloat(Fp);
    parCData->GlassColR = NuFParGetFloat(Fp);
    parCData->GlassColG = NuFParGetFloat(Fp);
    parCData->GlassColB = NuFParGetFloat(Fp);
}

/* A count incremented through a reference: the original has `inc dword ptr [mem]` (0x418770)
 * next to another access through the same base register. Written on the field itself, MSVC
 * splits it into load/inc/store and interleaves it with the neighbouring access. */
static __forceinline void xIncCount(int &n) {
    n++;
}

// FUNCTION: BIONICLE 0x4185b0
static void xJumpAnim(NUFPAR *Fp) {
    JUMPDATA *jump;
    int ix;

    parCData->Jumps[parCData->NumJumps] = (JUMPDATA *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(JUMPDATA);
    jump = parCData->Jumps[parCData->NumJumps];
    memset(jump, 0, sizeof(JUMPDATA));
    NuFParGetWord(Fp);
    ix = 0;
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        if (NuStrICmp(Fp->wbuff, "SET") == 0) {
            parCData->Jumps[parCData->NumJumps]->Set = NuFParGetInt(Fp);
        // STRING: BIONICLE 0x5c908c
        } else if (NuStrICmp(Fp->wbuff, "JUMPUP") == 0) {
            parCData->Jumps[parCData->NumJumps]->Flags |= 1;
        // STRING: BIONICLE 0x5c9080
        } else if (NuStrICmp(Fp->wbuff, "JUMPDOWN") == 0) {
            parCData->Jumps[parCData->NumJumps]->Flags |= 2;
        // STRING: BIONICLE 0x5c9078
        } else if (NuStrICmp(Fp->wbuff, "BOUNCE") == 0) {
            parCData->Jumps[parCData->NumJumps]->Flags |= 4;
        } else if (ix < 3) {
            parCData->Jumps[parCData->NumJumps]->Anim[ix] = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
            ix++;
        }
        NuFParGetWord(Fp);
    }
    if (parCData->Jumps[parCData->NumJumps]->Flags == 0) {
        parCData->Jumps[parCData->NumJumps]->Flags = 3;
    }
    parCData->ABILITIES |= 7;
    xIncCount(parCData->NumJumps);
}

// FUNCTION: BIONICLE 0x418780
static void xHitAnimState(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parHitAnim->Anim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x4187c0
static void xHitAnimSet(NUFPAR *Fp) {
    parHitAnim->AnimSet = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x4187e0
static void xHitWeight(NUFPAR *Fp) {
    parHitAnim->Weight = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x418800
static void xHitDamage(NUFPAR *Fp) {
    parHitAnim->DamageFlags = GetDamageType(Fp);
}

// FUNCTION: BIONICLE 0x418820
static void xHitAnim(NUFPAR *Fp) {
    parHitAnim = &parCData->HitAnims[parCData->NumHitAnims++];
    parHitAnim->Anim = 0;
    parHitAnim->AnimSet = -1;
    parHitAnim->Weight = 1.0f;
    parHitAnim->DamageFlags = 0;
    NuFParPushCom(Fp, hit_tab);
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        NuFParInterpretWord(Fp);
        NuFParGetWord(Fp);
    }
    NuFParPopCom(Fp);
    parHitAnim = NULL;
}

// FUNCTION: BIONICLE 0x4188c0
static void xDeathAnimState(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parDeathAnim->Anim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x418900
static void xDeathFallAnim(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parDeathAnim->FallAnim = charbaseFindAnimStateByDef(parCData->CharDef, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x418940
static void xDeathAnimSet(NUFPAR *Fp) {
    parDeathAnim->AnimSet = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x418960
static void xDeathWeight(NUFPAR *Fp) {
    parDeathAnim->Weight = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x418980
static void xDeathStart(NUFPAR *Fp) {
    parDeathAnim->MinTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4189a0
static void xDeathEnd(NUFPAR *Fp) {
    parDeathAnim->MaxTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4189c0
static void xDeathDamage(NUFPAR *Fp) {
    parDeathAnim->DamageFlags = GetDamageType(Fp);
}

// FUNCTION: BIONICLE 0x4189e0
static void xDeathAnim(NUFPAR *Fp) {
    parDeathAnim = &parCData->DeathAnims[parCData->NumDeathAnims++];
    parDeathAnim->Anim = -1;
    parDeathAnim->FallAnim = -1;
    parDeathAnim->AnimSet = -1;
    parDeathAnim->DamageFlags = 0;
    parDeathAnim->Weight = 1.0f;
    parDeathAnim->MinTime = 0.0f;
    parDeathAnim->MaxTime = 0.0f;
    NuFParPushCom(Fp, death_tab);
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        NuFParInterpretWord(Fp);
        NuFParGetWord(Fp);
    }
    NuFParPopCom(Fp);
    parDeathAnim = NULL;
}

// FUNCTION: BIONICLE 0x418a80
static void xMove(NUFPAR *Fp) {
    int i;

    NuFParGetWord(Fp);
    for (i = 0; i < MOVEFUNCNAMETOFUNCSIZE; i++) {
        if (NuStrICmp(Fp->wbuff, MoveFuncs[i].name) == 0) {
            MEMFN_COPY(parCData->MoveFn, MoveFuncs[i].func);
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x418b00
static void xMoveAnim(NUFPAR *Fp) {
    int i;

    NuFParGetWord(Fp);
    for (i = 0; i < MOVEANIMFUNCNAMETOFUNCSIZE; i++) {
        if (NuStrICmp(Fp->wbuff, MoveAnimFuncs[i].name) == 0) {
            MEMFN_COPY(parCData->MoveAnimFn, MoveAnimFuncs[i].func);
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x418b80
static void xHealthPickup(NUFPAR *Fp) {
    parCData->HealthPickupChance = NuFParGetFloat(Fp);
    if (Game.GenFlags[0x2c] != 0) {
        parCData->HealthPickupChance = parCData->HealthPickupChance * 2.0f;
    }
    if (parCData->HealthPickupChance > 1.0f) {
        parCData->HealthPickupChance = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x418bd0
static void xLegoPickups(NUFPAR *Fp) {
    parCData->MinLegoPickups = NuFParGetInt(Fp);
    parCData->MaxLegoPickups = NuFParGetInt(Fp);
    if (parCData->MaxLegoPickups < parCData->MinLegoPickups) {
        parCData->MaxLegoPickups = parCData->MinLegoPickups;
    }
    parCData->InstantCollect = 0;
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';') {
        // STRING: BIONICLE 0x5c90bc
        if (NuStrICmp(Fp->wbuff, "INSTANTCOLLECT") == 0) {
            parCData->InstantCollect = 1;
        // STRING: BIONICLE 0x5c90a8
        } else if (NuStrICmp(Fp->wbuff, "NOINSTANTCOLLECT") == 0) {
            parCData->InstantCollect = -1;
        // STRING: BIONICLE 0x5c9094
        } else if (NuStrICmp(Fp->wbuff, "DROPLEGOONDAMAGE") == 0) {
            parCData->DropLegoOnDamage = 1;
        }
        NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x418cd0
static void xLegoRigidParts(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->RigidExplosionName[0] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    parCData->RigidExplosionName[1] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    parCData->RigidExplosionName[2] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    parCData->RigidExplosionName[3] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    parCData->RigidExplosionName[4] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x418dc0
static void xZamorspheres(NUFPAR *Fp) {
    int i;
    int v;

    memset(parCData->NumZamorspheres, 0, sizeof(parCData->NumZamorspheres));
    for (i = 0; i < 6; i++) {
        v = NuFParGetInt(Fp);
        if (v > 0) {
            parCData->NumZamorspheres[i] = v;
            if (i < 3) {
                parCData->NumZamorspheres[i + 3] = v;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x418e20
static void xBossKamikazee(NUFPAR *Fp) {
    parCData->BossKamikazee = 1;
}

// FUNCTION: BIONICLE 0x418e30
static void xMask(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->LegoMaskPickup = ConvertNameToId(ColourList, Fp->wbuff) + 1;
}

// FUNCTION: BIONICLE 0x418e60
static void xBossIcon(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->BossMask = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x418ea0
static void xNoShadow(NUFPAR *Fp) {
    parCData->NoShadow = 1;
}

// FUNCTION: BIONICLE 0x418eb0
static void xBossContactDamage(NUFPAR *Fp) {
    POIDODAMAGEDATA *dmg;

    dmg = (POIDODAMAGEDATA *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(POIDODAMAGEDATA);
    parCData->BossContactDamage = dmg;
    if (dmg != NULL) {
        dmg->DamageAmount = NuFParGetInt(Fp);
        dmg->DamageHits = NuFParGetInt(Fp);
        dmg->DamageDelay = NuFParGetFloat(Fp);
        dmg->CameraShake = NuFParGetFloat(Fp);
        dmg->DamageType = GetDamageType(Fp);
    }
}

// FUNCTION: BIONICLE 0x418f20
static void xLegoParts(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != '\0' && Fp->wbuff[0] != ';' && parCData->NumLegoParts < 16) {
        parCData->LegoParts[parCData->NumLegoParts].Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        parCData->NumLegoParts++;
        NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x418fa0
static void xShieldVFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->ShieldVFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x418fe0
static void xShieldHitVFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->ShieldHitVFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x419020
static void xDeathVFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->DeathVFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x419060
static void xDeathSFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->DeathSFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4190a0
static void xHitSFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->HitSFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4190e0
static void xMutterSFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->MutterSFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x419120
static void xBounceSFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parCData->BounceSFX.Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x419160
static void xNumCutscene(NUFPAR *Fp) {
    int NumCut;

    NumCut = NuFParGetInt(Fp);
    if (NumCut != 0) {
        parCData->CutScene = (charptrArray *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += NumCut * (int)sizeof(charptrArray);
        parCData->Character = (charptrArray *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += NumCut * (int)sizeof(charptrArray);
        parCData->Scene = (charptrArray *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += NumCut * (int)sizeof(charptrArray);
        parCData->RefCutName = (charptrArray *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += NumCut * (int)sizeof(charptrArray);
        memset(parCData->RefCutName, 0, NumCut * (int)sizeof(charptrArray));
        memset(parCData->Scene, 0, NumCut * (int)sizeof(charptrArray));
        memset(parCData->Character, 0, NumCut * (int)sizeof(charptrArray));
        memset(parCData->CutScene, 0, NumCut * (int)sizeof(charptrArray));
    }
    parCData->NumWeaponCutscenes = NumCut;
    parCDataCS = 0;
}

// FUNCTION: BIONICLE 0x419290
static void xCutScene(NUFPAR *Fp) {
    if (parCData != NULL && parCDataCS <= parCData->NumWeaponCutscenes) {
        NuFParGetWord(Fp);
        parCData->RefCutName[parCDataCS] = readcfgStringAlloc(Fp->wbuff);
        while (NuFParGetWord(Fp) != 0) {
            if (NuStrIStr(Fp->wbuff, ".gsc") != 0) {
                parCData->Scene[parCDataCS] = readcfgStringAlloc(Fp->wbuff);
            } else if (NuStrIStr(Fp->wbuff, ".ghg") != 0) {
                parCData->Character[parCDataCS] = readcfgStringAlloc(Fp->wbuff);
            // STRING: BIONICLE 0x5c90cc
            } else if (NuStrIStr(Fp->wbuff, ".CU2") != 0) {
                parCData->CutScene[parCDataCS] = readcfgStringAlloc(Fp->wbuff);
            }
        }
        parCDataCS++;
    }
}

// FUNCTION: BIONICLE 0x4193a0
void CreatureData::Initialise() {
    // STRING: BIONICLE 0x5c9178
    AF_JUMP = charbaseAddAnimFlag("JUMP");
    // STRING: BIONICLE 0x5c916c
    AF_DONTDRAWGUN = charbaseAddAnimFlag("DONTDRAWGUN");
    AF_LOCKED = charbaseAddAnimFlag("Locked");
    charbaseAddPOIDataHandler("ATTACK", xPoiAttackSlot, Creature::PoiAttackCallback);
    // STRING: BIONICLE 0x5c9158
    charbaseAddPOIDataHandler("ATTACKMIDPT", xPoiAttackList, Creature::PoiAttackMidPtCallback);
    // STRING: BIONICLE 0x5c914c
    charbaseAddPOIDataHandler("ATTACKSRC", xPoiAttackList, Creature::PoiAttackSrcCallback);
    charbaseAddPOIDataHandler("CONTACTDAMAGE", xPoiDoDamage, Creature::SetDoDamageCallback);
    // STRING: BIONICLE 0x5c9144
    charbaseAddPOIDataHandler("TARGET", xPoiTarget, Creature::PoiTargetCallback);
    charbaseAddPOIDataHandler("COLLIDER", xPoiTarget, Creature::PoiColliderCallback);
    // STRING: BIONICLE 0x5c913c
    charbaseAddPOIDataHandler("TURN", xPoiTurn, Creature::PoiTurnCallback);
    charbaseAddPOIDataHandler("OBJECT", xPoiObject, Creature::PoiObjectCallback);
    // STRING: BIONICLE 0x5c9128
    charbaseAddPOIDataHandler("ABILITYHALO", NULL, Creature::PoiAbilityHaloCallback);
    // STRING: BIONICLE 0x5c911c
    charbaseAddPOIDataHandler("CAMERASHAKE", NULL, Creature::PoiCameraShakeCallback);
    // STRING: BIONICLE 0x5c9110
    charbaseAddPOIDataHandler("ATTACHMENT", NULL, Creature::PoiAttachmentCallback);
    // STRING: BIONICLE 0x5c9104
    charbaseAddPOIDataHandler("FOOTSTEP", (charbasepoidataparsefn *)NuEmptyFolded, Creature::FootstepPoiCB);
    charbaseAddPOIDataHandler("INCMESSAGE", xPoiIncMessage, Creature::PoiIncMessageCallback);
    // STRING: BIONICLE 0x5c90f4
    charbaseAddPOIDataHandler("INVULNERABLE", xFuncInvulnerable, Creature::SetInvulnerabilityCallback);
    // STRING: BIONICLE 0x5c90e4
    charbaseAddPOIDataHandler("SHIELDEFFECT", xFuncInvulnerable, Creature::SetShieldEffectCallback);
}

// FUNCTION: BIONICLE 0x419510
creaturedata_s *CreatureData::GetCData(char *name) {
    int i;

    for (i = 0; i < m_NumCData; i++) {
        if (NuStrICmp(name, m_CData[i]->name) == 0) {
            return m_CData[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x419560
int CreatureData::GetID(char *name) {
    int i;
    int j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (NuStrICmp(name, Game.CreatureDiffSimpleName[i][j]) == 0) {
                return Game.CreatureColourRemaps[j + i * 6]->id;
            }
        }
    }
    for (i = 0; i < m_NumCData; i++) {
        if (NuStrICmp(name, m_CData[i]->name) == 0) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x419610
void CreatureData::FixUpCreatureData(creaturedata_s *CData) {
    int i;
    CHARITERATOR iterator;
    POIOBJECT *poiobject;

    if (CData) {
        for (i = 0; i < 8; i++) {
            CData->Attacks[i].BulletType = TheWeaponManager->FindBulletType(CData->Attacks[i].BulletName);
            if (CData->Attacks[i].BulletType != 0 && TheWeaponManager) {
                EffectsManager::AddtoWeaponVFXLoadList(TheWeaponManager->GetBulletDef(CData->Attacks[i].BulletType), -1, NULL, NULL);
            } else if (CData->Attacks[i].BulletName) {
                EffectsManager::AddtoWeaponVFXLoadList(CData->Attacks[i].BulletName, 2, -1, NULL, NULL);
            }
        }
        if (CData->ShieldVFX.Name) {
            CData->ShieldVFX.Id = VFX_GetByName(CData->ShieldVFX.Name);
        }
        if (CData->ShieldHitVFX.Name) {
            CData->ShieldHitVFX.Id = VFX_GetByName(CData->ShieldHitVFX.Name);
        }
        CData->DeathVFX.Id = -1;
        if (CData->DeathVFX.Name) {
            CData->DeathVFX.Id = VFX_GetByName(CData->DeathVFX.Name);
        }
        if (CData->DeathVFX.Id < 0) {
            // STRING: BIONICLE 0x5c918c
            CData->DeathVFX.Id = VFX_GetByName("BLOWUP_ENEMY");
        } else {
            VFX_RequestCutscenes(CData->DeathVFX.Id, 0);
        }
        CData->DeathSFX.Id = -1;
        if (CData->DeathSFX.Name) {
            CData->DeathSFX.Id = GetSfxId(CData->DeathSFX.Name);
        }
        if (CData->DeathSFX.Id < 0) {
            // STRING: BIONICLE 0x5c9180
            CData->DeathSFX.Id = GetSfxId("en_dest_med");
        }
        CData->HitSFX.Id = -1;
        if (CData->HitSFX.Name) {
            CData->HitSFX.Id = GetSfxId(CData->HitSFX.Name);
        }
        CData->MutterSFX.Id = -1;
        if (CData->MutterSFX.Name) {
            CData->MutterSFX.Id = GetSfxId(CData->MutterSFX.Name);
        }
        CData->BounceSFX.Id = -1;
        if (CData->BounceSFX.Name) {
            CData->BounceSFX.Id = GetSfxId(CData->BounceSFX.Name);
        }
        for (i = 0; i < CData->NumLegoParts; i++) {
            CData->LegoParts[i].Id = TheEffectsManager->GetPartDebris(CData->LegoParts[i].Name);
        }
        memset(&iterator, 0, sizeof(iterator));
        while (charbaseIteratePOIData(CData->CharDef, Creature::PoiObjectCallback, &iterator, (void **)&poiobject) != 0) {
            if (NuSpecialFind(TheEffectsManager->GeneralScene, &poiobject->obj, poiobject->name, 0) == 0) {
                NuSpecialFind(LEV->Scene, &poiobject->obj, poiobject->name, 0);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x419870
void CreatureData::LoadLevelCreatures() {
    int i;

    for (i = 0; i < LEV->NumLevelChars; i++) {
        FixUpCreatureData(LEV->LevelChars[i]);
    }
    charsfxSetConsoleId(CreatureConsoleId);
    charsfxFixup();
    charptlFixup();
    charvfxFixup();
}

// FUNCTION: BIONICLE 0x4198d0
void CreatureData::ReleaseLevelCreatures() {
    int i;

    for (i = 0; i < m_NumCData; i++) {
        if (m_CData[i]->CharDef != NULL && m_CData[i]->CharDef->refcnt > 0) {
            if (CData.GetCData(i)->DiffRemapIndxA == -1) {
                SafeCharBaseCloseCharDef(CData.GetCData(i)->CharDef);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x419950
int CreatureData::GetAnimIdFromName(char *animname) {
    int i;
    int id;

    id = -1;
    for (i = 0; i < 21; i++) {
        if (NuStrICmp(animname, m_Anims[i].name) == 0) {
            id = i;
            break;
        }
    }
    return id;
}

// FUNCTION: BIONICLE 0x419990
void *CreatureData::AppDataAlloc() {
    CREATUREAPPDATA *appdata;

    appdata = NULL;
    if (parCData != NULL) {
        appdata = (CREATUREAPPDATA *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
        ParseBufferPtr->intaddr += sizeof(CREATUREAPPDATA);
        memset(appdata, 0, sizeof(CREATUREAPPDATA));
    }
    return appdata;
}

// FUNCTION: BIONICLE 0x4199d0
static void xEndAppData(NUFPAR *Fp, void *ctx) {
    ((CREATUREAPPDATA *)((CHARDEF *)ctx)->appdata)->m_sounds.AttachSounds(CreatureSFX, (short)NumCreatureSFX, ParseBufferPtr, ParseBufferEnd);
    CreatureData::ms_iQuitParser = 1;
}

// FUNCTION: BIONICLE 0x419a10
static void xAttachSound(NUFPAR *Fp, void *ctx) {
    int id;

    if (NumCreatureSFX < 32) {
        NuFParGetWord(Fp);
        if (Fp->wbuff[0] != '\0') {
            id = GetSfxId(Fp->wbuff);
            if (id >= 0) {
                CreatureSFX[NumCreatureSFX++] = id;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x419a60
void CreatureData::AppDataParse(NUFPAR *fp, CHARDEF *cd) {
    ms_iQuitParser = 0;
    NuFParPushCom(fp, (NUFPCOMJMP *)appdata_jmptab);
    while (NuFParGetLine(fp) != 0) {
        NuFParGetWord(fp);
        NuFParInterpretWordCTX(fp, cd);
        if (ms_iQuitParser != 0) {
            break;
        }
    }
    NuFParPopCom(fp);
}
