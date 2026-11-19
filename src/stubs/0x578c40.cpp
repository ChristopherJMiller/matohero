#include <windows.h>

/* Whether a product GUID is an XInput device: Microsoft's IsXInputDevice sample (WMI
 * Win32_PNPEntity, "IG_" in the device ID); needs wbemidl.h and the __uuidof GUIDs. */
// STUB: BIONICLE 0x578c40
extern "C" BOOL IsXInputProduct(const GUID *product) {
    return FALSE;
}
