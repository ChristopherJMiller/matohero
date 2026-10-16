/* PC platform layer functions the engine core calls, not decompiled yet. The PC layer has
 * no surviving names: these names are ours, from what the code does. */

// GLOBAL: BIONICLE 0x6189d8
int pc_app_active;

/* A PC device flag; with it set, materials with fxid 0x90 also go to the fx item list
 * (name ours). */
// GLOBAL: BIONICLE 0x3513db0
int pc_unknown_3513db0;

/* PC render flags; materials only cull with bit 3 set while their cull option is on
 * (name ours). */
// GLOBAL: BIONICLE 0x34b6cdc
int pc_render_flags;

/* Lets the renderer draw while the app is inactive (name ours). */
// GLOBAL: BIONICLE 0x34d7610
int pc_render_inactive;

/* Sets the vertex declaration of a VTXDCLTYPE (name ours). */
// STUB: BIONICLE 0x57de30
void PCSetVertexDeclaration(int type) {
}

// STUB: BIONICLE 0x57b940
void PCFrameLock(void) {
}

// STUB: BIONICLE 0x57b960
void PCFrameUnlock(void) {
}

// STUB: BIONICLE 0x573030
void PCSoundPause(void) {
}

// STUB: BIONICLE 0x5717b0
void PCSoundResume(void) {
}

// STUB: BIONICLE 0x57b490
int PCProcessMessages(void) {
    return 0;
}

// STUB: BIONICLE 0x57dd80
void PCCheckDevice(void) {
}

/* Writes the PC save folder (under the user's application data, created if missing) to
 * path (name ours). */
// STUB: BIONICLE 0x57b6b0
void PCGetSaveFolder(char *path) {
}

/* Before a movie: stops the music and stream channels if asked and waits for them
 * (name ours). */
// STUB: BIONICLE 0x572fb0
void PCFmvBegin(int stopstreams) {
}

/* After a movie (name ours). */
// STUB: BIONICLE 0x57a630
void PCFmvEnd(void) {
}

/* The index d3dGetDevice takes (name ours). */
// STUB: BIONICLE 0x572360
int PCGetDeviceIndex(void) {
    return 0;
}

/* The Direct3D device (name ours). */
// STUB: BIONICLE 0x580b00
void *d3dGetDevice(int index) {
    return 0;
}

/* The IDirect3D9 object (name ours). */
// GLOBAL: BIONICLE 0x3513528
void *pc_d3d;
