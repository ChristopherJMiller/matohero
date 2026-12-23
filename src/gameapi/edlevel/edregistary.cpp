#include "edclass.h"

extern "C" {
#include "numem.h"
#include "nustring.h"
#include "nuspecial.h"
}

/* The editor's registry (gameapi/edlevel/edregistary.cpp on the PS2): the types a class's
 * members can have, the registered classes and the members (EdRef) of each, and the
 * serialising of both and of the classes' objects through an EdStream. */

// GLOBAL: BIONICLE 0x6c7f64
EdRegistary theRegistary;

// GLOBAL: BIONICLE 0x6c7f8c
int EdType_Char;
// GLOBAL: BIONICLE 0x6c7f90
int EdType_Short;
// GLOBAL: BIONICLE 0x6c7f94
int EdType_Int;
// GLOBAL: BIONICLE 0x6c7f98
int EdType_Float;
// GLOBAL: BIONICLE 0x6c7f9c
int EdType_VuVec;
// GLOBAL: BIONICLE 0x6c7fa0
int EdType_VuMtx;
// GLOBAL: BIONICLE 0x6c7fa4
int EdType_Enumeration;
// GLOBAL: BIONICLE 0x6c7fa8
int EdType_String;
// GLOBAL: BIONICLE 0x6c7fac
int EdType_NuHSpecial;

/* The base types' serialisers. SerialiseShort, SerialiseFloat and SerialiseEnumeration have
 * SerialiseInt's body (4 bytes, even the short's), so the linker folded them into it. */

// FUNCTION: BIONICLE 0x503880
static void SerialiseVuVec(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 4, 3);
}

// FUNCTION: BIONICLE 0x5038a0
static void SerialiseVuMtx(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 4, 0x10);
}

// FUNCTION: BIONICLE 0x5038c0
static void SerialiseString(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseString((char *)Data, Size);
}

// FUNCTION: BIONICLE 0x5038e0
static void SerialiseNuHSpecial(EdStream &Stream, void *Data, int Size) {
    NUHSPECIAL *sph = (NUHSPECIAL *)Data;
    char *s;
    NUGSCN *Scene;
    char name[128];

    if (Stream.Direction == 2) {
        s = NuSpecialGetName(sph);
        Stream.SerialiseString(s, 0);
    }
    if (Stream.Direction == 1) {
        Scene = theLevelEditor.Scene;
        Stream.SerialiseString(name, 0x80);
        NuSpecialFind(Scene, sph, name, 0);
    }
}

// FUNCTION: BIONICLE 0x503970
void *EdRef::GetMemberObject(void *Object) {
    void *Addr = (char *)Object + Offset;

    if (Flags & 0x40000000) {
        Addr = *(void **)Addr;
    }
    return Addr;
}

// FUNCTION: BIONICLE 0x503990
int EdRef::GetAttributeData(void *Object, int Attr, int TypeId, void *Data, int DataSize) {
    VuMtx Mtx;

    if (Flags & Attr) {
        if ((Attr & 1) && Id == EdType_VuMtx) {
            GetMemberData(Object, EdType_VuMtx, &Mtx, 0);
            NuMemMove(Data, &Mtx.m[3][0], 0x10);
            return 1;
        }
        GetMemberData(Object, TypeId, Data, DataSize);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x503a10
int EdRef::SetAttributeData(void *Object, int Attr, int TypeId, void *Data, int DataSize) {
    VuMtx Mtx;

    if (Flags & Attr) {
        if ((Attr & 1) && Id == EdType_VuMtx) {
            GetMemberData(Object, EdType_VuMtx, &Mtx, 0);
            NuMemMove(&Mtx.m[3][0], Data, 0x10);
            SetMemberData(Object, EdType_VuMtx, &Mtx, 0);
            return 1;
        }
        SetMemberData(Object, TypeId, Data, DataSize);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x503ab0
void EdRegistary::Initialise(VARIPTR &ptr, VARIPTR &end, int nClasses, int nTypes, int nMappings) {
    MaxTypes = nTypes;
    MaxClasses = nClasses;
    MaxMappings = nMappings;
    NumTypes = 0;
    NumClasses = 0;
    NumMappings = 0;
    Types = (EdType *)((ptr.intaddr + 0xf) & ~0xf);
    ptr.intaddr = (ptr.intaddr + 0xf) & ~0xf;
    ptr.intaddr += MaxTypes * sizeof(EdType);
    memset(Types, 0, MaxTypes * sizeof(EdType));
    Classes = (EdClass *)((ptr.intaddr + 0xf) & ~0xf);
    ptr.intaddr = (ptr.intaddr + 0xf) & ~0xf;
    ptr.intaddr += MaxClasses * sizeof(EdClass);
    memset(Classes, 0, MaxClasses * sizeof(EdClass));
    Mappings = (EdMapping *)((ptr.intaddr + 0xf) & ~0xf);
    ptr.intaddr = (ptr.intaddr + 0xf) & ~0xf;
    ptr.intaddr += MaxMappings * sizeof(EdMapping);
    memset(Mappings, 0, MaxMappings * sizeof(EdMapping));
    Initialised = 1;
}

// Inlined everywhere (the PS2 has it out of line).
__inline int EdRegistary::RegisterType(char *Name, int Size, SerialiseTypeFn Serialise) {
    int id = NumTypes++;
    EdType *edtype = &Types[id];

    edtype->Name = Name;
    edtype->Size = Size;
    edtype->SerialiseObject = Serialise;
    return id;
}

// Inlined into EdRegistary::Serialise (the PS2 has it out of line).
__inline void EdType::Serialise(EdStream &Stream) {
    // STRING: BIONICLE 0x5d50d4
    if (Stream.BeginBlock("Type")) {
        Stream.SerialiseString(&Name);
        Stream.Serialise(Size);
        Stream.EndBlock();
    }
}

// FUNCTION: BIONICLE 0x503ba0
EdClass *EdRegistary::RegisterClass(char *Name, EdClassInterface *Interface, int attrib) {
    int id = NumClasses++;
    EdClass *edclass = &Classes[id];

    edclass->Name = Name;
    edclass->Iface = Interface;
    edclass->Attributes = attrib;
    return edclass;
}

// FUNCTION: BIONICLE 0x503bd0
int EdRegistary::AddMapping(char *FromName, char *ToName) {
    EdMapping *map = &Mappings[NumMappings++];

    map->FromName = FromName;
    map->ToName = ToName;
    return 1;
}

// FUNCTION: BIONICLE 0x503c00
int EdRegistary::GetTypeId(char *Name) {
    int i;

    for (i = 0; i < NumTypes; i++) {
        if (!NuStrICmp(Types[i].Name, Name)) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x503c50
int EdRegistary::GetClassId(char *Name) {
    int i;

    for (i = 0; i < NumClasses; i++) {
        if (!NuStrICmp(Classes[i].Name, Name)) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x503ca0
EdClass *EdRegistary::GetClass(char *Name) {
    int i;

    for (i = 0; i < NumClasses; i++) {
        if (!NuStrICmp(Classes[i].Name, Name)) {
            return &Classes[i];
        }
    }
    return 0;
}

// Inlined everywhere (the PS2 has it out of line).
__inline char *EdRegistary::MapName(char *Name) {
    int i;

    for (i = 0; i < NumMappings; i++) {
        if (!NuStrICmp(Mappings[i].FromName, Name)) {
            return Mappings[i].ToName;
        }
    }
    return Name;
}

// Inlined everywhere (the PS2 has it out of line).
__inline EdType *EdRegistary::GetType(int Id) {
    if (Id >= 0 && Id < NumTypes) {
        return &Types[Id];
    }
    return 0;
}

// FUNCTION: BIONICLE 0x503cf0
__inline EdClass *EdRegistary::GetClass(int Id) {
    if (Id >= 0 && Id < NumClasses) {
        return &Classes[Id];
    }
    return 0;
}

// FUNCTION: BIONICLE 0x503d10
void EdRegistary::ClassIFaceProcess(EdClass *Class, void *Object) {
    if (Class && Class->Iface) {
        Class->Iface->Process(Object);
    }
}

// FUNCTION: BIONICLE 0x503d30
void EdRegistary::ClassIFaceRender(EdClass *Class, void *Object, int Selected) {
    if (Class && Class->Iface) {
        Class->Iface->Render(Object, Selected);
    }
}

// FUNCTION: BIONICLE 0x503d60
static void SerialiseChar(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 1, 1);
}

// FUNCTION: BIONICLE 0x503d80
static void SerialiseInt(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 4, 1);
}

// Folded into SerialiseInt (0x503d80).
static void SerialiseShort(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 4, 1);
}

// Folded into SerialiseInt (0x503d80).
static void SerialiseFloat(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 4, 1);
}

// Folded into SerialiseInt (0x503d80).
static void SerialiseEnumeration(EdStream &Stream, void *Data, int Size) {
    Stream.SerialiseBuffer(Data, 4, 1);
}

// FUNCTION: BIONICLE 0x503da0
EdRef::EdRef(char *TYPE, char *NAME, int OFFSET, int SIZE, int FLAGS, EdControl *CONTROL) {
    char buff[32];
    int len;

    Flags = 0;
    len = NuStrLen(TYPE);
    if (len > 0 && TYPE[len - 1] == '*') {
        NuStrCpy(buff, TYPE);
        /* The original stores buff[len - 1] (0x503e04) before Flags (0x503e0d). */
        buff[len - 1] = 0;
        TYPE = buff;
        Flags |= 0x40000000;
    }
    Id = theRegistary.GetTypeId(TYPE);
    if (Id < 0) {
        Id = theRegistary.GetClassId(TYPE);
        Flags |= theRegistary.GetClass(Id)->Attributes | 0x80000000;
    }
    Name = NAME;
    Offset = OFFSET;
    Size = SIZE;
    Flags |= FLAGS;
    Control = CONTROL;
}

// FUNCTION: BIONICLE 0x503ea0
void EdRef::Serialise(EdStream &Stream) {
    if (Stream.Version == 0) {
        Stream.Serialise(Id);
        Stream.SerialiseString(&Name);
        Stream.Serialise(Offset);
        Stream.Serialise(Flags);
    } else {
        Stream.Serialise(Id);
        Stream.SerialiseString(&Name);
        Stream.Serialise(Offset);
        Stream.Serialise(Size);
        Stream.Serialise(Flags);
    }
}

// FUNCTION: BIONICLE 0x503f10
void EdRef::GetMemberData(void *Object, int TypeId, void *Data, int DataSize) {
    void *Addr;
    int TypeSize;

    Addr = (char *)Object + Offset;
    TypeSize = Size;
    if (TypeSize <= 0) {
        TypeSize = theRegistary.GetType(Id)->Size;
    }
    if (Flags & 0x40000000) {
        Addr = *(void **)Addr;
    }
    NuMemMove(Data, Addr, TypeSize);
}

// FUNCTION: BIONICLE 0x503f70
void EdRef::SetMemberData(void *Object, int TypeId, void *Data, int DataSize) {
    void *Addr;
    int TypeSize;

    Addr = (char *)Object + Offset;
    TypeSize = Size;
    if (TypeSize <= 0) {
        TypeSize = theRegistary.GetType(Id)->Size;
    }
    if (Flags & 0x40000000) {
        Addr = *(void **)Addr;
    }
    NuMemMove(Addr, Data, TypeSize);
}

// FUNCTION: BIONICLE 0x503fd0
void EdRegistary::RegisterBaseTypes() {
    // "Char" is 0x5dc058 (annotated in edptl.c)
    EdType_Char = RegisterType("Char", 1, SerialiseChar);
    // STRING: BIONICLE 0x5dc050
    EdType_Short = RegisterType("Short", 2, SerialiseInt);
    // STRING: BIONICLE 0x5c9dc8
    EdType_Int = RegisterType("Int", 4, SerialiseInt);
    // STRING: BIONICLE 0x5c9e14
    EdType_Float = RegisterType("Float", 4, SerialiseInt);
    // STRING: BIONICLE 0x5c9e68
    EdType_VuVec = RegisterType("VuVec", 0x10, SerialiseVuVec);
    // STRING: BIONICLE 0x5dbfc0
    EdType_VuMtx = RegisterType("VuMtx", 0x40, SerialiseVuMtx);
    // STRING: BIONICLE 0x5dc048
    EdType_Enumeration = RegisterType("Enum", 4, SerialiseInt);
    // STRING: BIONICLE 0x5dbfa4
    EdType_String = RegisterType("String", -1, SerialiseString);
    // STRING: BIONICLE 0x5dbfac
    EdType_NuHSpecial = RegisterType("NuHSpecial", 0xc, SerialiseNuHSpecial);
}

// FUNCTION: BIONICLE 0x504170
void EdClass::SerialiseObject(EdStream &Stream, void *Object) {
    EdClass *Class;
    EdType *Type;
    EdRef *Ref;
    int Size;
    char Buffer[256];

    // STRING: BIONICLE 0x5dbfb8
    if (Stream.BeginBlock("Object")) {
        for (Ref = Types.head; Ref; Ref = Ref->next) {
            if (!(Ref->Flags & 0x10000000)) {
                if (Ref->Flags & 0x80000000) {
                    Class = theRegistary.GetClass(Ref->Id);
                    Class->SerialiseObject(Stream, Ref->GetMemberObject(Object));
                } else {
                    Type = theRegistary.GetType(Ref->Id);
                    Size = Ref->Size > 0 ? Ref->Size : Type->Size;
                    if (Stream.Direction == 2) {
                        Ref->GetMemberData(Object, Ref->Id, Buffer, 0x100);
                    }
                    Type->SerialiseObject(Stream, Buffer, Size);
                    if (Stream.Direction == 1) {
                        Ref->SetMemberData(Object, Ref->Id, Buffer, 0x100);
                    }
                }
            }
        }
        Stream.EndBlock();
    }
}

// FUNCTION: BIONICLE 0x5042b0
void EdClass::CopyObject(void *ToObject, void *FromObject) {
    EdClass *Class;
    EdRef *Ref;
    void *From;
    void *To;
    char Buffer[256];

    for (Ref = Types.head; Ref; Ref = Ref->next) {
        if (Ref->Flags & 0x80000000) {
            Class = theRegistary.GetClass(Ref->Id);
            From = Ref->GetMemberObject(FromObject);
            To = Ref->GetMemberObject(ToObject);
            Class->CopyObject(To, From);
        } else {
            Ref->GetMemberData(FromObject, Ref->Id, Buffer, 0x100);
            Ref->SetMemberData(ToObject, Ref->Id, Buffer, 0x100);
        }
    }
}

// FUNCTION: BIONICLE 0x504380
__inline void EdClass::AddType(EdRef *Type) {
    Types.Append(Type);
    Attributes |= Type->Flags & 0x1fffffff;
}

// Inlined into EdClass::SerialiseObject (the PS2 has it out of line).
__inline EdRef *EdClass::FindTypeRef(char *Name, int SearchClassRefs) {
    EdClass *Class;
    EdRef *Ref;
    EdRef *TypeRef;

    for (Ref = Types.head; Ref; Ref = Ref->next) {
        if (Ref->Flags & 0x80000000) {
            if (SearchClassRefs) {
                Class = theRegistary.GetClass(Ref->Id);
                TypeRef = Class->FindTypeRef(Name, 1);
                if (TypeRef) {
                    return TypeRef;
                }
            }
        } else if (!NuStrICmp(Ref->Name, Name)) {
            return Ref;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x5043c0
EdRef *EdClass::FindTypeRef(int Flags, int SearchClassRefs) {
    EdClass *Class;
    EdRef *Ref;
    EdRef *TypeRef;

    for (Ref = Types.head; Ref; Ref = Ref->next) {
        if (Ref->Flags & 0x80000000) {
            if (SearchClassRefs) {
                Class = theRegistary.GetClass(Ref->Id);
                TypeRef = Class->FindTypeRef(Flags, 1);
                if (TypeRef) {
                    return TypeRef;
                }
            }
        } else if (Flags & Ref->Flags) {
            return Ref;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x504430
int EdClass::FindMember(EdMember *Member, void *Object, int Flags, int SearchClassRefs) {
    EdClass *Class;
    EdRef *Ref;

    for (Ref = Types.head; Ref; Ref = Ref->next) {
        if (Ref->Flags & 0x80000000) {
            if (SearchClassRefs) {
                Class = theRegistary.GetClass(Ref->Id);
                /* The original calls GetMemberObject (0x50447a) before it pushes FindMember's 1 and Flags
                 * (0x50447c, 0x50447e): a value local, not a nested argument. */
                void *RefObject = Ref->GetMemberObject(Object);
                if (Class->FindMember(Member, RefObject, Flags, 1)) {
                    return 1;
                }
            }
        } else if (Flags & Ref->Flags) {
            Member->Object = Object;
            Member->Ref = Ref;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x5044c0
void EdClass::Serialise(EdStream &Stream) {
    EdRef *Ref;
    int Count;
    int i;

    // STRING: BIONICLE 0x5dc060
    if (Stream.BeginBlock("Class")) {
        Stream.SerialiseString(&Name);
        if (Stream.Version == 0) {
            int Version;
            Stream.Serialise(Version);
        }
        if (Stream.Direction == 2) {
            Count = Types.m_count;
            Stream.Serialise(Count);
            for (Ref = Types.head; Ref; Ref = Ref->next) {
                Ref->Serialise(Stream);
            }
        }
        if (Stream.Direction == 1) {
            if (Stream.Version < 3) {
                Stream.Serialise(Count);
                for (i = 0; i < Count; i++) {
                    Ref = new (Stream.TempMem) EdRef;
                    Ref->Serialise(Stream);
                    AddType(Ref);
                }
            }
            Stream.Serialise(Count);
            for (i = 0; i < Count; i++) {
                Ref = new (Stream.TempMem) EdRef;
                Ref->Serialise(Stream);
                AddType(Ref);
            }
        }
        Stream.EndBlock();
    }
}

// FUNCTION: BIONICLE 0x504690
void EdClass::SerialiseObject(EdStream &Stream, void *Object, EdClass *FileClass, EdRegistary *FileRegistary) {
    EdClass *Class;
    EdClass *OtherClass;
    EdType *Type;
    EdType *OtherType;
    EdRef *Ref;
    EdRef *FileRef;
    void *member;
    int Size;
    char Buffer[256];

    if (Stream.BeginBlock("Object")) {
        for (FileRef = FileClass->Types.head; FileRef; FileRef = FileRef->next) {
            Ref = FindTypeRef(FileRef->Name, 0);
            if (Ref) {
                if (!(Ref->Flags & 0x10000000)) {
                    if (Ref->Flags & 0x80000000) {
                        OtherClass = FileRegistary->GetClass(FileRef->Id);
                        Class = theRegistary.GetClass(Ref->Id);
                        member = Ref->GetMemberObject(Object);
                        Class->SerialiseObject(Stream, member, OtherClass, FileRegistary);
                    } else {
                        Type = theRegistary.GetType(Ref->Id);
                        Size = Ref->Size > 0 ? Ref->Size : Type->Size;
                        if (Stream.Direction == 2) {
                            Ref->GetMemberData(Object, Ref->Id, Buffer, 0x100);
                        }
                        Type->SerialiseObject(Stream, Buffer, Size);
                        if (Stream.Direction == 1) {
                            Ref->SetMemberData(Object, Ref->Id, Buffer, 0x100);
                        }
                    }
                }
            } else {
                OtherType = FileRegistary->GetType(FileRef->Id);
                Size = FileRef->Size > 0 ? FileRef->Size : OtherType->Size;
                Stream.Eat(Size, 1);
            }
        }
        Stream.EndBlock();
    }
}

// FUNCTION: BIONICLE 0x504890
void EdRegistary::Serialise(EdStream &Stream) {
    int i;

    // STRING: BIONICLE 0x5dc074
    if (Stream.BeginBlock("TypeList")) {
        Stream.Serialise(NumTypes);
        for (i = 0; i < NumTypes; i++) {
            Types[i].Serialise(Stream);
        }
        Stream.EndBlock();
    }
    // STRING: BIONICLE 0x5dc068
    if (Stream.BeginBlock("ClassList")) {
        Stream.Serialise(NumClasses);
        for (i = 0; i < NumClasses; i++) {
            Classes[i].Serialise(Stream);
        }
        Stream.EndBlock();
    }
}

// FUNCTION: BIONICLE 0x504990
void EdRegistary::SerialiseObjects(EdStream &Stream, EdRegistary *FileRegistary) {
    EdClass *FileClass;
    EdClass *RealClass;
    int Count;
    int ClassId;
    int ObjectId;
    void *Object;
    char *Name;
    int i;

    if (Stream.Direction == 2) {
        for (ClassId = 0; ClassId < NumClasses; ClassId++) {
            // STRING: BIONICLE 0x5dc080
            Stream.BeginBlock("ObjectList");
            Count = Classes[ClassId].Iface->GetNumObjects();
            Stream.Serialise(Count);
            Object = Classes[ClassId].Iface->GetNextObject(0);
            while (Object) {
                Classes[ClassId].SerialiseObject(Stream, Object);
                Object = Classes[ClassId].Iface->GetNextObject(Object);
            }
            Stream.EndBlock();
        }
    }
    if (Stream.Direction == 1) {
        for (ClassId = 0; ClassId < FileRegistary->NumClasses; ClassId++) {
            if (Stream.BeginBlock("ObjectList")) {
                FileClass = FileRegistary->GetClass(ClassId);
                Name = FileClass->Name;
                for (i = 0; i < NumMappings; i++) {
                    if (!NuStrICmp(Mappings[i].FromName, Name)) {
                        Name = Mappings[i].ToName;
                        break;
                    }
                }
                RealClass = GetClass(Name);
                if (RealClass) {
                    Stream.Serialise(Count);
                    for (ObjectId = 0; ObjectId < Count; ObjectId++) {
                        Object = Classes[ClassId].Iface->CreateObject();
                        RealClass->SerialiseObject(Stream, Object, FileClass, FileRegistary);
                    }
                }
                Stream.EndBlock();
            }
        }
    }
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
static void (EdClass::*const bh_keep_AddType)(EdRef *) __attribute__((used)) = &EdClass::AddType;
static EdClass *(EdRegistary::*const bh_keep_GetClass)(int) __attribute__((used)) = &EdRegistary::GetClass;
#endif
