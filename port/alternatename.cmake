# The source's #pragma comment(linker, "/alternatename:A=B") on ELF, for cmake/linux.cmake (docs/linux.md
# 1.11). link.exe resolves A, when nothing defines it, to B; here lld defines A as B (--defsym). The
# names are the Itanium C++ ABI's. Two kinds need nothing on Linux, and one needs code:
# - C names for C++ globals (nurndr.c's _cpu_sse=?cpu_sse@@3HA, _pc_hw_feature_8): Itanium doesn't
#   mangle namespace-scope variables, so they are the same symbol already.
# - vfx_ed.c's and vfx_sys.c's __fastcall stand-ins for VuVec's and VuMtx's thiscall methods
#   (@VuVecScale@16 and the like) take a spare second argument for edx; on Linux everything is cdecl
#   and the methods take `this` on the stack, so they are functions of their own
#   (port/shim/alternatename.cpp).
set(BH_ALTERNATENAME_LINK_FLAGS
  # vfx_ed.c: C names for C++ functions (gameapi/edlevel).
  "-Wl,--defsym=cbEdLevelDestroyOnSelect=_Z24cbEdLevelDestroyOnSelectP10eduimenu_sP10eduiitem_sj"
  "-Wl,--defsym=EdDrawCross=_Z11EdDrawCrossR5VuVecfi"
  "-Wl,--defsym=EdDrawCube=_Z10EdDrawCubeR5VuMtxfi"
  "-Wl,--defsym=cbEffectChangeVolume=cbEffectChangeParameterValue"
  # Methods the original folded into an empty function or a return of 0 (levelmgr.cpp,
  # edpropertytool.cpp), and default constructors folded into VuVec's empty one (cutscn.h,
  # pickup.cpp, LoadingScreen.cpp), which is inline here: NuEmptyFolded does the same nothing.
  "-Wl,--defsym=_ZN10TargetInfo9DebugDrawEv=NuEmptyFolded"
  "-Wl,--defsym=_ZN13PUZZLESEGMENT9DebugDrawEv=NuEmptyFolded"
  "-Wl,--defsym=_ZN11ClassEditor12CreateObjectEv=NuZeroFolded"
  "-Wl,--defsym=_ZN10CutCtrlMtxC1Ev=NuEmptyFolded"
  "-Wl,--defsym=_ZN9DynDebrisC1Ev=NuEmptyFolded"
  "-Wl,--defsym=_ZN7LoadMtxC1Ev=NuEmptyFolded"
)

# Not /alternatename: the inline constructors and destructor other files call out of line. The
# source's Linux-only blocks (camera.cpp, edcontrol.cpp, edlevel.cpp: "cl emits an inline function
# out of line") make clang emit them, but only as the base-object variant (C2, D2): for a class
# without virtual bases clang calls that one for complete objects too, while the files that see only
# a declaration call the complete-object variant (C1, D1). Without virtual bases they are the same.
list(APPEND BH_ALTERNATENAME_LINK_FLAGS
  "-Wl,--defsym=_ZN10BaseCameraC1EP10nucamera_sP13nuviewport2_s=_ZN10BaseCameraC2EP10nucamera_sP13nuviewport2_s"
  "-Wl,--defsym=_ZN9EdControlC1Ev=_ZN9EdControlC2Ev"
  "-Wl,--defsym=_ZN15EdStringControlC1Ev=_ZN15EdStringControlC2Ev"
  "-Wl,--defsym=_ZN8EdStreamD1Ev=_ZN8EdStreamD2Ev"
)
