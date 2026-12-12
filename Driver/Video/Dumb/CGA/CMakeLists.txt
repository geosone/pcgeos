# The CGA driver (cga.geo): the C device part beside the cga*.asm, on
# DumbCom's monochrome part and the C vidcom (dos32).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_dumbcom dumbcom)
geos_geode(cga TREE SYSTEM/VIDEO ${_vidcom} ${_dumbcom}
           cgaAdmin.c cgaStringTab.c
           GP cga32.gp PROTOCOL 5.3
           DEFINITIONS DUMB_DRIVER_H="cga.h"
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../DumbCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
