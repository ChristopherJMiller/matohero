#include "aisys.h"
#include "folded.h"

/* PS2: gameapi/ai/aisys/aidraw.c. The AI editor's debug lines, culled by distance from the
 * editor camera. On PC the lines go to the empty folded function, and only
 * AiRndrLine3dDbg is left: AiRndrLine3d and SetAiRndrCullDistance were unused and dropped,
 * so the cull distance stays 0. */

// GLOBAL: BIONICLE 0x6c89b8
static float AiRndrCullDistance;

// GLOBAL: BIONICLE 0x6c89bc
static float AiRndrCullDistanceSqr;

/* Draws a debug line if its first end is within the cull distance of the editor camera
 * (or there's no cull distance). The second test repeats the first, on PS2 too: the
 * squared distance to the second end is computed there but never used. */
// FUNCTION: BIONICLE 0x521320
void AiRndrLine3dDbg(float x0, float y0, float z0, float x1, float y1, float z1, unsigned int colour) {
    _VUVEC dv;
    _VUVEC campos;
    float fMagSqr;

    if (AiRndrCullDistance > 0.0f) {
        campos.v = aieditor->cam_pos;
        dv.x = campos.x - x0;
        dv.y = campos.y - y0;
        dv.z = campos.z - z0;
        fMagSqr = dv.y * dv.y + (dv.z * dv.z + dv.x * dv.x);
        if (fMagSqr < AiRndrCullDistanceSqr || fMagSqr < AiRndrCullDistanceSqr) {
            NuRndrLine3dDbg(x0, y0, z0, x1, y1, z1, colour);
        }
    } else {
        NuRndrLine3dDbg(x0, y0, z0, x1, y1, z1, colour);
    }
}
