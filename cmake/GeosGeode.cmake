# GeosGeode.cmake -- build geodes in the module format of the host.
#
#   geos_geode(<name> <source>... [GP <geode.gp> [GOC <file.goc>...]
#              [REV <geode.rev>] [PROTOCOL <major.minor>]]
#              [INCLUDES dir...] [DEFINITIONS def...] [OPTIONS opt...]
#              [TREE <dir>] [FILE <file name>])
#
# Builds <name>.geo in the current binary directory and the target
# geode_<name>; the path of the file goes to the variable <name>_GEO,
# which every directory sees (an internal cache entry).  TREE puts the
# geode into <dir> of the run tree (`cmake --install`, the component
# runtree; Loader/CMakeLists.txt): SYSTEM, SYSTEM/VIDEO, WORLD ... as
# the 16-bit filetree (Tools/build/product/bbxensem/bbxensem.filetree).
# With GP it is a GEOS geode: the .goc files go through goc -cg
# (GeosGoc.cmake) and gpgeode (Tools/gpres) writes the GEOS data of
# the module (__geos_module, CInclude/geosmod.h) from the .gp file and
# the .rev file (default: the one of the .gp file's name next to it, else
# <name>.rev there, as for a <name>32.gp beside the 16-bit <name>.gp).
# PROTOCOL gives the protocol where the .rev file does not have it
# (drivers: glue took theirs from the .ldf file of their protocol, e.g.
# kbd.ldf for KEYBOARD_PROTO).  The format is the host's own
# (Port32/GHAL-Concept.md section 4.4, loaded by ghal_module):
#
#   linux (later gonware): ELF shared object, -shared -nostdlib -z now
#   dos32 (DJGPP):         DXE3, made by dxe3gen -U from the objects;
#                          a module with unwind tables (.eh_frame, also
#                          from libgcc) imports __register_frame_info and
#                          __deregister_frame_info, which the kernel takes
#                          from its own libgcc
#
# On ARM, libgcc's division by zero calls raise(SIGFPE): geodes that
# divide import "raise", which the kernel provides (a divide fault).
#
# A geode has no host C library; it may only import what the kernel and
# other geodes export.  libgcc is linked in (64-bit division on 32-bit
# hosts and the like).  No stack protector and no sanitizers: their
# runtime would be host imports.
#
# With GEOS_DEBUG_INFO (the default on Linux) the debug information of a
# geode is in <name>.geo.debug beside it; Port32/tools/geos-gdb.sh loads
# it into gdb when GEOS loads the geode.
#
#   geos_embed(<out-var> <file> <symbol>)
#
# Makes a C file that holds <file> as "const unsigned char <symbol>[]"
# and "const unsigned long <symbol>_size", for tests that load a geode
# without a file system.

include_guard(GLOBAL)
include(${CMAKE_CURRENT_LIST_DIR}/GeosGoc.cmake)

# the warnings of old goc code of the 16-bit build (@call results unused,
# message parameters unused, comparisons of unsigned values) that say
# nothing about the port: the old applications and libraries use these
set(GEOS_OLD_GOC_OPTIONS -Wno-unused-parameter -Wno-unused-value
    -Wno-type-limits -Wno-unused-but-set-variable
    -Wno-missing-field-initializers -Wno-missing-braces -Wno-dangling-else
    -Wno-endif-labels -Wno-switch -Wno-enum-conversion -Wno-pointer-sign
    -Wno-array-parameter)
set(_geos_geode_cflags -ffreestanding -fno-stack-protector -fno-sanitize=all)
# On AArch64 gcc calls libgcc's outline atomics, whose constructor reads
# the CPU features with getauxval, a host import: geodes inline their
# atomics instead (plain ARMv8.0 exclusives)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
  list(APPEND _geos_geode_cflags -mno-outline-atomics)
endif()

function(geos_geode name)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "FOLLOW_IFDEF" "GP;REV;PROTOCOL;TREE;FILE"
                        "GOC;GOC_DEPENDS;GOC_DEFINES;INCLUDES;DEFINITIONS;OPTIONS")
  set(sources ${ARG_UNPARSED_ARGUMENTS})
  # FILE: the file is <file name>.geo (two geodes of one name: the PDF
  # library in SYSTEM and the PDF printer driver in SYSTEM/PRINTER)
  if(NOT ARG_FILE)
    set(ARG_FILE ${name})
  endif()
  set(geo ${CMAKE_CURRENT_BINARY_DIR}/${ARG_FILE}.geo)
  set(incs ${ARG_INCLUDES})
  set(defs ${ARG_DEFINITIONS})
  set(opts ${_geos_geode_cflags} ${ARG_OPTIONS})

  if(ARG_GP)
    get_filename_component(gp ${ARG_GP} ABSOLUTE)
    get_filename_component(gp_dir ${gp} DIRECTORY)
    get_filename_component(geode ${gp} NAME_WE)
    set(gocs)
    foreach(g IN LISTS ARG_GOC)
      get_filename_component(g ${g} ABSOLUTE)
      list(APPEND gocs ${g})
    endforeach()
    set(goc_follow)
    if(ARG_FOLLOW_IFDEF)
      set(goc_follow FOLLOW_IFDEF)
    endif()
    geos_goc(wrappers ${gp} ${gocs} ${goc_follow} INCLUDES ${ARG_INCLUDES}
             DEFINES ${ARG_GOC_DEFINES}
             DEPENDS ${ARG_GOC_DEPENDS})
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/goc/${geode})
    set(module_c ${dir}/${geode}_module.c)
    set(rev)
    if(ARG_REV)
      # relative to the calling CMakeLists.txt, like the sources (gpgeode
      # runs in the build directory, where a relative name is not found)
      get_filename_component(rev ${ARG_REV} ABSOLUTE
                             BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
    endif()
    if(NOT rev AND EXISTS ${gp_dir}/${geode}.rev)
      set(rev ${gp_dir}/${geode}.rev)
    endif()
    # a <name>32.gp beside the 16-bit <name>.gp: the .rev of the geode
    if(NOT rev AND EXISTS ${gp_dir}/${name}.rev)
      set(rev ${gp_dir}/${name}.rev)
    endif()
    set(rev_args)
    if(rev)
      set(rev_args --rev ${rev})
    endif()
    if(ARG_PROTOCOL)
      list(APPEND rev_args --protocol ${ARG_PROTOCOL})
    endif()
    # the copyright notice glue had from -N in the local.mk beside the .gp
    # (FEA_NOTICE, GM_notice)
    set(mk_dep)
    if(EXISTS ${gp_dir}/local.mk)
      list(APPEND rev_args --local-mk ${gp_dir}/local.mk)
      set(mk_dep ${gp_dir}/local.mk)
    endif()
    # (the goc -D names: gpgeode follows @ifdef/@ifndef with them)
    set(gp_defs)
    if(ARG_FOLLOW_IFDEF)
      # (the resources of @ifdef parts not compiled are none)
      list(APPEND gp_defs --follow-ifdef)
    endif()
    foreach(d IN LISTS ARG_GOC_DEFINES)
      list(APPEND gp_defs -D${d})
    endforeach()
    add_custom_command(OUTPUT ${module_c}
      COMMAND ${CMAKE_COMMAND} -E make_directory ${dir}
      COMMAND ${GEOS_GPGEODE} -o ${module_c} ${gp_defs} ${rev_args} --res ${geode}_res.h
              --objs ${geode}_objs.h ${gp} ${gocs}
      DEPENDS ${gp} ${gocs} ${rev} ${mk_dep} ${GEOS_GPGEODE} geos_host_tools
      COMMENT "gpgeode ${geode}"
      VERBATIM)
    set_source_files_properties(${module_c} PROPERTIES
      OBJECT_DEPENDS "${dir}/${geode}_res.h;${dir}/${geode}_objs.h")
    list(APPEND sources ${wrappers} ${module_c})
    # GEOS's own C library headers (CInclude/Ansi) before the host's:
    # a geode imports the C functions from GEOS, not from the host
    list(APPEND incs ${gp_dir} ${PROJECT_SOURCE_DIR}/CInclude
         ${PROJECT_SOURCE_DIR}/CInclude/Ansi ${PROJECT_SOURCE_DIR}/CInclude)
    list(APPEND defs GEOS_PORT32)
  endif()

  if(GEOS_HOST STREQUAL "dos32")
    if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
      message(FATAL_ERROR "geos_geode: dos32 geodes need DJGPP gcc")
    endif()
    string(REGEX REPLACE "gcc$" "dxe3gen" _dxe3gen "${CMAKE_C_COMPILER}")
    find_program(GEOS_DXE3GEN NAMES ${_dxe3gen} i586-pc-msdosdjgpp-dxe3gen
                 dxe3gen REQUIRED)
    execute_process(COMMAND ${CMAKE_C_COMPILER} -print-libgcc-file-name
                    OUTPUT_VARIABLE _libgcc OUTPUT_STRIP_TRAILING_WHITESPACE)
    add_library(geode_${name}_obj OBJECT ${sources})
    target_compile_options(geode_${name}_obj PRIVATE ${opts})
    target_include_directories(geode_${name}_obj PRIVATE ${incs})
    target_compile_definitions(geode_${name}_obj PRIVATE ${defs})
    # dxe3gen writes dxe_tmp.* into the current directory: one directory
    # per geode, so parallel builds do not collide
    set(work ${CMAKE_CURRENT_BINARY_DIR}/dxe3gen/${name})
    file(MAKE_DIRECTORY ${work})
    add_custom_command(OUTPUT ${geo}
      COMMAND ${GEOS_DXE3GEN} -U -o ${geo} $<TARGET_OBJECTS:geode_${name}_obj>
              ${_libgcc}
      WORKING_DIRECTORY ${work}
      DEPENDS $<TARGET_OBJECTS:geode_${name}_obj>
      COMMAND_EXPAND_LISTS
      COMMENT "dxe3gen ${ARG_FILE}.geo"
      VERBATIM)
    add_custom_target(geode_${name} ALL DEPENDS ${geo})
  else()
    add_library(geode_${name} MODULE ${sources})
    set_target_properties(geode_${name} PROPERTIES
      PREFIX "" SUFFIX ".geo" OUTPUT_NAME ${ARG_FILE}
      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
      POSITION_INDEPENDENT_CODE ON)
    target_compile_options(geode_${name} PRIVATE ${opts})
    target_include_directories(geode_${name} PRIVATE ${incs})
    target_compile_definitions(geode_${name} PRIVATE ${defs})
    # the name in the file (DT_SONAME) tells a debugger which geode it is
    target_link_options(geode_${name} PRIVATE -nostdlib -fno-sanitize=all
      -Wl,-z,now -Wl,--hash-style=both -Wl,-soname,${ARG_FILE}.geo)
    target_link_libraries(geode_${name} PRIVATE gcc)
    if(GEOS_DEBUG_INFO)
      # the debug information goes to <name>.geo.debug: the geode itself
      # stays as small as it is loaded (and embedded in the tests)
      add_custom_command(TARGET geode_${name} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} --only-keep-debug ${geo} ${geo}.debug
        COMMAND ${CMAKE_STRIP} --strip-debug ${geo}
        BYPRODUCTS ${geo}.debug
        VERBATIM)
    endif()
  endif()
  if(ARG_TREE)
    install(FILES ${geo} DESTINATION ${ARG_TREE} COMPONENT runtree)
  endif()
  set(${name}_GEO ${geo} CACHE INTERNAL "the geode ${name}")
endfunction()

# geos_geode_depends(<geode> <target>): the geode is built after <target>
# (a driver's sources include the generated headers of the geode it
# drives).  Where the geode is an object library and a dxe3gen step (dos32,
# djgpp) the objects are what includes the headers, so they wait too.
function(geos_geode_depends name dep)
  add_dependencies(geode_${name} ${dep})
  if(TARGET geode_${name}_obj)
    add_dependencies(geode_${name}_obj ${dep})
  endif()
endfunction()
