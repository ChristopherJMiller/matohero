/* dinput8.lib's c_dfDIMouse (linked into the exe): the DirectInput data format for DIMOUSESTATE, as the
 * DirectX SDK's library defines it (values from the original). */
typedef struct {
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} DIGUID;

typedef struct {
    const DIGUID *pguid;
    unsigned long dwOfs;
    unsigned long dwType;
    unsigned long dwFlags;
} DIOBJDATAFORMAT;

typedef struct {
    unsigned long dwSize;
    unsigned long dwObjSize;
    unsigned long dwFlags;
    unsigned long dwDataSize;
    unsigned long dwNumObjs;
    const DIOBJDATAFORMAT *rgodf;
} DIDATAFMT;

static const DIGUID GUID_XAxis = { 0xa36d02e0, 0xc9f3, 0x11cf, { 0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };
static const DIGUID GUID_YAxis = { 0xa36d02e1, 0xc9f3, 0x11cf, { 0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };
static const DIGUID GUID_ZAxis = { 0xa36d02e2, 0xc9f3, 0x11cf, { 0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };

static const DIOBJDATAFORMAT c_rgodfDIMouse[7] = {
    { &GUID_XAxis, 0x0, 0xffff03, 0x0 },
    { &GUID_YAxis, 0x4, 0xffff03, 0x0 },
    { &GUID_ZAxis, 0x8, 0x80ffff03, 0x0 },
    { 0, 0xc, 0xffff0c, 0x0 },
    { 0, 0xd, 0xffff0c, 0x0 },
    { 0, 0xe, 0x80ffff0c, 0x0 },
    { 0, 0xf, 0x80ffff0c, 0x0 },
};

// GLOBAL: BIONICLE 0x5eb1f4
const DIDATAFMT c_dfDIMouse = { 0x18, 0x10, 0x2, 0x10, 0x7, c_rgodfDIMouse };
