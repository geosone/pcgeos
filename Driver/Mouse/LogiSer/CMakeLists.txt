# The driver of the Logitech serial mouse (logiser.geo): logiser.asm's device part
# on the serial driver (mouseSerCommon.c), every host.
geos_geode(logiser TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseSerCommon.c
           logiser.c GP logiser32.gp PROTOCOL 3.2 DEFINITIONS MOUSE_HAS_RATES
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
