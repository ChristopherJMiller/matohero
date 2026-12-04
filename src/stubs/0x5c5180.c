/* The PS2 debug-print hook: records the file and line, returns the printer (0x5c5110, a
 * printf-style function; the PC build never emits the text). Called as `Fn(file, line)(fmt,
 * ...)`. 0x5c50f0 is the twin (printer 0x5c5080). */
// STUB: BIONICLE 0x5c5180
void (*DbgFileLine(const char *file, int line))(const char *, ...) {
    return 0;
}
