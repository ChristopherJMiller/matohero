/* The key a shader is cached under (names after opensagadev/saga-pc's nushaderkey.cpp,
 * written from our own assembly). */

/* The CRC-16 table (poly 0x1021), filled by Crc16TableInit at startup. */
// GLOBAL: BIONICLE 0x3532e28
unsigned int crc16_table[256];

// FUNCTION: BIONICLE 0x58e010
int Crc16(const unsigned char *data, int length) {
    int crc;

    crc = 0xffff;
    while (length > 0) {
        crc = (crc << 8 ^ crc16_table[(crc >> 8 ^ *data) & 0xff]) & 0xffff;
        data++;
        length--;
    }
    return crc;
}

// FUNCTION: BIONICLE 0x58e050
int Crc16Reverse(const unsigned char *data, int length) {
    int crc;

    data += length;
    crc = 0xffff;
    while (length > 0) {
        data--;
        crc = (crc << 8 ^ crc16_table[(crc >> 8 ^ *data) & 0xff]) & 0xffff;
        length--;
    }
    return crc;
}
