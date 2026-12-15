# The ANSI C library (ansic.geo, "ANSI C Library") in C, beside the asm:
# one C file per asm file (ansic.c, string_asm.c, memory_asm.c,
# malloc_asm.c, stdlib_asm.c, stdio_asm.c), ctype.c (ctype.h: the 16-bit
# C compilers link their own table, a geode of the port imports it) and
# the C files of the 16-bit
# build (string.c, stdio.c, scanf.c; scanf takes its numbers from
# math.geo).
# ansic32.gp has the parameters; the 16-bit build keeps ansic.gp.
#
# It is GEOS's own C library: its routines must not become calls of the
# host's (or of themselves), so the compiler does not treat them as
# builtins nor recognize its loops as memcpy or memset.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ansic TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/ansic.c
           ${CMAKE_CURRENT_SOURCE_DIR}/string_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/memory_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/malloc_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/stdlib_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/stdio_asm.c
           ${CMAKE_CURRENT_SOURCE_DIR}/string.c
           ${CMAKE_CURRENT_SOURCE_DIR}/ctype.c
           ${CMAKE_CURRENT_SOURCE_DIR}/stdio.c
           ${CMAKE_CURRENT_SOURCE_DIR}/scanf.c
           GP ansic32.gp REV ansic.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS -fno-builtin -fno-tree-loop-distribute-patterns)

# (stdio.c has a comment opened inside a comment, which hides its
# "FALL-THRU" from the compiler)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/stdio.c
  PROPERTIES COMPILE_OPTIONS "-Wno-comment;-Wno-implicit-fallthrough")
