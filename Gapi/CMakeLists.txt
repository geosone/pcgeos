# GAPI, the GEOS Host API (Port32/GAPI-Concept.md): the system management
# of GEOS (clock, printers, power, network, ...) handed to the host's own
# services.  One backend per host; the interface is CInclude/gapi.h.
add_library(gapi STATIC)
target_include_directories(gapi PUBLIC ${PROJECT_SOURCE_DIR}/CInclude)
target_link_libraries(gapi PUBLIC ghal)

if(GEOS_HOST STREQUAL "linux")
  target_sources(gapi PRIVATE Linux/gapi_linux.c Linux/gapi_dbus.c
                              Linux/gapi_unix.c Linux/gapi_journal.c
                              Linux/gapi_ipp.c)
  # the D-Bus client and the sockets, for the tests
  target_include_directories(gapi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Linux)
elseif(GEOS_HOST STREQUAL "dos32")
  target_sources(gapi PRIVATE Dos32/gapi_dos32.c)
else()
  message(FATAL_ERROR "No GAPI backend for GEOS_HOST=${GEOS_HOST} yet")
endif()

# Where the target has no Hunspell, libhyphen or MyThes of its own
# (dos32 with DJGPP), GAPI builds them from their sources:
# GEOS_HUNSPELL_SOURCE, GEOS_HYPHEN_SOURCE and GEOS_MYTHES_SOURCE name the
# unpacked releases (hunspell-1.7.2, hyphen-2.8.8, mythes-1.2.5 of
# github.com/hunspell; not part of the repository).  Hunspell and MyThes
# are C++ and need the target's g++.
set(GEOS_HUNSPELL_SOURCE "" CACHE PATH "Hunspell's sources, built for the target")
set(GEOS_HYPHEN_SOURCE "" CACHE PATH "libhyphen's sources, built for the target")
set(GEOS_MYTHES_SOURCE "" CACHE PATH "MyThes' sources, built for the target")
set(GAPI_CXX_FROM_SOURCE OFF)
if(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER)
  find_program(_gapi_cxx ${CMAKE_CXX_COMPILER})
  if(_gapi_cxx)
    set(GAPI_CXX_FROM_SOURCE ON)
  endif()
endif()

# gapi_spell: Hunspell where its library is there for the target (the
# host's may not fit cross and -m32 builds: only if a program links with
# it), else GHAL_ERR_UNSUPPORTED (GEOS_HUNSPELL=OFF to leave it out)
option(GEOS_HUNSPELL "gapi_spell with Hunspell" ON)
target_sources(gapi PRIVATE Common/gapi_dict.c Common/gapi_spell.c)
if(GEOS_HUNSPELL AND GEOS_HOST STREQUAL "linux")
  find_package(PkgConfig QUIET)
  if(PKG_CONFIG_FOUND)
    pkg_check_modules(HUNSPELL QUIET IMPORTED_TARGET hunspell)
  endif()
  if(HUNSPELL_FOUND)
    include(CheckCSourceCompiles)
    set(CMAKE_REQUIRED_INCLUDES ${HUNSPELL_INCLUDE_DIRS})
    set(CMAKE_REQUIRED_LIBRARIES ${HUNSPELL_LINK_LIBRARIES})
    check_c_source_compiles("#include <hunspell.h>
int main(void) { Hunspell_destroy(Hunspell_create(\"a\", \"b\")); return 0; }"
      GAPI_HAVE_HUNSPELL)
    unset(CMAKE_REQUIRED_INCLUDES)
    unset(CMAKE_REQUIRED_LIBRARIES)
  endif()
  if(GAPI_HAVE_HUNSPELL)
    target_compile_definitions(gapi PRIVATE GAPI_HAVE_HUNSPELL)
    target_link_libraries(gapi PUBLIC PkgConfig::HUNSPELL)
  endif()
endif()
if(GEOS_HUNSPELL AND NOT GAPI_HAVE_HUNSPELL AND GAPI_CXX_FROM_SOURCE AND
   EXISTS ${GEOS_HUNSPELL_SOURCE}/src/hunspell/hunspell.h)
  enable_language(CXX)
  file(GLOB _src ${GEOS_HUNSPELL_SOURCE}/src/hunspell/*.cxx)
  add_library(gapi_hunspell STATIC ${_src})
  target_include_directories(gapi_hunspell SYSTEM PUBLIC
                             ${GEOS_HUNSPELL_SOURCE}/src/hunspell)
  target_compile_definitions(gapi_hunspell PUBLIC HUNSPELL_STATIC
                             PRIVATE BUILDING_LIBHUNSPELL)
  target_compile_options(gapi_hunspell PRIVATE -w)
  set(GAPI_HAVE_HUNSPELL 1)
  target_compile_definitions(gapi PRIVATE GAPI_HAVE_HUNSPELL)
  target_link_libraries(gapi_hunspell PUBLIC stdc++)
  target_link_libraries(gapi PUBLIC gapi_hunspell)
endif()
if(GAPI_HAVE_HUNSPELL)
  message(STATUS "gapi_spell: hunspell")
else()
  message(STATUS "gapi_spell: none")
endif()

# gapi_hyphen: libhyphen where it is there for the target (as Hunspell
# above; it has no pkg-config file), else GHAL_ERR_UNSUPPORTED
# (GEOS_HYPHEN=OFF to leave it out)
option(GEOS_HYPHEN "gapi_hyphen with libhyphen" ON)
target_sources(gapi PRIVATE Common/gapi_hyphen.c)
if(GEOS_HYPHEN AND GEOS_HOST STREQUAL "linux")
  find_path(HYPHEN_INCLUDE_DIR hyphen.h)
  find_library(HYPHEN_LIBRARY hyphen)
  if(HYPHEN_INCLUDE_DIR AND HYPHEN_LIBRARY)
    include(CheckCSourceCompiles)
    set(CMAKE_REQUIRED_INCLUDES ${HYPHEN_INCLUDE_DIR})
    set(CMAKE_REQUIRED_LIBRARIES ${HYPHEN_LIBRARY})
    check_c_source_compiles("#include <hyphen.h>
int main(void) { hnj_hyphen_free(hnj_hyphen_load(\"a\")); return 0; }"
      GAPI_HAVE_HYPHEN)
    unset(CMAKE_REQUIRED_INCLUDES)
    unset(CMAKE_REQUIRED_LIBRARIES)
  endif()
  if(GAPI_HAVE_HYPHEN)
    target_compile_definitions(gapi PRIVATE GAPI_HAVE_HYPHEN)
    target_include_directories(gapi PRIVATE ${HYPHEN_INCLUDE_DIR})
    target_link_libraries(gapi PUBLIC ${HYPHEN_LIBRARY})
  endif()
endif()
if(GEOS_HYPHEN AND NOT GAPI_HAVE_HYPHEN AND
   CMAKE_C_COMPILER_ID STREQUAL "GNU" AND EXISTS ${GEOS_HYPHEN_SOURCE}/hyphen.h)
  add_library(gapi_hyphenlib STATIC ${GEOS_HYPHEN_SOURCE}/hyphen.c
                                    ${GEOS_HYPHEN_SOURCE}/hnjalloc.c)
  target_include_directories(gapi_hyphenlib SYSTEM PUBLIC ${GEOS_HYPHEN_SOURCE})
  target_compile_options(gapi_hyphenlib PRIVATE -w)
  set(GAPI_HAVE_HYPHEN 1)
  target_compile_definitions(gapi PRIVATE GAPI_HAVE_HYPHEN)
  target_link_libraries(gapi PUBLIC gapi_hyphenlib)
endif()
if(GAPI_HAVE_HYPHEN)
  message(STATUS "gapi_hyphen: libhyphen")
else()
  message(STATUS "gapi_hyphen: none")
endif()

# gapi_thes: MyThes where it is there for the target (as Hunspell above),
# else GHAL_ERR_UNSUPPORTED (GEOS_MYTHES=OFF to leave it out).  MyThes is
# C++: gapi_mythes.cpp, the only C++ of GAPI, needs a C++ compiler for
# the target.
option(GEOS_MYTHES "gapi_thes with MyThes" ON)
target_sources(gapi PRIVATE Common/gapi_thes.c)
if(GEOS_MYTHES AND GEOS_HOST STREQUAL "linux")
  # (a cross build's C++ compiler is the one its toolchain names, if it
  # is there, never the host's)
  if(CMAKE_CXX_COMPILER)
    find_program(GAPI_CXX ${CMAKE_CXX_COMPILER})
  elseif(NOT CMAKE_CROSSCOMPILING)
    include(CheckLanguage)
    check_language(CXX)
    set(GAPI_CXX ${CMAKE_CXX_COMPILER})
  endif()
  if(GAPI_CXX)
    enable_language(CXX)
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
      pkg_check_modules(MYTHES QUIET IMPORTED_TARGET mythes)
    endif()
  endif()
  if(MYTHES_FOUND)
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_INCLUDES ${MYTHES_INCLUDE_DIRS})
    set(CMAKE_REQUIRED_LIBRARIES ${MYTHES_LINK_LIBRARIES})
    check_cxx_source_compiles("#include <cstdio>
#include <mythes.hxx>
int main() { MyThes t(\"a\", \"b\"); return t.get_th_encoding() != 0; }"
      GAPI_HAVE_MYTHES)
    unset(CMAKE_REQUIRED_INCLUDES)
    unset(CMAKE_REQUIRED_LIBRARIES)
  endif()
  if(GAPI_HAVE_MYTHES)
    target_sources(gapi PRIVATE Common/gapi_mythes.cpp)
    target_compile_definitions(gapi PRIVATE GAPI_HAVE_MYTHES)
    # (the C programs that link GAPI link the C++ library too)
    target_link_libraries(gapi PUBLIC PkgConfig::MYTHES stdc++)
  endif()
endif()
if(GEOS_MYTHES AND NOT GAPI_HAVE_MYTHES AND GAPI_CXX_FROM_SOURCE AND
   EXISTS ${GEOS_MYTHES_SOURCE}/mythes.hxx)
  enable_language(CXX)
  add_library(gapi_mytheslib STATIC ${GEOS_MYTHES_SOURCE}/mythes.cxx)
  target_include_directories(gapi_mytheslib SYSTEM PUBLIC ${GEOS_MYTHES_SOURCE})
  target_compile_options(gapi_mytheslib PRIVATE -w)
  set(GAPI_HAVE_MYTHES 1)
  target_sources(gapi PRIVATE Common/gapi_mythes.cpp)
  target_compile_definitions(gapi PRIVATE GAPI_HAVE_MYTHES)
  target_link_libraries(gapi_mytheslib PUBLIC stdc++)
  target_link_libraries(gapi PUBLIC gapi_mytheslib)
endif()
if(GAPI_HAVE_MYTHES)
  message(STATUS "gapi_thes: mythes")
else()
  message(STATUS "gapi_thes: none")
endif()
