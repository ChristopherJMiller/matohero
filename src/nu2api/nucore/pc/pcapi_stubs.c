/* PC platform layer functions the engine core calls, not decompiled yet. The PC layer has
 * no surviving names: these names are ours, from what the code does. */

// GLOBAL: BIONICLE 0x6189d8
int pc_app_active = 1;

/* A PC device flag; with it set, materials with fxid 0x90 also go to the fx item list
 * (name ours). */
#pragma bss_seg(".bhf$db0") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513db0
int pc_unknown_3513db0;
#pragma bss_seg()

/* PC render flags; materials only cull with bit 3 set while their cull option is on
 * (name ours). */
// GLOBAL: BIONICLE 0x34b6cdc
int pc_render_flags;

/* Lets the renderer draw while the app is inactive (name ours). */
// GLOBAL: BIONICLE 0x34d7610
int pc_render_inactive;


