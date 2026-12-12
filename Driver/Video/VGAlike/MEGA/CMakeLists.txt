# The EGA monochrome driver (mega.geo, 640x350 2 colors): the C device
# part beside the mega*.asm, on Dumb/DumbCom's monochrome part (its own
# device information instead of dumbcomDevInfo.c) and the C vidcom;
# dos32 only.
geos_get_sources(_vidcom vidcom)
geos_get_sources(_dumbcom dumbcom)
list(FILTER _dumbcom EXCLUDE REGEX "dumbcomDevInfo\\.c$")
geos_geode(mega TREE SYSTEM/VIDEO ${_vidcom} ${_dumbcom}
           megaAdmin.c megaDevInfo.c megaStringTab.c
           GP mega32.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${PROJECT_SOURCE_DIR}/Driver/Video/Dumb/DumbCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
