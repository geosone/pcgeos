# The Super VGA 16-color driver (svga.geo, 800x600 16 colors): the C
# device part beside the svga*.asm, on the planar VGACom part and the C
# vidcom; dos32 only (the PC's video BIOS, ports and planes through
# ghal_dos and ghal_io).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_vgacom vgacom)
geos_geode(svga TREE SYSTEM/VIDEO ${_vidcom} ${_vgacom}
           svgaAdmin.c svgaDevInfo.c svgaStringTab.c
           GP svga32.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../VGACom
                    ${CMAKE_CURRENT_SOURCE_DIR})
