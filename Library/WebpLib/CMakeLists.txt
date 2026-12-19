# The WebP library (webplib.geo): static lossy WebP decoding into a GEOS
# huge bitmap, row by row (ImpGraph and Graphvwr use it).  webpfilter.c is
# the twin of webpfilter.asm (the VP8 loop filters).  webplib32.gp has the
# parameters (the entries have the C names there); the 16-bit build keeps
# webplib.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(webplib TREE SYSTEM
           webpapi.c webpbit.c webpdsp.c webpfilter.c webpriff.c webpvp8.c
           GP webplib32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/webplib.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS -Wno-unused-parameter -Wno-sign-compare -Wno-unused-variable
                   -Wno-unused-but-set-variable)
