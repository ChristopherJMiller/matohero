#ifndef NVCPL_H
#define NVCPL_H

#include <windows.h>

/* The NVIDIA control panel library's (NVCPL.dll) answers about the driver: names ours. C++ only. */

/* What the driver says (filled by NvCplQuery; -1 or 0 for what it doesn't answer). */
struct PC_NV_DRIVER_INFO {
    int bus_mode;            /* +0x00: 1 PCI, 4 AGP, 8 PCI Express */
    int bus_transfer_rate;   /* +0x04 */
    int agp_memory_size;     /* +0x08: bytes */
    int video_memory_size;   /* +0x0c: MBytes */
    int aa_mode;             /* +0x10: 0 off, 1 2X, 2 Quincunx, 3 4X, 4 4X 9T, 5 4X skewed, 6 6XS, 7 8XS, 8 16XS */
    int frames_buffered;     /* +0x14 */
    int gpu_count;           /* +0x18 */
    int sli_gpu_count;       /* +0x1c */
    unsigned int sli_flags;  /* +0x20: 0x10000000 enabled, 1 AFR, 2 SFR, 4 single GPU */
};

extern "C" {
bool NvCplLoad(void);
void NvCplUnload(void);
void NvCplQuery(HMODULE module, PC_NV_DRIVER_INFO *info);
PC_NV_DRIVER_INFO *PCQueryNvidiaDriver(void);
}

#endif
