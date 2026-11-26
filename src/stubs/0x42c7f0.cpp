// The editor's shootable list (PS2: EdShootableHelper, Bionicle.ps2/editor.o).
struct EdShootableHelper {
    void *vtbl;
    char *First;
    char pad[8];
    void *GetNextObject(void *Prev);
};

// STUB: BIONICLE 0x42c7f0
void *EdShootableHelper::GetNextObject(void *Prev) {
    if (Prev == 0) {
        return First;
    }
    return *(void **)((char *)Prev + 400);
}
