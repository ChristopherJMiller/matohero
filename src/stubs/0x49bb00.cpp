#include "profile.h"

extern "C" void PCWriteNuConfig(void);

// FUNCTION: BIONICLE 0x49bb00
void Profile::WriteNuConfig() {
    PCWriteNuConfig();
}
