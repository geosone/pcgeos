# The AT&T 6300 video driver (att6300.geo): the C device part beside the att6300*.asm, on
# DumbCom's monochrome part and the C vidcom (dos32).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_dumbcom dumbcom)
geos_geode(att6300 TREE SYSTEM/VIDEO ${_vidcom} ${_dumbcom}
           att6300Admin.c att6300StringTab.c
           GP att630032.gp PROTOCOL 5.3
           DEFINITIONS DUMB_DRIVER_H="att6300.h"
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../DumbCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
