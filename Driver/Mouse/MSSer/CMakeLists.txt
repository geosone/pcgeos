# The driver of the Microsoft serial mouse (msser.geo): msser.asm's device part
# on the serial driver (mouseSerCommon.c), every host.
geos_geode(msser TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseSerCommon.c
           msser.c GP msser32.gp PROTOCOL 3.2
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
