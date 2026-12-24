BIONICLE Heroes (PC, 2006) for Linux, i686: a source port of the decompiled game
==============================================================================

This folder has the game's program, not its data. You need the PC game installed (on Windows, or under Wine):
its folder holds bionicle.dat, Audio and Movies.

    ./bionicle-heroes "/path/to/BIONICLE Heroes"     the first time (the folder is remembered)
    ./bionicle-heroes                                 afterwards

Your saves, settings (nuconfig.txt) and controller mappings (Mappings.dat) are kept in
~/.local/share/EIDOS/BIONICLE Heroes/ (or $XDG_DATA_HOME/EIDOS/BIONICLE Heroes/), with the same files and
layout as %LOCALAPPDATA%\EIDOS\BIONICLE Heroes\ on Windows: copy the savegame_N folders across either way. On the
first run the game picks the best shader version your graphics driver offers and writes nuconfig.txt; change
the resolution, shader version and the rest in Options > Video as on Windows.

Controllers: any pad SDL knows as a gamepad plays as an Xbox 360 pad (XInput; up to four), and other joysticks
as DirectInput joysticks, which the controls menu can bind. They can be plugged in while the game runs.

What the system needs (the 32-bit versions; a 64-bit system with Steam installed usually has them):
- glibc 2.31 or later (Debian 11, Ubuntu 20.04, Steam's "sniper" runtime and newer),
- the Vulkan loader (libvulkan.so.1) and a 32-bit Vulkan 1.3 driver with the features DXVK 3.2 asks for:
  NVIDIA's, or Mesa's radv or anv (Vulkan 1.3 since Mesa 22.0; not tried), or Mesa's software lavapipe from
  Mesa 25.0 (Debian 13, Ubuntu 24.04; Debian 12's 22.3 is refused). Debian 11's Mesa 20.3 and Ubuntu 20.04's
  21.2 have no Vulkan 1.3 driver. Without one the game stops at start-up and the launcher says so (DXVK's log:
  ~/.cache/bionicle-heroes/bionicle_d3d9.log),
- libX11, libXext and libXi (SDL's X11 video), and for sound PipeWire, PulseAudio or ALSA's library.

Environment: BH_GAME_DIR (the game folder), BH_USER_DIR (instead of the XDG folder), BH_WINDOWED=1 (a window
instead of full screen), DXVK_HUD and the other DXVK settings. Licences and sources: licenses/.
