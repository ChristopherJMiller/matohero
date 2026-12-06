/* The debug-print hooks: DbgFileLine(file, line)(format, ...) records where the message comes
 * from and returns the printer that formats it ("NuError - file(line) : ", the text, a
 * newline, then the message callback). Optimized code past the engine in the exe (file name
 * ours). */

/* The file and line of the message being printed (names ours). */
// GLOBAL: BIONICLE 0x35452d8
const char *pc_dbg_file;

// GLOBAL: BIONICLE 0x35452dc
int pc_dbg_line;

/* The printers (src/stubs). */
void NuErrorPrint(const char *fmt, ...);
void NuWarningPrint(const char *fmt, ...);

/* Twin of DbgFileLine; returns the error printer (0x5c5080; used for the "Jobs Fucked"
 * report). */
// FUNCTION: BIONICLE 0x5c50f0
void (*DbgFileLine2(const char *file, int line))(const char *, ...) {
    pc_dbg_file = file;
    pc_dbg_line = line;
    return NuErrorPrint;
}

/* Returns the warning printer (0x5c5110). */
// FUNCTION: BIONICLE 0x5c5180
void (*DbgFileLine(const char *file, int line))(const char *, ...) {
    pc_dbg_file = file;
    pc_dbg_line = line;
    return NuWarningPrint;
}
