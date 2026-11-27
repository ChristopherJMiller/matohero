#ifndef NURNDRSTENCIL_H
#define NURNDRSTENCIL_H

#include "numath.h"

/* A shadow caster's ellipsoid, cylinder and mesh data, and one queued caster (PS2 layouts;
 * the PC's stencil volumes are built from these in pc/nurndrstencil.cpp). */
typedef struct nuellipsoid_s {
    NUVEC centre;
    NUVEC y_axis;
    NUVEC x_axis;
    NUVEC z_axis;
} NUELLIPSOID;

typedef struct nucylinder_s {
    NUVEC centre;
    NUVEC y_axis;
    NUVEC4 x_axis;
    NUVEC4 z_axis;
    char pad[8];
} NUCYLINDER;

typedef struct nushadowmesh_s {
    NUVEC4 *normals;
    NUVEC4 *verts;
} NUSHADOWMESH;

/* A joint's shadow caster in a hierarchical object (PS2 layout, 0x10 bytes). */
typedef struct nushadowdata_s {
    NUELLIPSOID *ellipsoids;
    NUCYLINDER *cylinders;
    NUSHADOWMESH *shadow_meshes;
    unsigned char nellipsoids;
    unsigned char ncylinders;
    unsigned char nshadow_meshes;
    unsigned char joint;
} NUSHADOWDATA;

typedef struct shadstoretype_s {
    NUMTX mtx;
    NUELLIPSOID *ellipsoids;
    NUCYLINDER *cylinders;
    NUSHADOWMESH *shadow_meshes;
    NUVEC ldir;
    unsigned int shade;
    float fade;
    float fadefar;
    unsigned char nellipsoids;
    unsigned char ncylinders;
    unsigned char nshadow_meshes;
    unsigned char shadowid;
} shadstoretype;

#ifdef __cplusplus
extern "C" {
#endif
/* The queued shadow casters (0x35b4840) and how many (pc/nurndrstencil.cpp; names ours). */
extern shadstoretype pc_shadstore[0x118];
extern int pc_nshadstore;
#ifdef __cplusplus
}
#endif

#endif
