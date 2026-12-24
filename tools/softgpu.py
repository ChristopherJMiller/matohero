"""Software rendering only, for every program a tool starts (docs/decisions.md, 2026-12-24).

Wine and Mesa probe the machine's GPUs as they start, even when nothing is drawn: Wine lists the Vulkan
devices, and Mesa opens the DRM devices for GL. On a test machine that is a QEMU VM with a virtio GPU, the
host's QEMU once crashed on a GPU fault while our Wine runs were probing it. So every tool that starts Wine
(the MSVC compiler, reccmp's cvdump, the game) or a GL or Vulkan program pins Mesa to its software drivers
first: llvmpipe for GL, and lavapipe as the only Vulkan driver (none at all where lavapipe isn't installed
there). tools/playgame and tools/rungame set the same; the Linux game's own runs pin the 32-bit lavapipe.

    import softgpu; softgpu.apply()     # at the top of a tool, before it starts anything
"""
import os

_LVP64 = "/run/opengl-driver/share/vulkan/icd.d/lvp_icd.x86_64.json"
_NONE = "/nonexistent/bh-no-vulkan.json"


def env():
    """The variables, as a dict."""
    icd = _LVP64 if os.path.exists(_LVP64) else _NONE
    return {"LIBGL_ALWAYS_SOFTWARE": "1", "GALLIUM_DRIVER": "llvmpipe",
            "VK_DRIVER_FILES": icd, "VK_ICD_FILENAMES": icd}


def apply():
    """Set them in this process's environment, so every child inherits them."""
    os.environ.update(env())
