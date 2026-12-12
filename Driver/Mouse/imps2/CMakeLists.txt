# The IntelliMouse PS/2 wheel mouse driver (imps2.geo): imps2.asm's
# device part on the PS/2 BIOS services of mousePS2Bios.c (the 8042,
# IRQ 12).  dos32 only.
geos_geode(imps2 TREE SYSTEM/MOUSE ../mouseCommon.c ../mousePS2Bios.c
           imps2.c GP imps2.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_HAS_RATES MIDDLE_IS_DOUBLE_PRESS
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
