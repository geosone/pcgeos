# The CD-ROM library (cdrom.geo) in C, beside the asm: cdextensions.c for
# cdextensions.asm, the MSCDEX calls through ghal_dos_int (dos32; elsewhere
# the library reports no MSCDEX).  CInclude/cdrom.h has the API (the C
# form of Include/cdrom.def), cdrom32.gp the parameters; the 16-bit build
# keeps cdrom.gp.  Port32/ABI.md 13cz.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cdrom TREE SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/cdextensions.c
           GP cdrom32.gp
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
