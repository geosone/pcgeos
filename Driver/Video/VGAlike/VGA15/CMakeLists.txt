# The VESA 32K-color driver (vga15.geo): the C device part beside the
# vga15*.asm on the C vidcom; dos32 only (the PC's video BIOS and frame
# buffer through ghal_dos).
geos_get_sources(_vidcom vidcom)
geos_geode(vga15 TREE SYSTEM/VIDEO ${_vidcom}
           vga15Admin.c vga15DevInfo.c vga15Output.c vga15Pointer.c
           vga15StringTab.c vga15Utils.c
           GP vga1532.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
