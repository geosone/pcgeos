# The Gazelle pen digitizer driver (gazelle.geo): gazelle.asm's device part on
# the serial driver (mouseSerCommon.c), every host.
geos_geode(gazelle TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseSerCommon.c
           gazelle.c GP gazelle32.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_HAS_RATES MOUSE_DONT_ACCELERATE
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
