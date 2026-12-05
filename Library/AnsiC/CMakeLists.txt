# The ANSI C library (ansic.geo, "ANSI C Library") in C, beside the asm:
# one C file per asm file (ansic.c, string_asm.c, memory_asm.c,
# malloc_asm.c) and the C files of the 16-bit build (string.c).
# ansic32.gp has the parameters; the 16-bit build keeps ansic.gp.
#
# It is GEOS's own C library: its routines must not become calls of the
# host's (or of themselves), so the compiler does not treat them as
# builtins nor recognize its loops as memcpy or memset.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ansic
           ${CMAKE_CURRENT_SOURCE_DIR}/ansic.c
           ${CMAKE_CURRENT_SOURCE_DIR}/string_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/memory_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/malloc_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/string.c
           GP ansic32.gp REV ansic.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS -fno-builtin -fno-tree-loop-distribute-patterns)
