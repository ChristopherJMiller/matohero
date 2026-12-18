#include "nufile.h"

/* RNC ("PP") unpacker: loads a Pack-Pack (RNC method 1) compressed file and
 * expands it in place. Based on the Crash Bandicoot: The Wrath of Cortex PS2
 * decompilation (denzi-gh/crashwoc-decomp-ps2, GPL-3.0); names and locals from
 * the BIONICLE PS2 prototype. */

#define RNC_ID 0x02434E52

#define SWAP32(x) (((x) >> 24) | (((x) & 0xFF0000) >> 8) | (((x) & 0xFF00) << 8) | ((x) << 24))

#define NEXTBIT() BITBUF.l += BITBUF.l; EXT.l = BITBUF.l >> 8; EXT.l &= 1
#define REFILL() BITBUF.l = *INPUT.bP++; BITBUF.l <<= 1; BITBUF.l += EXT.l; EXT.l = BITBUF.l >> 8; EXT.l &= 1
#define GETBIT(refill) NEXTBIT(); BITBUF.l &= 0xFF; if (BITBUF.l == 0) goto refill

typedef union REG {
    int L;
    unsigned char b;
    unsigned short h;
    unsigned int l;
    unsigned char *bP;
    unsigned short *hP;
    unsigned int *lP;
} REG;

typedef struct RNCHDR {
    unsigned int type_hdr;
    unsigned int ulen;
    unsigned int plen;
} RNCHDR;

/* Expands the RNC image at paddr (its 18-byte header first) into waddr. A C rendering of
 * the 68000 unpacker: each REG is one of its registers. */
// FUNCTION: BIONICLE 0x56d320
void NuPPUnpack(char *paddr, char *waddr) {
    REG TEMP;
    REG EXT;
    REG POSTOP;
    REG BITBUF;
    REG LEN;
    REG POS;
    REG XD0;
    REG XD1;
    REG XA0;
    REG XSP;
    REG INPUT;
    REG OUTPUT;
    unsigned char work[132];

    XA0.bP = (unsigned char *)paddr;
    OUTPUT.bP = (unsigned char *)waddr;
    XA0.bP += 4;
    /* The header's first word goes on the work stack under a 0 count, which the loop at
     * the end pops. The count is always 0, so MSVC drops the loop and the header store.
     * The original keeps the 0 store (lea eax, [esp+0x8e]; mov word ptr [eax], 0 at
     * 0x56d33e) and so `work` and the cookie: the stack pointer is moved as an integer
     * (`XSP.l -= 2`, the 68000's subq), which hides where it points; `*--XSP.hP = 0` is
     * dropped as a dead store into `work`. */
    XSP.bP = work + 128;
    XD0.l = XA0.bP[0];
    XD1.l = XA0.bP[1];
    TEMP.l = XA0.bP[2];
    EXT.l = XA0.bP[3];
    XD0.l <<= 24;
    XD1.l <<= 16;
    TEMP.l <<= 8;
    XD0.l |= XD1.l;
    XD0.l |= TEMP.l;
    XD0.l |= EXT.l;
    *XSP.lP = XD0.l;
    XSP.l -= 2;
    *XSP.hP = 0;
    INPUT.bP = XA0.bP + 14;
    EXT.l = 1;
    REFILL();
    BITBUF.l += BITBUF.l;
    goto next;

refill1:
    REFILL();
    goto back1;
refill2:
    REFILL();
    goto back2;
refill3:
    REFILL();
    goto back3;
refill4:
    REFILL();
    goto back4;
refill5:
    REFILL();
    goto back5;
refill6:
    REFILL();
    goto back6;
refill7:
    REFILL();
    goto back7;
refill8:
    REFILL();
    goto back8;

raw3:
    LEN.l = 3;
raw:
    GETBIT(refill1);
back1:
    POS.l <<= 1;
    POS.l += EXT.l;
    if ((int)--LEN.l >= 0) goto raw;
    POS.l += 2;
    do {
        OUTPUT.bP[0] = INPUT.bP[0];
        OUTPUT.bP[1] = INPUT.bP[1];
        OUTPUT.bP[2] = INPUT.bP[2];
        OUTPUT.bP[3] = INPUT.bP[3];
        INPUT.bP += 4;
        OUTPUT.bP += 4;
    } while ((int)--POS.l >= 0);
    goto next;

getlen:
    GETBIT(refill2);
back2:
    LEN.l <<= 1;
    LEN.l += EXT.l;
    GETBIT(refill3);
back3:
    if (!EXT.l) goto getoffs_hi;
    LEN.l--;
    GETBIT(refill4);
back4:
    LEN.l <<= 1;
    LEN.l += EXT.l;
    if (LEN.l - 9 == 0) goto raw3;
getoffs_hi:
    GETBIT(refill5);
back5:
    if (!EXT.l) goto getoffs;
    GETBIT(refill6);
back6:
    POS.l <<= 1;
    POS.l += EXT.l;
    GETBIT(refill7);
back7:
    if (EXT.l) goto bigoffs;
    if (POS.l != 0) goto swap;
    POS.l = 1;
getoffs_lo:
    GETBIT(refill8);
back8:
    POS.l <<= 1;
    POS.l += EXT.l;
swap:
    TEMP.l = (POS.l << 8) & 0xFF00;
    POS.l >>= 8;
    POS.l |= TEMP.l;
getoffs:
    TEMP.l = POS.l & 0xFF00;
    EXT.l = LEN.l & 1;
    POS.l = *INPUT.bP++;
    POS.l |= TEMP.l;
    LEN.l >>= 1;
    POSTOP.bP = OUTPUT.bP - POS.l;
    POSTOP.bP--;
    if (EXT.l) {
        *OUTPUT.bP++ = *POSTOP.bP++;
    }
    LEN.l--;
    if (POS.l == 0) {
        POS.l = *POSTOP.bP;
        do {
            OUTPUT.bP[0] = POS.l;
            OUTPUT.bP[1] = POS.l;
            OUTPUT.bP += 2;
        } while ((int)--LEN.l >= 0);
        goto next;
    }
pairs:
    TEMP.l = POSTOP.bP[1];
    OUTPUT.bP[1] = TEMP.l;
    OUTPUT.bP[0] = POSTOP.bP[0];
    POSTOP.bP += 2;
    OUTPUT.bP += 2;
    if ((int)--LEN.l >= 0) goto pairs;
    goto next;

refill0:
    REFILL();
    if (EXT.l) goto copy;
literal:
    TEMP.l = *INPUT.bP++;
    *OUTPUT.bP++ = TEMP.l;
next:
    NEXTBIT();
    if (!EXT.l) {
        TEMP.l = *INPUT.bP++;
        *OUTPUT.bP++ = TEMP.l;
        NEXTBIT();
        if (!EXT.l) goto literal;
    }
    BITBUF.l &= 0xFF;
    if (BITBUF.l == 0) goto refill0;
copy:
    LEN.l = 2;
    POS.l = 0;
    GETBIT(refill9);
back9:
    if (!EXT.l) goto getlen;
    GETBIT(refill10);
back10:
    if (!EXT.l) goto getoffs;
    LEN.l = 3;
    GETBIT(refill11);
back11:
    if (!EXT.l) goto getoffs_hi;
    LEN.l = *INPUT.bP++;
    if (LEN.l == 0) goto chunkend;
    LEN.l += 8;
    goto getoffs_hi;
bigoffs:
    GETBIT(refill12);
back12:
    POS.l <<= 1;
    POS.l += EXT.l;
    POS.l |= 4;
    GETBIT(refill13);
back13:
    if (EXT.l) goto swap;
    goto getoffs_lo;

refill9:
    REFILL();
    goto back9;
refill10:
    REFILL();
    goto back10;
refill11:
    REFILL();
    goto back11;
refill12:
    REFILL();
    goto back12;
refill13:
    REFILL();
    goto back13;

chunkend:
    NEXTBIT();
    BITBUF.l &= 0xFF;
    if (BITBUF.l == 0) {
        REFILL();
    }
    if (EXT.l) goto next;
    for (XD0.l = *XSP.hP++; XD0.l != 0; XD0.l--) {
        XD1.l = *XSP.hP++;
        *OUTPUT.bP++ = XD1.b;
    }
}

/* Loads a file into mem, unpacking it if it carries an RNC header; returns
 * the unpacked size. */
// FUNCTION: BIONICLE 0x56d6b0
int NuPPLoadBuffer(NUFILE fh, void *mem, int buffsize) {
    RNCHDR hdr;
    int rv;
    int errval;
    char *loadaddr;

    do {
        if (NuFileSeek(fh, 0, 0) < 0) {
            while (NuFileSeek(fh, 0, 0) < 0) {
            }
        }
        errval = NuFileRead(fh, &hdr, sizeof(hdr));
    } while (errval < 0);

    if (hdr.type_hdr == RNC_ID) {
        hdr.ulen = SWAP32(hdr.ulen);
        hdr.plen = SWAP32(hdr.plen) + 0x12;
        loadaddr = (char *)mem + hdr.ulen - hdr.plen + 0x100;
        do {
            if (NuFileSeek(fh, 4, 0) < 0) {
                while (NuFileSeek(fh, 4, 0) < 0) {
                }
            }
            errval = NuFileRead(fh, loadaddr, hdr.plen - 4);
        } while (errval < 0);
        NuPPUnpack(loadaddr - 4, (char *)mem);
        return hdr.ulen;
    }
    rv = NuFileOpenSize(fh);
    do {
        if (NuFileSeek(fh, 0, 0) < 0) {
            while (NuFileSeek(fh, 0, 0) < 0) {
            }
        }
        errval = NuFileRead(fh, mem, rv);
    } while (errval < 0);
    return rv;
}
