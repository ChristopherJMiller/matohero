#include "gui/guimaker/guimaker.h"

/* The exe-wide `ret 4` the linker folded many empty functions into; here GUIMaker::LoadDataSet's
 * call after the script is parsed (an empty function on PC). Out of line so the caller keeps its call. */
// FUNCTION: BIONICLE 0x5292e0
void GUIMaker::DataSetLoaded(int set) {
}
