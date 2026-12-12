# The VESA 64K-color driver (vga16.geo): the C device part beside the
# vga16*.asm on the C vidcom; dos32 only (the PC's video BIOS and frame
# buffer through ghal_dos).
geos_get_sources(_vidcom vidcom)
geos_geode(vga16 TREE SYSTEM/VIDEO ${_vidcom}
           vga16Admin.c vga16DevInfo.c vga16Output.c vga16Pointer.c
           vga16StringTab.c vga16Utils.c
           GP vga1632.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
