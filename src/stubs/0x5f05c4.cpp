#include "shadercompiler.h"

/* How many registers each shader type takes (read-only data in the original). */
// GLOBAL: BIONICLE 0x5f05c4
int shader_type_order[11] = {-1, 1, 1, 2, 3, 4, 9, 16, 1, 1, -1};
