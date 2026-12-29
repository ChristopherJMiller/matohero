BIONICLE Heroes (PC, 2006) for Linux: a source port of the decompiled game
==========================================================================

This folder has the game's program, not its data. bionicle-heroes-linux-i686 is the 32-bit build,
bionicle-heroes-linux-x86_64 the 64-bit one: they play the same; pick the one your graphics driver has (below).
The data come from your copy of the PC game, either of two ways:

    ./bionicle-heroes /path/to/disc.iso                the PC disc's image, the first time
    ./bionicle-heroes "/path/to/BIONICLE Heroes"       or the folder of the game installed on Windows (or Wine)
    ./bionicle-heroes                                  afterwards (the choice is remembered)

From a disc image (the disc as an .iso, a raw .bin or its .cue, or a .zip holding one; the "No DRM" .iso too) the
launcher copies the files the game reads, bionicle.dat, Audio, Movies and nuconfig.txt (about 1 GB), into
~/.local/share/bionicle-heroes/game/ once, checking each against the installer's size and MD5, and plays from there;
it takes no program from the disc and nothing of its copy protection. That needs Python 3 (python3), which most
systems have (install-disc.py does the copying). A game folder is only read, never changed.

Your saves, settings (nuconfig.txt) and controller mappings (Mappings.dat) are kept in
~/.local/share/EIDOS/BIONICLE Heroes/ (or $XDG_DATA_HOME/EIDOS/BIONICLE Heroes/), with the same files and
layout as %LOCALAPPDATA%\EIDOS\BIONICLE Heroes\ on Windows: copy the savegame_N folders across either way. On the
first run the game picks the best shader version your graphics driver offers and writes nuconfig.txt; change
the resolution, shader version and the rest in Options > Video as on Windows.

Controllers: any pad SDL knows as a gamepad plays as an Xbox 360 pad (XInput; up to four), and other joysticks
as DirectInput joysticks, which the controls menu can bind. They can be plugged in while the game runs.

What the system needs, in the package's kind: 32-bit libraries for the i686 package, 64-bit ones for x86_64.
- glibc 2.31 or later (Debian 11, Ubuntu 20.04, Steam's "sniper" runtime and newer),
- the Vulkan loader (libvulkan.so.1) and a Vulkan 1.3 driver with the features DXVK 3.2 asks for: NVIDIA's, or
  Mesa's radv or anv (Vulkan 1.3 since Mesa 22.0; not tried), or Mesa's software lavapipe from Mesa 25.0 (Debian
  13, Ubuntu 24.04, Fedora 45; Debian 12's 22.3 is refused). Debian 11's Mesa 20.3 and Ubuntu 20.04's 21.2 have no
  Vulkan 1.3 driver. The x86_64 package needs the 64-bit driver a desktop system has anyway; the i686 package
  needs its 32-bit version too (Debian and Ubuntu: libvulkan1:i386 and mesa-vulkan-drivers:i386; Fedora:
  vulkan-loader.i686 and mesa-vulkan-drivers.i686; a 64-bit system with Steam installed usually has them).
  Without one the game stops at start-up and the launcher says so (DXVK's log:
  ~/.cache/bionicle-heroes/bionicle_d3d9.log),
- libX11, libXext and libXi (SDL's X11 video), and for sound PipeWire, PulseAudio or ALSA's library,
- python3, only to install from a disc image.

Environment: BH_GAME_DIR (the game folder), BH_USER_DIR (instead of the XDG folder), BH_WINDOWED=1 (a window
instead of full screen), DXVK_HUD and the other DXVK settings. Licences and sources: licenses/.
