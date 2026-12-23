/* <mmsystem.h> for the Linux build: the wave format and winmm's clock, as the sound layer uses
 * them (nusound.cpp). */
#ifndef BH_PORT_MMSYSTEM_H
#define BH_PORT_MMSYSTEM_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WAVE_FORMAT_PCM
#define WAVE_FORMAT_PCM 1
/* mmsystem.h packs it to 1: 18 bytes. */
#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
} WAVEFORMATEX, *PWAVEFORMATEX, *LPWAVEFORMATEX;
#pragma pack(pop)
typedef const WAVEFORMATEX *LPCWAVEFORMATEX;
#endif

DWORD WINAPI timeGetTime(void);

#ifdef __cplusplus
}
#endif

#endif
