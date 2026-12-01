# 32-bit x86 Linux build with the native multilib compiler (gcc/clang -m32).
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(CMAKE_C_FLAGS_INIT "-m32")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-m32")
# C++ (GAPI builds Hunspell and MyThes with it where no 32-bit ones are
# installed): the native one with -m32 too
find_program(GEOS_I686_CXX NAMES c++ g++)
if(GEOS_I686_CXX)
  set(CMAKE_CXX_COMPILER ${GEOS_I686_CXX})
endif()
set(CMAKE_CXX_FLAGS_INIT "-m32")
