#ifndef EDBASE_H
#define EDBASE_H

#include <string.h>

#include "edlevel/edsubsys.h"

extern "C" {
#include "nutypes.h"
#include "nufile.h"
#include "edtools/edui.h"
}

/* The level editor's support classes (gameapi/edlevel/ on the PS2: edstream, edsettings,
 * edsubsys, edbase...): the streams the editors read and write their data through, the
 * memory buffers they allocate from and the editors' base class. C++ (MSVC vtables, `this`
 * in ecx); the types and names are the PS2's, with the vtable pointer first. Only what
 * edlevel.cpp touches is here. */

/* A buffer carved up from a VARIPTR pair; the pointers are shared with the owner. */
class MemoryBuffer {
public:
    VARIPTR *MemPtr;
    VARIPTR *MemEnd;
    int Allocated;
    int Remaining;

    __inline MemoryBuffer() {
        MemPtr = 0;
        MemEnd = 0;
    }

    __inline void Initialise(VARIPTR *ptr, VARIPTR *end) {
        MemPtr = ptr;
        MemEnd = end;
        Allocated = 0;
        Remaining = (int)(MemEnd->s8 - MemPtr->s8);
    }

    __inline VARIPTR *GetPtr() {
        return MemPtr;
    }

    __inline int GetRemaining() {
        return Remaining;
    }

    __inline void *MemAlloc(unsigned int Size) {
        void *Mem = MemPtr->voidptr;

        if (Size < MemEnd->intaddr - MemPtr->intaddr) {
            MemPtr->intaddr += Size;
            Allocated += Size;
            Remaining -= Size;
        }
        return Mem;
    }

    /* The PS2's MemAlloc proper: aligned, and cleared. The original inlines it where the
     * serialisers allocate. */
    __forceinline void *MemAllocClear(unsigned int Size, int Align) {
        void *Mem = 0;

        if (Size < MemEnd->intaddr - MemPtr->intaddr) {
            MemPtr->intaddr = (MemPtr->intaddr + (Align - 1)) & ~(Align - 1);
            Mem = MemPtr->voidptr;
            MemPtr->intaddr += Size;
            memset(Mem, 0, Size);
            Allocated += Size;
            Remaining -= Size;
        }
        return Mem;
    }
};

class EdStream;

// VTABLE: BIONICLE 0x5dbd64
class EdStream {
public:
    int Version;
    int Direction;
    int SwapEndianess;
    MemoryBuffer *Mem;
    MemoryBuffer *TempMem;

    __inline EdStream() {
        Mem = 0;
        TempMem = 0;
        SwapEndianess = 0;
    }
    __inline EdStream(MemoryBuffer *mem, MemoryBuffer *temp) {
        Mem = mem;
        TempMem = temp;
        SwapEndianess = 0;
    }
    virtual ~EdStream();
    virtual int Eat(int Size, int Count) = 0;
    virtual int SerialiseBuffer(void *Data, int Size, int Count) = 0;
    /* MSVC lays overloads out in reverse declaration order: (char **, int), (char **),
     * (char *, int) in the vtable. */
    virtual int SerialiseString(char *String, int Size) = 0;
    virtual int SerialiseString(char **String) = 0;
    virtual int SerialiseString(char **String, int Size) = 0;
    virtual char *BeginBlock(const char *name) = 0;
    virtual void EndBlock() = 0;

    __inline int Serialise(int &i) {
        return SerialiseBuffer(&i, 4, 1);
    }
    __inline int Serialise(float &f) {
        return SerialiseBuffer(&f, 4, 1);
    }
};

// VTABLE: BIONICLE 0x5dfe4c
class EdInputStream : public EdStream {
public:
    EdInputStream(MemoryBuffer *mem, MemoryBuffer *temp);
    virtual int SerialiseString(char *String, int Size);
    virtual int SerialiseString(char **String);
    virtual int SerialiseString(char **String, int Size);
};

class EdOutputStream : public EdStream {
public:
    __inline EdOutputStream() {
        Direction = 2;
    }
    virtual int SerialiseString(char *String, int Size);
    virtual int SerialiseString(char **String);
    virtual int SerialiseString(char **String, int Size);
};

struct ReadBlockInfo {
    int start;
    int size;
    int pos;
};

/* A fixed-size stack (the PS2's CStack<T, N>): the array, then the count. */
template <class T, int N> class CStack {
public:
    T data[N];
    int ix;

    __inline CStack() {
        ix = 0;
    }
    __inline void Push(T t) {
        if (ix < N) {
            data[ix++] = t;
        }
    }
    __inline T Pop() {
        return data[--ix];
    }
    __inline T *Top() {
        return &data[ix - 1];
    }
    __inline int Size() {
        return ix;
    }
};

// VTABLE: BIONICLE 0x5dbd88
class EdFileInputStream : public EdInputStream {
public:
    CStack<ReadBlockInfo, 8> BlockInfo;
    char NameBuffer[256];
    int NameBufferPos;
    ReadBlockInfo NextBlock;
    int NextBlockPending;
    NUFILE fh;

    __inline EdFileInputStream(MemoryBuffer *mem, MemoryBuffer *temp) : EdInputStream(mem, temp) {
        fh = 0;
        NameBufferPos = 0;
        NextBlockPending = 0;
    }
    virtual ~EdFileInputStream() {
    }
    void Open(int FileHandle, int Version);
    virtual int Eat(int Size, int Count);
    virtual int SerialiseBuffer(void *Data, int Size, int Count);
    virtual char *BeginBlock(const char *name);
    virtual void EndBlock();
};

// VTABLE: BIONICLE 0x5dbda8
class EdFileOutputStream : public EdOutputStream {
public:
    CStack<int, 8> BlockStart;
    NUFILE fh;

    __inline EdFileOutputStream() {
        fh = 0;
    }
    void Open(int FileHandle, int Version);
    __inline void Close() {
        fh = 0;
    }
    virtual int Eat(int Size, int Count);
    virtual int SerialiseBuffer(void *Data, int Size, int Count);
    virtual char *BeginBlock(const char *name);
    virtual void EndBlock();
};

/* gameapi/edlevel/edsettings.cpp */
// VTABLE: BIONICLE 0x5dbd84
class EditorSettings {
public:
    float Range;
    int SnapTerrain;

    EditorSettings();
    virtual ~EditorSettings() {
    }
    void Serialise(EdStream &Stream);
    void AddMenuItems(EDUIMENU *menu);
};

/* A block of the editor's data file (EditorSettings and the editors' blocks). */
struct BlockHeader {
    int type;
    int size;
    int pad[2];
};

/* What WriteMetaData writes after a block's header (file data): 1, the records' size (-1: of
 * several sizes), their count and an extra word. */
struct BlockMetaData {
    int version;
    int size;
    int count;
    int exdata;
};

union DATAPTR {
    BlockHeader *block;
    void *voidptr;
    char *s8;
    int addr;
};

class EdInputContext;

/* The editors the level editor runs (the class, spline... editors), chained in a list. */
// VTABLE: BIONICLE 0x5df470
class BaseEditor : public CSListLink<BaseEditor> {
public:
    int EditMode;

    virtual ~BaseEditor();
    virtual void Initialise(VARIPTR &mem, VARIPTR &end, int editmode) = 0;
    virtual char *GetName() = 0;
    virtual int ReadBlock(DATAPTR *ptr) = 0;
    virtual void WriteBlock(NUFILE fh) = 0;
    virtual void Serialise(EdStream &stream) = 0;
    virtual void Enter() = 0;
    virtual void Exit() = 0;
    virtual void Process(EdInputContext &Input) = 0;
    virtual void Render() = 0;
    virtual void AddMenuItems(EDUIMENU *menu) = 0;

    /* gameapi/edlevel/edbase.cpp: the helpers the editors write and read their blocks with. */
    static int blockStart[8];
    static int blockDepth;
    static void WriteBeginBlock(NUFILE fh, int type);
    static void WriteEndBlock(NUFILE fh);
    static void WriteMetaData(NUFILE fh, int size, int count, int exdata);
    void ReadBuffer(void **buf, void *data, int size);
};

class CSListHeaderBaseEditor {
public:
    BaseEditor *head;
    BaseEditor *tail;
    int m_count;

    __inline CSListHeaderBaseEditor() {
        if (this != NULL) {
            Reset();
        }
    }
    __inline void Reset() {
        head = 0;
        tail = 0;
        m_count = 0;
    }
    __inline void Append(BaseEditor *link) {
        link->next = 0;
        link->prev = tail;
        if (tail) {
            tail->next = link;
        }
        tail = link;
        if (!head) {
            head = link;
        }
        m_count++;
    }
};

class BaseEditorList : public CSListHeaderBaseEditor {
public:
    __inline BaseEditorList() {
    }
};

// FUNCTION: BIONICLE 0x5352e0
__inline BaseEditor::~BaseEditor() {
}

/* The editors' globals (gameapi/edlevel/edclass.cpp, edspline.cpp); the real types are
 * ClassEditor (edclass.h) and SplineEditor (edspline.h). */
class ClassEditor;
extern ClassEditor theClassEditor;
class SplineEditor;
extern SplineEditor theSplineEditor;

#endif
