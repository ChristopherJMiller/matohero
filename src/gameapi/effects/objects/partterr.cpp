extern "C" {
#include "effects/objects/part.h"
#include "folded.h"
#include "nuvec.h"
}
#include "DynoSDK/DynoTerrain.h"
#include "DynoSDK/Engine/DynoScene.h"
#include "gamelib/NewTerrain.h"

/* The parts' terrain collisions (PS2: effects/objects/partterr.cpp): ray casts through the
 * scene's Dyno terrain, and the move of a part that casts them. */

/* The normal at the last ray cast's hit. */
// GLOBAL: BIONICLE 0x6cb2ac
static NUVEC part_ray_normal;

// GLOBAL: BIONICLE 0x6cb2b8
static DynoScene *partterrscene;

// GLOBAL: BIONICLE 0x6cb2bc
static int partterrgroups;

extern "C" float PARTSCALEUPTIME;

/* Gives the parts the Dyno scene they collide with, and the groups of it (the PS2's
 * PartTerrInit; the PC game calls it EdTerrainSetScene). */
// FUNCTION: BIONICLE 0x528d40
void PartTerrInit(DynoScene *scene, int groups) {
    partterrscene = scene;
    partterrgroups = groups;
}

/* Casts a sphere of the given size from vpos along vvel through the scene: 0 if it hits
 * nothing, 1 if it does, 0x11 if it starts embedded (the hit's distance is then pushed back
 * a little); keeps the hit's normal. */
// FUNCTION: BIONICLE 0x528d60
extern "C" int PartRayCast(VuVec *vpos, VuVec *vvel, float size, int camignore) {
    RayResult *res;

    res = NewTerrainGetRayCastResult();
    VuVec v(vvel->x, vvel->y, vvel->z);
    VuVec o(vpos->x, vpos->y, vpos->z);
    DynoRay Ray(o, v);

    Ray.Radius = size;
    if (!partterrscene->RayCast(Ray, *res, RAY_DEFAULT, (unsigned short)partterrgroups)) {
        return 0;
    }
    part_ray_normal = *(NUVEC *)&res->HitNormal;
    if (res->Tofi > 0.0f) {
        return 1;
    }
    res->Tofi = Ray.Radius * -0.1f;
    return 0x11;
}

/* Moves a part's collision along its momentum for `time`: casts for the part's sphere (and for
 * the growing or shrinking one while it scales), and on a hit makes it an impact (impact
 * point, normal, the time left). */
// FUNCTION: BIONICLE 0x528e40
extern "C" void CastPart(PART *part, float time) {
    int hit;
    NUVEC v;
    NUVEC v0;
    float radius;
    float mag;

    v.x = time * part->mom.x;
    part->impact = 0;
    part->time = time;
    v.y = ((time * time) * part->gravity) * 0.5f + (time * part->mom.y);
    v.z = time * part->mom.z;
    if (part->mom.y > 0.0f && v.y <= 0.0f) {
        time = -(part->mom.y / part->gravity);
        part->time = time;
        v.x = time * part->mom.x;
        v.y = ((time * time) * part->gravity) * 0.5f + (time * part->mom.y);
        v.z = time * part->mom.z;
    }
    mag = NuVecMagSqr(&v);
    if (mag < 0.001f) {
        part->hit_tertype = -1;
        return;
    }
    if (part->scaledir == 1) {
        radius = (time + part->scaletime) / PARTSCALEUPTIME * part->target_radius;
        if (radius > part->target_radius) {
            radius = part->target_radius;
        }
        v0 = v;
        hit = PartRayCast((VuVec *)&part->mtx._30, (VuVec *)&v0, radius, 0);
        if (hit == 0) {
            part->hit_tertype = -1;
            return;
        }
        part->hit_tertype = (signed char)NewRayCastGetImpactTerrainType();
        if ((NewRayCastGetTOFI() > 0.0f || part_ray_normal.y > 0.5f) && (!(part->flags & 0x10000000) || NuZeroFolded() != 4)) {
            part->impacted_platform = 0;
            part->impact = 1;
            part->terrainId = -1;
            part->time = NewRayCastGetTOFI() * part->time;
            part->impact_pos.x = v0.x + part->mtx._30;
            part->impact_pos.y = v0.y + part->mtx._31;
            part->impact_pos.z = v0.z + part->mtx._32;
            part->impact_norm = part_ray_normal;
            return;
        }
        if (hit > 0x10) {
            part->mtx._30 = part->mtx._30 - NewRayCastGetEmbedDist() * part_ray_normal.x * 1.05f;
            part->mtx._31 = part->mtx._31 - NewRayCastGetEmbedDist() * part_ray_normal.y * 1.05f;
            part->mtx._32 = part->mtx._32 - NewRayCastGetEmbedDist() * part_ray_normal.z * 1.05f;
        }
    }
    part->scaledir = 0;
    v0 = v;
    hit = PartRayCast((VuVec *)&part->mtx._30, (VuVec *)&v0, part->radius, 0);
    if (hit != 0) {
        part->hit_tertype = (signed char)NewRayCastGetImpactTerrainType();
        if ((NewRayCastGetTOFI() > 0.0f || part_ray_normal.y > 0.5f) && (!(part->flags & 0x10000000) || NuZeroFolded() != 4)) {
            part->impacted_platform = 0;
            part->terrainId = -1;
            part->impact = 1;
            part->time = NewRayCastGetTOFI() * part->time;
            part->impact_pos.x = v0.x + part->mtx._30;
            part->impact_pos.y = v0.y + part->mtx._31;
            part->impact_pos.z = v0.z + part->mtx._32;
            part->impact_norm = part_ray_normal;
            return;
        }
        if (hit > 0x10) {
            part->mtx._30 = part->mtx._30 - NewRayCastGetEmbedDist() * part_ray_normal.x * 1.05f;
            part->mtx._31 = part->mtx._31 - NewRayCastGetEmbedDist() * part_ray_normal.y * 1.05f;
            part->mtx._32 = part->mtx._32 - NewRayCastGetEmbedDist() * part_ray_normal.z * 1.05f;
        }
        radius = (part->scaletime - time) / PARTSCALEUPTIME * part->target_radius;
        if (!(radius > 0.0f)) {
            return;
        }
        part->scaledir = 2;
        v0 = v;
        hit = PartRayCast((VuVec *)&part->mtx._30, (VuVec *)&v0, radius, 0);
        if (hit != 0) {
            part->hit_tertype = (signed char)NewRayCastGetImpactTerrainType();
            if ((part->flags & 0x10000000) && NuZeroFolded() == 4) {
                return;
            }
            part->impacted_platform = 0;
            part->impact = 1;
            part->terrainId = -1;
            part->time = NewRayCastGetTOFI() * part->time;
            part->impact_pos.x = v0.x + part->mtx._30;
            part->impact_pos.y = v0.y + part->mtx._31;
            part->impact_pos.z = v0.z + part->mtx._32;
            part->impact_norm = part_ray_normal;
            return;
        }
    }
    part->hit_tertype = -1;
}
