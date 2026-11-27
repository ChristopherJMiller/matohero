#include "edlevel/edobject.h"
#include "edlevel/edclassiface.h"

extern "C" {
#include "nustring.h"
}

/* The editor's object classes by name (PS2: edlevel/edobject.cpp). */

// FUNCTION: BIONICLE 0x5031a0
void EditorObjectHelper::AddObjectType(char *Name, EdClassInterface *Helper) {
    int i;

    i = NumHelpers++;
    Names[i] = Name;
    Helpers[i] = Helper;
}

// FUNCTION: BIONICLE 0x5031d0
EditorObject *EditorObjectHelper::FindObject(char *Name) {
    int i;
    EdClassInterface *helper;
    EditorObject *obj;

    for (i = 0; i < NumHelpers; i++) {
        helper = Helpers[i];
        for (obj = (EditorObject *)helper->GetNextObject(NULL); obj != NULL; obj = (EditorObject *)helper->GetNextObject(obj)) {
            if (NuStrICmp(obj->GetName(), Name) == 0) {
                return obj;
            }
        }
    }
    return NULL;
}

// GLOBAL: BIONICLE 0x6c7ee0
EditorObjectHelper theEditorObjectHelper;
