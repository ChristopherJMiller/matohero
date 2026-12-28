#include <new>
#include "creature.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "lev.h"
#include "player.h"
#include "download.h"
extern "C" {
#include "nutrig.h"
}

/* game/radar.cpp (PS2: Bionicle.ps2/radar.cpp, PC 0x49eea0-0x49f750, the pieces with no stub):
 * the radar's virtuals. */

extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern float RadarFadeEnd;

// GLOBAL: BIONICLE 0x654804
NUMEMBLK *RadarBlip::memblk;

/* PS2: RadarManager::Process (the PS2's takes only the pad). */
// FUNCTION: BIONICLE 0x49eea0
void RadarManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    GameProgress *cur;
    VuVec *pos;
    RadarMap *map;

    cur = DAT_006517c0->GetCurrentProgressTask();
    prog = cur;
    show_all = Game.GenFlags[0x15] & 1;
    mask_required = -1;
    if (cur != NULL) {
        if (cur->Type == 1) {
            mask_required = ((ABILITYTRIGGER *)cur->Task)->Type - 1;
        } else if (cur->Type == 2) {
            mask_required = ((PUZZLE *)cur->Task)->Colour;
        }
    }
    if (DAT_00652cbc->CharacterDeathTime[mask_required] == 0.0f) {
        mask_required = -1;
    }
    pos = &DAT_00652cbc->GetPos();
    map = &radarMap;
    map->SetPosition(pos->x, pos->z, NuAtan2D(DAT_00652cbc->CameraMtx.m[2][0], -DAT_00652cbc->CameraMtx.m[2][2]));
    map->Process();
    if (found_hostile) {
        found_hostile = 0;
        hostiles_nearby = 1;
    } else {
        hostiles_nearby = 0;
    }
}

// FUNCTION: BIONICLE 0x49efa0
void RadarManager::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    suspended = 0;
}

/* PS2: RadarManager::ClearBlips, as the list's own loop. */
// FUNCTION: BIONICLE 0x49efb0
void RadarBlipList::Clear() {
    RadarBlip *link;
    RadarBlip *cur;

    link = head;
    while (link != NULL) {
        cur = link;
        link = link->next;
        NuMemBlkFree(RadarBlip::memblk, cur);
    }
    count = 0;
    head = NULL;
    tail = NULL;
}

// FUNCTION: BIONICLE 0x49eff0
void RadarManager::ClearBlips() {
    Blips.Clear();
}

// SYNTHETIC: BIONICLE 0x49f750
// RadarManager::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x49f110
RadarManager::~RadarManager() {
    suspended = 1;
    Blips.Clear();
    theRadar = NULL;
}

// FUNCTION: BIONICLE 0x49f140
void RadarManager::ExitLevel(leveldata_s *Lev, int Completed) {
    suspended = 1;
    Blips.Clear();
    radarMap.FreeMapSegments();
}

/* The map's segment loader, posted to the download manager (PC only: 0x49ee40 runs the
 * request, 0x49ee60 is the RadarMap's loadfn). */
// FUNCTION: BIONICLE 0x49ee40
void RadarMapLoadCallback(DOWNLOADINFO *Info) {
    theRadar->radarMap.BGLoadMapSegment((int)Info->BGParamA, (RADARMEMSLOT *)Info->BGParamB);
}

// FUNCTION: BIONICLE 0x49ee60
void RadarMapLoadSegment(int id, RADARMEMSLOT *Slot) {
    DOWNLOADINFO Info;

    Info.Func = RadarMapLoadCallback;
    Info.BGAction = BG_LOADEXTERNAL;
    Info.BGParamA = id;
    Info.BGParamB = (bh_intptr_t)Slot;
    DownloadBGPostRequest(1, &Info);
}

/* The pool's element is sizeof(RadarBlip): cl's 0x30; larger where pointers are 8 bytes (docs/64bit.md step 10). */
typedef char check_RadarBlip_pool_size[BH_LAYOUT32(sizeof(RadarBlip) == 0x30) ? 1 : -1];

// FUNCTION: BIONICLE 0x49f000
RadarManager::RadarManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int size;
    leveldata_s *lev;

    Type = TT_RADARMANAGER;
    theRadar = this;
    suspended = 1;
    m_HostileRange = 50.0f;
    size = NuMemBlkSize(sizeof(RadarBlip), 0x80, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    RadarBlip::memblk = NuMemBlkCreateEx(sizeof(RadarBlip), 0x80, 0xf, Buffer->voidptr);
    Buffer->intaddr += size;
    lev = (leveldata_s *)DAT_006509e8;
    if (lev->NumRadarLevels != 0 && Game.GenFlags[0x41] == 0) {
        theRadar->radarMap.Init(Buffer, BufferEnd, lev->Path, lev->SceneName, "", RadarMapLoadSegment, 0);
    } else {
        theRadar->radarMap.Init(Buffer, BufferEnd, NULL, NULL, NULL, NULL, 0);
    }
}

// FUNCTION: BIONICLE 0x49f160
RadarBlip *RadarManager::AddBlipInternal(VuVec *vec, int critical) {
    VuVec target_pos;
    RadarBlip *blip;
    VuVec v;
    float fMagSqr;
    void *mem;

    if (suspended) {
        return NULL;
    }
    v = *vec - DAT_00652cbc->GetPos();
    target_pos = v;
    fMagSqr = target_pos.x * target_pos.x + target_pos.z * target_pos.z;
    if (critical != 0 || fMagSqr < RadarFadeEnd * RadarFadeEnd) {
        mem = NuMemBlkAlloc(RadarBlip::memblk);
        if (mem != NULL) {
            memset(mem, 0, sizeof(RadarBlip));
        }
        blip = new (mem) RadarBlip;
        if (blip != NULL) {
            VuVec *bp = &blip->pos;
            bp->x = target_pos.x;
            bp->y = 0.0f;
            bp->z = target_pos.z;
            bp->w = target_pos.w;
            blip->critical = critical;
            blip->range_sqr = fMagSqr;
            blip->next = NULL;
            blip->prev = Blips.tail;
            if (Blips.tail != NULL) {
                Blips.tail->next = blip;
            }
            Blips.tail = blip;
            if (Blips.head == NULL) {
                Blips.head = blip;
            }
            Blips.count++;
        }
        if (critical != 0 && NULL != DAT_006517c0) {
            DAT_006517c0->SetCurrentProgressPos(vec);
        }
        return blip;
    }
    return NULL;
}
