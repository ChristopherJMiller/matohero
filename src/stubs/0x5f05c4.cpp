#include "shadercompiler.h"

#ifdef __clang__
/* Types 11 to 14 (sampler and sampler2D, sampler3D, samplerCUBE, hook: shader_parser.cpp) have no entry: the
 * original reads the .rdata after the table, the strings "defined" and "INDEX" (constant). The port builds give
 * them those bytes, as numbers (docs/linux.md 1.29). */
#define SHADER_TYPE_ORDER_PAST , 0x69666564, 0x0064656e, 0x45444e49, 0x58
#else
#define SHADER_TYPE_ORDER_PAST
#endif

/* How many registers each shader type takes (read-only data in the original). */
// GLOBAL: BIONICLE 0x5f05c4
int shader_type_order[] = {-1, 1, 1, 2, 3, 4, 9, 16, 1, 1, -1 SHADER_TYPE_ORDER_PAST};
