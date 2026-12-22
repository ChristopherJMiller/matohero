extern "C" {
#include "nuvec.h"
}
#include "NewTerrain.h"
#include "DynoSDK/DynoTerrain.h"
#include "DynoSDK/Geoms/KdTerrain.h"

/* The game's terrain layer over the scene's kd-tree terrain (PS2: gamelib/NewTerrain.cpp).
 * Only what the PC exe kept is here: the platform, wall spline and ray cast entry points
 * were unreferenced and the linker dropped them. */

/* Shadow cast results: what NewShadowEx last found under a point. The floor's y and
 * terrain type are only reached through ShadowInfo() and friends. */
// GLOBAL: BIONICLE 0x6c89cc
float EShadY;

// GLOBAL: BIONICLE 0x6c89d0
NUVEC EShadRoofNorm;

// GLOBAL: BIONICLE 0x6c89e0
float ShadRoofY;

// GLOBAL: BIONICLE 0x6c89e4
float EShadRoofY;

// GLOBAL: BIONICLE 0x6c89e8
NUVEC ShadRoofNorm;

// GLOBAL: BIONICLE 0x6c89fc
NUVEC ShadNorm;

/* The cast NewShadowEx hands to NuShadow (name ours). */
// GLOBAL: BIONICLE 0x6c8a08
static SHADINFO NewShadowInfo;

// GLOBAL: BIONICLE 0x6c8a64
NUVEC EShadNorm;

/* The terrain the queries run against. */
// GLOBAL: BIONICLE 0x6c8a70
static void *CurTerr;

/* The last ray cast's result (name ours). */
// GLOBAL: BIONICLE 0x6c8a90
static RayResult RayCastResult;

/* A ray from origin along vel. */
// FUNCTION: BIONICLE 0x521410
DynoRay::DynoRay(VuVec &origin, VuVec &vel) {
    Origin = origin;
    Length = vel.Magnitude();
    Normal = vel * (1.0f / Length);
    MinTime = 0.0f;
    MaxTime = Length;
}

// FUNCTION: BIONICLE 0x5214b0
RayResult *NewTerrainGetRayCastResult(void) {
    return &RayCastResult;
}

// FUNCTION: BIONICLE 0x5214c0
float NewRayCastGetTOFI(void) {
    return 0.0f > RayCastResult.Tofi ? 0.0f : RayCastResult.Tofi;
}

// FUNCTION: BIONICLE 0x5214f0
int NewRayCastGetImpactTerrainType(void) {
    return RayCastResult.TerrainType;
}

// FUNCTION: BIONICLE 0x521500
float NewRayCastGetEmbedDist(void) {
    if (RayCastResult.Tofi < 0.0f) {
        return RayCastResult.Tofi;
    }
    return 0.0f;
}

/* Casts a ray down through the triangles near pos and fills rv with the nearest floor,
 * roof and their "extra" (filtered) counterparts. */
// FUNCTION: BIONICLE 0x521530
static void NewCast(DynoTri *tri_list, int tri_cnt, VuVec &pos, float ytol, float eytol, SHADINFO &rv) {
    float ht = -2000000.0f;
    VuVec norm;
    DynoTri *terhit1 = 0;
    float ht2 = 2000000.0f;
    VuVec norm2;
    DynoTri *terhit2 = 0;
    float eht = -2000000.0f;
    VuVec enorm;
    DynoTri *eterhit1 = 0;
    float eht2 = 2000000.0f;
    VuVec enorm2;
    DynoTri *eterhit2 = 0;
    DynoRay ray;
    DynoTri *tri;
    RayResult cast_result;

    ray.Origin = VuVec(pos.x, 0.0f, pos.z);
    ray.Normal = VuVec(0.0f, -1.0f, 0.0f);
    ray.MinTime = -3.402823466e+38f;
    ray.MaxTime = 3.402823466e+38f;

    tri = tri_list + tri_cnt;
    while (tri != tri_list) {
        bool hit;
        int t;

        tri--;
        if (tri->Normal.y > 0.0f) {
            hit = tri->RayCast(ray, cast_result, RAY_NOBACKFACE);
            t = 1;
        } else if (tri->Normal.y < 0.0f) {
            hit = tri->RayCast(ray, cast_result, RAY_NOBACKFACE);
            t = 2;
        } else {
            continue;
        }
        if (!hit) {
            continue;
        }
        if (tri->GetTerrainFilter() != 0) {
            if (cast_result.HitPoint.y <= pos.y && cast_result.HitPoint.y > eht && t == 1) {
                eht = cast_result.HitPoint.y;
                eterhit1 = tri;
                enorm = tri->Normal;
            } else if (cast_result.HitPoint.y > pos.y && cast_result.HitPoint.y <= eht2
                       && (cast_result.HitPoint.y != eht2 || tri->Normal.y < enorm2.y)) {
                eterhit2 = tri;
                enorm2 = tri->Normal;
                eht2 = cast_result.HitPoint.y;
            }
        } else {
            if (cast_result.HitPoint.y <= pos.y && cast_result.HitPoint.y > ht && t == 1) {
                ht = cast_result.HitPoint.y;
                terhit1 = tri;
                norm = tri->Normal;
            } else if (cast_result.HitPoint.y > pos.y && cast_result.HitPoint.y <= ht2
                       && (cast_result.HitPoint.y != ht2 || tri->Normal.y < norm2.y)) {
                terhit2 = tri;
                norm2 = tri->Normal;
                ht2 = cast_result.HitPoint.y;
            }
        }
    }

    if (eht2 < 2000000.0f && enorm2.y < 0.0f && eht2 < pos.y + eytol) {
        if (ht2 < 2000000.0f && norm2.y < 0.0f && ht2 < pos.y + eytol && ht2 < eht2) {
            rv.extra_roof_y = 2000000.0f;
            rv.extra_roof_info = -1;
        } else {
            rv.extra_roof_y = eht2;
            rv.extra_roof_norm.x = enorm2.x;
            rv.extra_roof_norm.y = enorm2.y;
            rv.extra_roof_norm.z = enorm2.z;
            rv.extra_roof_info = eterhit2->GetTerrainType();
        }
    } else {
        rv.extra_roof_y = 2000000.0f;
        rv.extra_roof_info = -1;
    }

    if (eht2 < 2000000.0f && enorm2.y > 0.0f && eht2 < pos.y + eytol) {
        if (ht2 < 2000000.0f && norm2.y < 0.0f && ht2 < pos.y + eytol && ht2 < eht2) {
            rv.extra_norm.y = 1.0f;
            rv.extra_y = 2000000.0f;
            rv.extra_info = -1;
        } else {
            rv.extra_y = eht2;
            rv.extra_norm.x = enorm2.x;
            rv.extra_norm.y = enorm2.y;
            rv.extra_norm.z = enorm2.z;
            rv.extra_info = eterhit2->GetTerrainType();
        }
    } else if (eht > -2000000.0f && (!(ht > -2000000.0f) || !(ht > eht))) {
        rv.extra_y = eht;
        rv.extra_norm.x = enorm.x;
        rv.extra_norm.y = enorm.y;
        rv.extra_norm.z = enorm.z;
        rv.extra_info = eterhit1->GetTerrainType();
    } else {
        rv.extra_y = 2000000.0f;
        rv.extra_norm.y = 1.0f;
        rv.extra_info = -1;
    }

    if (ht2 < 2000000.0f && norm2.y < 0.0f && ht2 < pos.y + eytol) {
        rv.roof_norm.x = norm2.x;
        rv.roof_norm.y = norm2.y;
        rv.roof_norm.z = norm2.z;
        rv.roof_info = terhit2->GetTerrainType();
    } else {
        rv.roof_y = 2000000.0f;
        rv.roof_info = -1;
    }

    if (ht2 < 2000000.0f && norm2.y > 0.0f && ht2 < pos.y + ytol) {
        rv.y = ht2;
        rv.norm.x = norm2.x;
        rv.norm.y = norm2.y;
        rv.norm.z = norm2.z;
        rv.info = terhit2->GetTerrainType();
    } else if (ht > -2000000.0f) {
        rv.norm.x = norm.x;
        rv.norm.y = norm.y;
        rv.norm.z = norm.z;
        rv.info = terhit1->GetTerrainType();
        rv.y = ht;
    } else {
        rv.y = 2000000.0f;
        rv.norm.y = 1.0f;
        rv.info = -1;
    }
}

/* The reflection of L about N, into R. */
// FUNCTION: BIONICLE 0x521ad0
void FullReflect(NUVEC *N, NUVEC *L, NUVEC *R) {
    /* The original negates each product before adding it, ((-x) + (-z)) + (-y) (fchs after
     * each fmul at 0x521ae0, 0x521ae8, 0x521af2). Written as a sum of negations, MSVC merges
     * them into one fchs on the sum, which gives -0.0 where the original gives +0.0 when the
     * products cancel exactly; a subtraction is the addition of the negation in IEEE, so this
     * form gives the original's value for every input that is not a NaN (a NaN from the z or y
     * product keeps its sign here, where the original's fchs flips it). */
    float dotp = -(N->x * L->x) - N->z * L->z - N->y * L->y;

    R->x = N->x * dotp * 2.0f + L->x;
    R->y = N->y * dotp * 2.0f + L->y;
    R->z = N->z * dotp * 2.0f + L->z;
}

// FUNCTION: BIONICLE 0x521b30
void TerrainSetCur(void *CurrentScene) {
    CurTerr = CurrentScene;
}

// FUNCTION: BIONICLE 0x521b40
void *TerrainGetCur(void) {
    return CurTerr;
}

/* Casts down from ppos through the terrain's triangles whose filter matches
 * extra_mask (all when 0). */
// FUNCTION: BIONICLE 0x521b50
void NuShadow(KdTerrain *t, NUVEC *ppos, float ytol, float eytol, int extra_mask, SHADINFO &rv) {
    DynoTri tri_list[100];
    VuVec Origin;
    int tri_cnt;

    rv.y = 2000000.0f;
    rv.norm = nuvec_y;
    rv.roof_y = 2000000.0f;
    rv.roof_norm = nuvec_y;
    rv.extra_y = 2000000.0f;
    rv.extra_norm = nuvec_y;
    rv.extra_roof_y = 2000000.0f;
    rv.extra_roof_norm = nuvec_y;
    rv.info = -1;
    rv.roof_info = -1;
    rv.extra_info = -1;
    rv.extra_roof_info = -1;
    if (t) {
        unsigned short old_mask;

        Origin = VuVec(ppos->x, ppos->y, ppos->z);
        if (extra_mask == 0) {
            extra_mask = -1;
        }
        old_mask = t->GetFilterMask();
        t->SetFilterMask(extra_mask);
        tri_cnt = t->GetTrisNearVerticalLine(Origin, tri_list, 100);
        t->SetFilterMask(old_mask);
        if (tri_cnt) {
            NewCast(tri_list, tri_cnt, Origin, ytol, eytol, rv);
        }
    }
}

/* Shadow cast with a floor tolerance and an "extra" one; copies the normals out. */
// FUNCTION: BIONICLE 0x521c90
float NewShadowEx(NUVEC *ppos, float size, float ytol, float eytol, int extra_mask) {
    NuShadow((KdTerrain *)CurTerr, ppos, ytol, eytol, extra_mask, NewShadowInfo);
    ShadNorm = NewShadowInfo.norm;
    EShadY = NewShadowInfo.extra_y;
    EShadNorm = NewShadowInfo.extra_norm;
    ShadRoofY = NewShadowInfo.roof_y;
    ShadRoofNorm = NewShadowInfo.roof_norm;
    EShadRoofY = NewShadowInfo.extra_roof_y;
    EShadRoofNorm = NewShadowInfo.extra_roof_norm;
    return NewShadowInfo.y;
}

// FUNCTION: BIONICLE 0x521d70
float NewShadow(NUVEC *ppos, float size, float ytol, int extramask) {
    return NewShadowEx(ppos, size, ytol, ytol, extramask);
}
