# The GRiDPAD pen driver (gridpen.geo): gridpen.asm's device part on the
# pad's BIOS pen overlay (int 15h, ah = e4h).  dos32 only.
geos_geode(gridpen TREE SYSTEM/MOUSE ../mouseCommon.c gridpen.c
           GP gridpen.gp PROTOCOL 3.2
           DEFINITIONS MOUSE_DONT_ACCELERATE
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Mouse)
