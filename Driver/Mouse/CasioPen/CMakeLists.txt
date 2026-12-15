# The Casio Zoomer pen driver (casiopen.geo): casiopen.asm's device part on
# the Zoomer BIOS's pen (int 15h, ah = 70h) and its handler as a GHAL
# real-mode callback.  dos32 only.
geos_geode(casiopen TREE SYSTEM/MOUSE ../mouseCommon.c casiopen.c
           GP casiopen.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE MOUSE_CAN_BE_CALIBRATED
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
