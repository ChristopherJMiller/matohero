/* Added to lld's default linker script for the Linux build (cmake/linux.cmake): the sections that
 * give the one-element pools and PCInitGraphicsCaps's feature block their run-time layout
 * (tools/pools.py), sorted by name as link.exe sorts grouped sections: each pool's head (.bhp$NNa,
 * from the source's #pragma bss_seg) is followed by its reserved rest (.bhp$NNb), and the block's
 * globals (.bhf$<address>) are laid out in the original's order with the fillers between them.
 * NOLOAD: all zero (the heads' sections are PROGBITS on ELF, the rests NOBITS). */
SECTIONS
{
  .bhp (NOLOAD) : ALIGN(16) { *(SORT_BY_NAME(.bhp$*)) }
  .bhf (NOLOAD) : ALIGN(16) { *(SORT_BY_NAME(.bhf$*)) }
}
INSERT AFTER .bss;
