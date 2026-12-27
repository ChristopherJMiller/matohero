#ifndef GUIMAKER_H
#define GUIMAKER_H

extern "C" {
#include "nutypes.h"
#include "nufpar.h"
#include "nupad.h"
#include "nurndr.h"
#include "nurand.h"
#include "nustring.h"
#include <string.h>
}

/* gameapi/gui/guimaker: the menu system. Types and names are the PS2 prototype's
 * (orig/ps2proto/stdump/types.h), laid out as MSVC lays them out: the vtable pointer
 * comes first, then MemPool (the PS2 has them the other way round), and `int` bit
 * fields start a new dword (GUIImage's flags at 0x54, not 0x51). Only what GuiParser
 * touches is spelled out. GUIWindow and GUIMaker have fields the PS2's don't
 * (style[6], one more dword before x, four more bytes before current_language). */

enum TOKEN {
    TOK_DISPLAY = 0,
    TOK_ALLOCATE = 1,
    TOK_LANGUAGE = 2,
    TOK_BEGIN = 3,
    TOK_END = 4,
    TOK_POS = 5,
    TOK_SIZE = 6,
    TOK_ANIMATION = 7,
    TOK_ALPHA = 8,
    TOK_ICON = 9,
    TOK_ALIGN = 10,
    TOK_VALIGN = 11,
    TOK_PIVOT = 12,
    TOK_ANGLE = 13,
    TOK_STATE = 14,
    TOK_ACTION = 15,
    TOK_ONEVENT = 16,
    TOK_STYLE = 17,
    TOK_TEXT = 18,
    TOK_LOOPLIST = 19,
    TOK_CLAMP = 20,
    TOK_UVCOORDS = 21,
    TOK_UVSCROLL = 22,
    TOK_FGCOLOUR = 23,
    TOK_BGCOLOUR = 24,
    TOK_DATABANK = 25,
    TOK_PAKFILE = 26,
    TOK_COUNT = 27
};

enum QUERYTYPE {
    Q_TEXT = 0,
    Q_ICON = 1,
    Q_POSX = 2,
    Q_POSY = 3,
    Q_WIDTH = 4,
    Q_HEIGHT = 5,
    Q_Z = 6,
    Q_ALPHA = 7,
    Q_ANGLE = 8,
    Q_STATE = 9,
    Q_STYLE = 10,
    Q_TOOLTIP = 11,
    NUM_QUERYTYPES = 12
};

enum STATE { ENABLED = 0, SELECTED = 1, DISABLED = 2, DSELECTED = 3, NUM_STATES = 4 };

enum ANIM { NONE = 0, CHILDREN = 1, LINEAR = 2, ACCELERATE = 3, DECELERATE = 4, JUDDER = 5, NUM_ANIMS = 6 };

enum EVENTTYPE {
    ON_NONE = 0,
    ON_ACTIVATE = 1,
    ON_DEACTIVATE = 2,
    ON_DRAW = 3,
    ON_DRAW_OVERRIDE = 4,
    ON_BACKOUT = 5,
    ON_SELECTED = 6,
    ON_CREATE = 7,
    ON_INFO = 8,
    ON_CLOSING = 9,
    ON_OPENED = 10,
    ON_UNSELECTED = 11,
    ON_PROCESS = 12
};

enum INPUTTYPE { AX = 0, AY = 1, ACCEPT = 2, CANCEL = 3, SHIFT = 4, INFO = 5, NUM_INPUTTYPES = 6 };

enum FLAGS {
    FLAG_NOBLOCKINPUT = 1,
    FLAG_ANIMPIV = 2,
    FLAG_HOLD = 4,
    FLAG_WIDESCREEN_LEFT = 8,
    FLAG_WIDESCREEN_RIGHT = 16,
    FLAG_WIDESCREEN_CENTRE = 32,
    FLAG_ALL = 65535
};

/* The PS2's MemoryBuffer: a bump allocator over a VARIPTR pair (BigBuffer is the GUI's). */
struct GuiMemBuf {
    VARIPTR *MemPtr;
    VARIPTR *MemEnd;
    int Allocated;
    int Remaining;

    /* MemAlloc is inlined by the original at most call sites; the others call the exe's
     * copy at 0x41d8f0 (MemAllocCall). */
    __forceinline void *MemAlloc(unsigned int Size, int Align = 16, int Clear = 1) {
        void *Mem = NULL;

        if (Size < MemEnd->intaddr - MemPtr->intaddr) {
            MemPtr->intaddr = (MemPtr->intaddr + (Align - 1)) & ~(Align - 1);
            Mem = MemPtr->voidptr;
            MemPtr->intaddr += Size;
            if (Clear) {
                memset(Mem, 0, Size);
            }
            Allocated += Size;
            Remaining -= Size;
        }
        return Mem;
    }

    void *MemAllocCall(unsigned int Size, int Align, int Clear);
};

extern GuiMemBuf BigBuffer;

struct MemoryPoolBase {
    GuiMemBuf *Memory;
    void *Pool;
    int PoolSize;
    int MinPoolSize;
    int MaxPoolSize;
    int BlockSize;
    int AllocCount;
    int FreeCount;

    void Initialise();
    __forceinline void Reset() {
        Pool = NULL;
        PoolSize = 0;
        AllocCount = 0;
        FreeCount = 0;
    }
    void *Alloc();
    __inline void Free(void *p) {
        AllocCount--;
        FreeCount++;
        *(void **)p = Pool;
        Pool = p;
    }
};

template <class T> struct MemoryPool : MemoryPoolBase {
    __inline MemoryPool() {
        Memory = NULL;
        Pool = NULL;
        PoolSize = 0;
        BlockSize = sizeof(T);
        MaxPoolSize = 0;
        MinPoolSize = 0;
    }
    /* The data bank constructor sets a pool up and fills it in one go. */
    __forceinline void Setup(GuiMemBuf *mem) {
        Memory = mem;
        MaxPoolSize = 0;
        MinPoolSize = 0;
        Initialise();
    }
};

// VTABLE: BIONICLE 0x5d06b8
class MemoryPoolAllocator {
public:
    MemoryPoolBase *MemPool;

    __inline MemoryPoolAllocator() { MemPool = NULL; }
    virtual ~MemoryPoolAllocator() {}
    template <class T> static T *CreateObject(MemoryPool<T> &Pool);
    template <class T> static T *CreateObject(MemoryPool<T> &Pool, T &Data);
};

class GUIWindow;
class GUIMaker;
class GUINamed;

/* The PS2's CSListLink<GUINamed>, a second base of GUINamed (the null test in its constructor
 * is the pointer conversion to it). */
struct GuiListLink {
    GUINamed *next;
    GUINamed *prev;

    __inline GuiListLink() {
        if (this != NULL) {
            next = NULL;
            prev = NULL;
        }
    }
};

class GUINamed : public MemoryPoolAllocator, public GuiListLink {
public:
    char *name_gui;
    char type;
    int initialised;

    GUINamed() {}
    GUINamed(GUINamed &src) {
        name_gui = src.name_gui;
        type = src.type;
    }
    virtual void SetName(char *name);
    /* MSVC puts overloaded virtuals in the vtable in reverse order of declaration: the
     * PS2's GetName() comes second in the slots, so it is declared first. */
    virtual char *GetName() { return name_gui; }
    virtual int GetName(char *buffer, int size);
    virtual void Process(float dt, int b) {}
    virtual void Initialise();
    virtual void Load(int set, VARIPTR *Pntr, VARIPTR *End) {}
    virtual int Unload(int set);
};

struct CSListHeader {
    GUINamed *head;
    GUINamed *tail;
    int m_count;

    __inline CSListHeader() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            m_count = 0;
        }
    }
    void Insert(GUINamed *n, GUINamed *before);

    __forceinline void Remove(GUINamed *n) {
        if (n->next != NULL) {
            n->next->prev = n->prev;
        } else {
            tail = n->prev;
        }
        if (n->prev != NULL) {
            n->prev->next = n->next;
        } else {
            head = n->next;
        }
        n->next = NULL;
        n->prev = NULL;
        m_count--;
    }

    __forceinline void Append(GUINamed *n) {
        n->next = NULL;
        n->prev = tail;
        if (tail != NULL) {
            tail->next = n;
        }
        tail = n;
        if (head == NULL) {
            head = n;
        }
        m_count++;
    }
};

class GUINamedList : public MemoryPoolAllocator, public CSListHeader {
public:
    int pc_unknown;

    void Clear();
    GUINamed *Find(char *name);
};

// VTABLE: BIONICLE 0x5d9098
class GUIWindowList : public GUINamedList {
public:
    virtual ~GUIWindowList() {}
    void InsertWindow(GUIWindow *w);
    void Initialise();
};

template <class T, int N> struct CStack {
    T data[N];
    int ix;

    __inline CStack() {
        if (this != NULL) {
            ix = 0;
        }
    }
    int Size() { return ix; }
    void Push(T v) {
        if (ix < N) {
            data[ix++] = v;
        }
    }
    T Pop() {
        ix--;
        return data[ix];
    }
    T *Top() { return &data[ix - 1]; }
};

/* Actions are what buttons do (GuiActions.cpp), queries what text and state ask for. A query
 * writes its answer through `destination`: an int or a pointer, by the query. */
typedef void GUIACTIONFN(GUIWindow *caller, GUINamed *param);
typedef void GUIQUERYFN(GUIWindow *caller, void *destination, int param);

class GUIAction : public GUINamed {
public:
    GUIACTIONFN *fn;
};

class GUIQuery : public GUINamed {
public:
    GUIQUERYFN *fn;
};

class GUIActionList : public GUINamedList {
public:
    /* Declared, as GUIWindowList's (the PS2 lists ~GUIActionList and ~GUIQueryList beside ~GUIWindowList):
     * with them ~GUIMaker stores the three lists' vtables before its EH state 2, as the original
     * (0x4b9974, 0x4b997e, 0x4b9990, then 0x4b999b). */
    virtual ~GUIActionList() {}
    void NewAction(char *name, GUIACTIONFN *fn);
};

class GUIQueryList : public GUINamedList {
public:
    virtual ~GUIQueryList() {}
    void NewQuery(char *name, GUIQUERYFN *fn);
};

// VTABLE: BIONICLE 0x5d909c
class GUIFont : public GUINamed {
public:
    char filename[36];
    void *fnt;
    void *qfnt;
    int loaded;
    char dataset;
    float scale_x;
    float scale_y;

    GUIFont();
    virtual ~GUIFont();
    virtual void Load(int set, VARIPTR *Pntr, VARIPTR *End);
    virtual int Unload(int set);
};

// VTABLE: BIONICLE 0x5d90bc
class GUIImage : public GUINamed {
public:
    char filename[36];
    float w;
    float h;
    int size;
    int tid;
    char alpha;
    int unfiltered : 1;
    int clamped : 1;
    int loaded : 1;
    int refreshed : 1;
    unsigned char refcount;
    char dataset;
    char sourcePakFile;
    void *mtl;

    GUIImage();
    virtual ~GUIImage();
    virtual void Load(int set, VARIPTR *Pntr, VARIPTR *End);
    virtual int Unload(int set);
    virtual int UnloadImageOnly(int set);
    __inline void IncRef() {
        if (refcount >= 255) {
            refcount = 128;
        }
        refcount++;
    }
};

// VTABLE: BIONICLE 0x5d9210
class GUIMovie : public GUINamed {
public:
    char filename[36];
    float time;
    void *pMemfile;
    int sizeMemfile;
    int loaded;
    int visible;
    char dataset;
    unsigned char refcount;
    int fmvstream;
    void *fmvmtl;

    GUIMovie();
    /* The original's vtable (0x5d9210) differs from GUINamed's in two slots: Initialise (0x14)
     * is the exe-wide empty function (0x5af030) and Unload (0x1c) is 0x4b4a00, `return 0`; the
     * PS2 lists both, 8 bytes each. Without them ours inherited GUINamed's (initialised = 1,
     * return 1), and its table equalled GUIStyle's, so /OPT:ICF folded the two (2026-12-22).
     * The PS2's Process and Load overrides have GUINamed's PC bodies (the same slots).
     * Initialise is defined in GuiMaker.cpp, not here: an inline body here with Unload's
     * declaration changed MSVC's scheduling in frontend.cpp's MapRoomStuff::Initialise
     * (two loads swapped, away from the original's order). */
    virtual void Initialise();
    virtual int Unload(int set);
};

// VTABLE: BIONICLE 0x5d9238
class GUIIcon : public GUINamed {
public:
    GUIImage *image;
    GUIMovie *movie;
    float u;
    float v;
    float w;
    float h;
    float du;
    float dv;
    int col;
    int solid : 1;
    int ncoords : 1;
    int unused : 14;

    GUIIcon();
    void Animate(float dt);
    void Draw(float sx, float sy, float sw, float sh, float angle, float px, float py, NUCOLOUR32 c);
    virtual void Initialise();
};

// VTABLE: BIONICLE 0x5d91f0
class GUIStyle : public GUINamed {
public:
    int mask;
    GUIIcon *bkgIcon;
    int bkgColour;
    GUIIcon *brdrIcon[8];
    int brdrColour;
    float brdrThickness;
    GUIFont *font;
    int fontColour;
    float fontScale[2];
    float outline;
    int outlineColour;

    GUIStyle();
};

/* The input state (vptr first on the PC; GUIMaker::input). The flags are bit masks of
 * INPUTTYPE. */
// VTABLE: BIONICLE 0x5d9090
class GUIInput {
public:
    float repeatDelay;
    float repeatRepeat;
    int press;
    int press_db;
    int repeat;
    int release;
    float value[6];
    float time[6];

    __inline GUIInput() { Clear(); }
    virtual ~GUIInput() {}
    void Set(int type, float v, float dt);
    /* The original clears the whole object, vtable pointer included. */
    __inline void Clear() {
        memset(this, 0, sizeof(GUIInput));
        repeatDelay = 0.3f;
        repeatRepeat = 0.1f;
    }
    __inline float Get(int type) { return value[type]; }
    /* The original also has an out-of-line copy of Press at 0x4b5210 (the inline budget ran out in GUIButton::Update). */
    __inline float Press(int type) {
        if (press & (1 << type)) {
            return value[type];
        }
        return 0.0f;
    }
    __inline float Press_DB(int type) {
        if (press_db & (1 << type)) {
            return value[type];
        }
        return 0.0f;
    }
    __inline float Repeat(int type) {
        if (repeat & (1 << type)) {
            return value[type];
        }
        return 0.0f;
    }
    __inline float Release(int type) {
        if (release & (1 << type)) {
            return value[type];
        }
        return 0.0f;
    }
};

/* The linker folded this class's vtable with GUIWindowList's (0x5d9098, annotated there). */
class GUIInteraction : public MemoryPoolAllocator {
public:
    GUIAction *onEvent[3];
    GUINamed *onEventParam[3];
    EVENTTYPE onEventType[3];
    GUIQuery *query[3];
    int queryParam[3];
    QUERYTYPE querytype[3];
};

// VTABLE: BIONICLE 0x5d9124
class GUIText : public MemoryPoolAllocator {
public:
    GUIWindow *owner;
    char type;
    union {
        NUWCHAR *wtext;
        unsigned short *utext;
    };
    unsigned char alignment;
    unsigned char valignment;
    float margin_x;
    float margin_y;
    char DoPreScanForCode : 1;
    char unused : 7;

    GUIText();
    virtual void Draw();
};

// VTABLE: BIONICLE 0x5d912c
class GUIButton : public MemoryPoolAllocator {
public:
    GUIWindow *owner;
    char type;
    void *tooltip[6];
    short slider_value;
    short slider_stepsize;
    short slider_min;
    short slider_max;
    int has_focus;
    GUIAction *action[3];
    GUINamed *params[3];

    GUIButton();
    virtual void Update(float dt);
    virtual void Process(float dt, int b);
    virtual void Draw();
};

// VTABLE: BIONICLE 0x5d913c
class GUIList : public MemoryPoolAllocator {
public:
    GUIWindow *owner;
    char type;
    float space;
    GUIQuery *dynamic;
    GUIWindow *template_win;
    GUIWindow *uparrow;
    GUIWindow *downarrow;
    short i_selected;
    short num_visible_entries;
    short num_visible_entries_x;
    short num_visible_entries_y;
    int current_topmost;
    int current_count;
    int constrainX : 1;
    int constrainY : 1;
    int horizontal : 1;
    int looping : 1;
    int pagescroll : 1;
    int skip_dead_buttons : 1;
    int pad2 : 1;
    int pad3 : 1;
    int wrap;
    float scrollOffset;

    GUIList();
    virtual GUIWindow *ContainsPoint(float x, float y, int *depth);
    virtual void Process(float dt, int b);
    virtual void Update(float dt);
    virtual void Render();
    virtual void Initialise();
    virtual void Activate(int b);
    virtual void ActivateWithoutAnim(int b);
    GUIWindow *SelectNextValidEntry(GUIWindow *cur_sel);
    GUIWindow *SelectPrevValidEntry(GUIWindow *cur_sel);
    void ClearDynamicEntries();
    void CreateDynamicEntries();
    void SetSelected(int index);
    GUIWindow *GetSelected();
    /* GetSelected's body, for the callers that inline it (defined after GUIWindow). */
    __forceinline GUIWindow *GetSelectedInline();
    /* SetSelected(int)'s body, for CreateDynamicEntries, which inlines it with index 0
     * (0x4bd850-0x4bd85d) while GUI_HighlightCurrentToa in another file calls the
     * out-of-line copy (0x455ff3 calls 0x4bc6c0). */
    __forceinline void SetSelectedInline(int index);
    void SetUpArrow(GUIWindow *w);
    void SetDownArrow(GUIWindow *w);
    void SetSelected(GUIWindow *w);
};

// VTABLE: BIONICLE 0x5d90e0
class GUIWindow : public GUINamed {
public:
    GUIStyle *style[6];
    GUIWindowList childList;
    GUIWindow *parent;
    GUIWindow *dependency;
    GUIWindow *previous;
    unsigned short active : 1;
    unsigned short pad_active : 15;
    short flags;
    int depth;
    STATE state;
    float x;
    float y;
    float w;
    float h;
    float z;
    float alpha;
    float textPixelsWide;
    GUIInteraction *bolt_on_interaction;
    GUIText *bolt_on_text;
    GUIButton *bolt_on_button;
    GUIList *bolt_on_list;
    float pivx;
    float pivy;
    float angle;
    float aangle[3];
    ANIM animtype;
    float animdir;
    float ax[3];
    float ay[3];
    float aw[3];
    float ah[3];
    float aalpha[3];
    float alen;
    float time;
    float age;
    float timeout;
    GUIIcon *icon;
    GUIIcon *icon_prev;
    float icon_blend;

    GUIWindow();
    virtual ~GUIWindow();
    GUIWindow(GUIWindow &src);
    void CreateBoltOnInteraction();
    void OnActivate();
    void OnDeactivate();
    virtual void Process(float dt, int b);
    virtual void Initialise();
    int OnEvent(EVENTTYPE type);
    float GetAbsoluteX();
    float GetAbsoluteY();
    void SetTarget(float x, float y);
    void SetQuery(char *text, QUERYTYPE type, int param);
    void SetParentAnimated();
    GUIWindow *FindChild(char *tname);
    /* FindChild's body, for the caller that inlines it. */
    __forceinline GUIWindow *FindChildInline(char *tname) {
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
    int GetDepthFromParent();
    /* GetDepthFromParent's body, for the callers that inline it. */
    __forceinline int GetDepthInline() {
        if (parent == NULL) {
            return 0;
        }
        if (depth < 0) {
            depth = 0;
            for (GUINamed *p = prev; p != NULL; p = p->prev) {
                depth++;
            }
        }
        return depth;
    }
    int FinishedAnimating();
    int IsAnimating();
    float GetStartX();
    float GetTextPixelsWide();
    float GetCurrentY();
    GUIQuery *GetQueryForType(int type, int *p);
    /* GetQueryForType's search, for the callers that inline it. */
    __forceinline GUIQuery *FindQueryInline(int type) {
        GUIQuery *q = NULL;

        if (bolt_on_interaction != NULL) {
            for (int i = 0; i < 3; i++) {
                if (bolt_on_interaction->query[i] == NULL) {
                    break;
                }
                if (bolt_on_interaction->querytype[i] == type) {
                    q = bolt_on_interaction->query[i];
                    break;
                }
            }
        }
        return q;
    }
    void SetCurrentPos(float xx, float yy);
    virtual GUIWindow *ContainsPoint(float x, float y, int *depth);
    virtual GUIWindow *ContainsRotRectPoint(float x, float y, int *depth);
    virtual void Activate(int b);
    virtual void ActivateWithoutAnim(int b);
    virtual void SetState(STATE state);
    virtual void Animate(float dt);
    virtual void Update(float dt);
    virtual void Render();
    virtual void Draw();
};

__forceinline GUIWindow *GUIList::GetSelectedInline() {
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

/* A script pak file (PS2 guipackbuffer). */
struct GuiPackBuffer {
    char *Name;
    short Loaded;
    short Permanent;
    int Ident;
    void *PakHeader;
    VARIPTR BufferStart;
    VARIPTR BufferEnd;
};

class GUIDisplay;

struct GuiDataBank {
    MemoryPool<GUINamedList> NamedListPool;
    MemoryPool<GUINamed> NamedPool;
    MemoryPool<GUIWindowList> WindowListPool;
    MemoryPool<GUIActionList> ActionListPool;
    MemoryPool<GUIAction> ActionPool;
    MemoryPool<GUIFont> FontPool;
    MemoryPool<GUIImage> ImagePool;
    MemoryPool<GUIMovie> MoviePool;
    MemoryPool<GUIIcon> IconPool;
    MemoryPool<GUIStyle> StylePool;
    MemoryPool<GUIWindow> WindowPool;
    MemoryPool<GUIInteraction> InteractionPool;
    MemoryPool<GUIText> TextPool;
    MemoryPool<GUIButton> ButtonPool;
    MemoryPool<GUIList> ListPool;
    MemoryPool<GUIQueryList> QueryListPool;
    MemoryPool<GUIQuery> QueryPool;
    MemoryPool<GUIInput> InputPool;
    MemoryPool<GUIDisplay> DisplayPool;
    char name[32];
    GUINamedList fonts;
    GUINamedList images;
    GUINamedList movies;
    GUINamedList icons;
    GUINamedList styles;
    GUIWindowList windows;
    int m_NumPakFiles;
    GuiPackBuffer m_PakFile[40];
    int m_BusyLoading;

    GuiDataBank();
    void Clear();
    void Initialise();
    void LoadPakFile(int slot);
    void LoadPakFiles();
    void UnloadPakFiles();
    int LoadImgFromPakFile(char *filename, char *source_pak_file);
    __inline void UnloadPakFile(int slot) {
        if (slot >= 0 && slot < m_NumPakFiles) {
            m_PakFile[slot].PakHeader = NULL;
            m_PakFile[slot].Loaded = 0;
        }
    }
};

/* The window stack's entries and the PS2's GUIDisplay (vptr first on the PC). */
// VTABLE: BIONICLE 0x5d9094
class GUIDisplay {
public:
    float x;
    float y;
    float w;
    float h;
    float a;
    float s;
    float ang;

    // FUNCTION: BIONICLE 0x4b46a0
    __inline GUIDisplay() {}
    // FUNCTION: BIONICLE 0x4b46b0
    virtual ~GUIDisplay() {}
};

struct GuiStringFile {
    char *filename;
    char *label;
    char *language;
};

// VTABLE: BIONICLE 0x5d9258
class GUIMaker : public MemoryPoolAllocator {
public:
    GUIMaker();
    unsigned int gridColour;
    unsigned int solidBGColour;
    int clear_requested : 1;
    int initialised : 1;
    int exit : 1;
    int editmode : 1;
    int gridmode : 6;
    int gridOn : 1;
    int gridAlpha : 8;
    int safeAreaOn : 1;
    int solidBGOn : 1;
    int editmode_flashing : 1;
    int editor_launched : 1;
    int anyWindowsAnimating : 1;
    int anyWindowsAnimatingLastFrame : 1;
    int render_gui : 1;
    int show_debug_info : 1;
    int m_Backing_Out : 1;
    int stop_sfx : 1;
    int suppressControls : 1;
    int pad : 2;
    GUINamed *m_BackoutRequested;
    GUIWindow *m_BackoutCaller;
    GuiStringFile string_table_files[19];
    int current_language;
    int button_config;
    char *define_names;
    float *define_values;
    int define_count;
    GUIDisplay physicalDisplay;
    GUIDisplay virtualDisplay;
    CStack<GUIDisplay, 16> currentDisplay;
    float PhysToVirtualRatioWidth_4_3;
    float PhysToVirtualRatioWidth_16_9;
    float PhysToVirtualOffset_16_9;
    float PhysToVirtualRatioWidth;
    float PhysToVirtualRatioHeight;
    float InverseVirtualWidth;
    float InverseVirtualHeight;
    int m_DataBankCount;
    int m_DataBankCurrent;
    GuiDataBank *m_DataBank;
    GUIInput input;
    GUIActionList actions;
    GUIQueryList queries;
    GUIWindowList activewindows;
    GUIWindow *input_focus[8];
    GUIWindow *newPage[8];
    GUIWindow *editor_selection;
    NUMTL *editMtl;
    NUMTL *editMtlAlpha;
    int m_DeathWindowCount;
    GUIWindow *m_DeathWindowList[32];
    NUMTL *GUIBackBuff;
    NUMTL *GUIBackBuffCopy;
    void *m_FMVcache;
    int m_FMVcacheInUse;
    NUWCHAR m_TextBuffer[42][32];
    int m_TextBufferFree;
    unsigned short *m_Tooltip;
    int m_Decrypting;
    char *m_TokenData;
    char *m_TokenPtr;
    int m_ActiveWindowCount;
    GUIWindow *m_ActiveWindowList[32];
    GUIWindow *m_SpecialEffectWin;
    float m_SpecialEffectTime;
    float m_FlashTimer;
    GUIIcon *m_EmptyIcon;
    int m_UseRawScripts;
    int m_AcceptOverride;
    int m_Widescreen;
    float m_WideMultiplier;
    int m_CurrentWidescreenMode;
    int m_CurSelInList;
    GUIWindow *m_CurSelWindow;
    void (*m_PreScanCallback)(bh_intptr_t, int, bh_intptr_t, bh_intptr_t);

    GuiDataBank &CurrentBank() { return m_DataBank[m_DataBankCurrent]; }
    void Tokenize(TOKEN token, unsigned char datasize, void *data);
    void LocaliseFileName(char *input, char *mask);
    void PlatformCheckFileName(char *input, char *mask);
    void ParseFileWithinCommand(char *filename);
    int LoadScript(char *filename);
    int ParseFile(char *filename);
    float GetDefine(char *name);
    void AddDefine(char *name, float value);
    GUIIcon *FindIcon(char *name);
    GUIImage *FindImage(char *name);
    GUIMovie *FindMovie(char *name);
    GUIFont *FindFont(char *name);
    GUIStyle *FindStyle(char *name);
    GUIWindow *FindWindow(char *name, int bIncludeBusyLoading);
    GUIAction *FindAction(char *name);
    GUIQuery *FindQuery(char *name);
    char *AllocString(char *str);
    void SetVirtualDisplaySize(float w, float h);
    int GetTypeId(char *name);
    GUIWindow *FindWindowIncChildren(char *name);
    void RegisterDataBank(char bank, char *name);
    void RegisterPakFile(char bank, char *name, char perm);
    int SetLanguage(int language);
    void SetStringTable(int language, char *file, char *label, char *lang);
    void LoadStrings();
    int PreScanStringW(NUWCHAR *txt, char *dest_code, NUWCHAR *dest_string);
    int PreScanString(char *txt, char *dest_code, char *dest_string);
    void SetSuppressControls(int val);
    void RequestBackout(GUINamed *w);
    void SetAcceptOverride(int val);
    void SetFocus(GUIWindow *w);
    GUIWindow *GetFocus();
    void PurgeFocus(GUIWindow *w);
    void SetNewPage(GUIWindow *w);
    void Backout(GUIWindow *caller, int count);
    void ActiveWindowAdd(GUIWindow *win);
    void ActiveWindowRemove(GUIWindow *win);
    void CloseAllWindows(GUIWindow *except);
    void CloseAllWindowsImmediately(GUIWindow *except);
    void ResetBuffer(VARIPTR start, VARIPTR end); /* empty on the PC (folded into a ret 8; name ours) */
    int AnyWindowsActive();
    GUIWindow *GetTopmostParent(GUIWindow *w);
    __forceinline GUIWindow *GetTopmostParentInline(GUIWindow *w) {
        for (; w != NULL; w = w->parent) {
            if (w->parent == NULL) {
                return w;
            }
        }
        return NULL;
    }
    char *GetCurrentLanguageString();
    void PreScanCallback(bh_intptr_t a, int b, bh_intptr_t c, bh_intptr_t d);
    void SetFontScale(GUIStyle *s, float scalex, float scaley);
    static void SetFontFile(char *pName);
    void Render();
    void DrawSolidBG();
    void DrawBox(float x, float y, float w, float h, NUCOLOUR32 c, void *mtl);
    void DrawText(float x, float y, int origin, NUCOLOUR32 c, NUWCHAR *fmt, GUIStyle *s, float max_width, float max_height,
                  float *pixels_wide);
    float DrawChar(float x, float y, int origin, NUCOLOUR32 c, NUWCHAR *fmt, GUIStyle *s);
    void DrawBox(float x, float y, float w, float h, float u0, float v0, float u1, float v1, float angle, float px,
                 float py, NUCOLOUR32 c, void *mtl);
    /* The whole-texture overload (GuiGame.cpp). */
    void DrawBox(float x, float y, float w, float h, float angle, float px, float py, NUCOLOUR32 c, void *mtl);
    /* A ring of 42 scratch strings the text queries return (GuiGame.cpp has the out-of-line copy). */
    NUWCHAR *GetTempTextBuffer();

    /* Virtual (640x480) to screen coordinates, in the PS2's 1/16 pixel units. */
    __inline int GuiToScreenX(float x) { return (int)((physicalDisplay.x + x) * PhysToVirtualRatioWidth * 16.0f); }
    __inline int GuiToScreenY(float y) { return (int)((physicalDisplay.y + y) * PhysToVirtualRatioHeight * 16.0f); }

    static void Create(int NumDataBanks);
    static GuiDataBank *InitDataBanks(GuiMemBuf *mem, int NumDataBanks);
    int ActivateWindow(char *name, int b);
    void FlashScreen();
    void Process(float dt);
    void ProcessInput(float dt);
    void Initialise();
    void Clear();
    void LoadDataSet(int set, VARIPTR *Pntr, VARIPTR *End, char *filename);
    void UnloadDataSet(int set);
    void DataSetLoaded(int set); /* src/stubs/0x5292e0.cpp */
    GUIWindow *CloneWindow(GUIWindow *template_window);
    void DestroyWindow(GUIWindow *win);

    static char *guiTypeName[22];
};

union GUIPTR {
    GUINamed *named;
    GUIFont *font;
    GUIImage *image;
    GUIMovie *movie;
    GUIIcon *icon;
    GUIStyle *style;
    GUIWindow *window;
};

extern GUIMaker *theGuiMaker;
extern NUPAD *jpad[2];
extern int gui_input_blocked_65251c;
extern int gui_input_blocked_6a7b78;
extern float gui_rotrect_corners_6a7b50[8];
extern int gui_coord_mode_607bb0;
extern int gui_widescreen_607bbc;
extern int gui_draw_enabled_607c20;
extern int gui_text_raised_65245c;
extern int gui_text_draw_607c2c;
extern int gui_text_draw2_607c30;
extern float gui_text_squash_607c34;
extern float gui_text_raise_607c38;
extern float gui_text_yscale_607c3c;
extern int gui_text_utf8_6a7b8c;
extern NUWCHAR gui_text_buf_6a7348[256];
extern NUWCHAR gui_char_buf_6a7550[768];
extern float gui_box_override_w_607c24;
extern float gui_box_override_h_607c28;
extern int gui_box_override_6a7b80;
extern float gui_box_override_x_6a7b84;
extern float gui_box_override_y_6a7b88;
extern NURAND gui_nurand_6a7ea8;
extern NUWCHAR gui_prescan_buf_6a7eb0[256];

void GUI_AddGenericActions(GUIMaker *pGUIMaker);
void GUI_AddGenericQueries(GUIMaker *pGUIMaker);

void GuiSetVirtualKeyboardLetters(void *letters);
int GUIGetInt(NUFPAR *fp);
float GUIGetFloat(NUFPAR *fp);
void GUIGetOptionalFloat(NUFPAR *fp, float *val);

#endif
