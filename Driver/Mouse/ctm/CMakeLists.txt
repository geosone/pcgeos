# The CuteMouse wheel mouse driver (ctm.geo): ctm.asm's device part on
# the DOS mouse driver (INT 33h, mouseInt33.c), the wheel included.
# dos32 only.
geos_geode(ctm TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseInt33.c ctm.c
           GP ctm.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE MIDDLE_IS_DOUBLE_PRESS
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
