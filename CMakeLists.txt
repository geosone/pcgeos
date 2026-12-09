# PC/GEOS C port on top of the GHAL (GEOS Hardware Abstraction Layer).
# See Port32/PLAN.md and Port32/GHAL-Concept.md.
#
# C ports of asm files live next to the asm they replace; Port32/ only holds
# new material (docs, tools, tests).  The existing 16-bit/pm16 build still
# uses pmake (Port32/tools/geosbuild.sh) and is not touched by this file.
#
#   cmake -S . -B build -G Ninja                            # host linux, native
#   cmake -S . -B build32 -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-linux-i686.cmake
#   cmake -S . -B build-dos32 -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-dos32-djgpp.cmake
#   (cmake/toolchain-dos32-watcom.cmake: the older Open Watcom 386 build,
#    without goc -cg)
#   cmake --build build && ctest --test-dir build
#
# Every directory has its own CMakeLists.txt, which names its files and
# the directories below it; what they share is in cmake/:
#
#   GeosHostTools.cmake  the build tools (Tools/: goc, uic, the
#                        generators), built for the build host
#   GeosGoc.cmake        goc -cg on .goc files
#   GeosUic.cmake        geos_uic(): uic -g on .ui files
#   GeosGeode.cmake      geos_geode(): a geode
#   GeosEmbed.cmake      geos_embed(): a file as a C array
#   GeosSources.cmake    geos_sources(): the files of a geode, listed in
#                        its directories
#
# Linux builds have debug information; Port32/tools/geos-gdb.sh runs gdb
# with the symbols of the geodes GEOS loads.
cmake_minimum_required(VERSION 3.20)
project(PCGEOS LANGUAGES C)

set(GEOS_HOSTS dos32 linux win32 win64 gonware)
set(GEOS_HOST linux CACHE STRING "GHAL host: ${GEOS_HOSTS}")
set_property(CACHE GEOS_HOST PROPERTY STRINGS ${GEOS_HOSTS})
if(NOT GEOS_HOST IN_LIST GEOS_HOSTS)
  message(FATAL_ERROR "GEOS_HOST must be one of: ${GEOS_HOSTS}")
endif()

# x11 is implemented (null where the target has no X11 libraries);
# sdl3 and fbdev give the null display until they are
set(GEOS_LINUX_DISPLAYS x11 sdl3 fbdev)
set(GEOS_LINUX_DISPLAY x11 CACHE STRING "Display backend for GEOS_HOST=linux: ${GEOS_LINUX_DISPLAYS}")
set_property(CACHE GEOS_LINUX_DISPLAY PROPERTY STRINGS ${GEOS_LINUX_DISPLAYS})
if(NOT GEOS_LINUX_DISPLAY IN_LIST GEOS_LINUX_DISPLAYS)
  message(FATAL_ERROR "GEOS_LINUX_DISPLAY must be one of: ${GEOS_LINUX_DISPLAYS}")
endif()

option(GEOS_ERROR_CHECK "Build the error-checking (EC) variant" ON)

if(CMAKE_C_COMPILER_ID STREQUAL "OpenWatcom")
  # dos32: Open Watcom 386 (C99 mode, warning level 4); enums are ints
  # as with gcc (Watcom makes them as small as their values, which
  # changes structures such as TimerDateAndTime)
  add_compile_options(-za99 -w4 -ei)
else()
  set(CMAKE_C_STANDARD 11)
  set(CMAKE_C_STANDARD_REQUIRED ON)
  if(GEOS_HOST STREQUAL "dos32")
    # DJGPP hides its DOS/DPMI functions (inportb, _dos_*, __dpmi_*) from
    # strict ISO C: gnu11
    set(CMAKE_C_EXTENSIONS ON)
  else()
    set(CMAKE_C_EXTENSIONS OFF)
  endif()
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra)
endif()
if(GEOS_ERROR_CHECK)
  add_compile_definitions(DO_ERROR_CHECKING)   # GEOS convention; geos.h derives ERROR_CHECK
endif()
string(TOUPPER "${GEOS_HOST}" _host)
add_compile_definitions(GEOS_HOST_${_host})

message(STATUS "GEOS_HOST=${GEOS_HOST} arch=${CMAKE_SYSTEM_PROCESSOR} EC=${GEOS_ERROR_CHECK}")

# Debug information in every build of a Linux host (gdb; for the geodes
# see Port32/tools/geos-gdb.sh).  It changes no code.
set(_debug_default OFF)
if(GEOS_HOST STREQUAL "linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set(_debug_default ON)
endif()
option(GEOS_DEBUG_INFO "Compile with debug information (-g)" ${_debug_default})
if(GEOS_DEBUG_INFO)
  add_compile_options(-g)
endif()

# Geodes (module loading, goc -cg) need gcc or clang; goc -cg alone (C99
# compound literals) anything but Open Watcom.  goc is built for the
# build host from Tools/ (cmake/GeosHostTools.cmake).
# The build needs no Python (the tools are C programs, Tools/); some
# tests do, and the ghal-inventory targets.
find_package(Python3 COMPONENTS Interpreter)
set(GEOS_HAVE_GOC OFF)
set(GEOS_BUILD_GEODES OFF)
if(NOT CMAKE_C_COMPILER_ID STREQUAL "OpenWatcom")
  set(GEOS_HAVE_GOC ON)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(GEOS_BUILD_GEODES ON)
  endif()
endif()
list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)
include(GeosSources)
include(GeosHostTools)
include(GeosEmbed)
if(GEOS_HAVE_GOC)
  include(GeosGoc)
  include(GeosUic)
  include(GeosGeode)
endif()

enable_testing()
add_subdirectory(Ghal)
add_subdirectory(Gapi)
add_subdirectory(Driver)
add_subdirectory(Library)
add_subdirectory(Appl)
add_subdirectory(Loader)
add_subdirectory(Port32/Tests)

# Inventory of direct host contacts (plan P2).  Not part of 'all'.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_custom_target(ghal-inventory
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/Port32/tools/ghal_inventory.py
            --root ${CMAKE_CURRENT_SOURCE_DIR}
            --markdown ${CMAKE_BINARY_DIR}/GHAL-Inventory.md
            --json ${CMAKE_BINARY_DIR}/ghal_inventory.json
    COMMENT "Scanning GEOS sources for direct host contacts"
    VERBATIM)
  add_custom_target(ghal-inventory-check
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/Port32/tools/ghal_inventory.py
            --root ${CMAKE_CURRENT_SOURCE_DIR}
            --check ${CMAKE_CURRENT_SOURCE_DIR}/Port32/tools/ghal_baseline.json
    COMMENT "Checking for new host contacts against the baseline"
    VERBATIM)
endif()
