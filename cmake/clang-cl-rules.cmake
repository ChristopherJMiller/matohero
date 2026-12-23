# CMAKE_USER_MAKE_RULES_OVERRIDE for cmake/clang-cl-i686.cmake: read after CMake's platform
# defaults, before they become the cached flags. Only the toolchain's flags remain.
foreach(lang C CXX)
  set(CMAKE_${lang}_FLAGS_INIT "${BH_TOOLCHAIN_FLAGS}")
  foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_${lang}_FLAGS_${config}_INIT "")
  endforeach()
endforeach()
foreach(t EXE SHARED MODULE)
  set(CMAKE_${t}_LINKER_FLAGS_INIT "${BH_TOOLCHAIN_LINK_FLAGS}")
  foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_${t}_LINKER_FLAGS_${config}_INIT "")
  endforeach()
endforeach()
