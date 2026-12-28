#ifndef DYNO_MATERIAL_H
#define DYNO_MATERIAL_H

#include "Toolkit/Memory.h"

/* gameapi/DynoSDK/Engine/Material.cpp: the surface properties two geoms' contact is
 * built from. PS2 names; the PC layout starts at +0 (the PS2 pads its empty base). */
struct Material : DynoMem<Material> {
    float Restitution;
    float Friction;
    float StickyForce;
    int TerrainType;

    Material();
};
DYNO_SIZE32(Material, 0x10);

#endif
