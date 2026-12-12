# The VESA 256-color driver (vga8.geo): the C device part beside the
# vga8*.asm on the C vidcom; dos32 only (the PC's video BIOS and frame
# buffer through ghal_dos).
geos_get_sources(_vidcom vidcom)
geos_geode(vga8 TREE SYSTEM/VIDEO ${_vidcom}
           vga8Admin.c vga8DevInfo.c vga8Dither.c vga8Output.c
           vga8Palette.c vga8Pointer.c vga8StringTab.c vga8Utils.c
           GP vga832.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
