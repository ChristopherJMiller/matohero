# The portable build of the game with clang (docs/clang.md). tools/build.py stays the MSVC 7.1
# matching build that reccmp and the counting tools read; this one takes its file list, projects,
# include paths and flags from it (tools/cmakegen.py) and builds into its own directory.
#
#   cmake -S . -B build-clang -G Ninja --toolchain cmake/clang-cl-i686.cmake
#   ninja -C build-clang -j4
#
# The Linux build (docs/linux.md) is the same with --toolchain cmake/clang-linux-i686.cmake into
# build-linux; its flags, port layer and link are cmake/linux.cmake's.
cmake_minimum_required(VERSION 3.25)
project(Bionicle LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_C_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "This build is for clang; the MSVC 7.1 build is tools/build.py")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "32-bit targets only: the game loads its data files in place")
endif()
set(_bh_build_py_dir "${CMAKE_SOURCE_DIR}/build")
cmake_path(IS_PREFIX _bh_build_py_dir "${CMAKE_BINARY_DIR}" NORMALIZE _bh_in_build)
if(_bh_in_build OR CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
  message(FATAL_ERROR "build/ belongs to tools/build.py; configure into build-clang/")
endif()

find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(BH_GENERATED "${CMAKE_BINARY_DIR}/bh-sources.cmake")
set(BH_LINUX OFF)
set(_bh_gen_args)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(BH_LINUX ON)
  set(_bh_gen_args --gnu)
endif()
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/cmakegen.py" ${_bh_gen_args} "${BH_GENERATED}"
                RESULT_VARIABLE _bh_rc)
if(_bh_rc)
  message(FATAL_ERROR "tools/cmakegen.py failed")
endif()
include("${BH_GENERATED}")
# Configure again when build.py's lists change or a source appears or goes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_SOURCE_DIR}/tools/build.py" "${CMAKE_SOURCE_DIR}/tools/cmakegen.py")
file(GLOB_RECURSE _bh_watch CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.c" "${CMAKE_SOURCE_DIR}/src/*.cpp")

if(BH_LINUX)
  include(cmake/linux.cmake)
  return()
endif()

# What cl 7.1 does by default and clang-cl does not, so both compile the same language.
set(BH_CLANG_FLAGS
  # _MSC_VER 1310 and _MSC_FULL_VER 131006030 (cl 13.10.6030, 7.1 SP1), and the compatibility
  # behaviour clang keys on that version.
  -fms-compatibility-version=13.10.6030
  # wchar_t is a typedef for unsigned short, not a builtin type (/Zc:wchar_t- was 7.1's default):
  # it changes C++ mangling.
  /Zc:wchar_t-
  # No RTTI unless /GR (7.1's default).
  /GR-
  # cl 7.1 does not use signed overflow or a null dereference to delete code the way clang does;
  # the decompiled source is written against cl's code, so clang keeps those too.
  /clang:-fwrapv
  # Keeps `if (this != NULL)` (the list constructors') and the like, as cl does.
  -fno-delete-null-pointer-checks
  # C89, as cl 7.1's C: a call to an undeclared function declares it `int f()`.
  "$<$<COMPILE_LANGUAGE:C>:-Wno-error=implicit-function-declaration>"
  # cl takes the address of a temporary (`&(a + b)`); it lives to the end of the full expression
  # in both compilers. Where the source keeps such a pointer past that, it has a named copy
  # under __clang__ instead.
  "$<$<COMPILE_LANGUAGE:CXX>:-Wno-error=address-of-temporary>"
  # C++98, as cl 7.1: an int switch takes HRESULT case labels above INT_MAX, converted.
  "$<$<COMPILE_LANGUAGE:CXX>:-Wno-error=c++11-narrowing>"
  # Noise from the source's idioms, which clang handles as cl does: the layout checks
  # (typedef char chk[(int)&((T *)0)->m == N ? 1 : -1]) fold to constants, string literals
  # convert to char *, and `this != NULL` is kept (above).
  -Wno-vla-extension-static-assert -Wno-gnu-folding-constant -Wno-writable-strings
  -Wno-tautological-undefined-compare
  # Shims for what clang rejects in 7.1's headers or in the source, force-included by this build
  # only (the MSVC build never sees it).
  "/FI${CMAKE_SOURCE_DIR}/cmake/clang-compat.h"
)
# The 2003 headers and libraries are named for a case-insensitive file system (<windows.h> is
# Windows.h, user32.lib is User32.Lib); an overlay lets clang and lld-link find them as cl did.
if(BH_MSVC71)
  include(cmake/msvc71-fixes.cmake)
  set(BH_VFS "${CMAKE_BINARY_DIR}/msvc71-vfs.yaml")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/vfsoverlay.py" "${BH_VFS}"
                          ${BH_MSVC71_REPLACE}
                          "${BH_MSVC71}/include" "${BH_MSVC71}/PlatformSDK/Include"
                          "${BH_MSVC71}/lib" "${BH_MSVC71}/PlatformSDK/Lib"
                  RESULT_VARIABLE _bh_rc)
  if(_bh_rc)
    message(FATAL_ERROR "tools/vfsoverlay.py failed")
  endif()
  list(APPEND BH_CLANG_FLAGS "SHELL:-vfsoverlay \"${BH_VFS}\"")
  set(BH_CLANG_LINK_FLAGS "/vfsoverlay:${BH_VFS}")
  # 7.1's CRT objects name a type server PDB (libcmt.pdb beside libcmt.lib) in an older format
  # than lld-link reads ("Unsupported TPI Version", an error under /DEBUG). The same libraries
  # through links in a directory without the PDBs, searched first: lld-link then finds no type
  # server and links without the CRT's types, as it does for any library without its PDB.
  file(GLOB _bh_crt_pdbs "${BH_MSVC71}/lib/*.pdb")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/msvc71-lib")
  foreach(pdb IN LISTS _bh_crt_pdbs)
    get_filename_component(_name "${pdb}" NAME_WE)
    if(EXISTS "${BH_MSVC71}/lib/${_name}.lib")
      file(CREATE_LINK "${BH_MSVC71}/lib/${_name}.lib" "${CMAKE_BINARY_DIR}/msvc71-lib/${_name}.lib" SYMBOLIC)
    endif()
  endforeach()
  # Ahead of the toolchain's /libpath (CMAKE_EXE_LINKER_FLAGS comes first on the link line).
  set(CMAKE_EXE_LINKER_FLAGS "\"/libpath:${CMAKE_BINARY_DIR}/msvc71-lib\" ${CMAKE_EXE_LINKER_FLAGS}")
endif()

set(BH_OBJECTS)
foreach(t IN LISTS BH_PROJECTS)
  add_library(${t} OBJECT ${${t}_SOURCES})
  target_include_directories(${t} PRIVATE ${${t}_INCLUDES})
  # __FILE__ relative to the project root, as each original project compiled from its own
  # directory (".\\listman.c" there; clang drops the leading ".\\", so "listman.c" here).
  target_compile_options(${t} PRIVATE ${BH_COMMON_FLAGS} ${${t}_FLAGS}
                         "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>" ${BH_CLANG_FLAGS}
                         "/clang:-fmacro-prefix-map=${${t}_ROOT}/=")
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:${t}>")
endforeach()

# Import libraries for the DLLs the 2003 SDK has none for (tools/lib/*.def), as tools/build.py
# makes them, with llvm-lib.
set(BH_IMPLIBS)
foreach(def IN LISTS BH_IMPLIB_DEFS)
  get_filename_component(_name "${def}" NAME_WE)
  set(_lib "${CMAKE_BINARY_DIR}/lib/${_name}.lib")
  add_custom_command(OUTPUT "${_lib}"
                     COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/implib.py"
                             --llvm-lib "${CMAKE_AR}" "${def}" "${_lib}"
                     DEPENDS "${def}" "${CMAKE_SOURCE_DIR}/tools/implib.py"
                     COMMENT "Import library ${_name}.lib" VERBATIM)
  list(APPEND BH_IMPLIBS "${_lib}")
endforeach()
add_custom_target(bh_implibs DEPENDS ${BH_IMPLIBS})

add_executable(Bionicle WIN32 ${BH_OBJECTS})
set_target_properties(Bionicle PROPERTIES LINKER_LANGUAGE CXX
                      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_dependencies(Bionicle bh_implibs)
target_link_options(Bionicle PRIVATE ${BH_LINK_FLAGS} ${BH_CLANG_LINK_FLAGS}
  # The startup link.exe 7.1 takes for /SUBSYSTEM:WINDOWS, pulled in first: lld-link looks for
  # the entry point only after the objects' references are resolved, by which time the CRT's
  # own references (_amsg_exit, from crt0dat.obj) have loaded the console startup, crt0.obj,
  # which defines the same symbols as wincrt0.obj.
  /include:_WinMainCRTStartup
  # clang's C++ EH tables are for the VS2005 CRT's handler (__CxxFrameHandler3, FuncInfo magic
  # 0x19930522); 7.1's CRT has __CxxFrameHandler. The game throws no C++ exceptions, so it runs
  # only while an SEH exception (a crash) unwinds through a C++ frame.
  /alternatename:___CxxFrameHandler3=___CxxFrameHandler
  # link.exe 7.1's defaults where lld-link's differ, as the shipped exe has them: subsystem 4.0
  # (lld-link: 6.0), no DEP or terminal-server flags, no manifest.
  /SUBSYSTEM:WINDOWS,4.0 /NXCOMPAT:NO /TSAWARE:NO /MANIFEST:NO
  "/MAP:${CMAKE_BINARY_DIR}/Bionicle.map")
target_link_libraries(Bionicle PRIVATE ${BH_SYSTEM_LIBS} ${BH_IMPLIBS})
