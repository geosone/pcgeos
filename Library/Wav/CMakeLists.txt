# The wav library (wav.geo) in C, beside the asm (wavLocal.h).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(wav ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(wav TREE SYSTEM ${wav}/wav.c ${wav}/adpcm.c
           GP wav32.gp REV wav.rev INCLUDES ${wav})
