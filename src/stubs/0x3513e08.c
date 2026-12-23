#pragma bss_seg(".bhf$e08") /* the feature block PCInitGraphicsCaps clears, in the original's order */
#ifdef __clang__
/* clang applies #pragma bss_seg to C++ variables only (from C++11), never to C's: the
 * section by attribute. */
__attribute__((section(".bhf$e08"))) int pc_unknown_3513e08;
#else
// GLOBAL: BIONICLE 0x3513e08
int pc_unknown_3513e08;
#endif
#pragma bss_seg()
