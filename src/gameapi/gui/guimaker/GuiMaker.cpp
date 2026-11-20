#include "gui/guimaker/guimaker.h"

#include <new>

extern "C" {
#include "numem.h"
#include "nulang.h"
#include "folded.h"
#include "nufpar.h"
#include "nufmv.h"
#include "nufilepak.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "numtl.h"
#include "nutex.h"
#include "nustring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
}

/* gameapi/gui/guimaker/GuiMaker.cpp: the menu system's core (the GUI classes, the
 * maker, the data banks). Part 1: 0x4b44a0-. */

// FUNCTION: BIONICLE 0x4b4530
void MemoryPoolBase::Initialise() {
    if (MinPoolSize > 0) {
        while (PoolSize < MinPoolSize) {
            void *p = Memory->MemAlloc(BlockSize);

            *(void **)p = Pool;
            Pool = p;
            FreeCount++;
        }
    }
}

// FUNCTION: BIONICLE 0x4b45c0
void *MemoryPoolBase::Alloc() {
    void *p = NULL;

    if (Pool == NULL) {
        if (MaxPoolSize == 0 || PoolSize < MaxPoolSize) {
            p = Memory->MemAlloc(BlockSize);
            PoolSize++;
            AllocCount++;
        }
    } else {
        p = Pool;
        Pool = *(void **)p;
        memset(p, 0, BlockSize);
        AllocCount++;
        FreeCount--;
    }
    return p;
}

// FUNCTION: BIONICLE 0x4b4710
void GUINamed::SetName(char *str) {
    if (str != NULL) {
        name_gui = (char *)BigBuffer.MemAlloc(NuStrLen(str) + 1);
        NuStrCpy(name_gui, str);
    }
}

// FUNCTION: BIONICLE 0x4b47b0
void GUINamed::Initialise() {
    if (initialised == 0) {
        initialised = 1;
    }
}

// FUNCTION: BIONICLE 0x4b47c0
int GUINamed::Unload(int set) {
    return 1;
}

// FUNCTION: BIONICLE 0x4b4810
int GUINamed::GetName(char *buffer, int size) {
    if (name_gui == NULL) {
        return 0;
    }
    strncpy(buffer, name_gui, size);
    buffer[size - 1] = '\0';
    return strlen(buffer);
}

// FUNCTION: BIONICLE 0x4b4a10
void GUIIcon::Initialise() {
    if (initialised == 0) {
        if (movie != NULL) {
            if (movie->fmvmtl != NULL) {
                NuFmvMtlRewind((NUFMVMTL *)movie->fmvmtl);
            }
        }
        if (image != NULL) {
            if (image->mtl != NULL && image->loaded) {
                if (du != 0.0f) {
                    ((NUMTL *)image->mtl)->attrib.utc = 0;
                }
                if (dv != 0.0f) {
                    ((NUMTL *)image->mtl)->attrib.vtc = 0;
                }
                NuMtlUpdate((NUMTL *)image->mtl);
            }
            if (!ncoords) {
                if (image->w > 0.0f && image->h > 0.0f) {
                    du /= image->w;
                    dv /= image->h;
                    u /= image->w;
                    v /= image->h;
                    this->w /= image->w;
                    this->h /= image->h;
                    initialised = 1;
                }
            } else {
                initialised = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4b4b00
void GUIIcon::Animate(float dt) {
    if (image != NULL && (du != 0.0f || dv != 0.0f)) {
        u = dt * du + u;
        v = dt * dv + v;
        if (u < 0.0f) {
            u += 2.0f;
        }
        if (v < 0.0f) {
            v += 2.0f;
        }
        if (u > 2.0f) {
            u -= 2.0f;
        }
        if (v > 2.0f) {
            v -= 2.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x4b4cf0
int GUIWindow::OnEvent(EVENTTYPE type) {
    int ret = 0;

    if (bolt_on_interaction != NULL) {
        for (int i = 0; i < 3; i++) {
            if (bolt_on_interaction->onEventType[i] == type) {
                bolt_on_interaction->onEvent[i]->fn(this, bolt_on_interaction->onEventParam[i]);
                ret = 1;
            }
        }
    }
    return ret;
}

// FUNCTION: BIONICLE 0x4b4d40
int GUIWindow::FinishedAnimating() {
    GUIWindow *w = this;

    if (!w->active) {
        return 0;
    }
    do {
        if (w->animdir > 0.0f) {
            if (w->time >= w->alen) {
            } else {
                return 0;
            }
        } else if (w->animdir < 0.0f) {
            return 1;
        }
        w = w->parent;
        if (w == NULL) {
            return 1;
        }
    } while (w->active);
    return 0;
}

// FUNCTION: BIONICLE 0x4b4e20
void GUIWindow::SetParentAnimated() {
    for (GUIWindow *p = parent; p != NULL; p = p->parent) {
        if (p->animtype == NONE) {
            p->animtype = CHILDREN;
            if (p->alen < alen) {
                p->alen = alen;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4b4e70
void GUIWindow::Update(float dt) {
    if (bolt_on_button != NULL) {
        bolt_on_button->Update(dt);
    }
}

// FUNCTION: BIONICLE 0x4b4e90
float GUIWindow::GetAbsoluteX() {
    float r = 0.0f;

    for (GUIWindow *w = this; w != NULL; w = w->parent) {
        r += w->x;
    }
    return r;
}

// FUNCTION: BIONICLE 0x4b4ec0
float GUIWindow::GetStartX() {
    return ax[1];
}

// FUNCTION: BIONICLE 0x4b4ed0
float GUIWindow::GetTextPixelsWide() {
    return textPixelsWide;
}

// FUNCTION: BIONICLE 0x4b4ee0
GUIQuery *GUIWindow::GetQueryForType(int type, int *p) {
    if (bolt_on_interaction != NULL) {
        for (int i = 0; i < 3; i++) {
            if (bolt_on_interaction->query[i] == NULL) {
                return NULL;
            }
            if (bolt_on_interaction->querytype[i] == type) {
                if (p != NULL) {
                    *p = bolt_on_interaction->queryParam[i];
                }
                return bolt_on_interaction->query[i];
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b4f30
void GUIWindow::SetCurrentPos(float xx, float yy) {
    xx -= pivx;
    yy -= pivy;
    ax[2] = xx;
    ax[1] = xx;
    ax[0] = xx;
    x = xx;
    ay[2] = yy;
    ay[1] = yy;
    ay[0] = yy;
    y = yy;
    if (animdir >= 0.0f) {
        animdir = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4b4fa0
void GUIWindow::SetTarget(float xx, float yy) {
    xx -= pivx;
    yy -= pivy;
    if (animtype != NONE) {
        if (xx != ax[0] || yy != ay[0]) {
            ax[1] = x;
            ay[1] = y;
            ax[2] = ax[0];
            ay[2] = ay[0];
            ax[0] = xx;
            ay[0] = yy;
            time = 0.0f;
            animdir = 1.0f;
        }
    } else {
        ax[2] = xx;
        ax[1] = xx;
        ax[0] = xx;
        x = xx;
        ay[2] = yy;
        ay[1] = yy;
        ay[0] = yy;
        y = yy;
    }
}

// FUNCTION: BIONICLE 0x4b5080
float GUIWindow::GetCurrentY() {
    return y;
}

// FUNCTION: BIONICLE 0x4b5130
void GUIList::SetUpArrow(GUIWindow *w) {
    uparrow = w;
}

// FUNCTION: BIONICLE 0x4b5140
void GUIList::SetDownArrow(GUIWindow *w) {
    downarrow = w;
}

// FUNCTION: BIONICLE 0x4b5090
GUIText::GUIText() {
    type = 8;
}

// FUNCTION: BIONICLE 0x4b50b0
GUIButton::GUIButton() {
    type = 9;
    tooltip[0] = NULL;
    tooltip[1] = NULL;
    tooltip[2] = NULL;
    tooltip[3] = NULL;
    pc_unknown[0] = 0;
    pc_unknown[1] = 0;
}

// FUNCTION: BIONICLE 0x4b50e0
void GUIButton::Process(float dt, int b) {
    if (b == 0) {
        has_focus = 0;
    }
}

// FUNCTION: BIONICLE 0x4b5100
GUIList::GUIList() {
    dynamic = NULL;
    wrap = 0;
    current_count = 0;
    type = 10;
    i_selected = -1;
    constrainX = 0;
    constrainY = 0;
    horizontal = 0;
    looping = 0;
    pagescroll = 0;
    skip_dead_buttons = 0;
}

// FUNCTION: BIONICLE 0x4b5150
void GUIInput::Set(int type, float v, float dt) {
    if (v != 0.0f) {
        int bit = 1 << type;

        if (press & bit) {
            press_db &= ~bit;
        } else {
            press_db |= bit;
        }
        press |= bit;
        value[type] = v;
        if (repeatRepeat + repeatDelay <= time[type]) {
            time[type] = repeatDelay;
            repeat |= bit;
        } else if (time[type] == 0.0f) {
            repeat |= bit;
        }
        time[type] += dt;
    } else {
        int bit = 1 << type;

        if (press & bit) {
            release |= bit;
        }
        press &= ~bit;
        value[type] = v;
        time[type] = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4b5240
void GuiDataBank::LoadPakFile(int slot) {
    if (slot >= 0 && slot < m_NumPakFiles && m_PakFile[slot].PakHeader == NULL) {
        GuiPackBuffer *pak = &m_PakFile[slot];
        VARIPTR ptr;
        VARIPTR end;

        if (pak->BufferStart.intaddr == 0) {
            pak->BufferStart = *BigBuffer.MemPtr;
        }
        ptr = pak->BufferStart;
        end = pak->BufferEnd;
        if (end.intaddr == 0) {
            end = *BigBuffer.MemEnd;
        }
        pak->PakHeader = NuFilePakLoad(pak->Name, &ptr, end, 0x80);
        if (pak->PakHeader != NULL) {
            if (pak->BufferEnd.intaddr == 0) {
                pak->BufferEnd.intaddr = ptr.intaddr + 0x400;
                BigBuffer.MemPtr->intaddr = ptr.intaddr + 0x400;
            }
            m_PakFile[slot].Loaded = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x4b5300
void GuiDataBank::LoadPakFiles() {
    for (int i = 0; i < m_NumPakFiles; i++) {
        if (m_PakFile[i].Permanent != 0 && m_PakFile[i].PakHeader == NULL) {
            LoadPakFile(i);
        }
    }
}

// FUNCTION: BIONICLE 0x4b5340
void GuiDataBank::UnloadPakFiles() {
    for (int i = 0; i < m_NumPakFiles; i++) {
        UnloadPakFile(i);
    }
}

// FUNCTION: BIONICLE 0x4b5380
int GuiDataBank::LoadImgFromPakFile(char *filename, char *source_pak_file) {
    char name[256];
    char path[256];
    void *addr;
    int size;

    NuStrCpy(name, filename);
    NuStrCat(name, ".pnt");
    NuFileExtConvert(path, name, 0x100);
    for (int i = 0; i < m_NumPakFiles; i++) {
        if (m_PakFile[i].Loaded != 0) {
            int item = NuFilePakGetItem(m_PakFile[i].PakHeader, path);

            if (item != 0 && NuFilePakGetItemInfo(m_PakFile[i].PakHeader, item, &addr, &size) != 0) {
                int tid = NuTexCreateNative((NUTEX *)addr);

                *source_pak_file = (char)i;
                return tid;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4b5470
void GUIMaker::AddDefine(char *name, float value) {
    if (define_count < 100) {
        if (strlen(name) <= 16) {
            strcpy(&define_names[define_count * 16], name);
            define_values[define_count] = value;
            define_count++;
        }
    }
}

// FUNCTION: BIONICLE 0x4b54d0
float GUIMaker::GetDefine(char *name) {
    for (int i = 0; i < define_count; i++) {
        if (NuStrICmp(name, &define_names[i * 16]) == 0) {
            return define_values[i];
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4b5540
char *GUIMaker::AllocString(char *str) {
    char *p = (char *)BigBuffer.MemAlloc(NuStrLen(str) + 1);

    NuStrCpy(p, str);
    return p;
}

// FUNCTION: BIONICLE 0x4b55d0
void GUIMaker::SetSuppressControls(int val) {
    suppressControls = val;
}

// FUNCTION: BIONICLE 0x4b55f0
void GUIMaker::RequestBackout(GUINamed *w) {
    m_BackoutRequested = w;
}

// FUNCTION: BIONICLE 0x4b5600
void GUIMaker::SetAcceptOverride(int val) {
    m_AcceptOverride = val;
}

// FUNCTION: BIONICLE 0x4b5610
void GUIMaker::SetFocus(GUIWindow *w) {
    if (w != NULL) {
        if (w != input_focus[0]) {
            for (int i = 7; i > 0; i--) {
                input_focus[i] = input_focus[i - 1];
            }
            input_focus[0] = w;
        }
    } else {
        for (int i = 0; i < 7; i++) {
            input_focus[i] = input_focus[i + 1];
        }
        input_focus[7] = NULL;
    }
}

// FUNCTION: BIONICLE 0x4b56f0
GUIWindow *GUIMaker::GetFocus() {
    return input_focus[0];
}

// FUNCTION: BIONICLE 0x4b5700
void GUIMaker::PurgeFocus(GUIWindow *w) {
    for (int i = 7; i >= 0; i--) {
        if (input_focus[i] == w) {
            for (int j = i; j < 7; j++) {
                input_focus[j] = input_focus[j + 1];
            }
            input_focus[7] = NULL;
        }
    }
}

/* Debug override for the 16:9 offset; never set. */
// GLOBAL: BIONICLE 0x6a7b7c
static float widescreen_offset_override;

// FUNCTION: BIONICLE 0x4b5750
void GUIMaker::SetVirtualDisplaySize(float w, float h) {
    float ratio = physicalDisplay.w / w;

    virtualDisplay.w = w;
    virtualDisplay.h = h;
    PhysToVirtualRatioWidth = PhysToVirtualRatioWidth_4_3 = ratio;
    PhysToVirtualRatioWidth_16_9 = ratio * 0.75f;
    PhysToVirtualRatioHeight = physicalDisplay.h / h;
    PhysToVirtualOffset_16_9 = (physicalDisplay.w * 0.25f) * 0.5f;
    if (widescreen_offset_override > 0.0f) {
        PhysToVirtualOffset_16_9 = widescreen_offset_override;
    }
    InverseVirtualWidth = 1.0f / w;
    InverseVirtualHeight = 1.0f / h;
}

// FUNCTION: BIONICLE 0x4b5800
void GUIMaker::SetNewPage(GUIWindow *w) {
    for (int i = 0; i < 8; i++) {
        if (newPage[i] == NULL) {
            newPage[i] = w;
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x4b5830
void GUIMaker::ActiveWindowAdd(GUIWindow *win) {
    int count = m_ActiveWindowCount;
    int i = 0;
    int pos = -1;

    if (count < 32) {
        if (m_ActiveWindowList[0] == NULL) {
            pos = 0;
        }
        for (; i < m_ActiveWindowCount; i++) {
            GUIWindow *cur = m_ActiveWindowList[i];

            if (cur != NULL) {
                if (cur == win) {
                    return;
                }
                if (pos < 0 && cur->z < win->z) {
                    pos = i;
                }
            }
        }
        if (pos < 0) {
            pos = count;
        }
        for (int j = count - 1; j >= pos; j--) {
            m_ActiveWindowList[j + 1] = m_ActiveWindowList[j];
        }
        m_ActiveWindowList[pos] = win;
        m_ActiveWindowCount++;
    }
}

// FUNCTION: BIONICLE 0x4b58d0
void GUIMaker::ActiveWindowRemove(GUIWindow *win) {
    int i = 0;

    for (; i < m_ActiveWindowCount; i++) {
        if (m_ActiveWindowList[i] == win) {
            break;
        }
    }
    if (i < m_ActiveWindowCount) {
        for (; i < m_ActiveWindowCount; i++) {
            m_ActiveWindowList[i] = m_ActiveWindowList[i + 1];
        }
        m_ActiveWindowCount--;
    }
}

// FUNCTION: BIONICLE 0x4b5930
void GUIMaker::CloseAllWindows(GUIWindow *except) {
    GUIWindow *all[64];
    int n = 0;

    if (m_ActiveWindowCount > 0) {
        for (int i = 0; i < m_ActiveWindowCount; i++) {
            all[i] = m_ActiveWindowList[i];
        }
        n = m_ActiveWindowCount;
    }
    if (m_DeathWindowCount > 0) {
        for (int i = 0; i < m_DeathWindowCount; i++) {
            all[n + i] = m_DeathWindowList[i];
        }
        n += m_DeathWindowCount;
    }
    for (int i = 0; i < n; i++) {
        if (all[i] != except) {
            all[i]->Activate(0);
        }
    }
}

// FUNCTION: BIONICLE 0x4b59a0
void GUIMaker::CloseAllWindowsImmediately(GUIWindow *except) {
    GUIWindow *all[64];
    int n = 0;

    if (m_ActiveWindowCount > 0) {
        for (int i = 0; i < m_ActiveWindowCount; i++) {
            all[i] = m_ActiveWindowList[i];
        }
        n = m_ActiveWindowCount;
    }
    if (m_DeathWindowCount > 0) {
        for (int i = 0; i < m_DeathWindowCount; i++) {
            all[n + i] = m_DeathWindowList[i];
        }
        n += m_DeathWindowCount;
    }
    for (int i = 0; i < n; i++) {
        if (all[i] != except) {
            all[i]->ActivateWithoutAnim(0);
        }
    }
    for (int i = 0; i < 8; i++) {
        newPage[i] = NULL;
    }
}

/* The GUI element type names (GUIMaker::GetTypeId's table). */
// GLOBAL: BIONICLE 0x607bc0
char *GUIMaker::guiTypeName[22] = {
    // STRING: BIONICLE 0x5d9088
    "done",
    // STRING: BIONICLE 0x5d0edc
    "action",
    // STRING: BIONICLE 0x5d9080
    "font",
    // STRING: BIONICLE 0x5d9078
    "image",
    // STRING: BIONICLE 0x5d9070
    "movie",
    // STRING: BIONICLE 0x5d9068
    "icon",
    // STRING: BIONICLE 0x5d9060
    "style",
    // STRING: BIONICLE 0x5d9058
    "window",
    // STRING: BIONICLE 0x5d9050
    "text",
    // STRING: BIONICLE 0x5d9048
    "button",
    // STRING: BIONICLE 0x5d9040
    "list",
    // STRING: BIONICLE 0x5d9038
    "query",
    // STRING: BIONICLE 0x5d902c
    "namedlist",
    // STRING: BIONICLE 0x5d9024
    "named",
    // STRING: BIONICLE 0x5d9018
    "windowlist",
    // STRING: BIONICLE 0x5d900c
    "actionlist",
    // STRING: BIONICLE 0x5d9000
    "querylist",
    // STRING: BIONICLE 0x5d8ff8
    "input",
    // STRING: BIONICLE 0x5d8ff0
    "display",
    // STRING: BIONICLE 0x5d8fe4
    "interaction",
    // STRING: BIONICLE 0x5d8fd8
    "databank",
    NULL};

// FUNCTION: BIONICLE 0x4b5a60
int GUIMaker::GetTypeId(char *name) {
    int i = 0;

    if (guiTypeName[0] != NULL) {
        do {
            if (NuStrICmp(name, guiTypeName[i]) == 0) {
                return i;
            }
            i++;
        } while (guiTypeName[i] != NULL);
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4b5ab0
int GUIMaker::AnyWindowsActive() {
    return m_ActiveWindowCount > 0;
}

// FUNCTION: BIONICLE 0x4b5ac0
GUIWindow *GUIMaker::GetTopmostParent(GUIWindow *w) {
    for (; w != NULL; w = w->parent) {
        if (w->parent == NULL) {
            return w;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b5ae0
int GUIMaker::SetLanguage(int language) {
    if (language == current_language) {
        return 1;
    } else if (language > 19) {
        return 0;
    } else {
        bool ok = false;
        char *file;

        current_language = language;
        file = string_table_files[language].filename;
        if (file != NULL) {
            ok = *file != '\0';
        }
        return ok;
    }
}

// FUNCTION: BIONICLE 0x4b5b20
char *GUIMaker::GetCurrentLanguageString() {
    switch (current_language) {
    case 18:
        return "american";
    case 1:
        return "english";
    case 0:
        return "japanese";
    case 2:
        return "french";
    case 3:
        return "spanish";
    case 4:
        return "german";
    case 5:
        return "italian";
    case 6:
        return "dutch";
    case 7:
        return "portuguese";
    case 15:
        return "norwegian";
    case 17:
        return "finnish";
    case 8:
        return "danish";
    case 11:
        return "polish";
    case 12:
        return "russian";
    case 13:
        // STRING: BIONICLE 0x5d915c
        return "korean";
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b5be0
void GUIMaker::SetStringTable(int lang, char *fname, char *label, char *language) {
    if (lang <= 19) {
        char *p = (char *)BigBuffer.MemAlloc(NuStrLen(fname) + 1, 1);

        string_table_files[lang].filename = p;
        NuStrCpy(p, fname);
        if (label != NULL) {
            int n = NuStrLen(label) + 1;

            if (n > 1) {
                string_table_files[lang].label = (char *)BigBuffer.MemAllocCall(n, 1, 1);
                NuStrCpy(string_table_files[lang].label, label);
            }
        }
        if (language != NULL) {
            int n = NuStrLen(language) + 1;

            if (n > 1) {
                string_table_files[lang].language = (char *)BigBuffer.MemAllocCall(n, 1, 1);
                NuStrCpy(string_table_files[lang].language, language);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4b5cf0
void GUIMaker::LoadStrings() {
    char *label = string_table_files[current_language].label;
    char *file = string_table_files[current_language].filename;
    char *language = string_table_files[current_language].language;
    int isCsv = 0;
    char *ext = NuStrRChr(file, '.');

    if (ext != NULL) {
        // STRING: BIONICLE 0x5d91e4
        if (NuStrICmp(ext, ".csv") == 0) {
            isCsv = 1;
        }
    }
    NuStringTableSetBank(m_DataBankCurrent);
    if (isCsv) {
        NuStringTableLoadCSV(file, BigBuffer.MemPtr, *BigBuffer.MemEnd, label, language);
    } else {
        NuStringTableLoadTXT(file, BigBuffer.MemPtr, *BigBuffer.MemEnd);
    }
}

// FUNCTION: BIONICLE 0x4b5d90
void GUIMaker::RegisterDataBank(char bank, char *name) {
    NuStrCpy(m_DataBank[bank].name, name);
}

// FUNCTION: BIONICLE 0x4b5dc0
void GUIMaker::RegisterPakFile(char bank, char *name, char perm) {
    int idx = bank * 73 + m_DataBank[bank].m_NumPakFiles;

    m_DataBank->m_PakFile[idx].Name = (char *)BigBuffer.MemAlloc(NuStrLen(name) + 1);
    NuStrCpy(m_DataBank->m_PakFile[idx].Name, name);
    m_DataBank->m_PakFile[idx].Permanent = perm;
    m_DataBank->m_PakFile[idx].Loaded = 0;
    m_DataBank->m_PakFile[idx].BufferStart.intaddr = 0;
    m_DataBank->m_PakFile[idx].BufferEnd.intaddr = 0;
    m_DataBank[bank].m_NumPakFiles++;
}

// FUNCTION: BIONICLE 0x4b5f00
int GUIMaker::PreScanStringW(NUWCHAR *txt, char *dest_code, NUWCHAR *dest_string) {
    NUWCHAR code[66];
    NUWCHAR str[514];
    int ci = 0;
    int si = 0;
    int depth = 0;
    int ret = -1;
    NUWCHAR c = *txt;

    while (1) {
        if (c == 0) {
            code[ci] = 0;
            str[si] = 0;
            if (ret >= 0) {
                if (dest_code != NULL) {
                    NuUnicodeToAscii(dest_code, code);
                }
                if (dest_string != NULL) {
                    NuStrCpyW(dest_string, str);
                }
            } else {
                ret = -1;
            }
            return ret;
        }
        if (c == '[') {
            if (depth < 2) {
                depth++;
                goto next;
            }
        } else if (c == ']' && depth > 0) {
            depth--;
            goto next;
        }
        if (depth == 2) {
            if (ci <= 0x40) {
                code[ci] = c;
                ci++;
                ret = si;
            }
        } else if (depth == 0 && si <= 0x200) {
            str[si] = c;
            si++;
        }
    next:
        c = *++txt;
    }
}

// FUNCTION: BIONICLE 0x4b6000
int GUIMaker::PreScanString(char *txt, char *dest_code, char *dest_string) {
    char code[68];
    char str[516];
    int ci = 0;
    int si = 0;
    int depth = 0;
    int ret = -1;
    char c = *txt;

    while (1) {
        if (c == '\0') {
            code[ci] = '\0';
            str[si] = '\0';
            if (ret >= 0) {
                if (dest_code != NULL) {
                    NuStrCpy(dest_code, code);
                }
                if (dest_string != NULL) {
                    NuStrCpy(dest_string, str);
                }
            } else {
                ret = -1;
            }
            return ret;
        }
        if (c == '[') {
            if (depth < 2) {
                depth++;
                goto next;
            }
        } else if (c == ']' && depth > 0) {
            depth--;
            goto next;
        }
        if (depth == 2) {
            if (ci <= 0x40) {
                code[ci] = c;
                ci++;
                ret = si;
            }
        } else if (depth == 0 && si <= 0x200) {
            str[si] = c;
            si++;
        }
    next:
        c = *++txt;
    }
}

// FUNCTION: BIONICLE 0x4b60e0
void GUIMaker::DrawSolidBG() {
    int pts[8];
    float uvs[8];

    pts[0] = GuiToScreenX(0.0f);
    pts[1] = GuiToScreenY(0.0f);
    pts[2] = GuiToScreenX(640.0f);
    pts[3] = pts[1];
    pts[4] = pts[0];
    pts[5] = GuiToScreenY(480.0f);
    pts[6] = pts[2];
    pts[7] = pts[5];
    uvs[0] = 0.0f;
    uvs[1] = 0.0f;
    uvs[2] = 1.0f;
    uvs[3] = 0.0f;
    uvs[4] = 0.0f;
    uvs[5] = 1.0f;
    uvs[6] = 1.0f;
    uvs[7] = 1.0f;
    NuRndrTriStrip2di(pts, uvs, 8, solidBGColour, (NUMTL *)editMtl);
}

/* The font maker's script state: the font file, its description and the character list
 * (names after the PS2's). */
// GLOBAL: BIONICLE 0x6a7148
static char fntdesc[512];

// GLOBAL: BIONICLE 0x6a7b90
static char fntfile[256];

// GLOBAL: BIONICLE 0x6a7c90
static char fntname[256];

// GLOBAL: BIONICLE 0x6a7e90
static int fntheight;

// GLOBAL: BIONICLE 0x6a7e94
static int fntbase;

// GLOBAL: BIONICLE 0x6a7e98
static int fnttrans;

// GLOBAL: BIONICLE 0x6a7e9c
static int fntdescsize;

// FUNCTION: BIONICLE 0x4b61e0
static void fnName(NUFPAR *fp) {
    NuFParGetWord(fp);
    if (fp->unicode) {
        NuUnicodeToAscii(fntname, (NUWCHAR16 *)fp->wbuff);
        return;
    }
    NuStrCpy(fntname, fp->wbuff);
}

// FUNCTION: BIONICLE 0x4b6230
static void fnHeight(NUFPAR *fp) {
    fntheight = NuFParGetInt(fp);
}

// FUNCTION: BIONICLE 0x4b6250
static void fnBase(NUFPAR *fp) {
    fntbase = NuFParGetInt(fp);
}

// FUNCTION: BIONICLE 0x4b6270
static void fnTrans(NUFPAR *fp) {
    fnttrans = NuFParGetInt(fp);
}

// FUNCTION: BIONICLE 0x4b6290
static void fnChars(NUFPAR *fp) {
    NuFParGetWord(fp);
    if (fp->unicode) {
        NuUnicodeToAscii(&fntdesc[fntdescsize], (NUWCHAR16 *)fp->wbuff);
        fntdescsize += NuStrLenW((NUWCHAR *)fp->wbuff);
        return;
    }
    NuStrCpy(&fntdesc[fntdescsize], fp->wbuff);
    fntdescsize += NuStrLen(fp->wbuff);
}

/* The font maker's script commands. */
// GLOBAL: BIONICLE 0x607c40
NUFPCOMJMP font_com[6] = {
    // STRING: BIONICLE 0x5cbdbc
    {"name", fnName},
    // STRING: BIONICLE 0x5d8fd0
    {"height", fnHeight},
    // STRING: BIONICLE 0x5d8fc8
    {"base", fnBase},
    // STRING: BIONICLE 0x5d8fc0
    {"trans", fnTrans},
    // STRING: BIONICLE 0x5d8fb8
    {"chars", fnChars},
    {NULL, NULL}};

// FUNCTION: BIONICLE 0x4b6320
void GUIMaker::SetFontFile(char *pName) {
    NuStrNCpy(fntfile, pName, 256);
}

// FUNCTION: BIONICLE 0x4b6340
void GUIMaker::SetFontScale(GUIStyle *s, float scalex, float scaley) {
    float sx = (scalex * PhysToVirtualRatioWidth) / 16.0f;
    float sy = (scaley * PhysToVirtualRatioHeight) / 8.0f;

    NuQFntSetScale((NUQFNT *)s->font->qfnt, sx, sy);
}

// FUNCTION: BIONICLE 0x4b6390
void CSListHeader::Insert(GUINamed *n, GUINamed *before) {
    if (before != NULL) {
        n->next = before;
        n->prev = before->prev;
        if (before->prev != NULL) {
            before->prev->next = n;
            before->prev = n;
            m_count++;
            return;
        }
        head = n;
        before->prev = n;
        m_count++;
        return;
    }
    n->next = head;
    n->prev = NULL;
    if (head != NULL) {
        head->prev = n;
    }
    if (tail == NULL) {
        tail = n;
    }
    head = n;
    m_count++;
}

// TEMPLATE: BIONICLE 0x4b6400
// CStack<GUIDisplay,16>::Push
template void CStack<GUIDisplay, 16>::Push(GUIDisplay v);

// TEMPLATE: BIONICLE 0x4b6450
// CStack<GUIDisplay,16>::Pop
template GUIDisplay CStack<GUIDisplay, 16>::Pop();

// FUNCTION: BIONICLE 0x4b64e0
void GUINamedList::Clear() {
    GUINamed *p = head;

    while (p != NULL) {
        GUINamed *cur = p;

        p = p->next;
        cur->~GUINamed();
        cur->MemPool->Free(cur);
    }
    m_count = 0;
    head = NULL;
    tail = NULL;
}

// FUNCTION: BIONICLE 0x4b65a0
GUIFont::GUIFont() {
    type = 2;
    fnt = NULL;
    qfnt = NULL;
    loaded = 0;
    dataset = theGuiMaker->m_DataBankCurrent;
    scale_x = 1.0f;
    scale_y = 1.0f;
}

// FUNCTION: BIONICLE 0x4b6610
GUIImage::GUIImage() {
    type = 3;
    mtl = NULL;
    tid = 0;
    alpha = 1;
    loaded = 0;
    refreshed = 0;
    refcount = 0;
    dataset = theGuiMaker->m_DataBankCurrent;
    sourcePakFile = -1;
}

// FUNCTION: BIONICLE 0x4b68d0
GUIMovie::GUIMovie() {
    type = 4;
    dataset = theGuiMaker->m_DataBankCurrent;
    visible = 0;
    loaded = 0;
    pMemfile = NULL;
    refcount = 0;
    sizeMemfile = 0;
}

// FUNCTION: BIONICLE 0x4b6920
GUIIcon::GUIIcon() {
    type = 5;
    h = 0.0f;
    w = 0.0f;
    dv = 0.0f;
    du = 0.0f;
    v = 0.0f;
    u = 0.0f;
    col = 0;
    solid = 0;
}

// FUNCTION: BIONICLE 0x4b6970
GUIStyle::GUIStyle() {
    type = 6;
    outlineColour = 0;
}

// FUNCTION: BIONICLE 0x4b69a0
GUIWindow::GUIWindow() {
    dependency = NULL;
    previous = NULL;
    state = ENABLED;
    type = 7;
    animdir = 0.0f;
    aalpha[0] = 1.0f;
    aalpha[1] = 1.0f;
    aalpha[2] = 1.0f;
    age = 0.0f;
    time = 0.0f;
    z = 0.5f;
    icon = NULL;
    icon_prev = NULL;
    depth = -1;
}

template <class T> T *MemoryPoolAllocator::CreateObject(MemoryPool<T> &Pool) {
    T *obj = NULL;
    void *mem = Pool.Alloc();

    if (mem != NULL) {
        obj = new (mem) T;
        obj->MemPool = &Pool;
    }
    return obj;
}

// TEMPLATE: BIONICLE 0x4b64b0
// MemoryPoolAllocator::CreateObject<GUIInteraction>
template GUIInteraction *MemoryPoolAllocator::CreateObject<GUIInteraction>(MemoryPool<GUIInteraction> &Pool);

// FUNCTION: BIONICLE 0x4b6cd0
void GUIWindow::CreateBoltOnInteraction() {
    GUIInteraction *inter = MemoryPoolAllocator::CreateObject(
        theGuiMaker->m_DataBank[theGuiMaker->m_DataBankCurrent].InteractionPool);

    bolt_on_interaction = inter;
    inter->onEventType[0] = ON_NONE;
    bolt_on_interaction->onEvent[0] = NULL;
    bolt_on_interaction->onEventParam[0] = NULL;
    bolt_on_interaction->onEventType[1] = ON_NONE;
    bolt_on_interaction->onEvent[1] = NULL;
    bolt_on_interaction->onEventParam[1] = NULL;
    bolt_on_interaction->onEventType[2] = ON_NONE;
    bolt_on_interaction->onEvent[2] = NULL;
    bolt_on_interaction->onEventParam[2] = NULL;
}

// FUNCTION: BIONICLE 0x4b6d50
void GUIWindow::Initialise() {
    for (GUINamed *w = childList.head; w != NULL; w = w->next) {
        w->Initialise();
    }
    if (bolt_on_list != NULL) {
        bolt_on_list->Initialise();
    }
}

// FUNCTION: BIONICLE 0x4b6560
GUINamed *GUINamedList::Find(char *name) {
    for (GUINamed *p = head; p != NULL; p = p->next) {
        if (NuStrICmp(name, p->GetName()) == 0) {
            return p;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b84b0
GUIWindow *GUIWindow::FindChild(char *tname) {
    if (name_gui != NULL && NuStrICmp(name_gui, tname) == 0) {
        return this;
    }
    for (GUINamed *c = childList.head; c != NULL; c = c->next) {
        GUIWindow *found = ((GUIWindow *)c)->FindChild(tname);

        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b8500
int GUIWindow::GetDepthFromParent() {
    return GetDepthInline();
}

// FUNCTION: BIONICLE 0x4b8530
void GUIWindowList::InsertWindow(GUIWindow *w) {
    for (GUINamed *cur = head; cur != NULL; cur = cur->next) {
        if (w->z < ((GUIWindow *)cur)->z) {
            Insert(w, cur);
            return;
        }
    }
    Append(w);
}

// FUNCTION: BIONICLE 0x4b9010
GUIIcon *GUIMaker::FindIcon(char *name) {
    for (int i = 0; i < m_DataBankCount; i++) {
        GuiDataBank *bank = &m_DataBank[i];

        for (GUINamed *n = bank->icons.head; n != NULL; n = n->next) {
            if (NuStrICmp(name, n->GetName()) == 0) {
                return (GUIIcon *)n;
            }
        }
    }
    return m_EmptyIcon;
}

// FUNCTION: BIONICLE 0x4b9090
GUIImage *GUIMaker::FindImage(char *name) {
    for (int i = 0; i < m_DataBankCount; i++) {
        GuiDataBank *bank = &m_DataBank[i];

        for (GUINamed *n = bank->images.head; n != NULL; n = n->next) {
            if (NuStrICmp(name, n->GetName()) == 0) {
                return (GUIImage *)n;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b9110
GUIMovie *GUIMaker::FindMovie(char *name) {
    for (int i = 0; i < m_DataBankCount; i++) {
        GuiDataBank *bank = &m_DataBank[i];

        for (GUINamed *n = bank->movies.head; n != NULL; n = n->next) {
            if (NuStrICmp(name, n->GetName()) == 0) {
                return (GUIMovie *)n;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b9190
GUIFont *GUIMaker::FindFont(char *name) {
    for (int i = 0; i < m_DataBankCount; i++) {
        GuiDataBank *bank = &m_DataBank[i];

        for (GUINamed *n = bank->fonts.head; n != NULL; n = n->next) {
            if (NuStrICmp(name, n->GetName()) == 0) {
                return (GUIFont *)n;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b9210
GUIStyle *GUIMaker::FindStyle(char *name) {
    for (int i = 0; i < m_DataBankCount; i++) {
        GuiDataBank *bank = &m_DataBank[i];

        for (GUINamed *n = bank->styles.head; n != NULL; n = n->next) {
            if (NuStrICmp(name, n->GetName()) == 0) {
                return (GUIStyle *)n;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4ba0c0
GUIWindow *GUIMaker::FindWindowIncChildren(char *name) {
    for (int i = 0; i < m_DataBankCount; i++) {
        for (GUINamed *w = m_DataBank[i].windows.head; w != NULL; w = w->next) {
            GUIWindow *found = NULL;

            if (w->name_gui != NULL && NuStrICmp(w->name_gui, name) == 0) {
                found = (GUIWindow *)w;
                if (found != NULL) {
                    return found;
                }
            }
            for (GUINamed *c = ((GUIWindow *)w)->childList.head; c != NULL; c = c->next) {
                found = ((GUIWindow *)c)->FindChild(name);
                if (found != NULL) {
                    return found;
                }
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4bcfe0
GUIAction *GUIMaker::FindAction(char *name) {
    GUINamed *a = actions.Find(name);

    if (a == NULL) {
        // STRING: BIONICLE 0x5c9414
        a = actions.Find("dummy");
    }
    return (GUIAction *)a;
}

// FUNCTION: BIONICLE 0x4bd010
GUIQuery *GUIMaker::FindQuery(char *name) {
    GUINamed *q = queries.Find(name);

    if (q == NULL) {
        q = queries.Find("dummy");
    }
    return (GUIQuery *)q;
}

// FUNCTION: BIONICLE 0x4bd2a0
GUIWindow *GUIMaker::FindWindow(char *name, int bIncludeBusyLoading) {
    GUIWindow *found = NULL;

    for (int i = 0; i < m_DataBankCount; i++) {
        if (bIncludeBusyLoading != 0 || m_DataBank[i].m_BusyLoading == 0) {
            GUINamed *w = m_DataBank[i].windows.head;

            for (; w != NULL; w = w->next) {
                if (NuStrICmp(name, w->GetName()) == 0) {
                    break;
                }
            }
            found = (GUIWindow *)w;
            if (found != NULL) {
                break;
            }
        }
    }
    return found;
}

// FUNCTION: BIONICLE 0x4b7270
void GUIWindow::SetState(STATE newState) {
    if (bolt_on_interaction != NULL) {
        for (int i = 0; i < 3; i++) {
            if (bolt_on_interaction->query[i] == NULL) {
                break;
            }
            if (bolt_on_interaction->querytype[i] == Q_STATE) {
                GUIQuery *q = bolt_on_interaction->query[i];

                if (q != NULL) {
                    int result;

                    q->fn(this, &result, 0);
                    if (result != 0) {
                        if (newState == SELECTED || newState == DSELECTED) {
                            state = SELECTED;
                        } else {
                            state = ENABLED;
                        }
                    } else {
                        if (newState == SELECTED || newState == DSELECTED) {
                            state = DSELECTED;
                        } else {
                            state = DISABLED;
                        }
                    }
                    return;
                }
                break;
            }
        }
    }
    state = newState;
}

// FUNCTION: BIONICLE 0x4b6d90
void GUIWindow::OnActivate() {
    if (bolt_on_interaction != NULL) {
        for (int i = 0; i < 3; i++) {
            if (bolt_on_interaction->query[i] == NULL) {
                break;
            }
            if (bolt_on_interaction->querytype[i] == Q_ICON) {
                if (bolt_on_interaction->query[i] != NULL) {
                    icon = NULL;
                    icon_prev = NULL;
                    goto styles;
                }
                break;
            }
        }
    }
    if (icon != NULL) {
        GUIImage *img = icon->image;
        GUIMovie *mov;

        if (img != NULL) {
            img->IncRef();
        }
        mov = icon->movie;
        if (mov != NULL) {
            mov->refcount++;
        }
    }
styles:
    for (int i = 0; i < 6; i++) {
        if (style[i] != NULL && style[i]->bkgIcon != NULL && style[i]->bkgIcon->image != NULL) {
            style[i]->bkgIcon->image->IncRef();
        }
    }
    OnEvent(ON_ACTIVATE);
}

// FUNCTION: BIONICLE 0x4b6e90
void GUIWindow::OnDeactivate() {
    if (bolt_on_interaction != NULL) {
        for (int i = 0; i < 3; i++) {
            if (bolt_on_interaction->query[i] == NULL) {
                break;
            }
            if (bolt_on_interaction->querytype[i] == Q_ICON) {
                if (bolt_on_interaction->query[i] != NULL) {
                    icon = NULL;
                    icon_prev = NULL;
                }
                break;
            }
        }
    }
    if (icon != NULL) {
        GUIImage *img = icon->image;
        GUIMovie *mov;

        if (img != NULL) {
            img->refcount--;
        }
        mov = icon->movie;
        if (mov != NULL) {
            mov->refcount--;
        }
    }
    if (icon_prev != NULL && icon_prev != icon) {
        GUIImage *img = icon_prev->image;
        GUIMovie *mov;

        if (img != NULL) {
            img->refcount--;
        }
        mov = icon_prev->movie;
        if (mov != NULL) {
            mov->refcount--;
        }
    }
    icon_prev = icon;
    icon_blend = 0.0f;
    for (int i = 0; i < 6; i++) {
        if (style[i] != NULL && style[i]->bkgIcon != NULL) {
            GUIImage *img = style[i]->bkgIcon->image;
            GUIMovie *mov;

            if (img != NULL) {
                img->refcount--;
            }
            mov = style[i]->bkgIcon->movie;
            if (mov != NULL) {
                mov->refcount--;
            }
        }
    }
    theGuiMaker->PurgeFocus(this);
    theGuiMaker->ActiveWindowRemove(this);
    OnEvent(ON_DEACTIVATE);
}

// FUNCTION: BIONICLE 0x4b71b0
void GUIWindow::ActivateWithoutAnim(int b) {
    int on_deactivate;

    SetState((STATE)state);
    on_deactivate = 0;
    if (b != 0) {
        time = alen;
        if (!active) {
            OnActivate();
        }
    } else {
        time = 0.0f;
        if (active) {
            active = 0;
            on_deactivate = 1;
        }
    }
    animdir = 0.0f;
    age = 0.01f;
    active = b;
    for (GUINamed *w = childList.head; w != NULL; w = w->next) {
        ((GUIWindow *)w)->ActivateWithoutAnim(b);
    }
    if (on_deactivate) {
        OnDeactivate();
    }
    if (bolt_on_list != NULL) {
        bolt_on_list->ActivateWithoutAnim(b);
    }
}

// FUNCTION: BIONICLE 0x4b7310
void GUIWindow::Process(float dt, int b) {
    SetState(state);
    Animate(dt);
    if (icon != NULL) {
        icon->Animate(dt);
    }
    if (style[state] != NULL && style[state]->bkgIcon != NULL) {
        style[state]->bkgIcon->Animate(dt);
    }
    if (b != 0) {
        Update(dt);
    }
    if (bolt_on_list != NULL) {
        bolt_on_list->Process(dt, b);
    } else {
        for (GUINamed *w = childList.head; w != NULL; w = w->next) {
            if (((GUIWindow *)w)->active) {
                ((GUIWindow *)w)->Process(dt, b);
            }
        }
    }
    OnEvent(ON_PROCESS);
    if (bolt_on_button != NULL) {
        bolt_on_button->Process(dt, b);
    }
}

// FUNCTION: BIONICLE 0x4b6ff0
void GUIWindow::Activate(int b) {
    int on_activate;
    int on_closing;

    SetState((STATE)state);
    on_closing = 0;
    on_activate = 0;
    if (b != 0) {
        if (!active) {
            alpha = aalpha[1];
            angle = aangle[1];
            x = ax[1];
            y = ay[1];
            w = aw[1];
            h = ah[1];
        }
        if (!active || animdir < 0.0f) {
            time = 0.0f;
            on_activate = 1;
            active = b;
            if (parent == NULL) {
                theGuiMaker->ActiveWindowAdd(this);
            }
            if (animtype != NONE) {
                if (!(flags & FLAG_NOBLOCKINPUT)) {
                    theGuiMaker->anyWindowsAnimating = 1;
                }
                animdir = 1.0f;
            }
        }
        age = 0.01f;
    } else if (animdir >= 0.0f) {
        if (animtype != NONE) {
            if (!(flags & FLAG_NOBLOCKINPUT)) {
                theGuiMaker->anyWindowsAnimating = 1;
            }
            if (active) {
                if (animdir != -1.0f) {
                    on_closing = 1;
                }
            }
            animdir = -1.0f;
            time = alen;
        } else if (parent == NULL) {
            on_closing = 1;
            ActivateWithoutAnim(0);
        }
    }
    for (GUINamed *c = childList.head; c != NULL; c = c->next) {
        ((GUIWindow *)c)->Activate(b);
    }
    if (on_closing) {
        OnEvent(ON_CLOSING);
    }
    if (on_activate) {
        OnActivate();
    }
    if (bolt_on_list != NULL) {
        bolt_on_list->Activate(b);
    }
}

// FUNCTION: BIONICLE 0x4b4850
void GUIFont::Load(int set, VARIPTR *Pntr, VARIPTR *End) {
    if (loaded == 0 && set == dataset) {
        qfnt = NuQFntLoadPtr(filename, NULL, 4, 0, Pntr, End);
        if (fnt != NULL) {
            ((NUFNT *)fnt)->icgap = 1;
            ((void (*)(void *))NuEmptyFolded)(fnt);
            qfnt = NuQFntCreate((NUFNT *)fnt, 4, 0, Pntr, *End);
        }
        if (qfnt != NULL) {
            NuQFntSet((NUQFNT *)qfnt);
            NuQFntSetICGap((NUQFNT *)qfnt, 2.0f);
            NuQFntSetSpaceWidth((NUQFNT *)qfnt, 10.0f);
            loaded = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x4b4900
int GUIFont::Unload(int set) {
    if (set == dataset) {
        if (loaded != 0) {
            fnt = NULL;
            qfnt = NULL;
            loaded = 0;
        }
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4b4970
int GUIImage::Unload(int set) {
    if (set == dataset) {
        if (loaded) {
            NuMtlDestroy((NUMTL *)mtl);
            mtl = NULL;
            NuTexDestroy(tid);
            tid = 0;
            loaded = 0;
        }
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4b49c0
int GUIImage::UnloadImageOnly(int set) {
    if (set == dataset) {
        if (loaded) {
            NuTexDestroy(tid);
            tid = 0;
            loaded = 0;
        }
        return 1;
    }
    return 0;
}

/* GUIMaker::FindQuery and GUINamedList::Find as the original inlined them into SetQuery. */
static __forceinline GUINamed *FindInline(GUINamedList *list, char *name) {
    for (GUINamed *p = list->head; p != NULL; p = p->next) {
        if (NuStrICmp(name, p->GetName()) == 0) {
            return p;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4bd470
void GUIWindow::SetQuery(char *qname, QUERYTYPE type, int param) {
    int freeslot;

    if (bolt_on_interaction == NULL) {
        CreateBoltOnInteraction();
    }
    freeslot = -1;
    for (int i = 0; i < 3; i++) {
        if (bolt_on_interaction->query[i] == NULL) {
            freeslot = i;
            break;
        }
    }
    NuStrToLower(qname);
    GUINamed *q = FindInline(&theGuiMaker->queries, qname);

    if (q == NULL) {
        q = FindInline(&theGuiMaker->queries, "dummy");
    }
    bolt_on_interaction->query[freeslot] = (GUIQuery *)q;
    bolt_on_interaction->querytype[freeslot] = type;
    bolt_on_interaction->queryParam[freeslot] = param;
}

// FUNCTION: BIONICLE 0x4b7f60
GUIWindow *GUIWindow::ContainsPoint(float px, float py, int *depth) {
    for (GUINamed *c = childList.head; c != NULL; c = c->next) {
        GUIWindow *hit = ((GUIWindow *)c)->ContainsPoint(px - x, py - y, depth);

        if (hit != NULL) {
            if (*depth == 0) {
                return hit;
            }
            (*depth)--;
        }
    }
    if (px > x && py > y && x + w > px && y + h > py) {
        if (*depth == 0) {
            return this;
        }
        (*depth)--;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b8640
void GUIButton::Draw() {
    GUIInteraction *inter = owner->bolt_on_interaction;

    if (inter != NULL) {
        for (int i = 0; i < 3; i++) {
            if (inter->query[i] == NULL) {
                return;
            }
            if (inter->querytype[i] == Q_TOOLTIP) {
                GUIQuery *q = inter->query[i];

                if (q != NULL) {
                    int *result = (int *)&tooltip[owner->state];

                    q->fn(owner, result, owner->GetDepthInline());
                }
                return;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4b8750
GUIWindow *GUIList::GetSelected() {
    if (i_selected >= 0) {
        GUINamed *w = owner->childList.head;

        if (w != NULL) {
            for (int i = 0; i < i_selected; i++) {
                w = w->next;
                if (w == NULL) {
                    return NULL;
                }
            }
            return (GUIWindow *)w;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4b86d0
void GUIList::Initialise() {
    GUIWindow *templ = (GUIWindow *)template_win;

    num_visible_entries = 0;
    if (templ == NULL) {
        templ = (GUIWindow *)owner->childList.head;
        if (templ == NULL) {
            return;
        }
    }
    num_visible_entries_x = (short)(owner->w / (templ->w + space) + 0.1f);
    if (num_visible_entries_x < 1) {
        num_visible_entries_x = 1;
    }
    num_visible_entries_y = (short)(owner->h / (templ->h + space) + 0.1f);
    if (num_visible_entries_y < 1) {
        num_visible_entries_y = 1;
    }
    num_visible_entries = num_visible_entries_x * num_visible_entries_y;
}
