# The MCGA video driver (mcga.geo): the C device part beside the mcga*.asm, on
# DumbCom's monochrome part and the C vidcom (dos32).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_dumbcom dumbcom)
geos_geode(mcga TREE SYSTEM/VIDEO ${_vidcom} ${_dumbcom}
           mcgaAdmin.c mcgaStringTab.c
           GP mcga32.gp PROTOCOL 5.3
           DEFINITIONS DUMB_DRIVER_H="mcga.h"
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../DumbCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
