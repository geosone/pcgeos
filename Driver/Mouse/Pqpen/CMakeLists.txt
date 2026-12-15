# The PoqetPad pen digitizer driver (pqpen.geo): pqpen.asm's device part on
# the PoqetPad's own UART (ports 3e8h, 3eah, IRQ 2).  dos32 only.
geos_geode(pqpen TREE SYSTEM/MOUSE ../mouseCommon.c pqpen.c
           GP pqpen.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
