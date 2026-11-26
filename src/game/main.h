#ifndef MAIN_H
#define MAIN_H

/* game/main.cpp: the game's main loop and start-up (PS2: Bionicle.ps2/main.cpp; PC
 * 0x486240-0x489be0). */

struct NUPAD_;

#include "nutypes.h"

extern "C" {
#include "nucamera.h"
#include "nuvport.h"
}

/* The picture-in-picture windows' camera (PS2: camera.cpp; only what main.cpp touches; the
 * vtable's other slots are placeholders so that Set lands in slot 19, the PC's 0x4c). */
struct BaseCamera {
    /* The PC allocates the cameras out of the level's buffer (PS2: operator new(size, clear)),
     * 16-byte aligned, the block zeroed when clear is set; defined inline where it's used. */
    static void *operator new(unsigned int size, int clear);
    static void operator delete(void *mem, int clear);
    BaseCamera(NUCAMERA *cam, NUVIEWPORT2 *vp);
    virtual ~BaseCamera();
    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual void Slot5();
    virtual void Slot6();
    virtual void Slot7();
    virtual void Slot8();
    virtual void Slot9();
    virtual void Slot10();
    virtual void Slot11();
    virtual void Slot12();
    virtual void Slot13();
    virtual void Slot14();
    virtual void Slot15();
    virtual void Slot16();
    virtual void Slot17();
    virtual void Slot18();
    virtual void Set(int editor_active);
    char pad_04[0x4c - 0x04];
    int ChangedLastFrame;
    char pad_50[0x40];
};

/* A picture-in-picture window (PS2: pipwindow_s; the PC's is the same 0x1c bytes). */
struct pipwindow_s {
    float LastRequestTime;
    int Active;
    int UniqueId;
    int OwnerId;
    BaseCamera *Cam;
    int Flags; /* 1 = the main window, 8 = draws the level */
    void *SpecificThing;
};

void DrawObj(pipwindow_s *PipWindow);
void RenderPipWindow(pipwindow_s *PipWindow);
void MainRender3d(int rtarget, int ztarget, int clear, pipwindow_s *PipWindow);
void InitSpecialMaterials(VARIPTR *ptr, VARIPTR end);
void InitDebrisStuff();
struct bgprocinfo_s;
void PlayFMV(char *fname, int skippable, int FinalClear, VARIPTR *BuffStart, VARIPTR *BuffEnd);
void PlayLevelFMV(int type);
void LoadLevelFn(bgprocinfo_s *info);
void GUI_ProcessStatusScr(void (*fn)(bgprocinfo_s *info), int arg);
void PlayLevel();
void ProcessScreenDump();
void MainLevelLoop();
void InitLevelObj(VARIPTR *Ptr, VARIPTR End);
void ProcessInputs();
void SummonPauseMenu();

#endif
