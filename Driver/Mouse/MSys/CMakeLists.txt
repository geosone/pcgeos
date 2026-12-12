# The driver of the Mouse Systems serial mouse (msys.geo): msys.asm's device part
# on the serial driver (mouseSerCommon.c), every host.
geos_geode(msys TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseSerCommon.c
           msys.c GP msys32.gp PROTOCOL 3.2
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
