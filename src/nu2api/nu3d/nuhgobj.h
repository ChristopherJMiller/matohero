#ifndef NUHGOBJ_H
#define NUHGOBJ_H

#include "nuanim.h"

/* A hierarchical (jointed) object, PS2 layout. Pointer fields whose types aren't
 * decompiled yet are void *. */
struct nuhgobj_s {
    short *tids;
    int numtid;
    void **mtls;
    int nummtl;
    int loadtype;
    NUJOINTDATA *joints;
    NUMTX *T;
    NUMTX *INV_WT;
    unsigned char *joint_ixs;
    void *layers;
    void *points_of_interest;
    unsigned char *poi_ixs;
    char *string_table;
    int string_table_size;
    float tbrdist;
    void *shadow_data;
    float sphere_radius;
    float sphere_yoff;
    NUVEC min;
    NUVEC max;
    float cylinder_yoff;
    float cylinder_height;
    float cylinder_radius;
    void *collision_data;
    int numtexanims;
    struct nutexanim_s *texanims;
    short *texanim_tids;
    unsigned char num_joints;
    unsigned char num_joint_ixs;
    unsigned char num_layers;
    unsigned char num_points_of_interest;
    unsigned char num_poi_ixs;
    unsigned char shadowoff;
    void *display_scene;
    void *specials;
    VARIPTR data_start;
    VARIPTR data_end;
    int nshadow_data;
    void *ps;
};

void NuHGobjEvalAnim2(NUHGOBJ *hgobj, NUANIMDATA2 *animdata, float time, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array);

#endif
