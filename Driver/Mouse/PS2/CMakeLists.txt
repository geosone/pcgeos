# The PS/2 mouse driver (ps2.geo): ps2.asm's device part on the PS/2
# BIOS services of mousePS2Bios.c (the 8042, IRQ 12).  dos32 only.
geos_geode(ps2 TREE SYSTEM/MOUSE ../mouseCommon.c ../mousePS2Bios.c ps2.c
           GP ps2.gp PROTOCOL 3.2 DEFINITIONS MOUSE_HAS_RATES
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
