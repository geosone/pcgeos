# The CD audio library (cdaudio.lib, Breadbox): the C of the 16-bit build,
# cdaudio_asm.c for cdaudio_asm.asm (the calls of the driver cdados.geo,
# Library/Breadbox/CDADOS).  Port32/ABI.md 13eh.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cdaudio TREE SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/cdaudio_asm.c
           GP cdaudio32.gp REV cdaudio.rev PROTOCOL 1.0
           GOC cdaudio.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/Library/Breadbox/CDADOS
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-parentheses -Wno-unknown-pragmas)
