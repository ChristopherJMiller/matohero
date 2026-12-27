#ifndef BH_LOADERS_H
#define BH_LOADERS_H

/* bh_loaders.h: the port builds' converting loaders that need the game's C++ headers (port/loaders/; docs/64bit.md
 * 5, step 5). The matching build never includes this: its callers' seams are under __clang__. */

#ifdef __cplusplus
extern "C" {
#endif

/* A scene's pointer blocks that the game reads (nugscn.c's NuGScnLoadFix, at the block's data: where the
 * original's NuPtrBlockRead starts). NKDT: the terrain's kd-tree, a KdTerrainDescriptor; DNO2: the physics set, a
 * DynoSetData. Each returns a struct of its own with the pointers the original's fix-up gives, from the scene's
 * buffer (bh_scene_alloc); the block is not written. scene: the file's name, for the check. */
void *bh_scene_kd_block(void *block, const char *scene);
void *bh_scene_dyno_block(void *block, const char *scene);
/* A pointer block nothing reads (TREE, BOXT, OCLU, ABSP, DYNO): its data as the file has it, not fixed up; with
 * BH_DAT_CHECK one line naming it. */
void *bh_scene_unread_block(void *block, const char *kind, const char *scene);

/* BH_DAT_CHECK_LOAD (checkload.c): with BH_DAT_CHECK too, every file of the kinds it names through the port's
 * loaders, then exit (NuDatSet calls it). */
struct nudathdr_s;
void bh_check_loaders(struct nudathdr_s *ndh);

/* cutscene.c: a cutscene file (version 10 on) converted into structs of our own from buff (NULL for an older one),
 * the file not written. bh_cutscene_load: the same, then NuGCutSceneRemapFocusIdToLocaterNum, as the loaders do
 * (gcutscn.c's NuGCutSceneLoadAddr and NuGCutSceneLoad call it); with BH_DAT_CHECK, compared with the original's
 * in-place load of a copy (bh_cutscene_inplace set: gcutscn.c's own) and a U line appended to its file. */
union variptr_u;
struct NUGCUTSCENE_s;
struct NUGCUTSCENE_s *bh_cutscene_convert(const void *file, int fsize, union variptr_u *buff, union variptr_u *end,
                                          const char *name);
struct NUGCUTSCENE_s *bh_cutscene_load(char *name, void *data, int fsize, union variptr_u *buff, union variptr_u *end);
extern int bh_cutscene_inplace;
/* the file's is_streaming bit (its field offsets are cl's i686 ones) */
int bh_cutscene_streams(const void *file);

/* ghg.c: a hierarchical object (.hgp) converted into structs of its own from *ptr, the file at start not written:
 * the port builds' NuGHGFixup (nuhgobj.c; NuGHGLoad passes the file's name, NULL for a pak's item). With
 * BH_DAT_CHECK, compared with the original's relocation of a copy and a G line appended to its file.
 * bh_ghg_check_only (BH_DAT_CHECK_LOAD): convert and check only, without the materials, textures and buffers. */
struct nuhgobj_s;
struct nuhgobj_s *bh_ghg_fixup(union variptr_u start, union variptr_u *ptr, union variptr_u end, const char *name);
extern int bh_ghg_check_only;

/* nugscn.c: size bytes from the scene's buffer (NuGScnBufferAllocAligned), alignment a power of 2. */
void *bh_scene_alloc(int size, int alignment);
/* nugscn.c: the scene buffer's room left (below its temporary workspace) */
int bh_scene_room(void);

/* ghg.c: a material's 0x214 bytes in the file (cl's i686 layout) into m, the pointer fields as the file has them
 * (the objects' and the scenes' materials). */
struct numtl_s;
void bh_mtl_from_file(struct numtl_s *m, const char *f);

/* scene.c: the scene blocks' records nugscn.c's readers used in place, converted into structs of our own from the
 * scene's buffer (the file not written; docs/64bit.md 5, step 7): the pointer fields as the file has them until the
 * reader replaces them. bh_gscn_begin before a scene's blocks, bh_gscn_check after them (BH_DAT_CHECK, i686: the
 * records against the original's in-place fix-up of a copy of the file; an S line). */
struct nugeom_s;
struct nugeomprim_s;
struct nufaceongeom_s;
struct nugeomvbset_s;
struct nuinstance_s;
struct nuspecial_s;
struct nutexanim_s;
struct nuroom_s;
struct nuportal_s;
struct nuanimdata_s;
void bh_gscn_begin(const char *name);
void bh_gscn_set_check_only(int on); /* bh_gscn_check_load's: the check without TST0's textures */
void bh_gscn_check(const void *file, int size);
struct numtl_s *bh_gscn_mtl(const void *f);
struct nugeom_s *bh_gscn_geom(const void *f);
struct nugeomprim_s *bh_gscn_prim(const void *f);
struct nufaceongeom_s *bh_gscn_faceon(const void *f);
struct nugeomvbset_s *bh_gscn_vbset(struct nugeom_s *geom, const void *data, int size);
struct nuinstance_s *bh_gscn_instances(const void *file, int n);
struct nuspecial_s *bh_gscn_specials(const void *file, int n);
struct nutexanim_s *bh_gscn_texanims(const void *file, int n);
short *bh_gscn_tids(const void *file, struct nutexanim_s *a, int n);
struct nuroom_s *bh_gscn_rooms(const void *file, int n);
struct nuportal_s *bh_gscn_portals(const void *file, int n);
struct nuanimdata_s **bh_gscn_ala3(const void *file, int n);
/* A display scene (a DISP block; an object's of a later version; none in bionicle.dat: docs/64bit.md 5, step 9),
 * converted into structs of our own from the file (cl's i686 layout) at file, which is not written: its records with
 * pointers, each pointer field the file's offset from the field (from the item for an item's next) in our layout, so
 * that the original's FixDisplayScene, which the caller runs on it next, makes the same pointers. mtl_files and mtls:
 * the materials converted already (the file's record and ours), for the material items; alloc(ctx, size, size64)
 * gives zeroed memory for the records (size64: the same on x86_64, for the scene's measure). what and name for the
 * messages. bh_gscn_disp is nugscn.c's DISP case (the scene's buffer; the records in the S line's check);
 * bh_gscn_disp_seen bh_gscn_check_load's count. bh_disp_check_ref: a test's reference for the check (the original's
 * FixDisplayScene on the copy's display scene), in place of scene.c's own. */
struct nudisplayscene_s;
typedef void *(*BhDispAlloc)(void *ctx, __SIZE_TYPE__ size, __SIZE_TYPE__ size64);
struct nudisplayscene_s *bh_disp_convert(const void *file, const void *const *mtl_files, struct numtl_s *const *mtls,
                                         int nmtls, BhDispAlloc alloc, void *ctx, const char *what, const char *name);
struct nudisplayscene_s *bh_gscn_disp(void *block, const char *name);
void bh_gscn_disp_seen(void);
extern void (*bh_disp_check_ref)(struct nudisplayscene_s *ds, struct numtl_s **mtls);
/* nugscn.c: the scene NAME through the seven readers only (MS00, OBJ0, INST, SPEC, TAS0, PORT, ALA3, with NTBL), into a
 * buffer of BUFSIZE bytes, with the check (BH_DAT_CHECK_LOAD=nup); 0 if it isn't a NU20 scene */
int bh_gscn_check_load(char *name, void *buffer, int bufsize);

#ifdef __cplusplus
}
#endif

#endif
