#include "nutrig.h"
#include "nuvec.h"

/* The display's gamma table and a vector the PC layer clears: optimized code past the engine
 * in the exe (file name ours). */

/* Fills a 256-entry table with i^gamma scaled so 255 maps to 255 * brightness, clamped to
 * 255. */
// FUNCTION: BIONICLE 0x5c4fe0
void NuBuildGammaTable(float gamma, float brightness, unsigned char *table) {
    float scale;
    float v;
    int i;

    scale = brightness * 255.0f / NuPowFast(255.0f, gamma);
    for (i = 0; i < 256; i++) {
        v = NuPowFast((float)i, gamma) * scale;
        if (v > 255.0f) {
            v = 255.0f;
        }
        table[i] = (unsigned char)(int)v;
    }
}

/* Three words the PC layer clears at start-up: (0, -1, 0), a direction (name ours). */
// GLOBAL: BIONICLE 0x3544e6c
NUVEC pc_unk_3544e6c;

// FUNCTION: BIONICLE 0x5c5060
void PCInitUnknown5c5060(void) {
    pc_unk_3544e6c.x = 0.0f;
    pc_unk_3544e6c.y = -1.0f;
    pc_unk_3544e6c.z = 0.0f;
}
