#include "creature.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "lev.h"
#include "player.h"
extern "C" {
#include "nutrig.h"
}

/* game/radar.cpp (PS2: Bionicle.ps2/radar.cpp, PC 0x49eea0-0x49f750, the pieces with no stub):
 * the radar's virtuals. */

extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;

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
    pos = &DAT_00652cbc->Pos;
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
