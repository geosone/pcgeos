# The generic mouse driver (genmouse.geo): genmouse.asm's device part on
# the DOS mouse driver (INT 33h, mouseInt33.c: the event handler as a
# real-mode callback of the GHAL).  dos32 only.
geos_geode(genmouse TREE SYSTEM/MOUSE ../mouseCommon.c ../mouseInt33.c
           genmouse.c GP genmouse.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
