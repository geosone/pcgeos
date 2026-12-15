# The Fast JPEG decompression library (fjpeg.geo, NewDeal): a JPEG file
# into scan lines, with its own memory chain of movable blocks (the
# "far" pointers of the 16-bit code are flat pointers here; `far` is
# empty).  fjpeg32.gp has the parameters (the entries have the C names
# there); the 16-bit build keeps fjpeg.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(fjpeg TREE SYSTEM GP fjpeg32.gp
           code/decode.c code/init.c code/main.c
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-shift-negative-value
                   -Wno-unknown-pragmas -Wno-comment -Wno-empty-body)
