# The Scriptel pen digitizer driver (scripen.geo): scripen.asm's device part on
# the serial driver (mouseSerCommon.c), every host.
geos_geode(scripen TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseSerCommon.c
           scripen.c GP scripen32.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_HAS_RATES MOUSE_DONT_ACCELERATE
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
