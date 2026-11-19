#ifndef GUIMAKER_H
#define GUIMAKER_H

extern "C" {
#include "nutypes.h"
#include "nufpar.h"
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

enum FLAGS {
    FLAG_NOBLOCKINPUT = 1,
    FLAG_ANIMPIV = 2,
    FLAG_HOLD = 4,
    FLAG_WIDESCREEN_LEFT = 8,
    FLAG_WIDESCREEN_RIGHT = 16,
    FLAG_WIDESCREEN_CENTRE = 32,
    FLAG_ALL = 65535
};

struct MemoryPoolBase {
    void *Memory;
    void *Pool;
    int PoolSize;
    int MinPoolSize;
    int MaxPoolSize;
    int BlockSize;
    int AllocCount;
    int FreeCount;

    void *Alloc();
};

template <class T> struct MemoryPool : MemoryPoolBase {};

class MemoryPoolAllocator {
public:
    MemoryPoolBase *MemPool;

    virtual ~MemoryPoolAllocator();
    template <class T> static T *CreateObject(MemoryPool<T> &Pool);
};

class GUIWindow;
class GUIQuery;
class GUIMaker;

class GUINamed : public MemoryPoolAllocator {
public:
    GUINamed *next;
    GUINamed *prev;
    char *name_gui;
    char type;
    int initialised;

    virtual void SetName(char *name);
    virtual char *GetName();
    /* Folded with other classes' empty functions (0x502810, 0x49ef90, 0x48a030). */
    virtual int GetNameLength() { return 0; }
    virtual void Process() {}
    virtual void Initialise();
    virtual void Load() {}
    virtual int Unload();
};

struct CSListHeader {
    GUINamed *head;
    GUINamed *tail;
    int m_count;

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

class GUINamedList : public MemoryPoolAllocator {
public:
    CSListHeader list;
    int pc_unknown;
};

class GUIWindowList : public GUINamedList {
public:
    void Append(GUIWindow *w);
};

template <class T, int N> struct CStack {
    T data[N];
    int ix;

    int Size() { return ix; }
    void Push(T v) {
        if (ix < N) {
            data[ix] = v;
            ix++;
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
    void NewAction(char *name, GUIACTIONFN *fn);
};

class GUIQueryList : public GUINamedList {
public:
    void NewQuery(char *name, GUIQUERYFN *fn);
};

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
};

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
};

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
};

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
};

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

class GUIInteraction : public MemoryPoolAllocator {
public:
    GUIAction *onEvent[3];
    GUINamed *onEventParam[3];
    EVENTTYPE onEventType[3];
    GUIQuery *query[3];
    int queryParam[3];
    QUERYTYPE querytype[3];
};

class GUIText : public MemoryPoolAllocator {
public:
    GUIWindow *owner;
    char type;
    void *wtext;
    unsigned char alignment;
    unsigned char valignment;
    float margin_x;
    float margin_y;
    char DoPreScanForCode : 1;
    char unused : 7;

    GUIText();
    virtual void Draw();
};

class GUIButton : public MemoryPoolAllocator {
public:
    GUIWindow *owner;
    char type;
    void *tooltip[4];
    int pc_unknown[2];
    short slider_value;
    short slider_stepsize;
    short slider_min;
    short slider_max;
    int has_focus;
    GUIAction *action[3];
    GUINamed *params[3];

    GUIButton();
    virtual void Update();
    virtual void Process();
    virtual void Draw();
};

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
    void SetUpArrow(GUIWindow *arrow);
    void SetDownArrow(GUIWindow *arrow);
    GUIWindow *GetSelected();
    void SetSelected(GUIWindow *w);
};

class GUIWindow : public GUINamed {
public:
    GUIStyle *style[6];
    GUIWindowList childList;
    GUIWindow *parent;
    GUIWindow *dependency;
    GUIWindow *previous;
    short active : 1;
    short depth : 15;
    short flags;
    int pc_unknown;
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
    void CreateBoltOnInteraction();
    int OnEvent(EVENTTYPE type);
    float GetAbsoluteX();
    float GetAbsoluteY();
    int GetIndex();
    void SetTarget(float x, float y);
    void SetQuery(char *text, QUERYTYPE type, int param);
    void SetParentAnimated();
    virtual GUIWindow *ContainsPoint(float x, float y);
    virtual GUIWindow *ContainsRotRectPoint(float x, float y);
    virtual void Activate(int b);
    virtual void ActivateWithoutAnim(int b);
    virtual void SetState(STATE state);
    virtual void Animate();
    virtual void Update();
    virtual void Render();
    virtual void Draw();
};

struct GuiDataBank {
    char pad0[0xa0];
    MemoryPool<GUIFont> FontPool;
    MemoryPool<GUIImage> ImagePool;
    MemoryPool<GUIMovie> MoviePool;
    MemoryPool<GUIIcon> IconPool;
    MemoryPool<GUIStyle> StylePool;
    MemoryPool<GUIWindow> WindowPool;
    char pad1[0x20];
    MemoryPool<GUIText> TextPool;
    MemoryPool<GUIButton> ButtonPool;
    MemoryPool<GUIList> ListPool;
    char pad2[0x280 - 0x1e0];
    GUINamedList fonts;
    GUINamedList images;
    GUINamedList movies;
    GUINamedList icons;
    GUINamedList styles;
    GUIWindowList windows;
    char pad3[0x6d8 - 0x310];
};

class GUIMaker : public MemoryPoolAllocator {
public:
    char pad00[0x10 - 8];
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
    int unused_bits : 9;
    char pad0[0x100 - 0x14];
    int current_language;
    char pad1[0x108 - 0x104];
    char *define_names;
    float *define_values;
    char pad2[0x378 - 0x110];
    int m_DataBankCurrent;
    GuiDataBank *m_DataBank;
    char pad3[0x3cc - 0x380];
    GUIActionList actions;
    GUIQueryList queries;
    char pad3b[0x460 - 0x3fc];
    int m_DeathWindowCount;
    GUIWindow *m_DeathWindowList[32];
    char pad3c[0xf78 - 0x4e4];
    unsigned short *m_Tooltip;
    int m_Decrypting;
    char *m_TokenData;
    char *m_TokenPtr;
    char pad4[0x101c - 0xf88];
    int m_UseRawScripts;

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
    GUIWindow *FindWindow(char *name);
    GUIAction *FindAction(char *name);
    GUIQuery *FindQuery(char *name);
    char *AllocString(char *str);
    void SetVirtualDisplaySize(float w, float h);
    int GetTypeId(char *name);
    void RegisterDataBank(char bank, char *name);
    void RegisterPakFile(int dataset, char *filename, int perm);
    void SetLanguage(int language);
    void SetStringTable(int language, char *file, char *label, char *lang);
    void LoadStrings();
    int PreScanStringW(void *text, int a, int b);
    int PreScanString(void *text, int a, int b);
    void SetNewPage(GUIWindow *page);
    GUIWindow *GetTopmostParent(GUIWindow *child);
    void Backout(GUIWindow *caller, int count);
    GUIWindow *GetFocus();
    void SetFocus(GUIWindow *win);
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

void GuiSetVirtualKeyboardLetters(void *letters);
int GUIGetInt(NUFPAR *fp);
float GUIGetFloat(NUFPAR *fp);
void GUIGetOptionalFloat(NUFPAR *fp, float *val);

#endif
