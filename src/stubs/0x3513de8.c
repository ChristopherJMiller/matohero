#pragma bss_seg(".bhf$de8") /* the feature block PCInitGraphicsCaps clears, in the original's order */
#ifdef __clang__
/* clang applies #pragma bss_seg to C++ variables only (from C++11), never to C's: the
 * section by attribute. */
__attribute__((section(".bhf$de8"))) int pc_unknown_3513de8;
#else
// GLOBAL: BIONICLE 0x3513de8
int pc_unknown_3513de8;
#endif
#pragma bss_seg()
