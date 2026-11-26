#include <stdio.h>
#include <windows.h>

#include "nvcpl.h"

/* The NVIDIA driver's information through NVCPL.dll (PC only; the file name and the names
 * in it are ours): loads the library, asks for what the driver knows (bus, AA, SLI), prints
 * it and hands back the block. */

/* NVCPL.dll, and the block of answers. */
// GLOBAL: BIONICLE 0x351f788
HMODULE pc_nvcpl_module;

// GLOBAL: BIONICLE 0x351f78c
PC_NV_DRIVER_INFO pc_nv_driver_info;

typedef int(__cdecl *NVCPLGETDATAINT)(unsigned int index, int *value);
typedef int(__cdecl *NVCPLSETDATAINT)(unsigned int index, int value);

// FUNCTION: BIONICLE 0x587b60
extern "C" bool NvCplLoad(void) {
    // STRING: BIONICLE 0x5eaac8
    pc_nvcpl_module = LoadLibraryA("NVCPL.dll");
    if (pc_nvcpl_module == NULL) {
        return false;
    }
    return true;
}

// FUNCTION: BIONICLE 0x587b90
extern "C" void NvCplUnload(void) {
    FreeLibrary(pc_nvcpl_module);
}

/* Asks the library for each value (an index each); a value it can't give is -1 (0 for the
 * GPU counts and SLI flags). */
/* The locals' names were chosen to give the original's /Od stack slots (tools/odrank.py): j is
 * the SLI flags, framesPtr the frame count, aaMo the AA mode, agpM the AGP memory, bus the bus
 * mode and values the library's out-parameter. */
// FUNCTION: BIONICLE 0x587bb0
extern "C" void NvCplQuery(HMODULE module, PC_NV_DRIVER_INFO *info) {
    unsigned int j;
    int sliGpus;
    int gpus;
    int framesPtr;
    int aaMo;
    int videoMemory;
    int agpM;
    int busRate;
    int bus;
    NVCPLSETDATAINT set;
    int values;
    NVCPLGETDATAINT get;

    info->bus_mode = -1;
    // STRING: BIONICLE 0x5eaae4
    get = (NVCPLGETDATAINT)GetProcAddress(module, "NvCplGetDataInt");
    // STRING: BIONICLE 0x5eaad4
    set = (NVCPLSETDATAINT)GetProcAddress(module, "NvCplSetDataInt");
    if (get == NULL || set == NULL) {
        info->bus_mode = -1;
        return;
    }
    if (get(1, &values)) {
        info->bus_mode = values;
        bus = values;
    } else {
        info->bus_mode = -1;
        bus = -1;
    }
    if (get(3, &values)) {
        info->bus_transfer_rate = values;
        busRate = values;
    } else {
        info->bus_transfer_rate = -1;
        busRate = -1;
    }
    if (get(5, &values)) {
        info->agp_memory_size = values;
        agpM = values;
    } else {
        info->agp_memory_size = -1;
        agpM = -1;
    }
    if (get(2, &values)) {
        info->video_memory_size = values;
        videoMemory = values;
    } else {
        info->video_memory_size = -1;
        videoMemory = -1;
    }
    if (get(4, &values)) {
        info->aa_mode = values;
        aaMo = values;
    } else {
        info->aa_mode = -1;
        aaMo = -1;
    }
    if (get(6, &values)) {
        info->frames_buffered = values;
        framesPtr = values;
    } else {
        info->frames_buffered = -1;
        framesPtr = -1;
    }
    if (get(7, &values)) {
        info->gpu_count = values;
        gpus = values;
    } else {
        info->gpu_count = 0;
        gpus = 0;
    }
    if (get(8, &values)) {
        info->sli_gpu_count = values;
        sliGpus = values;
    } else {
        info->sli_gpu_count = 0;
        sliGpus = 0;
    }
    if (get(9, &values)) {
        info->sli_flags = values;
        j = values;
    } else {
        info->sli_flags = 0;
        j = 0;
    }
}

/* Loads the library, asks it and prints what it says (to the console); null if it won't
 * load. */
// FUNCTION: BIONICLE 0x5878c0
extern "C" PC_NV_DRIVER_INFO *PCQueryNvidiaDriver(void) {
    if (!NvCplLoad()) {
        // STRING: BIONICLE 0x5eaaac
        printf("Unable to load NVCPL.dll\n");
        return NULL;
    }
    NvCplQuery(pc_nvcpl_module, &pc_nv_driver_info);
    switch (pc_nv_driver_info.bus_mode) {
    case 1:
        // STRING: BIONICLE 0x5eaa9c
        printf("BusMode: PCI\n");
        break;
    case 4:
        // STRING: BIONICLE 0x5eaa8c
        printf("BusMode: AGP\n");
        break;
    case 8:
        // STRING: BIONICLE 0x5eaa74
        printf("BusMode: PCI Express\n");
        break;
    default:
        // STRING: BIONICLE 0x5eaa60
        printf("BusMode: Unknown\n");
        break;
    }
    // STRING: BIONICLE 0x5eaa48
    printf("BusTransferRate: %dX\n", pc_nv_driver_info.bus_transfer_rate);
    // STRING: BIONICLE 0x5eaa2c
    printf("AGPMemorySize:   %d MBytes\n", pc_nv_driver_info.agp_memory_size / 0x100000);
    // STRING: BIONICLE 0x5eaa10
    printf("videoMemorySize: %d MBytes\n", pc_nv_driver_info.video_memory_size);
    switch (pc_nv_driver_info.aa_mode) {
    case 0:
        // STRING: BIONICLE 0x5eaa00
        printf("AAMode: Off\n");
        break;
    case 1:
        // STRING: BIONICLE 0x5ea9f4
        printf("AAMode: 2X\n");
        break;
    case 2:
        // STRING: BIONICLE 0x5ea9e0
        printf("AAMode: Quincunx\n");
        break;
    case 3:
        // STRING: BIONICLE 0x5ea9d4
        printf("AAMode: 4X\n");
        break;
    case 4:
        // STRING: BIONICLE 0x5ea9c4
        printf("AAMode: 4X 9T\n");
        break;
    case 5:
        // STRING: BIONICLE 0x5ea9b0
        printf("AAMode: 4X Skewed\n");
        break;
    case 6:
        // STRING: BIONICLE 0x5ea9a0
        printf("AAMode: 6XS\n");
        break;
    case 7:
        // STRING: BIONICLE 0x5ea990
        printf("AAMode: 8XS\n");
        break;
    case 8:
        // STRING: BIONICLE 0x5ea980
        printf("AAMode: 16XS\n");
        break;
    default:
        // STRING: BIONICLE 0x5ea96c
        printf("AAMode: Unknown\n");
        break;
    }
    // STRING: BIONICLE 0x5ea94c
    printf("numFramesBuffered: %d Frame(s)\n", pc_nv_driver_info.frames_buffered);
    // STRING: BIONICLE 0x5ea934
    printf("Number of GPUs: %ld.\n", pc_nv_driver_info.gpu_count);
    // STRING: BIONICLE 0x5ea910
    printf("Number of GPUs in SLI mode: %ld.\n", pc_nv_driver_info.sli_gpu_count);
    if (pc_nv_driver_info.sli_gpu_count < 2) {
        // STRING: BIONICLE 0x5ea8ec
        printf("SLI rendering mode: not available");
    } else if ((pc_nv_driver_info.sli_flags & 0x10000000) == 0) {
        // STRING: BIONICLE 0x5ea8c8
        printf("SLI rendering mode: not enabled.\n");
    } else if (0) {
        // STRING: BIONICLE 0x5ea8a0
        printf("SLI rendering mode: auto-select mode.\n");
    } else if ((pc_nv_driver_info.sli_flags & 1) != 0) {
        // STRING: BIONICLE 0x5ea880
        printf("SLI rendering mode: AFR mode.\n");
    } else if ((pc_nv_driver_info.sli_flags & 2) != 0) {
        // STRING: BIONICLE 0x5ea860
        printf("SLI rendering mode: SFR mode.\n");
    } else if ((pc_nv_driver_info.sli_flags & 4) != 0) {
        // STRING: BIONICLE 0x5ea838
        printf("SLI rendering mode: single GPU mode.\n");
    } else {
        // STRING: BIONICLE 0x5ea814
        printf("SLI rendering mode: unknown mode.\n");
    }
    NvCplUnload();
    return &pc_nv_driver_info;
}
