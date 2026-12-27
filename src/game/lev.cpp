#include "effectsmgr.h"
#include "lev.h"
#include "gamesys.h"
#include "frontend.h"
#include "soundmgr.h"
#include "scenemgr.h"

extern "C" {
#include <string.h>
#include <stdio.h>
}

extern "C" {
#include "nustring.h"
#include "nurndr.h"
#include "nufpar.h"
#include "nuvec.h"
}
/* The port's level-change lines (docs/linux.md 1.24). Not even included by cl: the include alone changed cl's
 * registers in a function of frontend.cpp. */
#ifdef __clang__
#include "../../port/diag/bh_levlog.h"
#endif

/* game/lev.cpp (PC 0x467ad0-0x46dfb0). */

typedef char SizeCheck_leveldata[BH_LAYOUT32(sizeof(leveldata_s) == 0xcf0) ? 1 : -1];
typedef char SizeCheck_AmbArea[BH_LAYOUT32(sizeof(AMB_AREA) == 0x50) ? 1 : -1];
typedef char SizeCheck_pseg[BH_LAYOUT32(sizeof(PUZZLESEGMENT) == 0x1f0) ? 1 : -1];
typedef char SizeCheck_puzzle[BH_LAYOUT32(sizeof(PUZZLE) == 0xa0) ? 1 : -1];
typedef char SizeCheck_shoot[BH_LAYOUT32(sizeof(SHOOTABLEINIT) == 0x190) ? 1 : -1];
typedef char SizeCheck_ff[BH_LAYOUT32(sizeof(FORCEFIELDINIT) == 0x28) ? 1 : -1];
typedef char SizeCheck_TintSpline[BH_LAYOUT32(sizeof(TINTSPLINE) == 0x50) ? 1 : -1];

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern NAMEID CDiffCreNameList[4];
extern NAMEID LevTypeConvertList[11];
extern NAMEID LevelStatusList[10];
extern CreatureData CData;
extern NAMEID BossCDataNameList[37];
extern LevelManager *DAT_006517c0;
extern int *DAT_0064dc44;

/* Parser statics (the level or lighting section being read). */
// GLOBAL: BIONICLE 0x6509f0
leveldata_s *Lev;

// GLOBAL: BIONICLE 0x650a18
static LEVELCONTROL *Control;

// GLOBAL: BIONICLE 0x6509fc
static CONTEXTMOVEINIT *ContextMoveInit;

// GLOBAL: BIONICLE 0x650a00
static CONTEXTCAMERAINIT *ContextCameraInit;

// GLOBAL: BIONICLE 0x650a04
static SHOOTABLEINIT *ShootableInit;

// GLOBAL: BIONICLE 0x650a08
static SHOOTABLEEXTRA *ShootableExtra;

// GLOBAL: BIONICLE 0x650a0c
static FORCEFIELDINIT *ForceFieldInit;

// GLOBAL: BIONICLE 0x650a10
static int ShootableVulnInit;

// GLOBAL: BIONICLE 0x6509e4
static int ParseGameCriticalProgress;

// GLOBAL: BIONICLE 0x650a14
static PUZZLE *PuzzleInit;

// GLOBAL: BIONICLE 0x6509f8
static int CurrentLevelsAvailMatched;

// GLOBAL: BIONICLE 0x6509e0
static LIGHTDEF *CurrentLight;

// GLOBAL: BIONICLE 0x650a2c
static int LevelSetInsert;

// GLOBAL: BIONICLE 0x6049f0
static char xCurColour = -1;

// GLOBAL: BIONICLE 0x6509ec
static int LevelSetInsertIndx;

// GLOBAL: BIONICLE 0x650a24
static PUZZLESEGMENT *parSeg;

// GLOBAL: BIONICLE 0x650a1c
LevelsAvailData *LevelsAvail;

extern NAMEID ColourList[18];
extern NAMEID VulnerableList[24];
extern NUFPCOMJMP cfgtab_LevelControl[14];
extern NUFPCOMJMP cfgtab_ContextMovement[19];
extern NUFPCOMJMP cfgtab_ContextCamera[8];
extern NUFPCOMJMP cfgtab_ShootableExtra[3];
extern NUFPCOMJMP cfgtab_Shootable[52];
extern NUFPCOMJMP cfgtab_ForceField[7];
extern NUFPCOMJMP cfgtab_PuzzleCutscene[46];
extern NUFPCOMJMP cfgtab_Level[48];
extern NUFPCOMJMP cfgtab_Puzzle[20];
extern NUFPCOMJMP cfgtab_upgradeWeaponLevels[3];
extern NUFPCOMJMP cfgtab_upgradeHealthLevels[3];
extern NUFPCOMJMP cfgtab_upgradeAbilityLevels[3];
extern NUFPCOMJMP cfgtab_upgradeLevels[5];
extern NUFPCOMJMP cfgtab_SceneLight[6];
extern NUFPCOMJMP cfgtab_Global[24];
extern NUFPCOMJMP cfgtab_DifficultyLevel[3];
extern NUFPCOMJMP cfgtab_LevelsAvailIgnore[2];
extern NUFPCOMJMP cfgtab_LevelsAvail[5];
extern NUFPCOMJMP cfgtab_UnlockBonus[5];
char *readcfgStringAlloc(char *String);
char *readcfgStringAllocBuff(char *String, VARIPTR *Buff, VARIPTR End);
CutInfo *CreateCutInfo(MemoryBuffer &Mem);
CutSceneInfo *CreateCutSceneInfo(MemoryBuffer &Mem);
SceneInfo *CreateSceneInfo(MemoryBuffer &Mem);
CharacterInfo *CreateCharacterInfo(MemoryBuffer &Mem);
extern VARIPTR *ParseBufferPtr;
extern VARIPTR ParseBufferEnd;

// GLOBAL: BIONICLE 0x604850
static LIGHTDEF DefaultLights = {
    {{1.5f, 1.5f, 1.5f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}},
    {-0.2628f, 0.8496f, -0.8052f},
    {{-0.219f, 0.708f, -0.671f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
    {1.0f, 1.0f, 1.0f, 0.0f},
    1.2f};

// FUNCTION: BIONICLE 0x46cfd0
void SetSceneLights() {
    LIGHTDEF *Light;

    Light = ((leveldata_s *)DAT_006509e8)->Lights;
    if (DAT_006509e8 == 0) {
        Light = &DefaultLights;
    }
    NuRndrSetDirectionalLights(&Light->Direction[0], &Light->Colour[0], &Light->Direction[1], &Light->Colour[1],
                               &Light->Direction[2], &Light->Colour[2]);
    NuRndrSetAmbientLight((NUVEC *)&Light->Ambient);
    NuRndrSetSpecularLight(&Light->DirectionSpec, 0);
}

// FUNCTION: BIONICLE 0x46d020
int FindLevelSlotByName(char *Name) {
    int i;

    if (LevelsAvail != 0 && Name != 0 && *Name != 0) {
        for (i = 0; i < LevelsAvail->NumLevelsAvail; i++) {
            if (NuStrICmp(Name, LevelsAvail->LevelName[i]) == 0) {
                return i;
            }
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x46d080
leveldata_s *AssesAllAvailableLevels(VARIPTR *Ptr, VARIPTR End) {
    int i;
    int j;
    int Last;

    if (LevelsAvail == 0) {
        return (leveldata_s *)LevelsAvail;
    }
    for (i = 0; i < LevelsAvail->NumLevelSets; i++) {
        LevelsAvail->LevelSet[i].NumLevels = 0;
        if (i >= LevelsAvail->NumLevelSets - 1) {
            Last = LevelsAvail->NumLevelsAvail;
        } else {
            Last = LevelsAvail->LevelSet[i + 1].Indx;
        }
        for (j = LevelsAvail->LevelSet[i].Indx; j < Last; j++) {
            if (LevelsAvail->LevelCFGPath[j] != 0) {
                LevelsAvail->LevelType[j] = LevelsAvail->LevelSet[i].LevType;
                LevelsAvail->LevelTypeSlot[j] = LevelsAvail->LevelSet[i].NumLevels;
                LevelsAvail->LevelSet[i].NumLevels++;
                LevelsAvail->LevelSetSlot[j] = i;
            }
        }
    }
    return (leveldata_s *)LevelsAvail;
}

#if BH_LEVLOG
const char *bh_levlog_name(int slot) {
    if (LevelsAvail == 0 || slot < 0 || slot >= LevelsAvail->NumLevelsAvail || slot >= 50 || LevelsAvail->LevelName[slot] == 0) {
        return "?";
    }
    return LevelsAvail->LevelName[slot];
}

/* The name ChangeLevel(char *, int) was given, for its line. */
static const char *bh_levlog_by_name;
/* The last refusal logged (its slot and check) and how many like it followed, not logged: the callers retry
 * every frame until the level changes. */
static int bh_levlog_last_slot = -2, bh_levlog_last_why = -1, bh_levlog_repeats;

/* " (the last refusal repeated N times)" when some were not logged, and a new count. */
static const char *bh_levlog_repeated(char *out, size_t size) {
    out[0] = 0;
    if (bh_levlog_repeats != 0) {
        bh_levlog_format(out, size, " (ChangeLevel's last refusal repeated %d times)", bh_levlog_repeats);
    }
    bh_levlog_last_slot = -2;
    bh_levlog_last_why = -1;
    bh_levlog_repeats = 0;
    return out;
}

/* ChangeLevel's line: accepted, or refused and by which of its checks. */
static void bh_levlog_change(int NextSlot, int FEndStart) {
    char what[128];
    char after[64];
    int why;

    why = NextSlot == -1 ? 1 : Game.QuitLevelTimer != 0 ? 2 : Game.QuitLevelNow != 0 ? 3 : LevelsAvail->LevelName[NextSlot] == 0 ? 4 : 0;
    if (why != 0 && why == bh_levlog_last_why && NextSlot == bh_levlog_last_slot) {
        bh_levlog_repeats++;
        return;
    }
    if (bh_levlog_by_name != 0) {
        bh_levlog_format(what, sizeof what, "ChangeLevel(\"%s\" = slot %d %s, %d)", bh_levlog_by_name, NextSlot,
                         bh_levlog_name(NextSlot), FEndStart);
    } else {
        bh_levlog_format(what, sizeof what, "ChangeLevel(slot %d %s, %d)", NextSlot, bh_levlog_name(NextSlot), FEndStart);
    }
    bh_levlog_repeated(after, sizeof after);
    switch (why) {
    case 0:
        bh_levlog("%s accepted: Game.LevelSlotToLoad %d, QuitLevelTimer 10, the fade out begins%s", what, NextSlot, after);
        break;
    case 1:
        bh_levlog("%s refused: no such level%s", what, after);
        break;
    case 2:
        bh_levlog("%s refused: a level change is under way (Game.QuitLevelTimer %d, slot %d %s to load)%s", what,
                  Game.QuitLevelTimer, Game.LevelSlotToLoad, bh_levlog_name(Game.LevelSlotToLoad), after);
        break;
    case 3:
        bh_levlog("%s refused: the level is being quit (Game.QuitLevelNow %d)%s", what, Game.QuitLevelNow, after);
        break;
    default:
        bh_levlog("%s refused: the slot has no level (LevelsAvail->LevelName[%d] is NULL)%s", what, NextSlot, after);
        break;
    }
    if (why != 0) {
        bh_levlog_last_slot = NextSlot;
        bh_levlog_last_why = why;
    }
}
#endif

// FUNCTION: BIONICLE 0x46d5c0
int ChangeLevel(int NextSlot, int FEndStart) {
#if BH_LEVLOG
    bh_levlog_change(NextSlot, FEndStart);
#endif
    Game.FrontEndEnterLocation = FEndStart;
    if (NextSlot != -1 && Game.QuitLevelTimer == 0 && Game.QuitLevelNow == 0 && LevelsAvail->LevelName[NextSlot] != 0) {
        Game.LevelSlotToLoad = NextSlot;
        Game.QuitLevelTimer = 10;
        DAT_006517c0->FadeOutLevelNow = 1;
        if (DAT_0064dc44 != 0) {
            ((FrontEnd *)DAT_0064dc44)->ChangingLevel = 1;
        }
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x46d630
int FindLevelByName(char *name) {
    int i;

    if (LevelsAvail != 0 && name != 0) {
        for (i = 0; i < LevelsAvail->NumLevelsAvail; i++) {
            if (NuStrICmp(LevelsAvail->LevelName[i], name) == 0) {
                return i;
            }
        }
    }
    return -1;
}

/* PS2: ChangeLevel(char *Name, int FEndStart). */
// FUNCTION: BIONICLE 0x46da50
void ChangeLevel(char *Name, int FEndStart) {
#if BH_LEVLOG
    bh_levlog_by_name = Name;
#endif
    ChangeLevel(FindLevelByName(Name), FEndStart);
#if BH_LEVLOG
    bh_levlog_by_name = 0;
#endif
}

// FUNCTION: BIONICLE 0x46da70
void xGScene(NUFPAR *Fp) {
    MemoryBuffer Mem(ParseBufferPtr, &ParseBufferEnd);
    CutInfo *info;
    SceneInfo *si;

    if (Lev != 0) {
        if (Lev->LevelCutscenes == 0) {
            Lev->LevelCutscenes = CreateCutInfo(Mem);
        }
        info = Lev->LevelCutscenes;
    } else {
        if (CutSceneManager::GlobalCutInfo == 0) {
            CutSceneManager::GlobalCutInfo = CreateCutInfo(Mem);
        }
        info = CutSceneManager::GlobalCutInfo;
    }
    NuFParGetWord(Fp);
    for (si = info->sceneInfo.head; si != 0; si = si->next) {
        if (NuStrICmp(Fp->wbuff, si->file) == 0) {
            return;
        }
    }
    si = CreateSceneInfo(Mem);
    si->next = 0;
    si->prev = info->sceneInfo.tail;
    if (info->sceneInfo.tail != 0) {
        info->sceneInfo.tail->next = si;
    }
    info->sceneInfo.tail = si;
    if (info->sceneInfo.head == 0) {
        info->sceneInfo.head = si;
    }
    info->sceneInfo.m_count++;
    si->file = Mem.MemAllocString(Fp->wbuff);
}

// FUNCTION: BIONICLE 0x46db70
void xCutscene(NUFPAR *Fp) {
    MemoryBuffer Mem(ParseBufferPtr, &ParseBufferEnd);
    char Str[256];
    char *File;
    CutSceneInfo *csi;
    CutInfo *info;
    SceneInfo *si;
    CharacterInfo *ci;
    int scanning;

    if (Lev != 0) {
        if (Lev->LevelCutscenes == 0) {
            Lev->LevelCutscenes = CreateCutInfo(Mem);
        }
        info = Lev->LevelCutscenes;
    } else {
        if (CutSceneManager::GlobalCutInfo == 0) {
            CutSceneManager::GlobalCutInfo = CreateCutInfo(Mem);
        }
        info = CutSceneManager::GlobalCutInfo;
    }
    csi = CreateCutSceneInfo(Mem);
    csi->next = 0;
    csi->prev = info->cutSceneInfo.tail;
    if (info->cutSceneInfo.tail != 0) {
        info->cutSceneInfo.tail->next = csi;
    }
    info->cutSceneInfo.tail = csi;
    if (info->cutSceneInfo.head == 0) {
        info->cutSceneInfo.head = csi;
    }
    info->cutSceneInfo.m_count++;
    NuFParGetWord(Fp);
    csi->name = Mem.MemAllocString(Fp->wbuff);
    scanning = 2;
    do {
        NuFParGetWord(Fp);
        if (NuStrIStr(Fp->wbuff, ".cu2") != 0) {
            if (Lev != 0) {
                NuStrCpy(Str, Lev->Path);
                NuStrCat(Str, "\\");
            } else {
                NuStrCpy(Str, "");
            }
            NuStrCat(Str, Fp->wbuff);
            csi->file = readcfgStringAlloc(Str);
            csi->force_instanced = 0;
            csi->rate = 30.0f;
            csi->gcutscene = 0;
            csi->inst = 0;
        } else {
            // STRING: BIONICLE 0x5d37f4
            if (NuStrICmp(Fp->wbuff, "instanced") == 0) {
                csi->force_instanced = 1;
            } else {
                // STRING: BIONICLE 0x5d37ec
                if (NuStrIStr(Fp->wbuff, "search") != 0) {
                    csi->search[0] = Mem.MemAllocString(Fp->wbuff + NuStrLen("search="));
                } else {
                    // STRING: BIONICLE 0x5d37e4
                    if (NuStrIStr(Fp->wbuff, "replace") != 0) {
                        // STRING: BIONICLE 0x5d37d8
                        csi->replace[0] = Mem.MemAllocString(Fp->wbuff + NuStrLen("replace="));
                    } else if (NuStrIStr(Fp->wbuff, ".ghg") != 0) {
                        for (ci = info->characterInfo.head; ci != 0; ci = ci->next) {
                            if (NuStrICmp(Fp->wbuff, ci->file) == 0) {
                                break;
                            }
                        }
                        if (ci == 0) {
                            ci = CreateCharacterInfo(Mem);
                            ci->next = 0;
                            ci->prev = info->characterInfo.tail;
                            if (info->characterInfo.tail != 0) {
                                info->characterInfo.tail->next = ci;
                            }
                            info->characterInfo.tail = ci;
                            if (info->characterInfo.head == 0) {
                                info->characterInfo.head = ci;
                            }
                            info->characterInfo.m_count++;
                            ci->name = Mem.MemAllocString(csi->name);
                            ci->file = Mem.MemAllocString(Fp->wbuff);
                            /* The store in each arm, which MSVC merges into the original's one store
                             * (0x46de28; round 81's tail-merge rule): it moves csi's register weight. */
                            csi->charinfo = ci;
                        } else {
                            csi->charinfo = ci;
                        }
                    } else if (NuStrIStr(Fp->wbuff, ".gsc") != 0) {
                        File = Fp->wbuff;
                        for (si = info->sceneInfo.head; si != 0; si = si->next) {
                            if (NuStrICmp(File, si->file) == 0) {
                                break;
                            }
                        }
                        if (si == 0) {
                            si = CreateSceneInfo(Mem);
                            si->next = 0;
                            si->prev = info->sceneInfo.tail;
                            if (info->sceneInfo.tail != 0) {
                                info->sceneInfo.tail->next = si;
                            }
                            info->sceneInfo.tail = si;
                            if (info->sceneInfo.head == 0) {
                                info->sceneInfo.head = si;
                            }
                            info->sceneInfo.m_count++;
                            si->file = Mem.MemAllocString(File);
                        }
                        csi->sceneinfo = si;
                        NuFParGetWord(Fp);
                        // STRING: BIONICLE 0x5d37d0
                        if (NuStrICmp(Fp->wbuff, "NOLOAD") == 0) {
                            csi->sceneinfo->NoLoad = 1;
                        } else {
                            csi->sceneinfo->NoLoad = 0;
                        }
                    } else if (*Fp->wbuff == 0) {
                        scanning--;
                    }
                }
            }
        }
    } while (scanning != 0);
}

// FUNCTION: BIONICLE 0x468b00
void xMusic(NUFPAR *Fp) {
    int track;
    float seek_point;
    int found_zero_once;

    NuFParGetWord(Fp);
    if (Lev != 0 && theSoundManager != 0) {
        track = Lev->LevelMusicCount;
        Lev->LevelMusicCount++;
        Lev->LevelMusic[track].Track = theSoundManager->FindStreamByName(Fp->wbuff);
        found_zero_once = 0;
        while (Lev->LevelMusic[track].NumSeek < 5) {
            seek_point = NuFParGetFloat(Fp);
            Lev->LevelMusic[track].Seek[Lev->LevelMusic[track].NumSeek] = seek_point;
            Lev->LevelMusic[track].NumSeek++;
            if (seek_point == 0.0f) {
                if (found_zero_once != 0) {
                    Lev->LevelMusic[track].NumSeek--;
                    return;
                }
                found_zero_once = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x468bf0
void xSfxPakFile(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    if (Lev != 0 && theSoundManager != 0) {
        Lev->SfxPakName = readcfgStringAlloc(Fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x468c30
void xEnvBright(NUFPAR *Fp) {
    Lev->EnvBright = NuFParGetInt(Fp) << 24;
}

// FUNCTION: BIONICLE 0x468c50
void xIntEnvBright(NUFPAR *Fp) {
    Lev->IntEnvBright = NuFParGetInt(Fp) << 24;
}

// FUNCTION: BIONICLE 0x468c70
void xPath(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    Lev->Path = readcfgStringAlloc(Fp->wbuff);
}

// FUNCTION: BIONICLE 0x468ca0
void xRadar(NUFPAR *Fp) {
    int more;

    Lev->NumRadarLevels = 1;
    more = NuFParGetWord(Fp);
    while (more != 0 && Lev->NumRadarLevels < 8) {
        Lev->RadarLevelName[Lev->NumRadarLevels] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        Lev->NumRadarLevels++;
        more = NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x468d20
void xCanIgnoreRemap(NUFPAR *Fp) {
    Lev->CanIgnoreCreatureRemaps = 1;
}

// FUNCTION: BIONICLE 0x468d30
void xWaitIntroCutscene(NUFPAR *Fp) {
    Lev->WaitIntroCutscene = 1;
}

// FUNCTION: BIONICLE 0x468d40
void xScene(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    Lev->SceneName = readcfgStringAlloc(Fp->wbuff);
}

// FUNCTION: BIONICLE 0x468d70
void xLevelExtraThing(NUFPAR *Fp) {
    if (Lev->NumLevelExtraThings < 4) {
        NuFParGetWord(Fp);
        Lev->LevelExtraThingNames[Lev->NumLevelExtraThings] = readcfgStringAlloc(Fp->wbuff);
        Lev->LevelExtraThingParams[Lev->NumLevelExtraThings] = NuFParGetInt(Fp);
        Lev->NumLevelExtraThings++;
    }
}

// FUNCTION: BIONICLE 0x468de0
void xSkies(NUFPAR *Fp) {
    Lev->SkydomeIndex[0] = NuFParGetInt(Fp);
    Lev->SkydomeIndex[1] = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x468f10
void xStartPos(NUFPAR *Fp) {
    Lev->StartPos.x = NuFParGetFloat(Fp);
    Lev->StartPos.y = NuFParGetFloat(Fp);
    Lev->StartPos.z = NuFParGetFloat(Fp);
    Lev->StartAng.y = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x468f70
void xEndLevelControl(NUFPAR *Fp) {
    NuFParPopCom(Fp);
    Control = 0;
}

// FUNCTION: BIONICLE 0x468f90
void xLevelControl(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_LevelControl);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x4690b0
void xNewToa(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    Lev->NewToaId = ConvertNameToId(ColourList, Fp->wbuff);
}

// FUNCTION: BIONICLE 0x469400
void xEndContextMove(NUFPAR *Fp) {
    NuFParPopCom(Fp);
    ContextMoveInit = 0;
}

// FUNCTION: BIONICLE 0x469420
void xContextMoveBounds(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->BoundsName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469460
void xContextMovePoint(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->PointName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4694a0
void xContextMoveInterest(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->InterestName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4694e0
void xContextMoveFront(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->FrontName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469520
void xContextMoveBack(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->BackName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469560
void xContextMoveCentre(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->CentreName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4695a0
void xContextMoveTarget(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->TargetName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4695e0
void xContextMoveTargetShootable(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->TargetShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469620
void xContextMoveEdge(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->EdgeName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469660
void xContextMoveWaitStartMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->WaitStartMessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ContextMoveInit->WaitStartMessageVal = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x4696b0
void xContextMoveWaitEndMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->WaitEndMessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ContextMoveInit->WaitEndMessageVal = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x469700
void xContextMoveSetMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit->SetMessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ContextMoveInit->SetMessageVal = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x469750
void xContextMoveInactive(NUFPAR *Fp) {
    ContextMoveInit->InitActive = 0;
}

// FUNCTION: BIONICLE 0x469760
void xContextMoveClosed(NUFPAR *Fp) {
    ContextMoveInit->Closed = 1;
}

// FUNCTION: BIONICLE 0x469770
void xContextMoveAllowCheckpoint(NUFPAR *Fp) {
    ContextMoveInit->AllowCheckpoint = 1;
}

// FUNCTION: BIONICLE 0x469780
void xContextMoveAllowAbilityTarget(NUFPAR *Fp) {
    ContextMoveInit->AllowAbilityTarget = 1;
}

// FUNCTION: BIONICLE 0x469790
void xContextMoveTargetWidth(NUFPAR *Fp) {
    ContextMoveInit->TargetWidth = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x4697b0
void xContextMove(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextMoveInit = (CONTEXTMOVEINIT *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(CONTEXTMOVEINIT);
    memset(ContextMoveInit, 0, sizeof(CONTEXTMOVEINIT));
    ContextMoveInit->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ContextMoveInit->Closed = 0;
    ContextMoveInit->AllowCheckpoint = 0;
    ContextMoveInit->AllowAbilityTarget = 0;
    ContextMoveInit->SetMessageVal = -1;
    ContextMoveInit->WaitStartMessageVal = -1;
    ContextMoveInit->WaitEndMessageVal = -1;
    ContextMoveInit->InitActive = 1;
    ContextMoveInit->Next = Control->ContextMoveInit;
    Control->ContextMoveInit = ContextMoveInit;
    NuFParPushCom(Fp, cfgtab_ContextMovement);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x469850
void xEndContextCamera(NUFPAR *Fp) {
    NuFParPopCom(Fp);
    ContextCameraInit = 0;
}

// FUNCTION: BIONICLE 0x469870
void xContextCameraDist(NUFPAR *Fp) {
    ContextCameraInit->CamDist = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x469890
void xContextCameraBounds(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextCameraInit->BoundsName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x4698d0
void xContextCameraNoAuto(NUFPAR *Fp) {
    ContextCameraInit->NoAuto = 1;
}

// FUNCTION: BIONICLE 0x4698e0
void xContextCameraSpline(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextCameraInit->SplineName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469920
void xContextCameraInactive(NUFPAR *Fp) {
    ContextCameraInit->InitActive = 0;
}

// FUNCTION: BIONICLE 0x469930
void xContextCameraClosed(NUFPAR *Fp) {
    ContextCameraInit->Closed = 1;
}

// FUNCTION: BIONICLE 0x469940
void xContextCamera(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ContextCameraInit = (CONTEXTCAMERAINIT *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(CONTEXTCAMERAINIT);
    memset(ContextCameraInit, 0, sizeof(CONTEXTCAMERAINIT));
    ContextCameraInit->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ContextCameraInit->InitActive = 1;
    ContextCameraInit->Closed = 0;
    ContextCameraInit->CamDist = 1.0f;
    ContextCameraInit->Next = Control->ContextCameraInit;
    Control->ContextCameraInit = ContextCameraInit;
    NuFParPushCom(Fp, cfgtab_ContextCamera);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x4699f0
void xEndShootableExtra(NUFPAR *Fp) {
    NuFParPopCom(Fp);
    ShootableExtra = 0;
}

// FUNCTION: BIONICLE 0x469a10
void xShootableExtraRespawnGoldPuzzle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableExtra->RespawnGoldPuzzleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469a50
void xShootableExtra(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableExtra = (SHOOTABLEEXTRA *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += sizeof(SHOOTABLEEXTRA);
    memset(ShootableExtra, 0, sizeof(SHOOTABLEEXTRA));
    ShootableExtra->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ShootableExtra->Next = Control->ShootableExtra;
    Control->ShootableExtra = ShootableExtra;
    NuFParPushCom(Fp, cfgtab_ShootableExtra);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x469ae0
void xEndShootable(NUFPAR *Fp) {
    SHOOTABLEINIT *init;

    NuFParPopCom(Fp);
    if (ShootableInit != 0) {
        if (ShootableInit->LegoTarget == 100) {
            if (ShootableInit->Vortex) {
                ShootableInit->LegoTarget = 3;
            } else {
                ShootableInit->LegoTarget = ShootableInit->Grow;
            }
        }
        if ((ShootableInit->Vulnerable & 0xe03f7f) == 0) {
            ShootableInit->Vulnerable |= 0xe00000;
        }
        init = ShootableInit;
        ShootableInit = 0;
        if ((init->Vulnerable & 0x3f7f) == 0) {
            init->Vulnerable |= 0x7f;
        }
    } else {
        ShootableInit = 0;
    }
}

// FUNCTION: BIONICLE 0x469b60
void xShootableObj(NUFPAR *Fp) {
    char *name;

    NuFParGetWord(Fp);
    ShootableInit->Objs[ShootableInit->NumCombinedObjs].Name =
        readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    name = Fp->wbuff;
    if (name != 0) {
        ShootableInit->Objs[ShootableInit->NumCombinedObjs].OtherName =
            readcfgStringAllocBuff(name, ParseBufferPtr, ParseBufferEnd);
    }
    ShootableInit->NumCombinedObjs++;
}

// FUNCTION: BIONICLE 0x469bf0
void xShootableDynoMass(NUFPAR *Fp) {
    ShootableInit->DynoMass = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x469c10
void xShootableSetMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ShootableInit->MessageMode = 1;
    ShootableInit->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x469c60
void xShootableAddMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ShootableInit->MessageMode = 2;
    ShootableInit->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x469cb0
void xShootableEffect(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->EffectName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469cf0
void xShootableDetonatePart(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->DetonatePartName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469d90
void xShootableDetonateSFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->DetonateSFXName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469ee0
void xShootableForceField(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->ForceFieldName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x469f20
void xShootableLegoTarget(NUFPAR *Fp) {
    ShootableInit->LegoTarget = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46a010
void xShootableMaxTargetRange(NUFPAR *Fp) {
    ShootableInit->MaxTargetRange = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a1e0
void xShootableStopOnPuzzle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->StopOnPuzzleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a220
void xShootableInitialHits_(NUFPAR *Fp) {
    ShootableInit->InitialHits = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46a240
void xShootableNotLockable(NUFPAR *Fp) {
    ShootableInit->NotLockable = 1;
}

// FUNCTION: BIONICLE 0x46a250
void xShootableRefOnly(NUFPAR *Fp) {
    ShootableInit->RefOnly = 1;
}

// FUNCTION: BIONICLE 0x46a260
void xShootableS2CLoop(NUFPAR *Fp) {
    ShootableInit->S2CLoop = 1;
    ShootableInit->S2CLoopMax = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46a290
void xShootableTargetable_(NUFPAR *Fp) {
    ShootableInit->Targetable = 0;
}

// FUNCTION: BIONICLE 0x46a2c0
void xShootableBlastRadius(NUFPAR *Fp) {
    ShootableInit->BlastRadius = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a2e0
void xShootableBlastDamage(NUFPAR *Fp) {
    ShootableInit->BlastDamage = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46a360
void xShootableHighPriority(NUFPAR *Fp) {
    ShootableInit->HighPriority = 1;
}

// FUNCTION: BIONICLE 0x46a3b0
void xShootableInvMessageName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->InvMessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ShootableInit->InvMessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a400
void xShootableHiddenByShootableName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->HiddenByShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a440
void xShootableHiddenByPuzzle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->HiddenByPuzzleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a480
void xShootableTargetHiddenByShootableName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->TargetHiddenByShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a4c0
void xShootableWobbleScale(NUFPAR *Fp) {
    ShootableInit->WobbleScale = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a4e0
void xShootableHealthPickupChance_(NUFPAR *Fp) {
    ShootableInit->HealthPickupChance = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a500
void xShootableCamRel(NUFPAR *Fp) {
    ShootableInit->CamRel = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a650
void xShootableSpline(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->SplineName = readcfgStringAlloc(Fp->wbuff);
}

// FUNCTION: BIONICLE 0x46a680
void xShootableRandomTimeMin_(NUFPAR *Fp) {
    ShootableInit->RandomTimeMin = NuFParGetFloat(Fp);
    ShootableInit->RandomTimeMax = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a6b0
void xShootableSpawnDelay(NUFPAR *Fp) {
    ShootableInit->SpawnDelay = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a6e0
void xShootableContactDamage(NUFPAR *Fp) {
    ShootableInit->ContactDamage = 1;
    ShootableInit->ContactDamageAmount = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46a710
void xShootableRespawnGoldPuzzle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->RespawnGoldPuzzleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a8e0
void xForceFieldDrawObjName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ForceFieldInit->DrawObjName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a920
void xForceFieldDeactivateTriggerName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ForceFieldInit->DeactivateTriggerName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a960
void xForceFieldDeactiveTime(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ForceFieldInit->DeactiveTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46a980
void xForceFieldReactivateReset(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ForceFieldInit->ReactivateResetName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46a9c0
void xForceFieldMessageName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ForceFieldInit->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ForceFieldInit->DeactivateMessageVal = NuFParGetFloat(Fp);
    ForceFieldInit->ActivateMessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46abc0
void xPuzzleCompletedByUnlockY_(NUFPAR *Fp) {
    PuzzleInit->CompletedByUnlockY = NuFParGetInt(Fp);
    PuzzleInit->CompletedByUnlockX = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46abf0
void xPuzzleSetMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    PuzzleInit->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    PuzzleInit->MessageMode = 1;
    PuzzleInit->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46ac40
void xPuzzleAddMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    PuzzleInit->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    PuzzleInit->MessageMode = 2;
    PuzzleInit->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46ad00
void xPuzzleHiddenByPuzzleName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    PuzzleInit->HiddenByPuzzleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46ad40
void xPuzzleHiddenByShootableName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    PuzzleInit->HiddenByShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46ad80
void xPuzzleRepeatTime(NUFPAR *Fp) {
    PuzzleInit->RepeatTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46ada0
void xPuzzleCutsceneCanisterHiddenId_(NUFPAR *Fp) {
    parSeg->CanisterHiddenId = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46ae00
void xPuzzleCutsceneTriggerRadius_(NUFPAR *Fp) {
    parSeg->TriggerRadius = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46ae20
void xPuzzleCutscenePlayRate_(NUFPAR *Fp) {
    parSeg->PlayRate = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46aeb0
void xPuzzleCutsceneConstractCollision2D_(NUFPAR *Fp) {
    parSeg->ConstractCollision2D = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46aed0
void xPuzzleCutsceneConstractCollisionSpline(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->ConstractCollisionSplineName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46af10
void xPuzzleCutsceneBecomeShootableType_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->BecomeShootableType = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    parSeg->BecomeShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46af70
void xPuzzleCutsceneMinLegoPickups_(NUFPAR *Fp) {
    parSeg->MinLegoPickups = NuFParGetInt(Fp);
    parSeg->MaxLegoPickups = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46b010
void xPuzzleCutsceneTriggerBoundsName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->TriggerBoundsName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46b050
void xPuzzleCutsceneAutomatic_(NUFPAR *Fp) {
    parSeg->Automatic = 1;
    parSeg->NoHoldButton = 1;
}

// FUNCTION: BIONICLE 0x46b060
void xPuzzleCutsceneWaitMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->WaitMessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    parSeg->WaitMessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b240
void xPuzzleCutsceneShockwave(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->ShockwaveName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46b280
void xPuzzleCutsceneShockwaveVFX(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->ShockwaveVFX = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46b400
void xPuzzleCutsceneResetfirst(NUFPAR *Fp) {
    parSeg->ResetFirst = 1;
}

// FUNCTION: BIONICLE 0x46b410
void xPuzzleCutsceneExplodePartName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->ExplodePartName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46b450
void xPuzzleCutsceneFailTime(NUFPAR *Fp) {
    parSeg->FailTime = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b470
void xPuzzleCutsceneHidehotspot(NUFPAR *Fp) {
    parSeg->HideHotSpot = 1;
}

// FUNCTION: BIONICLE 0x46b480
void xPuzzleCutsceneResetToFrame(NUFPAR *Fp) {
    parSeg->ResetToFrame = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46b4a0
void xPuzzleCutsceneIsMagnet(NUFPAR *Fp) {
    parSeg->IsMagnet = 1;
}

// FUNCTION: BIONICLE 0x46b560
void xPuzzleCutsceneNoHoldButton_(NUFPAR *Fp) {
    parSeg->NoHoldButton = 1;
    parSeg->NoPressButton = 1;
    parSeg->HoldDuration = 0;
}

// FUNCTION: BIONICLE 0x46b580
void xPuzzleCutsceneNomagnet(NUFPAR *Fp) {
    parSeg->NoMagnet = 1;
}

// FUNCTION: BIONICLE 0x46b590
void xPuzzleCutsceneNoLockCamera(NUFPAR *Fp) {
    parSeg->NoLockCamera = 1;
}

// FUNCTION: BIONICLE 0x46b5a0
void xPuzzleCutsceneLockCamera(NUFPAR *Fp) {
    parSeg->LockCamera = 1;
}

// FUNCTION: BIONICLE 0x46b5b0
void xPuzzleCutsceneMagnetShake(NUFPAR *Fp) {
    parSeg->MagnetShake = 1;
}

// FUNCTION: BIONICLE 0x46b640
void xPuzzleCutsceneHiddenByShootableName_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->HiddenByShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46b680
void xPuzzleCutsceneHideEntireCutscene_(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->HideEntireCutscene = 1;
    parSeg->HiddenByShootableName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}

// FUNCTION: BIONICLE 0x46b6d0
void xPuzzleCutsceneHaloX_(NUFPAR *Fp) {
    parSeg->HaloX = NuFParGetFloat(Fp);
    parSeg->HaloY = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b700
void xPuzzleCutsceneRepeat(NUFPAR *Fp) {
    parSeg->Repeat = 1;
}

// FUNCTION: BIONICLE 0x46b710
void xPuzzleCutsceneNojiggy(NUFPAR *Fp) {
    parSeg->NoJiggy = 1;
}

// FUNCTION: BIONICLE 0x46b720
void xPuzzleCutsceneYOffset(NUFPAR *Fp) {
    parSeg->YOff = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b9d0
void xPuzzleYOffset(NUFPAR *Fp) {
    PuzzleInit->YOff = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b9f0
void xPuzzleRadarVisible_(NUFPAR *Fp) {
    PuzzleInit->RadarVisible = 1;
}

// FUNCTION: BIONICLE 0x46ba00
void xPuzzleResetToCheckpoint(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    PuzzleInit->ResetToCheckpointName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
}


// FUNCTION: BIONICLE 0x469f80
void xShootableZamorspheres(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 3; i++) {
        ShootableInit->NumZamorspheres[i] = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x469fb0
void xShootableCanisters(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 2; i++) {
        ShootableInit->NumCanisters[i] = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x469fe0
void xShootableMask(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->LegoMaskPickup = ConvertNameToId(ColourList, Fp->wbuff) + 1;
}

// FUNCTION: BIONICLE 0x46a2a0
void xShootableReallyNotTargetable(NUFPAR *Fp) {
    ShootableInit->Targetable = 0;
    ShootableInit->ReallyNotTargetable = 1;
}

// FUNCTION: BIONICLE 0x46a300
void xShootableVulnerable(NUFPAR *Fp) {
    int Flags;

    NuFParGetWord(Fp);
    Flags = ConvertNameToId(VulnerableList, Fp->wbuff);
    if (Flags != -1) {
        if (ShootableVulnInit == 0) {
            ShootableInit->Vulnerable = 0;
        }
        Flags |= ShootableInit->Vulnerable;
        ShootableVulnInit = 1;
        ShootableInit->Vulnerable = Flags;
    }
}

// FUNCTION: BIONICLE 0x46a370
void xShootableNotVulnerable(NUFPAR *Fp) {
    int Flags;

    NuFParGetWord(Fp);
    Flags = ConvertNameToId(VulnerableList, Fp->wbuff);
    if (Flags != -1) {
        ShootableInit->NotVulnerable |= Flags;
    }
}

// FUNCTION: BIONICLE 0x46a520
void xShootableCollRadius(NUFPAR *Fp) {
    ShootableInit->CollRadius = NuFParGetFloat(Fp);
    ShootableInit->CollRadiusYScale = NuFParGetFloat(Fp);
    if (ShootableInit->CollRadiusYScale == 0.0f) {
        ShootableInit->CollRadiusYScale = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x46a5e0
void xShootableVortex(NUFPAR *Fp) {
    ShootableInit->Vortex = 1;
    // STRING: BIONICLE 0x5d2f0c
    if (NuStrICmp(Fp->wbuff, "BOSSVORTEX") == 0) {
        ShootableInit->BossVortex = 1;
    }
    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5d365c
    if (NuStrICmp(Fp->wbuff, "BOMB") == 0) {
        ShootableInit->SmartBomb = 1;
    }
}

// FUNCTION: BIONICLE 0x46a6d0
void xShootableNoRayCast(NUFPAR *Fp) {
    ShootableInit->NoRayCast = 1;
}

// FUNCTION: BIONICLE 0x46a750
void xShootableCritProgress(NUFPAR *Fp) {
    ParseGameCriticalProgress++;
    ShootableInit->GameCriticalProgress = ParseGameCriticalProgress;
}

// FUNCTION: BIONICLE 0x46a770
void xShootable(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit = (SHOOTABLEINIT *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += sizeof(SHOOTABLEINIT);
    InitShootableInit(ShootableInit, 0, readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd));
    ShootableInit->Next = Control->ShootableInit;
    ShootableVulnInit = 0;
    Control->ShootableInit = ShootableInit;
    NuFParPushCom(Fp, cfgtab_Shootable);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x46a800
void xShootableAmend(NUFPAR *Fp) {
    SHOOTABLEINIT *BaseInit;
    SHOOTABLEINIT *MatchInit;

    NuFParGetWord(Fp);
    ShootableInit = (SHOOTABLEINIT *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += sizeof(SHOOTABLEINIT);
    MatchInit = 0;
    for (BaseInit = Control->ShootableInit; BaseInit != 0 && MatchInit == 0; BaseInit = BaseInit->Next) {
        if (BaseInit->Amend == 0 && NuStrICmpWC(BaseInit->Name, Fp->wbuff, 0) == 0) {
            MatchInit = BaseInit;
        }
    }
    InitShootableInit(ShootableInit, MatchInit, readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd));
    ShootableInit->Amend = MatchInit;
    ShootableInit->Amended = 0;
    MatchInit->Amended = 1;
    ShootableInit->Next = Control->ShootableInit;
    Control->ShootableInit = ShootableInit;
    NuFParPushCom(Fp, cfgtab_Shootable);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x46aa10
void xEndForceField(NUFPAR *Fp) {
    NuFParPopCom(Fp);
    ForceFieldInit = 0;
}

// FUNCTION: BIONICLE 0x46aa30
void xForceField(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ForceFieldInit = (FORCEFIELDINIT *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += sizeof(FORCEFIELDINIT);
    memset(ForceFieldInit, 0, sizeof(FORCEFIELDINIT));
    ForceFieldInit->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ForceFieldInit->Next = Control->ForceFieldInit;
    Control->ForceFieldInit = ForceFieldInit;
    NuFParPushCom(Fp, cfgtab_ForceField);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x46aad0
void xEndPuzzle(NUFPAR *Fp) {
    NuFParPopCom(Fp);
    PuzzleInit = 0;
}

// FUNCTION: BIONICLE 0x46aaf0
void xPuzzleReference(NUFPAR *Fp) {
    PuzzleInit->Ref = 1;
    PuzzleInit->Child = (PUZZLESFROMREF *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += 0xc8;
    memset(PuzzleInit->Child, 0, 0xc8);
}

// FUNCTION: BIONICLE 0x46ab40
void xPuzzleUnlockedBy(NUFPAR *Fp) {
    if (Game.GenFlags[0x93] == 0) {
        PuzzleInit->HiddenByUnlockY = NuFParGetInt(Fp);
        PuzzleInit->HiddenByUnlockX = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x46ab80
void xPuzzleUnlockedByCut(NUFPAR *Fp) {
    if (Game.GenFlags[0x93] == 0) {
        PuzzleInit->HiddenByUnlockCutY = NuFParGetInt(Fp);
        PuzzleInit->HiddenByUnlockCutX = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x46ac90
void xPuzzleColour(NUFPAR *Fp) {
    char *txt;

    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5d3664
    txt = NuStrIStr(Fp->wbuff, "upgrade");
    if (txt != 0) {
        *txt = 0;
        PuzzleInit->ColourUpgrade = 1;
    }
    PuzzleInit->Colour = ConvertNameToId(ColourList, Fp->wbuff);
    if (PuzzleInit->Colour == 0 || PuzzleInit->Colour == 1 || PuzzleInit->Colour == 2 || PuzzleInit->Colour == 3 ||
        PuzzleInit->Colour == 5) {
        PuzzleInit->ColourUpgrade = 1;
    }
}

// FUNCTION: BIONICLE 0x46adc0
void xPuzzleCutsceneStage(NUFPAR *Fp) {
    char *Stage;

    Stage = &parSeg->Stage;
    *Stage = NuFParGetInt(Fp);
    if (*Stage < PuzzleInit->Progress) {
        PuzzleInit->Progress = *Stage;
    }
}

// FUNCTION: BIONICLE 0x46ae40
void xPuzzleCutsceneColour(NUFPAR *Fp) {
    char *txt;

    NuFParGetWord(Fp);
    txt = NuStrIStr(Fp->wbuff, "upgrade");
    if (txt != 0) {
        *txt = 0;
        parSeg->SegColourUpgrade = 1;
    }
    parSeg->SegColour = ConvertNameToId(ColourList, Fp->wbuff);
    if (parSeg->SegColour == 0 || parSeg->SegColour == 1 || parSeg->SegColour == 2 || parSeg->SegColour == 3 ||
        parSeg->SegColour == 5) {
        parSeg->SegColourUpgrade = 1;
    }
}

// FUNCTION: BIONICLE 0x46afa0
void xPuzzleCutsceneZamorspheres(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 3; i++) {
        parSeg->NumZamorspheres[i] = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x46afd0
void xPuzzleCutsceneHopScale(NUFPAR *Fp) {
    parSeg->HopScale = NuFParGetFloat(Fp) * 8.0f;
    parSeg->HopAngScale = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b2c0
void xPuzzleCutsceneResetToStage(NUFPAR *Fp) {
    parSeg->ResetToStage = 1;
    parSeg->ResetToStageNumber = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46b4b0
void xPuzzleCutsceneNohold(NUFPAR *Fp) {
    float duration;

    duration = 0.0f;
    NuFParGetOptionalFloat(Fp, &duration);
    parSeg->NoHoldButton = 1;
    parSeg->HoldDuration = duration;
    parSeg->HoldComplete = 0;
    if (parSeg->PickupDelay == 0.0f) {
        parSeg->PickupDelay = 100.0f;
    }
}

// FUNCTION: BIONICLE 0x46b520
void xPuzzleCutsceneDelayPickups(NUFPAR *Fp) {
    float duration;

    duration = 100.0f;
    NuFParGetOptionalFloat(Fp, &duration);
    parSeg->PickupDelay = duration;
    parSeg->bPickupDelay = 1;
}

// FUNCTION: BIONICLE 0x46b740
void xPuzzleCutsceneEnd(NUFPAR *Fp) {
    parSeg = 0;
    NuFParPopCom(Fp);
}

// FUNCTION: BIONICLE 0x46b750
void xPuzzleCutsceneMask(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->LegoMaskPickup = ConvertNameToId(ColourList, Fp->wbuff) + 1;
}

// FUNCTION: BIONICLE 0x46b780
void xPuzzleCutsceneCanisters(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 2; i++) {
        parSeg->NumCanisters[i] = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x46b7b0
void xPuzzleCutsceneGoldRequired(NUFPAR *Fp) {
    int amount;
    int i;

    for (i = 0; i < 4; i++) {
        amount = NuFParGetInt(Fp);
        if (amount == 0) {
            amount = 650;
        }
        parSeg->GoldAmountRequired[parSeg->GoldAmountsStored] = amount;
        parSeg->GoldAmountsStored++;
    }
}

// FUNCTION: BIONICLE 0x46b9a0
void xPuzzleRepeat(NUFPAR *Fp) {
    int count;

    count = NuFParGetInt(Fp);
    if (count != 0) {
        PuzzleInit->RepeatCountInit = count;
    } else {
        PuzzleInit->RepeatCountInit = -1;
    }
    PuzzleInit->RepeatCount = PuzzleInit->RepeatCountInit;
}

// FUNCTION: BIONICLE 0x46ba40
void xPuzzleCritProgress(NUFPAR *Fp) {
    ParseGameCriticalProgress++;
    PuzzleInit->GameCriticalProgress = ParseGameCriticalProgress;
}

// FUNCTION: BIONICLE 0x46b5c0
void xPuzzleCutsceneSfx(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->SfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    while (Fp->wbuff[0] != 0) {
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5d36c4
        if (NuStrICmp(Fp->wbuff, "noloop") == 0) {
            parSeg->NoLoopSfx = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x46b0b0
void xPuzzleCutsceneMessage(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5d36a4
    if (NuStrICmp(Fp->wbuff, "StartStopAdd") == 0) {
        parSeg->MessageMode = 6;
    // STRING: BIONICLE 0x5d3698
    } else if (NuStrICmp(Fp->wbuff, "StartAdd") == 0) {
        parSeg->MessageMode = 4;
    } else if (NuStrICmp(Fp->wbuff, "Add") == 0) {
        parSeg->MessageMode = 2;
    // STRING: BIONICLE 0x5d3684
    } else if (NuStrICmp(Fp->wbuff, "StartStopSet") == 0) {
        parSeg->MessageMode = 5;
    // STRING: BIONICLE 0x5d3678
    } else if (NuStrICmp(Fp->wbuff, "StartSet") == 0) {
        parSeg->MessageMode = 3;
    // STRING: BIONICLE 0x5d3674
    } else if (NuStrICmp(Fp->wbuff, "Set") == 0) {
        parSeg->MessageMode = 1;
    // STRING: BIONICLE 0x5d366c
    } else if (NuStrICmp(Fp->wbuff, "SetTime") == 0) {
        parSeg->MessageMode = 7;
        parSeg->MessageTime = NuFParGetFloat(Fp);
    }
    NuFParGetWord(Fp);
    parSeg->MessageName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    parSeg->MessageVal = NuFParGetFloat(Fp);
}

// FUNCTION: BIONICLE 0x46b300
void xPuzzleCutsceneSpawn(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    parSeg->SpawnMode = 1;
    // STRING: BIONICLE 0x5d36bc
    if (NuStrICmp(Fp->wbuff, "Start") == 0) {
        parSeg->SpawnMode = 0;
    }
    // STRING: BIONICLE 0x5d36b4
    if (NuStrICmp(Fp->wbuff, "Stop") == 0) {
        parSeg->SpawnMode = 1;
    }
    parSeg->SpawnMin = NuFParGetInt(Fp);
    parSeg->SpawnMax = NuFParGetInt(Fp);
    parSeg->SpawnCount = 0;
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != 0 && Fp->wbuff[0] != ';') {
        parSeg->SpawnCritters[parSeg->SpawnCount] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        parSeg->SpawnCount++;
        NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x46b800
void xPuzzleCutsceneBegin(NUFPAR *Fp) {
    PUZZLESEGMENT *oldParSeg;
    PUZZLESEGMENT *seg;

    PUZZLESEGMENT *last;

    oldParSeg = 0;
    if (PuzzleInit->PuzzleSegment == 0) {
        seg = (PUZZLESEGMENT *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
        PuzzleInit->PuzzleSegment = seg;
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += sizeof(PUZZLESEGMENT);
    } else {
        last = PuzzleInit->PuzzleSegment;
        while (last->Next != 0) {
            last = last->Next;
        }
        last->Next = (PUZZLESEGMENT *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += sizeof(PUZZLESEGMENT);
        seg = last->Next;
        oldParSeg = last;
    }
    memset(seg, 0, sizeof(PUZZLESEGMENT));
    seg->Prev = oldParSeg;
    PuzzleInit->NumSegments++;
    seg->bPickupDelay = 0;
    seg->HopAngScale = 1.0f;
    seg->HaloX = 1.0f;
    seg->HaloY = 1.0f;
    seg->Stage = 1;
    seg->BecomeShootableType = 0;
    seg->BecomeShootableName = 0;
    seg->BecomeShootable = 0;
    seg->LegoMaskPickup = 0;
    seg->PlayRate = 0.0f;
    seg->Parent = PuzzleInit;
    seg->HopScale = 8.0f;
    seg->TriggerRadius = 10.0f;
    seg->PickupDelay = 100.0f;
    seg->CanisterHiddenId = -1;
    seg->SegColour = -1;
    seg->NoJiggy = PuzzleInit->NumSegments > 1;
    parSeg = seg;
    seg->ResetToFrame = -1;
    NuFParGetWord(Fp);
    parSeg->CutsceneName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParPushCom(Fp, cfgtab_PuzzleCutscene);
}

// GLOBAL: BIONICLE 0x650a40
static leveldata_s LevelBuf;

/* The level named "Default" (a template the other levels' blocks can start from). */
// GLOBAL: BIONICLE 0x6509f4
static leveldata_s *DefaultLev;

// FUNCTION: BIONICLE 0x46ba60
void DefineLevel(NUFPAR *Fp) {
    int i;
    int j;

    Lev = &LevelBuf;
    memset(Lev, 0, sizeof(leveldata_s));
    Lev->EnvBright = 0x20000000;
    Lev->IntEnvBright = -1;
    Lev->SkydomeIndex[0] = -1;
    Lev->SkydomeIndex[1] = -1;
    Lev->FarPlane = -1.0f;
    Lev->NearPlane = -1.0f;
    Lev->DesiredZamors = 3000;
    Lev->NumLevelExtraThings = 0;
    Lev->BitDepth = 32;
    Lev->NewToaId = -1;
    Lev->DefaultGoldAmount = 650;
    Lev->NumCharAreas = 0;
    Lev->NumLevelChars = 0;
    // STRING: BIONICLE 0x5d36d4
    Lev->CharAreaName[Lev->NumCharAreas] = "Common";
    Lev->CharAreaStart[Lev->NumCharAreas] = 0;
    Lev->NumCharAreas++;
    Lev->CreatureKillY = -500.0f;
    Lev->MaskCheckpointInitial[0] = 0;
    Lev->NumMaskCheckpoints = 1;
    Lev->LevelMusicCount = 0;
    memset(Lev->LevelMusic, 0, sizeof(Lev->LevelMusic));
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseGameCriticalProgress = 0;
    for (i = 0; i < 15; i++) {
        Lev->TintColours[i].Name = NULL;
        Lev->TintColours[i].Col = -1;
        Lev->TintColours[i].Mode = -1;
    }
    for (i = 0; i < 10; i++) {
        Lev->TintSplines[i].Name = NULL;
        Lev->TintSplines[i].InSpline = NULL;
        Lev->TintSplines[i].OutSpline = NULL;
        for (j = 0; j < 8; j++) {
            Lev->TintSplines[i].TintColour[j] = NULL;
            Lev->TintSplines[i].Alphas[j] = -1.0f;
        }
    }
    for (i = 0; i < 8; i++) {
        Lev->DayTransitions[i] = 0.0f;
    }
    for (i = 0; i < 10; i++) {
        Lev->AmbSfx[i].Name = NULL;
        Lev->AmbSfx[i].Vol = 0.0f;
        Lev->AmbSfx[i].MinTime = -1;
        Lev->AmbSfx[i].MaxTime = -1;
        Lev->AmbSfx[i].Timer = 0.0f;
        Lev->AmbSfx[i].Looping = 0;
    }
    for (i = 0; i < 7; i++) {
        Lev->AmbArea[i].Name = NULL;
        Lev->AmbArea[i].Vol = 0.0f;
        for (j = 0; j < 4; j++) {
            Lev->AmbArea[i].Sfx[j] = NULL;
        }
        Lev->AmbArea[i].InSpline = NULL;
        Lev->AmbArea[i].OutSpline = NULL;
        Lev->AmbArea[i].Active = 0;
    }
    Control = &Lev->LevelControl;
    Control->ContextCameraInit = NULL;
    Control->ContextMoveInit = NULL;
    Control->ShootableInit = NULL;
    Control->PuzzleInit = NULL;
    Control->ShootableExtra = NULL;
    NuFParPushCom(Fp, cfgtab_Level);
    NuFParGetWord(Fp);
    Lev->Name = readcfgStringAlloc(Fp->wbuff);
    // STRING: BIONICLE 0x5d36cc
    if (NuStrICmp(Lev->Name, "Default") == 0) {
        DefaultLev = Lev;
    }
    for (i = 0; i < 6; i++) {
        Lev->Lights[i] = DefaultLights;
    }
}

// FUNCTION: BIONICLE 0x46c0b0
void DefineSceneLights(NUFPAR *Fp) {
    char *Name;

    NuFParPushCom(Fp, cfgtab_SceneLight);
    NuFParGetWord(Fp);
    Name = readcfgStringAlloc(Fp->wbuff);
    // STRING: BIONICLE 0x5d3408
    if (NuStrICmp(Name, "SCENE") == 0) {
        CurrentLight = &Lev->Lights[0];
    } else {
        CurrentLight = 0;
    }
}

// FUNCTION: BIONICLE 0x46c110
void xSkySortPri(NUFPAR *Fp) {
    Game.SortPrioritySky = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46c130
void xHorizonSortPri(NUFPAR *Fp) {
    Game.SortPriorityHorizon = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46c150
void xSpecularSortPri(NUFPAR *Fp) {
    Game.SortPrioritySpecular = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46c170
void xSetPirakaMem(NUFPAR *Fp) {
    Game.PirakaMemSlotSize = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46c190
void xSetIdleAnimMem(NUFPAR *Fp) {
    Game.IdleAnimMemSize = NuFParGetInt(Fp);
}

// FUNCTION: BIONICLE 0x46c1b0
void xSetReserveMem(NUFPAR *Fp) {
    if (Game.GenFlags[0x85] == 0) {
        Game.ReserveMemSize = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x46c1e0
void xSetCharPermMem(NUFPAR *Fp) {
    int i;

    if (Game.NoAiCreatures == 0) {
        for (i = 0; i < 3; i++) {
            Game.CharPermMemSize[i] = NuFParGetInt(Fp);
        }
    }
}

// FUNCTION: BIONICLE 0x46c210
void xSetWeapPermMem(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 7; i++) {
        Game.WeapPermMemSize[i] = NuFParGetInt(Fp) << 1;
    }
}

// FUNCTION: BIONICLE 0x46c2b0
void DefineGlobal(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_Global);
}

// FUNCTION: BIONICLE 0x46c4a0
void xDefineDifficultyLevel(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_DifficultyLevel);
    memset(Game.CreatureDiffLevels, -1, sizeof(Game.CreatureDiffLevels));
}

// FUNCTION: BIONICLE 0x46c540
void xEndLevelsAvail(NUFPAR *Fp) {
    if (CurrentLevelsAvailMatched != 0 && Game.LevelName == 0 && LevelsAvail->NumLevelsAvail != 0) {
        Game.LevelName = LevelsAvail->LevelName[0];
    }
    NuFParPopCom(Fp);
}

// FUNCTION: BIONICLE 0x46c670
void xDefault(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    if (CurrentLevelsAvailMatched != 0 && Game.LevelName == 0) {
        Game.LevelName = readcfgStringAlloc(Fp->wbuff);
    }
}

/* LEVEL <name> [UNLOCK n] [<status> | Levels <cfg> <status>] ...: adds a level to the available
 * levels, or inserts it into the set being read (LevelSetInsert). */
// FUNCTION: BIONICLE 0x46c6b0
void xLevel(NUFPAR *Fp) {
    char *Name;
    char *RemapName;
    char *UnlockName;
    char *UnlockChar;
    int Status;
    int AllMem;
    int CompleteId;
    int BossUnlock;
    int UnlockBy;
    int BonusStage;
    int Rules;
    signed char Masks[4];
    int i;
    int Indx;
    int Pos;

    NuFParGetWord(Fp);
    char *CFGPath;
    if (CurrentLevelsAvailMatched != 0) {
        Status = 0;
        UnlockName = 0;
        UnlockChar = 0;
        CompleteId = 0;
        UnlockBy = 0;
        BossUnlock = 0;
        AllMem = 0;
        BonusStage = 0;
        Rules = 0;
        Masks[0] = -1;
        Masks[1] = -1;
        Masks[2] = -1;
        Masks[3] = -1;
        Name = readcfgStringAlloc(Fp->wbuff);
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5d3758
        if (NuStrNICmp("UNLOCK", Fp->wbuff, -1) == 0) {
            NuFParGetWord(Fp);
            UnlockName = readcfgStringAlloc(Fp->wbuff);
            NuFParGetWord(Fp);
        }
        CFGPath = 0;
        if (Fp->wbuff[0] != 0) {
            // STRING: BIONICLE 0x5d3750
            if (NuStrNICmp("Levels", Fp->wbuff, -1) == 0) {
                CFGPath = readcfgStringAlloc(Fp->wbuff);
                NuFParGetWord(Fp);
                Status = ConvertNameToId(LevelStatusList, Fp->wbuff);
                if (Status == -1) {
                    Status = 0;
                }
            } else {
                Status = ConvertNameToId(LevelStatusList, Fp->wbuff);
                if (Status == -1) {
                    Status = 0;
                }
                NuFParGetWord(Fp);
                if (NuStrNICmp("UNLOCK", Fp->wbuff, -1) == 0) {
                    NuFParGetWord(Fp);
                    UnlockName = readcfgStringAlloc(Fp->wbuff);
                    NuFParGetWord(Fp);
                }
                CFGPath = readcfgStringAlloc(Fp->wbuff);
            }
        }
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5d3748
        if (NuStrNICmp("Allmem", Fp->wbuff, -1) == 0) {
            AllMem = 1;
            NuFParGetWord(Fp);
        }
        // STRING: BIONICLE 0x5d373c
        if (NuStrNICmp("AllmemNGC", Fp->wbuff, -1) == 0) {
            NuFParGetWord(Fp);
        }
        if (NuStrNICmp("UNLOCK", Fp->wbuff, -1) == 0) {
            NuFParGetWord(Fp);
            UnlockName = readcfgStringAlloc(Fp->wbuff);
            NuFParGetWord(Fp);
        }
        // STRING: BIONICLE 0x5d3730
        if (NuStrNICmp("COMPLETEID", Fp->wbuff, -1) == 0) {
            CompleteId = NuFParGetInt(Fp);
            NuFParGetWord(Fp);
        }
        // STRING: BIONICLE 0x5d3724
        if (NuStrNICmp("BOSSUNLOCK", Fp->wbuff, -1) == 0) {
            BossUnlock = 1;
            NuFParGetWord(Fp);
        }
        // STRING: BIONICLE 0x5d3718
        if (NuStrNICmp("UNLOCKBY", Fp->wbuff, -1) == 0) {
            UnlockBy = NuFParGetInt(Fp);
            NuFParGetWord(Fp);
        }
        // STRING: BIONICLE 0x5d3710
        if (NuStrNICmp("MASKS", Fp->wbuff, -1) == 0) {
            for (i = 0; i < 4; i++) {
                Masks[i] = NuFParGetInt(Fp);
            }
        }
        if (Fp->wbuff[0] != 0) {
            RemapName = readcfgStringAlloc(Fp->wbuff);
        } else {
            RemapName = Name;
        }
        // STRING: BIONICLE 0x5d3704
        if (NuStrNICmp("BONUSSTAGE", Fp->wbuff, -1) == 0) {
            BonusStage = NuFParGetInt(Fp);
            Rules = 2;
        }
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5d36f8
        if (NuStrNICmp("UNLOCKCHAR", Fp->wbuff, -1) == 0) {
            NuFParGetWord(Fp);
            UnlockChar = readcfgStringAlloc(Fp->wbuff);
            NuFParGetWord(Fp);
        }
        // STRING: BIONICLE 0x5d36ec
        if (NuStrNICmp("STAGERULES", Fp->wbuff, -1) == 0) {
            Rules = NuFParGetInt(Fp);
        }
        Pos = LevelSetInsertIndx;
        Indx = LevelsAvail->NumLevelsAvail;
        if (Indx < 50) {
            if (LevelSetInsert != 0) {
                if (Indx > LevelsAvail->LevelSet[Pos].Indx) {
                    do {
                        LevelsAvail->LevelName[Indx] = LevelsAvail->LevelName[Indx - 1];
                        LevelsAvail->RemapName[Indx] = LevelsAvail->RemapName[Indx - 1];
                        LevelsAvail->LevelCFGPath[Indx] = LevelsAvail->LevelCFGPath[Indx - 1];
                        LevelsAvail->Status[Indx] = LevelsAvail->Status[Indx - 1];
                        LevelsAvail->RulesType[Indx] = Rules;
                        Indx--;
                    } while (Indx > LevelsAvail->LevelSet[Pos].Indx);
                }
                LevelsAvail->LevelName[Indx] = Name;
                LevelsAvail->RemapName[Indx] = RemapName;
                LevelsAvail->LevelCFGPath[Indx] = CFGPath;
                LevelsAvail->Status[Indx] = Status;
                for (Pos++; Pos < LevelsAvail->NumLevelSets; Pos++) {
                    LevelsAvail->LevelSet[Pos].Indx++;
                }
                LevelsAvail->NumLevelsAvail++;
            } else {
                LevelsAvail->LevelName[Indx] = Name;
                LevelsAvail->RemapName[LevelsAvail->NumLevelsAvail] = RemapName;
                if (UnlockName != 0) {
                    LevelsAvail->UnlockBonusId[Indx] = ConvertNameToId(BossCDataNameList, UnlockName);
                } else {
                    LevelsAvail->UnlockBonusId[Indx] = -1;
                }
                if (UnlockChar != 0) {
                    LevelsAvail->UnlockCharId[Indx] = ConvertNameToId(BossCDataNameList, UnlockChar);
                } else {
                    LevelsAvail->UnlockCharId[Indx] = -1;
                }
                if (Game.GenFlags[0x67] != 0) {
                    AllMem = 1;
                }
                LevelsAvail->CompletionId[Indx] = CompleteId;
                LevelsAvail->BossUnlock[Indx] = BossUnlock;
                LevelsAvail->UnlockedById[Indx] = UnlockBy;
                LevelsAvail->AllMem[Indx] = AllMem;
                LevelsAvail->BonusStage[Indx] = BonusStage;
                LevelsAvail->RulesType[Indx] = Rules;
                LevelsAvail->LevelCFGPath[LevelsAvail->NumLevelsAvail] = CFGPath;
                LevelsAvail->Status[LevelsAvail->NumLevelsAvail] = Status;
                LevelsAvail->GoldMasksAvailable[LevelsAvail->NumLevelsAvail][0] = Masks[0];
                LevelsAvail->GoldMasksAvailable[LevelsAvail->NumLevelsAvail][1] = Masks[1];
                LevelsAvail->GoldMasksAvailable[LevelsAvail->NumLevelsAvail][2] = Masks[2];
                LevelsAvail->GoldMasksAvailable[LevelsAvail->NumLevelsAvail][3] = Masks[3];
                LevelsAvail->NumLevelsAvail++;
            }
        }
    } else {
        NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x46cce0
void DefineLevelsAvail(NUFPAR *Fp) {
    int i;
    int j;

    NuFParGetWord(Fp);
    CurrentLevelsAvailMatched = NuStrICmp(Game.LevelAvailName, Fp->wbuff) == 0;
    if (CurrentLevelsAvailMatched != 0) {
        if (LevelsAvail == 0) {
            LevelsAvail = (LevelsAvailData *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
            ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
            ParseBufferPtr->intaddr += sizeof(LevelsAvailData);
            memset(LevelsAvail, 0, sizeof(LevelsAvailData));
            LevelsAvail->Name = readcfgStringAlloc(Fp->wbuff);
            LevelsAvail->NumLevelSets = 0;
            for (i = 0; i < 50; i++) {
                for (j = 0; j < 4; j++) {
                    LevelsAvail->GoldMasksAvailable[i][j] = -1;
                    LevelsAvail->OriginalGoldMasksAvailable[i][j] = -1;
                }
            }
        }
        NuFParPushCom(Fp, cfgtab_LevelsAvail);
    } else {
        NuFParPushCom(Fp, cfgtab_LevelsAvailIgnore);
    }
}

// FUNCTION: BIONICLE 0x46cdd0
void DefineUnlockBonus(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_UnlockBonus);
}

// FUNCTION: BIONICLE 0x468fb0
void xStartMask(NUFPAR *Fp) {
    int Indx;
    int MaskId;

    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5d35e4
    if (NuStrNICmp("CheckPoint", Fp->wbuff, -1) == 0) {
        Indx = Lev->NumMaskCheckpoints;
        Lev->MaskCheckPointNames[Indx] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        NuFParGetWord(Fp);
    } else {
        Indx = 0;
        Lev->MaskCheckPointNames[0] = 0;
    }
    Lev->MaskCheckpointInitial[Indx] = 0;
    Lev->MaskCheckpointDefault[Indx] = -1;
    do {
        MaskId = ConvertNameToId(ColourList, Fp->wbuff);
        if (MaskId != -1) {
            if (Lev->MaskCheckpointDefault[Indx] == -1) {
                Lev->MaskCheckpointDefault[Indx] = MaskId;
            }
            Lev->MaskCheckpointInitial[Indx] |= 1 << MaskId;
        }
    } while (NuFParGetWord(Fp) != 0);
    if (Indx != 0) {
        Lev->NumMaskCheckpoints++;
    }
}

// FUNCTION: BIONICLE 0x4690e0
void xAbilityJump(NUFPAR *Fp) {
    ABILITYINIT *AbilityInit;

    AbilityInit = (ABILITYINIT *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(ABILITYINIT) + 8;
    memset(AbilityInit, 0, sizeof(ABILITYINIT) + 8);
    AbilityInit->Data = (ABILITYINITDATA *)(AbilityInit + 1);
    NuFParGetWord(Fp);
    AbilityInit->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    if (NuFParGetWord(Fp) != 0) {
        do {
            // STRING: BIONICLE 0x5d35f0
            if (NuStrICmp(Fp->wbuff, "hidden") == 0) {
                NuFParGetWord(Fp);
                AbilityInit->HiddenByShootableName =
                    readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
            }
            // STRING: BIONICLE 0x5d2ebc
            if (NuStrICmp(Fp->wbuff, "PROGRESS") == 0) {
                ParseGameCriticalProgress++;
                AbilityInit->GameCriticalProgress = ParseGameCriticalProgress;
            }
        } while (NuFParGetWord(Fp) != 0);
    }
    AbilityInit->Next = Control->AbilityInit;
    Control->AbilityInit = AbilityInit;
}

// FUNCTION: BIONICLE 0x4691f0
void xAbilityGeneric(NUFPAR *Fp) {
    ABILITYINIT *AbilityInit;

    AbilityInit = (ABILITYINIT *)((ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 3) & ~(bh_uintptr_t)3;
    ParseBufferPtr->intaddr += sizeof(ABILITYINIT);
    memset(AbilityInit, 0, sizeof(ABILITYINIT));
    AbilityInit->Data = 0;
    NuFParGetWord(Fp);
    AbilityInit->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    AbilityInit->ClimbStrafeMode = 1;
    AbilityInit->ClimbStrafeSplineLookAhead = 0.0f;
    if (NuFParGetWord(Fp) != 0) {
        do {
            if (NuStrICmp(Fp->wbuff, "hidden") == 0) {
                NuFParGetWord(Fp);
                AbilityInit->HiddenByShootableName =
                    readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
            }
            // STRING: BIONICLE 0x5d3638
            if (NuStrICmp(Fp->wbuff, "VerticalStrafe") == 0) {
                AbilityInit->ClimbStrafeMode = 1;
            }
            // STRING: BIONICLE 0x5d3624
            if (NuStrICmp(Fp->wbuff, "VerticalDownStrafe") == 0) {
                AbilityInit->ClimbStrafeMode = 2;
            }
            // STRING: BIONICLE 0x5d3614
            if (NuStrICmp(Fp->wbuff, "SplineStrafe") == 0 ||
                // STRING: BIONICLE 0x5d3604
                NuStrICmp(Fp->wbuff, "SplineStrafe2") == 0) {
                AbilityInit->ClimbStrafeMode = 3;
                if (NuStrICmp(Fp->wbuff, "SplineStrafe2") == 0) {
                    AbilityInit->ClimbStrafeMode = 4;
                }
                NuFParGetWord(Fp);
                AbilityInit->ClimbStrafeSplineName[0] =
                    readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
                NuFParGetWord(Fp);
                AbilityInit->ClimbStrafeSplineName[1] =
                    readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
                AbilityInit->ClimbStrafeSplineLookAhead = NuFParGetFloat(Fp);
            }
            // STRING: BIONICLE 0x5d35f8
            if (NuStrICmp(Fp->wbuff, "NoStrafe") == 0) {
                AbilityInit->ClimbStrafeMode = 0;
            }
            if (NuStrICmp(Fp->wbuff, "PROGRESS") == 0) {
                ParseGameCriticalProgress++;
                AbilityInit->GameCriticalProgress = ParseGameCriticalProgress;
            }
        } while (NuFParGetWord(Fp) != 0);
    }
    AbilityInit->Next = Control->AbilityInit;
    Control->AbilityInit = AbilityInit;
}

// FUNCTION: BIONICLE 0x46c2d0
void xCreatureRemap(NUFPAR *Fp) {
    char EasyName[64];
    char HardName[64];
    int CreId;
    int i;
    creaturedata_s *cdata;

    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5d36e4
    sprintf(EasyName, "%s Easy", Fp->wbuff);
    // STRING: BIONICLE 0x5d36dc
    sprintf(HardName, "%s Hard", Fp->wbuff);
    CreId = ConvertNameToId(CDiffCreNameList, Fp->wbuff);
    if (CreId != -1 && Game.CharPermMemSize[CreId] != 0) {
        for (i = 0; i < 6; i++) {
            NuFParGetWord(Fp);
            cdata = CData.GetCData(Fp->wbuff);
            if (cdata != NULL) {
                Game.CreatureDiffRemaps[CreId * 6 + i] = cdata;
                cdata->DiffRemapIndxA = CreId;
                cdata->DiffRemapIndxB = cdata->name[0] - '1';
                Game.CreatureColourRemaps[CreId * 6 + cdata->DiffRemapIndxB] = cdata;
                if (cdata->DiffRemapIndxB != 0) {
                    cdata->DiffRemapIndxB = 1;
                }
                if (cdata->DiffRemapIndxB != 0) {
                    Game.CreatureDiffSimpleName[CreId][cdata->DiffRemapIndxB] = readcfgStringAllocBuff(HardName, ParseBufferPtr, ParseBufferEnd);
                } else {
                    Game.CreatureDiffSimpleName[CreId][cdata->DiffRemapIndxB] = readcfgStringAllocBuff(EasyName, ParseBufferPtr, ParseBufferEnd);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x46c410
void xSetDifficultyLevel(NUFPAR *Fp) {
    int LevIndx;
    int CreIndx;
    int i;

    LevIndx = NuFParGetInt(Fp);
    NuFParGetWord(Fp);
    if (LevIndx >= 0 && LevIndx < 32 && Fp->wbuff[0] != 0) {
        while (Fp->wbuff[0] != 0 && Fp->wbuff[0] != ';') {
            CreIndx = ConvertNameToId(CDiffCreNameList, Fp->wbuff);
            if (CreIndx != -1) {
                for (i = 0; i < 2; i++) {
                    Game.CreatureDiffLevels[LevIndx][CreIndx][i] = NuFParGetInt(Fp) - 1;
                }
            }
            NuFParGetWord(Fp);
        }
    }
}

// FUNCTION: BIONICLE 0x46c4d0
void xEndDifficultyLevel(NUFPAR *Fp) {
    int k;
    int j;

    NuFParPopCom(Fp);
    for (k = 0; k < 3; k++) {
        if (Game.CreatureDiffLevels[0][k][0] == -1) {
            Game.CreatureDiffLevels[0][k][0] = 0;
        }
        if (Game.CreatureDiffLevels[0][k][1] == -1) {
            Game.CreatureDiffLevels[0][k][1] = 1;
        }
    }
    for (j = 1; j < 32; j++) {
        for (k = 0; 3 > k; k++) {
            if (Game.CreatureDiffLevels[j][k][0] == -1) {
                Game.CreatureDiffLevels[j][k][0] = Game.CreatureDiffLevels[j - 1][k][0];
            }
            if (Game.CreatureDiffLevels[j][k][1] == -1) {
                Game.CreatureDiffLevels[j][k][1] = Game.CreatureDiffLevels[j - 1][k][1];
            }
        }
    }
}

// FUNCTION: BIONICLE 0x46c570
void xLevelSet(NUFPAR *Fp) {
    int i;

    LevelSetInsert = 0;
    NuFParGetWord(Fp);
    if (CurrentLevelsAvailMatched != 0) {
        for (i = 0; i < LevelsAvail->NumLevelSets; i++) {
            if (NuStrICmp(Fp->wbuff, LevelsAvail->LevelSet[i].Name) == 0) {
                LevelSetInsertIndx = i;
                LevelSetInsert = 1;
                return;
            }
        }
        if (LevelSetInsert == 0) {
            LevelsAvail->LevelSet[LevelsAvail->NumLevelSets].Name = readcfgStringAlloc(Fp->wbuff);
            LevelsAvail->LevelSet[LevelsAvail->NumLevelSets].Indx = LevelsAvail->NumLevelsAvail;
            LevelsAvail->LevelSet[LevelsAvail->NumLevelSets].LevType =
                ConvertNameToId(LevTypeConvertList, LevelsAvail->LevelSet[LevelsAvail->NumLevelSets].Name);
            LevelsAvail->NumLevelSets++;
        }
    }
}

// FUNCTION: BIONICLE 0x46cdf0
void xUnlockBonus(NUFPAR *Fp) {
    char *UBName;
    char *UBPath;
    char *UBString;
    char *UBString2;
    int index;
    int i;

    NuFParGetWord(Fp);
    UBName = readcfgStringAlloc(Fp->wbuff);
    NuFParGetWord(Fp);
    UBPath = readcfgStringAlloc(Fp->wbuff);
    NuFParGetWord(Fp);
    UBString = readcfgStringAlloc(Fp->wbuff);
    NuFParGetWord(Fp);
    UBString2 = readcfgStringAlloc(Fp->wbuff);
    index = ConvertNameToId(BossCDataNameList, UBName);
    if (index >= 0) {
        for (i = 0; i < 4; i++) {
            *((char *)DAT_0064dc44 + index * 20 + 0x302c + i) = NuFParGetInt(Fp);
        }
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x301c) = UBName;
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x3020) = UBString;
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x3024) = UBString2;
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x3028) = UBPath;
    }
}

// FUNCTION: BIONICLE 0x46cee0
void xUnlockMask(NUFPAR *Fp) {
    char *UBName;
    char *UBPath;
    char *UBString;
    int index;

    index = NuFParGetInt(Fp);
    NuFParGetWord(Fp);
    UBName = readcfgStringAlloc(Fp->wbuff);
    NuFParGetWord(Fp);
    UBPath = readcfgStringAlloc(Fp->wbuff);
    NuFParGetWord(Fp);
    UBString = readcfgStringAlloc(Fp->wbuff);
    if (index >= 0) {
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x32ec) = UBName;
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x32f0) = UBString;
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x32f8) = UBPath;
    }
}

// FUNCTION: BIONICLE 0x46cf70
void xUnlockAchieve(NUFPAR *Fp) {
    char *UBName;
    char *UBString;
    int index;

    index = NuFParGetInt(Fp);
    NuFParGetWord(Fp);
    UBName = readcfgStringAlloc(Fp->wbuff);
    NuFParGetWord(Fp);
    UBString = readcfgStringAlloc(Fp->wbuff);
    if (index >= 0) {
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x3abc) = UBName;
        *(char **)((char *)DAT_0064dc44 + index * 20 + 0x3ac0) = UBString;
    }
}

// FUNCTION: BIONICLE 0x469d30
void xShootableDetonateParticle(NUFPAR *Fp) {
    int i;

    NuFParGetWord(Fp);
    for (i = 0; i < 3; i++) {
        if (ShootableInit->DetonateParticleName[i] == 0) {
            ShootableInit->DetonateParticleName[i] = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        }
    }
}

// FUNCTION: BIONICLE 0x469dd0
void xShootableSpawn(NUFPAR *Fp) {
    ShootableInit->SpawnMin = NuFParGetInt(Fp);
    ShootableInit->SpawnMax = NuFParGetInt(Fp);
    ShootableInit->SpawnCount = 0;
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != 0 && Fp->wbuff[0] != ';') {
        ShootableInit->SpawnCritters[ShootableInit->SpawnCount] =
            readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        ShootableInit->SpawnCount++;
        NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x469e70
void xShootableSpawnPuzzle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    while (Fp->wbuff[0] != 0 && Fp->wbuff[0] != ';') {
        ShootableInit->SpawnPuzzleName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        ShootableInit->SpawnPuzzleChance = NuFParGetFloatRDP(Fp);
        NuFParGetWord(Fp);
    }
}

// FUNCTION: BIONICLE 0x469f40
void xShootableLegoPickups(NUFPAR *Fp) {
    ShootableInit->MinLegoPickups = NuFParGetInt(Fp);
    ShootableInit->MaxLegoPickups = NuFParGetInt(Fp);
    if (ShootableInit->MaxLegoPickups < ShootableInit->MinLegoPickups) {
        ShootableInit->MaxLegoPickups = ShootableInit->MinLegoPickups;
    }
}

// FUNCTION: BIONICLE 0x46a030
void xShootableCutscene(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->CutsceneName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    ShootableInit->CutTriggerMode = 0;
    while (Fp->wbuff[0] != 0) {
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5d364c
        if (NuStrICmp(Fp->wbuff, "ANY") == 0) {
            ShootableInit->CutTriggerMode++;
        // STRING: BIONICLE 0x5d3648
        } else if (NuStrICmp(Fp->wbuff, "ALL") == 0) {
            ShootableInit->CutTriggerMode += 2;
        // STRING: BIONICLE 0x5d2e24
        } else if (NuStrICmp(Fp->wbuff, "MESSAGE") == 0) {
            ShootableInit->CutTriggerMode += 4;
        // STRING: BIONICLE 0x5d2d54
        } else if (NuStrICmp(Fp->wbuff, "SFX") == 0) {
            NuFParGetWord(Fp);
            ShootableInit->CutsceneSfxName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
        }
    }
}

// FUNCTION: BIONICLE 0x46a160
void xShootableRebuild(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    ShootableInit->RebuildCutsceneName = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    NuFParGetWord(Fp);
    // STRING: BIONICLE 0x5d3650
    if (NuStrICmp(Fp->wbuff, "BACKWARDS") == 0) {
        ShootableInit->RebuildCutsceneDir = 0;
    } else {
        ShootableInit->RebuildCutsceneDir = 1;
    }
}

// FUNCTION: BIONICLE 0x46a570
void xShootableCollRadiusVec(NUFPAR *Fp) {
    VuVec temp0;
    float x, y, z;

    x = NuFParGetFloat(Fp);
    y = NuFParGetFloat(Fp);
    z = NuFParGetFloat(Fp);
    ShootableInit->UseCollRadiusVec = 1;
    ShootableInit->CollRadiusVec.Set(x, y, z);
}

// FUNCTION: BIONICLE 0x4689c0
void xGUIScript(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    Lev->GUIScript = readcfgStringAlloc(Fp->wbuff);
}

// FUNCTION: BIONICLE 0x4689f0
void xFMV(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 3; i++) {
        if (Game.CurrentLevelFMV[i].Name[0] == 0) {
            NuFParGetWord(Fp);
            // STRING: BIONICLE 0x5cebc4
            if (NuStrICmp(Fp->wbuff, "INTRO") == 0) {
                Game.CurrentLevelFMV[i].Type = 0;
            // STRING: BIONICLE 0x5d35dc
            } else if (NuStrICmp(Fp->wbuff, "OUTRO") == 0) {
                Game.CurrentLevelFMV[i].Type = 1;
            // STRING: BIONICLE 0x5d35d0
            } else if (NuStrICmp(Fp->wbuff, "OUTRO_WON") == 0) {
                Game.CurrentLevelFMV[i].Type = 2;
            // STRING: BIONICLE 0x5d35c4
            } else if (NuStrICmp(Fp->wbuff, "OUTRO_LOST") == 0) {
                Game.CurrentLevelFMV[i].Type = 3;
            }
            NuFParGetWord(Fp);
            NuStrCpy(Game.CurrentLevelFMV[i].Name, Fp->wbuff);
            Game.CurrentLevelFMV[i].Skippable = 1;
            // STRING: BIONICLE 0x5d35bc
            if (NuStrICmp(Fp->wbuff, "NOSKIP") == 0) {
                Game.CurrentLevelFMV[i].Skippable = 0;
            }
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x468e10
void xEndLevel(NUFPAR *Fp) {
    int i;

    for (i = 0; i < 6; i++) {
        if (Lev->Lights[i].Direction[0].x != 0.0f && Lev->Lights[i].Direction[0].y != 0.0f &&
            Lev->Lights[i].Direction[0].z != 0.0f) {
            NuVecNorm(&Lev->Lights[i].DirectionSpec, &Lev->Lights[i].Direction[0]);
        }
        NuVecScale(&Lev->Lights[i].DirectionSpec, &Lev->Lights[i].DirectionSpec, Lev->Lights[i].Specular);
    }
    if (Lev->IntEnvBright == -1) {
        Lev->IntEnvBright = Lev->EnvBright;
    }
    Lev->CharAreaName[Lev->NumCharAreas] = "End";
    Lev->CharAreaStart[Lev->NumCharAreas] = Lev->NumLevelChars;
    Lev->NumCharAreas++;
    if (Lev->MaskCheckpointInitial[0] == 0) {
        Lev->MaskCheckpointInitial[0] = 0x3f;
    }
    NuFParPopCom(Fp);
}

// FUNCTION: BIONICLE 0x467a40
void xFarPlane(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->FarPlane = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x467a70
void xAmbient(NUFPAR *Fp) {
    if (CurrentLight != 0) {
        CurrentLight->Ambient.x = NuFParGetFloat(Fp) * 0.0078125f;
        CurrentLight->Ambient.y = NuFParGetFloat(Fp) * 0.0078125f;
        CurrentLight->Ambient.z = NuFParGetFloat(Fp) * 0.0078125f;
    }
}

// FUNCTION: BIONICLE 0x467ad0
void xColour(NUFPAR *Fp) {
    int Indx;

    Indx = NuFParGetInt(Fp);
    if (CurrentLight != 0) {
        CurrentLight->Colour[Indx].r = NuFParGetFloat(Fp) * 0.0078125f;
        CurrentLight->Colour[Indx].g = NuFParGetFloat(Fp) * 0.0078125f;
        CurrentLight->Colour[Indx].b = NuFParGetFloat(Fp) * 0.0078125f;
    }
}

// FUNCTION: BIONICLE 0x467b40
void xDirection(NUFPAR *Fp) {
    int Indx;

    Indx = NuFParGetInt(Fp);
    if (CurrentLight != 0) {
        CurrentLight->Direction[Indx].x = NuFParGetFloat(Fp);
        CurrentLight->Direction[Indx].y = NuFParGetFloat(Fp);
        CurrentLight->Direction[Indx].z = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x467ba0
void xSpecular(NUFPAR *Fp) {
    if (CurrentLight != 0) {
        CurrentLight->Specular = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x467bc0
void xBurnoutIntensity(NUFPAR *Fp) {
    float burnout;

    if (Lev != 0) {
        burnout = NuFParGetFloat(Fp);
        if (Lev->TintColours[0].Name == 0) {
            Lev->TintColours[0].Burn = burnout;
        }
        Lev->BurnoutIntensity = burnout;
    }
}

// FUNCTION: BIONICLE 0x467c00
void xBurnoutThreshold(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->BurnoutThreshold = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x467c30
void xBurnoutFlare(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->BurnoutFlare = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x467c60
AMB_SFX *FindAmbSound(char *name) {
    AMB_SFX *Sfx;
    int i;

    if (Game.GenFlags[0x55] != 0) {
        return 0;
    }
    Sfx = 0;
    for (i = 0; i < 10; i++) {
        if (NuStrICmp(Lev->AmbSfx[i].Name, name) == 0) {
            Sfx = &Lev->AmbSfx[i];
        }
    }
    return Sfx;
}

// FUNCTION: BIONICLE 0x4680a0
void xDayNight(NUFPAR *Fp) {
    int i;

    if (Lev != 0) {
        for (i = 0; i < 8; i++) {
            Lev->DayTransitions[i] = NuFParGetFloat(Fp);
        }
    }
}

// FUNCTION: BIONICLE 0x4680e0
TINTCOLOUR *FindTintColour(char *name) {
    TINTCOLOUR *Col;
    int i;

    Col = 0;
    for (i = 0; i < 15; i++) {
        if (NuStrICmp(Lev->TintColours[i].Name, name) == 0) {
            Col = &Lev->TintColours[i];
        }
    }
    return Col;
}

// FUNCTION: BIONICLE 0x468130
void xTintSpline(NUFPAR *Fp) {
    int indx;
    int colIndx;

    if (Lev != 0) {
        indx = NuFParGetInt(Fp);
        if (indx != -1) {
            NuFParGetWord(Fp);
            Lev->TintSplines[indx].Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
            NuFParGetWord(Fp);
            if (NuStrLen(Fp->wbuff) != 0) {
                colIndx = 0;
                do {
                    Lev->TintSplines[indx].TintColour[colIndx] = FindTintColour(Fp->wbuff);
                    colIndx++;
                    NuFParGetWord(Fp);
                } while (NuStrLen(Fp->wbuff) != 0);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x468610
void xWeatherFog(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->FogAlpha = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x468640
void xWeatherFogCol(NUFPAR *Fp) {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;

    r = NuFParGetInt(Fp);
    g = NuFParGetInt(Fp);
    b = NuFParGetInt(Fp);
    a = NuFParGetInt(Fp);
    if (Lev != 0) {
        Lev->FogColour = (a << 24) | (b << 16) | (g << 8) | r;
    }
}

// FUNCTION: BIONICLE 0x4686a0
void xWeatherFogNear(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->FogNear = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x4686d0
void xWeatherFogFar(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->FogFar = NuFParGetFloat(Fp);
    }
}

// FUNCTION: BIONICLE 0x468700
void xEndLights(NUFPAR *Fp) {
    CurrentLight = 0;
    NuFParPopCom(Fp);
}

// FUNCTION: BIONICLE 0x468710
void xBitDepth(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->BitDepth = NuFParGetInt(Fp);
    }
    if (Lev->BitDepth != 0x20) {
        Lev->BitDepth = 0x10;
    }
}

// FUNCTION: BIONICLE 0x468750
void xZamorsAmount(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->DesiredZamors = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x468780
void xDefaultGold(NUFPAR *Fp) {
    if (Lev != 0) {
        Lev->DefaultGoldAmount = NuFParGetInt(Fp);
    }
}

// FUNCTION: BIONICLE 0x4687b0
void xSetCharMem(NUFPAR *Fp) {
    float Val;

    if (Lev != 0) {
        Val = NuFParGetFloat(Fp);
        if (Val < 100.0f) {
            Val = Val * 1048576.0f;
        }
        Lev->CharacterMemSize = (int)Val;
    }
}

// FUNCTION: BIONICLE 0x4687f0
void xCreature(NUFPAR *Fp) {
    creaturedata_s *cdata;

    if (Game.NoAiCreatures == 0) {
        NuFParGetWord(Fp);
        cdata = CData.GetCData(Fp->wbuff);
        if (cdata != 0) {
            if (cdata->DiffRemapIndxA == -1) {
                Lev->LevelChars[Lev->NumLevelChars] = cdata;
                Lev->NumLevelChars++;
            }
            NuFParGetWord(Fp);
            // STRING: BIONICLE 0x5d35b4
            if (NuStrICmp(Fp->wbuff, "BOSS") == 0) {
                cdata->IsBoss = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x468870
void xCreatureArea(NUFPAR *Fp) {
    if (Game.NoAiCreatures == 0 && Lev->NumCharAreas < 8) {
        NuFParGetWord(Fp);
        Lev->CharAreaName[Lev->NumCharAreas] = readcfgStringAlloc(Fp->wbuff);
        Lev->CharAreaStart[Lev->NumCharAreas] = Lev->NumLevelChars;
        Lev->NumCharAreas++;
    }
}

// FUNCTION: BIONICLE 0x4688d0
void xStatus(NUFPAR *Fp) {
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x4688e0
void xRigidExplosion(NUFPAR *Fp) {
    RIGIDEXPLOSION *pointer;
    RIGIDEXPLOSION *prev;

    prev = 0;
    pointer = EffectsManager::RigidExplosion;
    if (pointer != 0) {
        while (pointer != 0) {
            prev = pointer;
            pointer = pointer->next;
        }
    }
    pointer = (RIGIDEXPLOSION *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += sizeof(RIGIDEXPLOSION);
    if (prev != 0) {
        prev->next = pointer;
    } else {
        EffectsManager::RigidExplosion = pointer;
    }
    if (pointer != 0) {
        memset(pointer, 0, sizeof(RIGIDEXPLOSION));
        NuFParGetWord(Fp);
        pointer->Id = NuFParGetInt(Fp);
        pointer->Name = readcfgStringAlloc(Fp->wbuff);
        pointer->NumToCreate = NuFParGetInt(Fp);
        pointer->NumToSpawn = NuFParGetInt(Fp);
        pointer->SpinVal = NuFParGetFloat(Fp);
        pointer->MinX = NuFParGetFloat(Fp);
        pointer->MaxX = NuFParGetFloat(Fp);
        pointer->MinY = NuFParGetFloat(Fp);
        pointer->MaxY = NuFParGetFloat(Fp);
    }
}

/* The LIGHTS keyword: a bare jump to DefineSceneLights. */
// FUNCTION: BIONICLE 0x46d950
static void xLights(NUFPAR *Fp) {
    DefineSceneLights(Fp);
}

// FUNCTION: BIONICLE 0x46d960
void xPuzzle(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    PuzzleInit = (PUZZLE *)((ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf);
    ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 15) & ~(bh_uintptr_t)0xf;
    ParseBufferPtr->intaddr += sizeof(PUZZLE);
    memset(PuzzleInit, 0, sizeof(PUZZLE));
    PuzzleInit->Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
    PuzzleInit->Progress = 0xff;
    PuzzleInit->Colour = -1;
    PuzzleInit->HiddenByUnlockY = -1;
    PuzzleInit->CompletedByUnlockY = -1;
    PuzzleInit->HiddenByUnlockCutY = -1;
    PuzzleInit->Next = Control->PuzzleInit;
    if (Control->PuzzleInit != 0) {
        Control->PuzzleInit->Prev = PuzzleInit;
    }
    Control->PuzzleInit = PuzzleInit;
    // STRING: BIONICLE 0x5d37c4
    if (NuStrNICmp("Boss_Head_", PuzzleInit->Name, -1) == 0) {
        PuzzleInit->LevelAccessId = FindLevelSlotByName(PuzzleInit->Name + 10);
    }
    NuFParPushCom(Fp, cfgtab_Puzzle);
    NuFParGetWord(Fp);
}

// FUNCTION: BIONICLE 0x46d680
void xUpgradeEnd(NUFPAR *Fp) {
    TheProfile.ToaWeaponLevel[xCurColour] = 0;
    NuFParPopCom(Fp);
    xCurColour = -1;
    TheProfile.ToaAbilityLevel[5] = 0;
}

// FUNCTION: BIONICLE 0x46d6b0
void xUpgradeWeaponLevel(NUFPAR *Fp) {
    int Val = 0;
    int Lev;

    Lev = NuFParGetInt(Fp);
    if (Lev <= 11 && Lev >= 0) {
        NuFParGetWord(Fp);
        NuFParGetInt(Fp);
        if (Lev > 0) {
            Val = TheProfile.GetToaWeaponLevel(xCurColour);
        }
        NuFParGetOptionalInt(Fp, &Val);
        TheProfile.FillUpgradeToaLevel(xCurColour, 0, Lev, (float)Val);
        TheProfile.ToaWeaponLevel[xCurColour] = Lev;
    }
}

// FUNCTION: BIONICLE 0x46d740
void xUpgradeWeapon(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    xCurColour = ConvertNameToId(ColourList, Fp->wbuff);
    if (xCurColour <= 6 && xCurColour >= 0) {
        NuFParPushCom(Fp, cfgtab_upgradeWeaponLevels);
    }
}

// FUNCTION: BIONICLE 0x46d780
void xUpgradeHealthLevel(NUFPAR *Fp) {
    float Val = 0;
    int Lev;

    Lev = NuFParGetInt(Fp);
    if (Lev <= 11 && Lev >= 0) {
        NuFParGetWord(Fp);
        NuFParGetInt(Fp);
        if (Lev > 0) {
            Val = (float)TheProfile.GetToaWeaponLevel(xCurColour);
        }
        NuFParGetOptionalFloat(Fp, &Val);
        TheProfile.FillUpgradeToaLevel(xCurColour, 2, Lev, Val);
        TheProfile.ToaStrengthLevel[xCurColour] = Lev;
    }
}

// FUNCTION: BIONICLE 0x46d810
void xUpgradeHealth(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    xCurColour = ConvertNameToId(ColourList, Fp->wbuff);
    if (xCurColour <= 6 && xCurColour >= 0) {
        NuFParPushCom(Fp, cfgtab_upgradeHealthLevels);
    }
}

// FUNCTION: BIONICLE 0x46d850
void xUpgradeAbilityLevel(NUFPAR *Fp) {
    int Val = 0;
    int Lev;

    Lev = NuFParGetInt(Fp);
    if (Lev <= 11 && Lev >= 0) {
        NuFParGetWord(Fp);
        NuFParGetInt(Fp);
        if (Lev > 0) {
            Val = TheProfile.GetToaWeaponLevel(xCurColour);
        }
        NuFParGetOptionalInt(Fp, &Val);
        TheProfile.FillUpgradeToaLevel(xCurColour, 1, Lev, (float)Val);
        TheProfile.ToaAbilityLevel[xCurColour] = Lev;
    }
}

// FUNCTION: BIONICLE 0x46d8e0
void xUpgradeAbility(NUFPAR *Fp) {
    NuFParGetWord(Fp);
    xCurColour = ConvertNameToId(ColourList, Fp->wbuff);
    if (xCurColour <= 6 && xCurColour >= 0) {
        NuFParPushCom(Fp, cfgtab_upgradeAbilityLevels);
    }
}

// FUNCTION: BIONICLE 0x46d920
void DefineUpgradeStuff(NUFPAR *Fp) {
    NuFParPushCom(Fp, cfgtab_upgradeLevels);
    if (Profile::ToaUpgrade == NULL) {
        xCreateToaUpgradeList();
    }
}

// FUNCTION: BIONICLE 0x4681f0
void xTintColour(NUFPAR *Fp) {
    int indx;
    int i;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;

    if (Lev != 0) {
        indx = -1;
        for (i = 0; i < 15; i++) {
            if (Lev->TintColours[i].Name == 0) {
                indx = i;
                break;
            }
        }
        if (indx != -1) {
            NuFParGetWord(Fp);
            Lev->TintColours[indx].Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
            NuFParGetInt(Fp);
            r = NuAToI(Fp->wbuff);
            NuFParGetInt(Fp);
            g = NuAToI(Fp->wbuff);
            NuFParGetInt(Fp);
            b = NuAToI(Fp->wbuff);
            NuFParGetInt(Fp);
            a = NuAToI(Fp->wbuff);
            Lev->TintColours[indx].Col = (a << 24) | (b << 16) | (g << 8) | r;
            NuFParGetWord(Fp);
            if (Lev != 0) {
                // STRING: BIONICLE 0x5ccd5c
                if (NuStrICmp(Fp->wbuff, "MOD") == 0) {
                    Lev->TintColours[indx].Mode = 1;
                }
                if (NuStrICmp(Fp->wbuff, "ADD") == 0) {
                    Lev->TintColours[indx].Mode = 2;
                }
                if (NuStrICmp(Fp->wbuff, "SUB") == 0) {
                    Lev->TintColours[indx].Mode = 3;
                }
                if (NuStrICmp(Fp->wbuff, "LIGHTEN") == 0) {
                    Lev->TintColours[indx].Mode = 4;
                }
                if (NuStrICmp(Fp->wbuff, "DARKEN") == 0) {
                    Lev->TintColours[indx].Mode = 5;
                }
            }
            if (Lev->TintColours[indx].Burn == 0.0f) {
                Lev->TintColours[indx].Burn = NuFParGetFloat(Fp);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x467cc0
void xAmbArea(NUFPAR *Fp) {
    int id;
    int i;

    if (Game.GenFlags[0x55] == 0) {
        id = NuFParGetInt(Fp);
        NuFParGetLine(Fp);
        NuFParGetWord(Fp);
        // STRING: BIONICLE 0x5d3584
        if (NuStrCmp(Fp->wbuff, "END_AREA") != 0) {
            do {
                // STRING: BIONICLE 0x5c8b88
                if (NuStrCmp(Fp->wbuff, "NAME") == 0) {
                    if (NuFParGetWord(Fp) != 0) {
                        Lev->AmbArea[id].Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
                    }
                // STRING: BIONICLE 0x5d357c
                } else if (NuStrCmp(Fp->wbuff, "VOLUME") == 0) {
                    Lev->AmbArea[id].Vol = NuFParGetFloat(Fp);
                } else if (NuStrCmp(Fp->wbuff, "SFX") == 0) {
                    i = NuFParGetInt(Fp);
                    NuFParGetWord(Fp);
                    Lev->AmbArea[id].Sfx[i] = FindAmbSound(Fp->wbuff);
                // STRING: BIONICLE 0x5c8ae0
                } else if (NuStrCmp(Fp->wbuff, "TYPE") == 0) {
                    NuFParGetWord(Fp);
                    // STRING: BIONICLE 0x5d3578
                    if (NuStrCmp(Fp->wbuff, "EXC") == 0) {
                        Lev->AmbArea[id].Type = 0;
                    } else if (NuStrCmp(Fp->wbuff, "ADD") == 0) {
                        Lev->AmbArea[id].Type = 1;
                    }
                } else {
                    NuFParGetLine(Fp);
                }
                NuFParGetWord(Fp);
            } while (NuStrCmp(Fp->wbuff, "END_AREA") != 0);
        }
    }
}

// FUNCTION: BIONICLE 0x467ea0
void xAmbSfx(NUFPAR *Fp) {
    int id;
    int i;

    if (Game.GenFlags[0x55] == 0) {
        id = 0;
        for (i = 0; i < 10; i++) {
            if (Lev->AmbSfx[i].Name == 0) {
                id = i;
                break;
            }
            if (i == 9) {
                return;
            }
        }
        // STRING: BIONICLE 0x5d35a8
        if (NuStrCmp(Fp->wbuff, "END_SFX") != 0) {
            do {
                if (NuStrCmp(Fp->wbuff, "NAME") == 0) {
                    if (NuFParGetWord(Fp) != 0) {
                        Lev->AmbSfx[id].Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
                    }
                } else if (NuStrCmp(Fp->wbuff, "VOLUME") == 0) {
                    Lev->AmbSfx[id].Vol = NuFParGetFloat(Fp);
                // STRING: BIONICLE 0x5d35a0
                } else if (NuStrCmp(Fp->wbuff, "PERIOD") == 0) {
                    Lev->AmbSfx[id].MinTime = (int)NuFParGetFloat(Fp);
                    Lev->AmbSfx[id].MaxTime = (int)NuFParGetFloat(Fp);
                // STRING: BIONICLE 0x5d3598
                } else if (NuStrCmp(Fp->wbuff, "LOOPING") == 0) {
                    Lev->AmbSfx[id].Looping = NuFParGetInt(Fp);
                // STRING: BIONICLE 0x5d3590
                } else if (NuStrCmp(Fp->wbuff, "SAMPLE") == 0) {
                    if (NuFParGetWord(Fp) != 0) {
                        Lev->AmbSfx[id].Sample = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
                    }
                }
                NuFParGetLine(Fp);
                NuFParGetWord(Fp);
            } while (NuStrCmp(Fp->wbuff, "END_SFX") != 0);
        }
    }
}

// FUNCTION: BIONICLE 0x4683f0
void xTintColourMatch(NUFPAR *Fp) {
    int indx;
    int i;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;

    if (Lev != 0) {
        NuFParGetWord(Fp);
        indx = -1;
        for (i = 0; i < 15; i++) {
            if (Lev->TintColours[i].Name == 0 || NuStrICmp(Fp->wbuff, Lev->TintColours[i].Name) == 0) {
                indx = i;
                break;
            }
        }
        if (indx != -1) {
            Lev->TintColours[indx].Name = readcfgStringAllocBuff(Fp->wbuff, ParseBufferPtr, ParseBufferEnd);
            NuFParGetInt(Fp);
            r = NuAToI(Fp->wbuff);
            NuFParGetInt(Fp);
            g = NuAToI(Fp->wbuff);
            NuFParGetInt(Fp);
            b = NuAToI(Fp->wbuff);
            NuFParGetInt(Fp);
            a = NuAToI(Fp->wbuff);
            Lev->TintColours[indx].Col = (a << 24) | (b << 16) | (g << 8) | r;
            NuFParGetWord(Fp);
            if (Lev != 0) {
                if (NuStrICmp(Fp->wbuff, "MOD") == 0) {
                    Lev->TintColours[indx].Mode = 1;
                }
                if (NuStrICmp(Fp->wbuff, "ADD") == 0) {
                    Lev->TintColours[indx].Mode = 2;
                }
                if (NuStrICmp(Fp->wbuff, "SUB") == 0) {
                    Lev->TintColours[indx].Mode = 3;
                }
                if (NuStrICmp(Fp->wbuff, "LIGHTEN") == 0) {
                    Lev->TintColours[indx].Mode = 4;
                }
                if (NuStrICmp(Fp->wbuff, "DARKEN") == 0) {
                    Lev->TintColours[indx].Mode = 5;
                }
            }
            if (Lev->TintColours[indx].Burn == 0.0f) {
                Lev->TintColours[indx].Burn = NuFParGetFloat(Fp);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x46c240
void xCreaturePerm(NUFPAR *Fp) {
    MemoryBuffer Mem(ParseBufferPtr, &ParseBufferEnd);

    NuFParGetWord(Fp);
    if (Game.NumPermCreatures < 16) {
        Game.PermCreatureName[Game.NumPermCreatures] = Mem.MemAllocString(Fp->wbuff);
        Game.NumPermCreatures++;
    }
}

/* The GLOBAL block's "}" (folded with the other empty-body NuFParPopCom handlers, 0x434670). */
static void xEndGlobal(NUFPAR *Fp) {
    NuFParPopCom(Fp);
}

/* The keywords of the CFG's GLOBAL block. */
// GLOBAL: BIONICLE 0x6048b8
NUFPCOMJMP cfgtab_Global[24] = {
    // STRING: BIONICLE 0x5d2c34
    {"SKYDOME_SORT_PRIORITY", xSkySortPri},
    // STRING: BIONICLE 0x5d2c1c
    {"HORIZON_SORT_PRIORITY", xHorizonSortPri},
    // STRING: BIONICLE 0x5d2c04
    {"SPECULAR_SORT_PRIORITY", xSpecularSortPri},
    // STRING: BIONICLE 0x5d2bf8
    {"EVRESER_PC", xSetReserveMem},
    // STRING: BIONICLE 0x5d2be4
    {"PERMCHARACTERMEM_PC", xSetCharPermMem},
    // STRING: BIONICLE 0x5d2bd0
    {"PERMWEAPONMEM_PC", xSetWeapPermMem},
    // STRING: BIONICLE 0x5d2bc0
    {"PIRAKAMEM_PC", xSetPirakaMem},
    // STRING: BIONICLE 0x5d2bb0
    {"IDLEBUFFER_PC", xSetIdleAnimMem},
    // STRING: BIONICLE 0x5d3234
    {"GSCENE", xGScene},
    {"CUTSCENE", xCutscene},
    // STRING: BIONICLE 0x5d2ba0
    {"MAXSHOCKWAVES", SceneManager::xMaxShockWaves},
    {"SHOCKWAVE", SceneManager::xShockWave},
    // STRING: BIONICLE 0x5d2b90
    {"RIGIDEXPLOSION", xRigidExplosion},
    // STRING: BIONICLE 0x5d2b84
    {"MAXPAIRS", SceneManager::xMaxPairs},
    // STRING: BIONICLE 0x5d2b78
    {"MAXCONTACTS", SceneManager::xMaxContacts},
    // STRING: BIONICLE 0x5d2b68
    {"MAXCONSTRAINTS", SceneManager::xMaxConstraints},
    // STRING: BIONICLE 0x5d2b5c
    {"MAXBODIES", SceneManager::xMaxBodies},
    // STRING: BIONICLE 0x5d2b50
    {"MAXBOXES", SceneManager::xMaxBoxes},
    // STRING: BIONICLE 0x5d2b44
    {"MAXSPHERES", SceneManager::xMaxSpheres},
    // STRING: BIONICLE 0x5d2b38
    {"MAXELLIPSES", SceneManager::xMaxEllipses},
    // STRING: BIONICLE 0x5d2b28
    {"DIFFICULTYREMAP", xDefineDifficultyLevel},
    // STRING: BIONICLE 0x5d2b18
    {"CREATUREPERM", xCreaturePerm},
    // STRING: BIONICLE 0x5d2b0c
    {"ENDGLOBAL", xEndGlobal},
    {0, 0},
};

/* The "}" of the UNLOCKBONUS block: the exe folded it with CShopRoom::End (0x434670). */
static void xUnlockBonusEnd(NUFPAR *Fp) {
    NuFParPopCom(Fp);
}

/* The light block's keywords (LIGHTS <name> ... ENDLIGHTS). */
// GLOBAL: BIONICLE 0x604144
NUFPCOMJMP cfgtab_SceneLight[6] = {
    // STRING: BIONICLE 0x5d344c
    {"AMBIENT", xAmbient},
    // STRING: BIONICLE 0x5d3444
    {"COLOUR", xColour},
    // STRING: BIONICLE 0x5d3438
    {"DIRECTION", xDirection},
    // STRING: BIONICLE 0x5d342c
    {"SPECULAR", xSpecular},
    // STRING: BIONICLE 0x5d3420
    {"ENDLIGHTS", xEndLights},
    {NULL, NULL},
};

/* The LEVEL block's keywords (the exe has a terminator before the FMV table; the PS2's table
 * has 46 entries). */
// GLOBAL: BIONICLE 0x604178
NUFPCOMJMP cfgtab_Level[48] = {
    // STRING: BIONICLE 0x5d3418
    {"STATUS", xStatus},
    {"PATH", xPath},
    {"SCENE", xScene},
    // STRING: BIONICLE 0x5d33f4
    {"WAITINTROCUTSCENE", xWaitIntroCutscene},
    // STRING: BIONICLE 0x5d33e0
    {"CANIGNOREDIFFREMAP", xCanIgnoreRemap},
    {"INCLUDE", readcfgInclude},
    // STRING: BIONICLE 0x5d33d8
    {"RADAR", xRadar},
    // STRING: BIONICLE 0x5d33d0
    {"CONTROL", xLevelControl},
    // STRING: BIONICLE 0x5d33c4
    {"STARTMASK", xStartMask},
    // STRING: BIONICLE 0x5d33bc
    {"NEWTOA", xNewToa},
    // STRING: BIONICLE 0x5d33b0
    {"STARTPOS", xStartPos},
    // STRING: BIONICLE 0x5d33a8
    {"LIGHTS", xLights},
    // STRING: BIONICLE 0x5d33a0
    {"SKIES", xSkies},
    // STRING: BIONICLE 0x5d339c
    {"FOG", xWeatherFog},
    // STRING: BIONICLE 0x5d3390
    {"FOGCOLOUR", xWeatherFogCol},
    // STRING: BIONICLE 0x5d3388
    {"FOGNEAR", xWeatherFogNear},
    // STRING: BIONICLE 0x5d3380
    {"FOGFAR", xWeatherFogFar},
    // STRING: BIONICLE 0x5d3378
    {"TINT", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5d336c
    {"TINTCOLOUR", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5d3360
    {"TINTMODE", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5d3354
    {"TINTSPLINE", xTintSpline},
    // STRING: BIONICLE 0x5d3348
    {"TINT_COLOUR", xTintColour},
    // STRING: BIONICLE 0x5d3338
    {"TINT_COLOURPC", xTintColourMatch},
    // STRING: BIONICLE 0x5d3328
    {"TINT_COLOUR360", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5d331c
    {"DAY_NIGHT", xDayNight},
    // STRING: BIONICLE 0x5d3310
    {"AMB_AREA", xAmbArea},
    // STRING: BIONICLE 0x5d3308
    {"AMB_SFX", xAmbSfx},
    // STRING: BIONICLE 0x5d32fc
    {"FARPLANE", xFarPlane},
    // STRING: BIONICLE 0x5d32f4
    {"BURNOUT", xBurnoutIntensity},
    // STRING: BIONICLE 0x5d32e0
    {"BURNOUTINTENSITY", xBurnoutIntensity},
    // STRING: BIONICLE 0x5d32cc
    {"BURNOUTTHRESHOLD", xBurnoutThreshold},
    // STRING: BIONICLE 0x5d32bc
    {"BURNOUTFLARE", xBurnoutFlare},
    // STRING: BIONICLE 0x5d32b0
    {"ENDLEVEL", xEndLevel},
    // STRING: BIONICLE 0x5d32a4
    {"ENVBRIGHT", xEnvBright},
    // STRING: BIONICLE 0x5d3294
    {"INTENVBRIGHT", xIntEnvBright},
    // STRING: BIONICLE 0x5d3288
    {"BITDEPTH", xBitDepth},
    {"MUSIC", xMusic}, /* "MUSIC" is pooled: marked in main.cpp */
    // STRING: BIONICLE 0x5d3274
    {"SFXPAKFILE", xSfxPakFile},
    // STRING: BIONICLE 0x5d3268
    {"EXTRATHING", xLevelExtraThing},
    // STRING: BIONICLE 0x5d3260
    {"ZAMORS", xZamorsAmount},
    // STRING: BIONICLE 0x5d3258
    {"GOLD", xDefaultGold},
    // STRING: BIONICLE 0x5d324c
    {"CHARMEM_PC", xSetCharMem},
    {"CREATURE", xCreature},
    // STRING: BIONICLE 0x5d323c
    {"CREATUREAREA", xCreatureArea},
    {"GSCENE", xGScene},
    {"CUTSCENE", xCutscene},
    // STRING: BIONICLE 0x5d3228
    {"GUISCRIPT", xGUIScript},
    {NULL, NULL},
};

/* The FMV keyword: unreachable from the LEVEL table (it sits after that table's terminator). */
// GLOBAL: BIONICLE 0x6042f8
NUFPCOMJMP cfgtab_FMV[2] = {
    // STRING: BIONICLE 0x5cd5c0
    {"FMV", xFMV},
    {NULL, NULL},
};

/* The PUZZLE block's keywords. */
// GLOBAL: BIONICLE 0x6047b0
NUFPCOMJMP cfgtab_Puzzle[20] = {
    {"END", xEndPuzzle},
    // STRING: BIONICLE 0x5d2eb4
    {"REFONLY", xPuzzleReference},
    // STRING: BIONICLE 0x5d2cc4
    {"UNLOCKEDBYSHOP", xPuzzleUnlockedBy},
    // STRING: BIONICLE 0x5d2cb8
    {"UNLOCKEDBY", xPuzzleUnlockedBy},
    // STRING: BIONICLE 0x5d2ca8
    {"UNLOCKEDBYCUT", xPuzzleUnlockedByCut},
    // STRING: BIONICLE 0x5d2c9c
    {"COMPLETEDBY", xPuzzleCompletedByUnlockY_},
    {"SETMESSAGE", xPuzzleSetMessage},
    // STRING: BIONICLE 0x5d3068
    {"ADDMESSAGE", xPuzzleAddMessage},
    {"COLOUR", xPuzzleColour},
    // STRING: BIONICLE 0x5d2f80
    {"HIDDEN", xPuzzleHiddenByPuzzleName_},
    // STRING: BIONICLE 0x5d2c8c
    {"HIDDENBYSHOOT", xPuzzleHiddenByShootableName_},
    {"CUTSCENE", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5d2c7c
    {"CUTSCENEBEGIN", xPuzzleCutsceneBegin},
    // STRING: BIONICLE 0x5d2d38
    {"REPEAT", xPuzzleRepeat},
    // STRING: BIONICLE 0x5d2c70
    {"REPEATTIME", xPuzzleRepeatTime},
    // STRING: BIONICLE 0x5d2c60
    {"SPAWNYOFFSET", xPuzzleYOffset},
    {"RADAR", xPuzzleRadarVisible_},
    {"PROGRESS", xPuzzleCritProgress},
    // STRING: BIONICLE 0x5d2c4c
    {"RESETTOCHECKPOINT", xPuzzleResetToCheckpoint},
    {NULL, NULL},
};

/* The difficulty remap block's keywords (no terminator in the exe). */
// GLOBAL: BIONICLE 0x604978
NUFPCOMJMP cfgtab_DifficultyLevel[3] = {
    // STRING: BIONICLE 0x5d2af8
    {"ENDDIFFICULTYREMAP", xEndDifficultyLevel},
    {"LEVEL", xSetDifficultyLevel}, /* "LEVEL" is pooled: marked in readcfg.cpp */
    // STRING: BIONICLE 0x5d2ae0
    {"CREATUREREMAP", xCreatureRemap},
};

/* The levels-available block of another game version: only its end counts. */
// GLOBAL: BIONICLE 0x604990
NUFPCOMJMP cfgtab_LevelsAvailIgnore[2] = {
    // STRING: BIONICLE 0x5d2ad0
    {"ENDLEVELSAVAIL", xEndLevelsAvail},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x6049a0
NUFPCOMJMP cfgtab_LevelsAvail[5] = {
    {"ENDLEVELSAVAIL", xEndLevelsAvail},
    {"DEFAULT", xDefault},
    {"LEVEL", xLevel},
    // STRING: BIONICLE 0x5d2ac4
    {"LEVELSET", xLevelSet},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x6049c8
NUFPCOMJMP cfgtab_UnlockBonus[5] = {
    // STRING: BIONICLE 0x5d2ab8
    {"UNLOCKBONUS", xUnlockBonus},
    // STRING: BIONICLE 0x5d2aac
    {"UNLOCKMASK", xUnlockMask},
    // STRING: BIONICLE 0x5d2a9c
    {"UNLOCKACHIEVE", xUnlockAchieve},
    // STRING: BIONICLE 0x5d2a8c
    {"UNLOCKBONUSEND", xUnlockBonusEnd},
    {NULL, NULL},
};

/* The LVL blocks of the upgrade tables (one per colour: weapon, health, ability). */
// GLOBAL: BIONICLE 0x6049f4
NUFPCOMJMP cfgtab_upgradeWeaponLevels[3] = {
    {"LVL", xUpgradeWeaponLevel},
    {"END", xUpgradeEnd},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x604a0c
NUFPCOMJMP cfgtab_upgradeHealthLevels[3] = {
    {"LVL", xUpgradeHealthLevel},
    {"END", xUpgradeEnd},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x604a24
NUFPCOMJMP cfgtab_upgradeAbilityLevels[3] = {
    {"LVL", xUpgradeAbilityLevel},
    {"END", xUpgradeEnd},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x604a3c
NUFPCOMJMP cfgtab_upgradeLevels[5] = {
    {"WEAPON", xUpgradeWeapon},
    {"HEALTH", xUpgradeHealth},
    {"ABILITY", xUpgradeAbility},
    {"SHOPEND", xUpgradeEnd},
    {NULL, NULL},
};

/* LoadLevel's progress through the loading bar (10 to 130). */
// GLOBAL: BIONICLE 0x650a30
volatile float LoadLevelProgress;

void Func_49fa80(VARIPTR *Buffer, VARIPTR End, char *File);
int ZonePiraka(int LevSlot);
extern "C" NUGSCN *NuGScnRead(VARIPTR *buffer, VARIPTR buffend, char *gscfile);
extern "C" void NuEmptyFolded(void);
#include "pickup.h"
#include "frontend.h"
extern "C" {
#include "numtx.h"
#include "nuspecial.h"
#include "nulang.h"
}
extern GUIMaker *theGuiMaker;
class LevelEditor;
extern LevelEditor theLevelEditor;
/* The editor's scene (gameapi/edlevel/edcontrol.h's LevelEditor::Scene, offset 0x60). */
#define EDITOR_SCENE (*(NUGSCN **)LEVED_AT((char *)&theLevelEditor, 0x60))

// FUNCTION: BIONICLE 0x46d140
leveldata_s *LoadLevel(int LevSlot, VARIPTR *Ptr, VARIPTR End) {
    leveldata_s *Level;
    int NextPirakaCharacter;
    int LastPirakaCharacter;
    int Skydome;
    char *Slash;
    NUHSPECIAL Special;
    SPLINEHOLDER Holder;
    char FileName[256];
    char GuiFile[256];
    char Path[256];

#if BH_LEVLOG
    {
        char after[64];

        bh_levlog("LoadLevel(slot %d %s)%s", LevSlot, bh_levlog_name(LevSlot), bh_levlog_repeated(after, sizeof after));
    }
#endif
    Level = NULL;
    LoadLevelProgress = 10.0f;
    LoadLevelProgress = 20.0f;
    if (LevSlot == -1 || LevSlot >= LevelsAvail->NumLevelsAvail) {
        return NULL;
    }
    // STRING: BIONICLE 0x5d37b8
    Game.MemWatchStart("Level CFG");
    if (((int (*)(VARIPTR *, VARIPTR, char *))Func_49fa80)(Ptr, End, LevelsAvail->LevelCFGPath[LevSlot]) != 0) {
        Level = Lev;
    }
    Game.MemWatchStop();
    LevelsAvail->CurrentLevelSlot = LevSlot;
    LoadLevelProgress = 30.0f;
    NextPirakaCharacter = ZonePiraka(-1);
    if (TheProfile.IsPirakaPending(6) != 0 || TheProfile.GetPirakaUnlocked(6) != 0) {
        NextPirakaCharacter = 12;
    } else {
        LastPirakaCharacter = -1;
        if (NextPirakaCharacter != LastPirakaCharacter) {
            if (TheProfile.GetPirakaUnlocked(NextPirakaCharacter - 6) == 0) {
                NextPirakaCharacter = LastPirakaCharacter;
            }
        } else {
            LastPirakaCharacter = ZonePiraka(Game.LastLevelPlayed);
            if (LastPirakaCharacter != NextPirakaCharacter) {
                if (TheProfile.IsPirakaPending(LastPirakaCharacter - 6) != 0) {
                    NextPirakaCharacter = LastPirakaCharacter;
                }
            }
        }
    }
    if (NextPirakaCharacter != -1 && NextPirakaCharacter != TheDownloadManager->Toy.PirakaCharacterIndx) {
        TheDownloadManager->Toy.DirectLoadPiraka(NextPirakaCharacter);
    }
    LoadLevelProgress = 40.0f;
    if (theSoundManager != NULL) {
        ((PickupManager *)theSoundManager)->PickupManager::LoadLevelData(Level, Ptr, &End);
    }
    LoadLevelProgress = 50.0f;
    if (theGuiMaker != NULL) {
        if (NuLanguageGet() != 12 && NuLanguageGet() != 11) {
            theGuiMaker->LoadDataSet(1, Ptr, &End, Level->GUIScript);
        } else {
            NuStrCpy(GuiFile, Level->GUIScript);
            // STRING: BIONICLE 0x5d37ac
            if (strstr(GuiFile, "frontend") != NULL) {
                // STRING: BIONICLE 0x5d3798
                NuStrCpy(GuiFile, "GUI\\frontend_ru.gui");
            }
            theGuiMaker->LoadDataSet(1, Ptr, &End, GuiFile);
        }
    }
    LoadLevelProgress = 60.0f;
    strcpy(Path, Level->Path);
    Level->Scene = NULL;
    Level->Skydome = NULL;
    sprintf(FileName, "%s\\%s.gsc", Path, Level->SceneName);
    // STRING: BIONICLE 0x5d378c
    Game.MemWatchStart("Scene Main");
    Level->Scene = NuGScnRead(Ptr, End, FileName);
    Game.MemWatchStop();
    ((void (*)(NUGSCN *))NuEmptyFolded)(Level->Scene);
    Level->RndrCnt = 0;
    Level->RndrTab = NULL;
    LoadLevelProgress = 70.0f;
    if (Level->Scene != NULL) {
        if (NuSpecialFind(Level->Scene, &Special, Game.DefaultStartPos, 0) != 0) {
            Level->StartMtx = *(VuMtx *)NuSpecialGetMtx(&Special);
        } else if (GenSplineFindAllBeg(Level->Scene, Game.DefaultStartPos, &Holder, 1) != 0) {
            GenSplineGetDirMtx(&Holder, (VuVec *)&v010, &Level->StartMtx);
        } else {
            NuMtxSetTranslation((NUMTX *)&Level->StartMtx, &Level->StartPos);
        }
    }
    LoadLevelProgress = 80.0f;
    Skydome = Level->SkydomeIndex[1];
    if (Skydome >= 0 && ((Slash = strchr(Path, '/')) != NULL || (Slash = strchr(Path, '\\')) != NULL)) {
        *Slash = 0;
        // STRING: BIONICLE 0x5d3780
        strcat(Path, "\\skydomes");
        // STRING: BIONICLE 0x5d3770
        sprintf(FileName, "%s\\Sky%d.gsc", Path, Skydome);
        // STRING: BIONICLE 0x5d3760
        Game.MemWatchStart("Scene Sky Dome");
        Level->Skydome = NuGScnRead(Ptr, End, FileName);
        Game.MemWatchStop();
    }
    LoadLevelProgress = 90.0f;
    Level->CurrentLightType = 6;
    LoadLevelProgress = 100.0f;
    Ptr->intaddr = (Ptr->intaddr + 15) & ~15;
    LoadLevelProgress = 110.0f;
    EDITOR_SCENE = Level->Scene;
    LoadLevelProgress = 120.0f;
    if (LevSlot == 3) {
        CShopRoom::ReadShopCFG();
    }
    LoadLevelProgress = 130.0f;
    return Level;
}

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
/* gamesys.h's GS_LEV_*: the level data's fields gamesys.cpp reads, by name (gamesys.cpp has no leveldata_s) */
NUGSCN *bh_lev_scene(void) {
    return ((leveldata_s *)DAT_006509e8)->Scene;
}

char *bh_lev_tints(void) {
    return (char *)((leveldata_s *)DAT_006509e8)->TintColours;
}

void *bh_lev_cutscenes(void) {
    return ((leveldata_s *)DAT_006509e8)->LevelCutscenes;
}
#endif
