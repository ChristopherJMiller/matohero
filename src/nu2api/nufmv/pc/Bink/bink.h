#ifndef BINK_H
#define BINK_H

/* The parts of RAD's Bink API (binkw32.dll) the PC movie player uses. Our own
 * declarations, from the names Bionicle.exe imports; only the BINK fields read here. */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BINK {
    unsigned int Width;
    unsigned int Height;
    unsigned int Frames;
    unsigned int FrameNum;
} BINK, *HBINK;

typedef void *BINKSNDOPEN;

/* A sound system's open function, for BinkSetSoundSystem (BinkOpenDirectSound). */
typedef BINKSNDOPEN(__stdcall *BINKSNDSYSOPEN)(unsigned int param);

/* BinkOpen flags. */
#define BINKSNDTRACK 0x00004000

/* BinkCopyToBufferRect flags: the surface type (BINKSURFACE*) plus these. */
#define BINKCOPYALL 0x80000000

#define RADIMPORT __declspec(dllimport)

RADIMPORT HBINK __stdcall BinkOpen(const char *name, unsigned int flags);
RADIMPORT void __stdcall BinkClose(HBINK bnk);
RADIMPORT int __stdcall BinkDoFrame(HBINK bnk);
RADIMPORT void __stdcall BinkNextFrame(HBINK bnk);
RADIMPORT int __stdcall BinkWait(HBINK bnk);
RADIMPORT void __stdcall BinkGoto(HBINK bnk, unsigned int frame, int flags);
RADIMPORT int __stdcall BinkCopyToBufferRect(HBINK bnk, void *dest, int destpitch, unsigned int destheight, unsigned int destx, unsigned int desty, unsigned int srcx, unsigned int srcy, unsigned int srcw, unsigned int srch, unsigned int flags);
RADIMPORT int __stdcall BinkSetSoundSystem(BINKSNDSYSOPEN open, unsigned int param);
RADIMPORT BINKSNDOPEN __stdcall BinkOpenDirectSound(unsigned int param);
RADIMPORT void __stdcall BinkSetVolume(HBINK bnk, unsigned int trackid, int volume);
RADIMPORT void __stdcall BinkSetSoundTrack(unsigned int total_tracks, unsigned int *tracks);

#ifdef __cplusplus
}
#endif

#endif
