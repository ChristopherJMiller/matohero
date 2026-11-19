#ifndef EDFILE_H
#define EDFILE_H

#include "nufile.h"
#include "numath.h"
#include "folded.h"

extern int edfile_handle;
extern int edfile_write_flag;
extern int edfile_readwrongendianess;

void EdFileSetMedia(int media);
void EdFileSetPakFile(void *pakfile);
void EdFileFillBuffer(void);
int EdFileOpen(char *name, NUFILEMODE mode);
void EdFileFlushBuffer(void);
int EdFileClose(void);
void EdFileWrite(void *data, int size);
void EdFileWriteFloat(float data);
void EdFileWriteInt(int data);
void EdFileWriteShort(short data);
void EdFileWriteChar(char data);
void EdFileWriteNuVec(NUVEC *data);
void EdFileRead(void *data, int size);
float EdFileReadFloat(void);
int EdFileReadInt(void);
short EdFileReadShort(void);
char EdFileReadChar(void);
int EdFileBackup(char *fname, char *bname);

/* The PC linker folded each unsigned writer into its signed twin (same code) and the
 * endianness setter into the engine's empty function. Callers use the PS2 names, which
 * keep their argument conversions (zero-extending for the unsigned writers). */
#define EdFileWriteUnsignedShort ((void (*)(unsigned short))EdFileWriteShort)
#define EdFileWriteUnsignedChar ((void (*)(unsigned char))EdFileWriteChar)
#define EdFileWriteUnsignedInt EdFileWriteInt
#define EdFileSetReadWrongEndianess NuEmptyFolded

#endif
