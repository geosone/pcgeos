# The Hercules video driver (hgc.geo): the C device part beside the hgc*.asm, on
# DumbCom's monochrome part and the C vidcom (dos32).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_dumbcom dumbcom)
geos_geode(hgc TREE SYSTEM/VIDEO ${_vidcom} ${_dumbcom}
           hgcAdmin.c hgcStringTab.c hgcTables.c
           GP hgc32.gp PROTOCOL 5.3
           DEFINITIONS DUMB_DRIVER_H="hgc.h"
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../DumbCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
