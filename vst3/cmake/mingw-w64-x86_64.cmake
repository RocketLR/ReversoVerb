# Cross-compile Windows x64 from Linux with MinGW-w64 (posix threads).
# JUCE 8 needs Direct2D 1.3 headers (d2d1_3.h, dcomp.h): mingw-w64 >= 12. If the distro ships an
# older one, unpack a newer mingw-w64-x86-64-dev .deb and pass -DMINGW_SYSROOT=<dir>/usr/x86_64-w64-mingw32
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER   x86_64-w64-mingw32-gcc-posix)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++-posix)
set(CMAKE_RC_COMPILER  x86_64-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

set(_extra "")
if(MINGW_SYSROOT)
  set(_extra "-isystem ${MINGW_SYSROOT}/include")
  set(_extra_ld "-L${MINGW_SYSROOT}/lib")
endif()

# JUCE 8 relies on <cstring> arriving via MSVC headers; MinGW needs it explicitly
set(CMAKE_C_FLAGS_INIT   "${_extra}")
set(CMAKE_CXX_FLAGS_INIT "${_extra} -include cstring")
# fully static runtime: the .vst3 needs no MinGW DLLs on the target machine
set(_static "-static -static-libgcc -static-libstdc++ ${_extra_ld}")
set(CMAKE_EXE_LINKER_FLAGS_INIT    "${_static}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_static}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_static}")
