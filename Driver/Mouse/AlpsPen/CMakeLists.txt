# The Alps pen digitizer driver (alpspen.geo): alpspen.asm's device part on
# the digitizer's ports (200h-206h, IRQ 1), with calibration and hard icons.
# dos32 only.
geos_geode(alpspen TREE SYSTEM/MOUSE ../mouseCommon.c alpspen.c
           GP alpspen.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE MOUSE_CAN_BE_CALIBRATED
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
