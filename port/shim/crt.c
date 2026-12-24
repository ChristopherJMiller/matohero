/* MSVC 7.1's C library where the game's results depend on it, for the Linux build (docs/linux.md 1.19):
 * rand() and srand().
 *
 * The original and the clang-cl exe link LIBCMT, the multithreaded static CRT (tools/build.py's /MT; the
 * original's map: _rand and _srand from LIBCMT:rand.obj). Its rand.c keeps the state per thread, in the
 * thread's _tiddata (_getptd()->_holdrand, at +0x14: the original's rand at 0x5b562a and srand at 0x5b561d),
 * which _getptd starts at 1 when it makes a thread's block (0x5b9ae3), and returns 15 bits:
 *
 *     ptd->_holdrand = ptd->_holdrand * 214013L + 2531011L;
 *     return (ptd->_holdrand >> 16) & 0x7fff;
 *
 * glibc's rand() is random() (another generator, RAND_MAX 2^31-1, one state for the process behind a lock),
 * so the Linux build drew other numbers from the same seeds: other creature, pickup and loading-screen choices
 * (RandomInt and RandomFloat, support.cpp), and debris.c's GenCodeImplode, whose life rate scales rand() by
 * 1503238528 (0.7 * 2^31, a 31-bit rand()'s range), gave imploding debris up to 2.43 times the original's life
 * (docs/replay.md). bh-linux.h gives the game's sources RAND_MAX 0x7fff to go with it.
 *
 * Defined in the exe with hidden visibility: every call in the exe (the game, the port layer, the replay
 * harness's seed) binds here, and nothing is exported, so the shared libraries (SDL, DXVK, FFmpeg, Mesa, the
 * plugins) keep glibc's rand() with glibc's RAND_MAX and can't draw from the game's sequence. A thread's
 * state is its own, as with LIBCMT: the loader and sound threads don't move the main thread's sequence. */

#define BH_CRT_HIDDEN __attribute__((visibility("hidden")))

/* MSVC's _holdrand is an unsigned long, 32 bits there. */
static __thread unsigned int bh_holdrand = 1;

BH_CRT_HIDDEN int rand(void) {
    bh_holdrand = bh_holdrand * 214013u + 2531011u;
    return (int)((bh_holdrand >> 16) & 0x7fffu);
}

BH_CRT_HIDDEN void srand(unsigned int seed) {
    bh_holdrand = seed;
}

/* For the replay harness's debug line (port/replay/state.cpp): this thread's state, read only. */
BH_CRT_HIDDEN unsigned int bh_crt_rand_state(void) {
    return bh_holdrand;
}
