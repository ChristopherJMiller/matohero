# Software rendering only (tools/softgpu.py says why): sourced by the shell tools that start Wine.
export LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe
bh_lvp64=/run/opengl-driver/share/vulkan/icd.d/lvp_icd.x86_64.json
[[ -f $bh_lvp64 ]] || bh_lvp64=/nonexistent/bh-no-vulkan.json
export VK_DRIVER_FILES="$bh_lvp64" VK_ICD_FILENAMES="$bh_lvp64"
unset bh_lvp64
