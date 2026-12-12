# The double-scan CGA video driver (dscga.geo): the C device part beside the dscga*.asm, on
# DumbCom's monochrome part and the C vidcom (dos32).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_dumbcom dumbcom)
geos_geode(dscga TREE SYSTEM/VIDEO ${_vidcom} ${_dumbcom}
           dscgaAdmin.c dscgaStringTab.c
           GP dscga32.gp PROTOCOL 5.3
           DEFINITIONS DUMB_DRIVER_H="dscga.h"
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../DumbCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
