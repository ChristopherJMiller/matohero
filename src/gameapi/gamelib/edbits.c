#include "edbits.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nustring.h"
#include "nurndr.h"
#include "nuspecial.h"
#include "folded.h"

/* The editor's helpers (gameapi/gamelib/edbits.c on the PS2). The PC build has only the
 * pieces its editor code uses, in a different order from the PS2. */

// GLOBAL: BIONICLE 0x6c82f0
char edbits_general_save_directory[256];

// GLOBAL: BIONICLE 0x6c83f0
char edbits_general_save_name[256];

// GLOBAL: BIONICLE 0x6c84f0
char edbits_general_save_extension[256];

// GLOBAL: BIONICLE 0x6c85f0
char edbits_level_save_directory[256];

// GLOBAL: BIONICLE 0x6c86f0
char edbits_level_save_name[256];

// GLOBAL: BIONICLE 0x6c87f0
char edbits_level_save_extension[256];

// GLOBAL: BIONICLE 0x6c88f0
NUGSCN *edbits_base_scene;

// GLOBAL: BIONICLE 0x6c88f4
NUGSCN *edbits_things_scene;

// GLOBAL: BIONICLE 0x6c88f8
void *edbits_base_terrain;

// GLOBAL: BIONICLE 0x6c88fc
int edbits_particle_general_page;

// GLOBAL: BIONICLE 0x6c8904
int edbits_editmode;

// GLOBAL: BIONICLE 0x6c8908
int edbits_part_general_page;

// GLOBAL: BIONICLE 0x6c890c
static int edbits_local_editor_enabled;

// GLOBAL: BIONICLE 0x6091e0
int edbits_particle_char_page = 1;

// GLOBAL: BIONICLE 0x6091e4
int edbits_particle_level_page = 2;

// GLOBAL: BIONICLE 0x6091e8
int edbits_anim_page = 1;

// GLOBAL: BIONICLE 0x6091ec
int *edbits_editor_enabled = &edbits_local_editor_enabled;

// GLOBAL: BIONICLE 0x6091f0
EDUIATTR edblack = {{0x80000000, 0x80ff0000}, {0x80808080, 0x80404040}};

// GLOBAL: BIONICLE 0x609200
EDUIATTR edgrey = {{0x80303030, 0x80303030}, {0x80808080, 0x80808080}};

// GLOBAL: BIONICLE 0x609210
EDUIATTR eddarkred = {{0x80000050, 0x80ff0000}, {0x80808080, 0x80404040}};

// GLOBAL: BIONICLE 0x609220
EDUIATTR edred = {{0x800000c0, 0x80ff0000}, {0x80808080, 0x80404040}};

/* 128 switches the debris keys test (PS2: edbits.o's bss). */
// GLOBAL: BIONICLE 0x3547740
unsigned char object_switches[128];

/* Copies the six save path strings (an empty string for a NULL one). */
// FUNCTION: BIONICLE 0x51bb40
void edbitsRegisterSaveFormat(char *general_save_directory, char *general_save_name, char *general_save_extension, char *level_save_directory, char *level_save_name, char *level_save_extension) {
    if (general_save_directory != NULL) {
        NuStrCpy(edbits_general_save_directory, general_save_directory);
    } else {
        edbits_general_save_directory[0] = 0;
    }
    if (general_save_name != NULL) {
        NuStrCpy(edbits_general_save_name, general_save_name);
    } else {
        edbits_general_save_name[0] = 0;
    }
    if (general_save_extension != NULL) {
        NuStrCpy(edbits_general_save_extension, general_save_extension);
    } else {
        edbits_general_save_extension[0] = 0;
    }
    if (level_save_directory != NULL) {
        NuStrCpy(edbits_level_save_directory, level_save_directory);
    } else {
        edbits_level_save_directory[0] = 0;
    }
    if (level_save_name != NULL) {
        NuStrCpy(edbits_level_save_name, level_save_name);
    } else {
        edbits_level_save_name[0] = 0;
    }
    if (level_save_extension != NULL) {
        NuStrCpy(edbits_level_save_extension, level_save_extension);
    } else {
        edbits_level_save_extension[0] = 0;
    }
}

// FUNCTION: BIONICLE 0x51bc00
void edbitsRegisterBaseScene(NUGSCN *scn) {
    edbits_base_scene = scn;
}

// FUNCTION: BIONICLE 0x51bc10
void edbitsRegisterThingsScene(NUGSCN *scn) {
    edbits_things_scene = scn;
}

// FUNCTION: BIONICLE 0x51bc20
void edbitsRegisterBaseTerrain(void *ter) {
    edbits_base_terrain = ter;
}

/* Draws a box as 16 lines: each corner point pair is scaled, rotated by rot1 (Z, Y, X)
 * then rot2 (Z, Y) and moved to the centre. */
// FUNCTION: BIONICLE 0x51bc30
void edbitsDrawCube(float cx, float cy, float cz, float dx, float dy, float dz, int rot1z, int rot1y, int rot1x, int rot2z, int rot2y, int diffuse, NUMTL *mtl) {
    NUVTX_TC1 p[2];
    NUVEC tv1;
    NUVEC tv2;
    float pnts[60] = {
        -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f,
        1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f,
        1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f, -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f,
        1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f,
        1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f
    };
    int n;
    int m;

    for (n = 0; n < 4; n++) {
        for (m = 0; m < 4; m++) {
            tv1.x = dx * pnts[n * 15 + m * 3];
            tv1.y = dy * pnts[n * 15 + m * 3 + 1];
            tv1.z = dz * pnts[n * 15 + m * 3 + 2];
            tv2.x = dx * pnts[n * 15 + m * 3 + 3];
            tv2.y = dy * pnts[n * 15 + m * 3 + 4];
            tv2.z = dz * pnts[n * 15 + m * 3 + 5];
            NuVecRotateZ(&tv1, &tv1, rot1z);
            NuVecRotateY(&tv1, &tv1, rot1y);
            NuVecRotateX(&tv1, &tv1, rot1x);
            NuVecRotateZ(&tv1, &tv1, rot2z);
            NuVecRotateY(&tv1, &tv1, rot2y);
            NuVecRotateZ(&tv2, &tv2, rot1z);
            NuVecRotateY(&tv2, &tv2, rot1y);
            NuVecRotateX(&tv2, &tv2, rot1x);
            NuVecRotateZ(&tv2, &tv2, rot2z);
            NuVecRotateY(&tv2, &tv2, rot2y);
            p[0].pnt.x = tv1.x + cx;
            p[0].pnt.y = tv1.y + cy;
            p[0].pnt.z = tv1.z + cz;
            p[1].pnt.x = tv2.x + cx;
            p[1].pnt.y = tv2.y + cy;
            p[1].pnt.z = tv2.z + cz;
            p[0].diffuse = diffuse;
            p[1].diffuse = diffuse;
            NuRndrLine3d(p, mtl, NULL);
        }
    }
}

/* Draws the four corner-to-corner diagonals of a cube of half-size d. */
// FUNCTION: BIONICLE 0x51bfc0
void edbitsDrawDiagonalCross(float cx, float cy, float cz, float d, unsigned int diffuse, NUMTL *mtl) {
    NUVTX_TC1 p[2];
    float pnts[12] = {1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f};
    int i;

    for (i = 0; i < 12; i += 3) {
        p[0].pnt.x = d * pnts[i] + cx;
        p[0].pnt.y = d * pnts[i + 1] + cy;
        p[0].pnt.z = d * pnts[i + 2] + cz;
        p[1].pnt.x = cx - d * pnts[i];
        p[1].pnt.y = cy - d * pnts[i + 1];
        p[1].pnt.z = cz - d * pnts[i + 2];
        p[0].diffuse = diffuse;
        p[1].diffuse = diffuse;
        NuRndrLine3d(p, mtl, NULL);
    }
}

/* Draws a three-axis cross of half-size d. */
// FUNCTION: BIONICLE 0x51c0d0
void edbitsDrawCross(float cx, float cy, float cz, float d, unsigned int diffuse, NUMTL *mtl) {
    NUVTX_TC1 p[2];
    float pnts[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    int i;

    for (i = 0; i < 9; i += 3) {
        p[0].pnt.x = d * pnts[i] + cx;
        p[0].pnt.y = d * pnts[i + 1] + cy;
        p[0].pnt.z = d * pnts[i + 2] + cz;
        p[1].pnt.x = cx - d * pnts[i];
        p[1].pnt.y = cy - d * pnts[i + 1];
        p[1].pnt.z = cz - d * pnts[i + 2];
        p[0].diffuse = diffuse;
        p[1].diffuse = diffuse;
        NuRndrLine3d(p, mtl, NULL);
    }
}

/* An ellipse (rx by rz) in 10 segments, rotated about Z then Y, then moved to pos. The
 * line draw is the empty folded function on PC (the material goes unused). */
// FUNCTION: BIONICLE 0x51c1d0
void edbitsDrawOvalTilted(NUVEC *pos, float rx, float rz, unsigned int color, NUMTL *mtl, int rotz, int roty) {
    NUVEC p[2];
    int i;

    p[1].x = 0.0f;
    p[1].y = 0.0f;
    p[1].z = rz;
    if (rotz != 0) {
        NuVecRotateZ(&p[1], &p[1], rotz);
    }
    if (roty != 0) {
        NuVecRotateY(&p[1], &p[1], roty);
    }
    p[1].x += pos->x;
    p[1].y += pos->y;
    p[1].z += pos->z;
    for (i = 1; i <= 10; i++) {
        p[0] = p[1];
        p[1].x = rx * NU_SIN_LUT((i << 16) / 10);
        p[1].y = 0.0f;
        p[1].z = rz * NU_COS_LUT((i << 16) / 10);
        if (rotz != 0) {
            NuVecRotateZ(&p[1], &p[1], rotz);
        }
        if (roty != 0) {
            NuVecRotateY(&p[1], &p[1], roty);
        }
        p[1].x += pos->x;
        p[1].y += pos->y;
        p[1].z += pos->z;
        NuRndrLine3dDbg(p[0].x, p[0].y, p[0].z, p[1].x, p[1].y, p[1].z, color);
    }
}

// FUNCTION: BIONICLE 0x51c340
void edbitsDrawCircleTilted(NUVEC *pos, float rad, unsigned int color, NUMTL *mtl, int rotz, int roty) {
    edbitsDrawOvalTilted(pos, rad, rad, color, mtl, rotz, roty);
}

/* A ring of ovals: circles r1 - r2 and r1 + r2 around pos, two of radius r1 at +-r3 in
 * height, and ten ovals (r3 by r2) round the ring. */
// FUNCTION: BIONICLE 0x51c370
void edbitsDrawTorus(NUVEC *pos, float r1, float r2, float r3, unsigned int color, NUMTL *mtl) {
    NUVEC tpos;
    NUVEC p;
    int i;

    edbitsDrawOvalTilted(pos, r1 - r2, r1 - r2, color, mtl, 0, 0);
    edbitsDrawOvalTilted(pos, r1 + r2, r1 + r2, color, mtl, 0, 0);
    tpos = *pos;
    tpos.y -= r3;
    edbitsDrawOvalTilted(&tpos, r1, r1, color, mtl, 0, 0);
    tpos = *pos;
    tpos.y += r3;
    edbitsDrawOvalTilted(&tpos, r1, r1, color, mtl, 0, 0);
    for (i = 0; i <= 10; i++) {
        p.x = pos->x;
        p.y = pos->y;
        p.z = pos->z;
        p.x += r1 * NU_SIN_LUT((i << 16) / 10);
        p.z += r1 * NU_COS_LUT((i << 16) / 10);
        edbitsDrawOvalTilted(&p, r3, r2, color, mtl, 0x4000, (i << 16) / 10);
    }
}

/* Three great circles and four more at 45 degrees, as a wire sphere. */
// FUNCTION: BIONICLE 0x51c4d0
void edbitsDrawSphere(NUVEC *pos, float r, unsigned int colour, NUMTL *mtl) {
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0, 0);
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0x2000, 0);
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0x4000, 0);
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0x6000, 0);
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0x4000, 0x2000);
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0x4000, 0x4000);
    edbitsDrawOvalTilted(pos, r, r, colour, mtl, 0x4000, 0x6000);
}

/* The index of the special called name (first 19 characters) in base_scene, or -1. */
// FUNCTION: BIONICLE 0x51c570
int edbitsLookupInstance(char *name, NUGSCN *base_scene) {
    int i;
    NUHSPECIAL spec;

    if (base_scene != NULL) {
        for (i = 0; i < NuGScnNumSpecials(base_scene); i++) {
            NuGScnGetSpecial(&spec, base_scene, i);
            if (NuStrNICmp(NuSpecialGetName(&spec), name, 19) == 0) {
                return i;
            }
        }
    }
    return -1;
}
