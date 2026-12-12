# The absolute wheel mouse driver (ctmabs.geo): ctmabs.asm's device part
# on the DOS mouse driver's position (INT 33h, mouseInt33.c), for
# Basebox and CuteMouse.  dos32 only.
geos_geode(ctmabs TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseInt33.c
           ctmabs.c GP ctmabs.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE MIDDLE_IS_DOUBLE_PRESS
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
