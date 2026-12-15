# The C and T handheld pen driver (candtpen.geo): candtpen.asm's device part
# on the digitizer's ports (100h-104h, IRQ 7).  dos32 only.
geos_geode(candtpen TREE SYSTEM/MOUSE ../mouseCommon.c candtpen.c
           GP candtpen32.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
