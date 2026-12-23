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
- glibc 2.44 or later (for now: the build's own),
- the Vulkan loader (libvulkan.so.1) and a 32-bit Vulkan driver (Mesa's radv, anv or lavapipe, or NVIDIA's),
  Vulkan 1.3 with the extensions DXVK 3.2 asks for,
- libX11, libXext and libXi (SDL's X11 video), and for sound PipeWire, PulseAudio or ALSA's library.

Environment: BH_GAME_DIR (the game folder), BH_USER_DIR (instead of the XDG folder), BH_WINDOWED=1 (a window
instead of full screen), DXVK_HUD and the other DXVK settings. Licences and sources: licenses/.
