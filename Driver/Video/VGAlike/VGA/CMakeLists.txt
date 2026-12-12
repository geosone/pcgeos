# The standard VGA driver (vga.geo, 640x480 16 colors): the C device
# part beside the vga*.asm, on the planar VGACom part and the C vidcom;
# dos32 only (the PC's video BIOS and planes through ghal_dos).
geos_get_sources(_vidcom vidcom)
geos_get_sources(_vgacom vgacom)
geos_geode(vga TREE SYSTEM/VIDEO ${_vidcom} ${_vgacom}
           vgaAdmin.c vgaDevInfo.c vgaStringTab.c
           GP vga32.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR}/../VGACom
                    ${CMAKE_CURRENT_SOURCE_DIR})
