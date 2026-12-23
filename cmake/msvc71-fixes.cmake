# Fixes to MSVC 7.1's headers that clang needs, applied to copies in the build directory; the
# VFS overlay (tools/vfsoverlay.py --replace) serves each copy in place of the original, so
# toolchain/msvc71 stays as tools/setup_msvc.py made it and cl never sees a change.
#
#   bh_msvc71_fix(<path under BH_MSVC71> <text> <replacement>)
# Afterwards BH_MSVC71_REPLACE holds the --replace arguments for tools/vfsoverlay.py.

set(BH_MSVC71_FIXED)
function(bh_msvc71_fix file old new)
  set(dst "${CMAKE_BINARY_DIR}/msvc71-fixes/${file}")
  if(file IN_LIST BH_MSVC71_FIXED)
    file(READ "${dst}.new" text)
  else()
    file(READ "${BH_MSVC71}/${file}" text)
    set(BH_MSVC71_FIXED ${BH_MSVC71_FIXED} "${file}" PARENT_SCOPE)
  endif()
  string(FIND "${text}" "${old}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "cmake/msvc71-fixes.cmake: ${file} has no \"${old}\"")
  endif()
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE "${dst}.new" "${text}")
endfunction()

# basic_string::npos's definition casts to a dependent type without `typename` (cl 7.1 has no
# two-phase lookup); clang rejects it when <stdexcept> instantiates std::string.
bh_msvc71_fix(include/xstring
  "(basic_string<_Elem, _Traits, _Alloc>::size_type)(-1);"
  "(typename basic_string<_Elem, _Traits, _Alloc>::size_type)(-1);")

set(BH_MSVC71_REPLACE)
foreach(file IN LISTS BH_MSVC71_FIXED)
  set(dst "${CMAKE_BINARY_DIR}/msvc71-fixes/${file}")
  # Written only when it changes, so a reconfigure doesn't rebuild every user of the header.
  file(COPY_FILE "${dst}.new" "${dst}" ONLY_IF_DIFFERENT)
  file(REMOVE "${dst}.new")
  list(APPEND BH_MSVC71_REPLACE --replace "${BH_MSVC71}/${file}=${dst}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_FILE}")
