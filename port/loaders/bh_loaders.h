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

#ifdef __cplusplus
}
#endif

#endif
