#include "edbase.h"

extern "C" {
#include "nufile.h"
}
#include "edcontrol.h"

/* The editors' base class (gameapi/edlevel/edbase.cpp on the PS2) and the level editor's
 * settings (edsettings.cpp): the helpers the editors write and read their blocks with. A
 * block is its type, a size patched in when it ends, and two spare words. */

// GLOBAL: BIONICLE 0x968a40
int BaseEditor::blockStart[8];

// GLOBAL: BIONICLE 0x968a60
int BaseEditor::blockDepth;

// FUNCTION: BIONICLE 0x5352e0
BaseEditor::~BaseEditor() {
}

// FUNCTION: BIONICLE 0x536420
EditorSettings::EditorSettings() {
    Range = 1.0f;
    SnapTerrain = 1;
}

// FUNCTION: BIONICLE 0x536440
void EditorSettings::AddMenuItems(EDUIMENU *menu) {
    // STRING: BIONICLE 0x5dff78
    eduiMenuAddItem(menu, eduiItemSliderCreate((unsigned int)&Range, &EdLevelAttr, 0, cbEdLevelSetSliderFloat, 1.0f, 50.0f, Range, "Cursor Radius"));
    // STRING: BIONICLE 0x5dff68
    eduiMenuAddItem(menu, eduiItemCheckCreate((unsigned int)&SnapTerrain, &EdLevelAttr, SnapTerrain, 0, cbEdLevelToggleInt, "Snap Terrain"));
    edui_last_item->highlight = SnapTerrain;
}

// FUNCTION: BIONICLE 0x5364c0
void EditorSettings::Serialise(EdStream &Stream) {
    Stream.Serialise(Range);
    Stream.Serialise(SnapTerrain);
}

// FUNCTION: BIONICLE 0x5364f0
void BaseEditor::Initialise(VARIPTR &mem, VARIPTR &end, int editmode) {
    EditMode = editmode;
}

// FUNCTION: BIONICLE 0x536500
void BaseEditor::WriteBeginBlock(NUFILE fh, int type) {
    blockStart[blockDepth++] = NuFilePos(fh);
    NuFileWriteInt(fh, type);
    NuFileWriteInt(fh, 0);
    NuFileWriteInt(fh, 0);
    NuFileWriteInt(fh, 0);
}

// FUNCTION: BIONICLE 0x536550
void BaseEditor::WriteEndBlock(NUFILE fh) {
    int pos;

    blockDepth--;
    NuFileAlign(fh, 0xf);
    pos = NuFilePos(fh);
    NuFileSeek(fh, blockStart[blockDepth] + 4, 0);
    NuFileWriteInt(fh, pos - blockStart[blockDepth]);
    NuFileSeek(fh, pos, 0);
}

// FUNCTION: BIONICLE 0x5365c0
void BaseEditor::WriteMetaData(NUFILE fh, int size, int count, int exdata) {
    NuFileWriteInt(fh, 1);
    NuFileWriteInt(fh, size);
    NuFileWriteInt(fh, count);
    NuFileWriteInt(fh, exdata);
}

// FUNCTION: BIONICLE 0x536600
void BaseEditor::ReadBuffer(void **buf, void *data, int size) {
    if (EditMode) {
        memcpy(*buf, data, size);
    } else {
        *buf = data;
    }
}
