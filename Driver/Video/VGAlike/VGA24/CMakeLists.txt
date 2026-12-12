# The VESA TrueColor driver (vga24.geo): the C device part beside the
# vga24*.asm on the C vidcom; dos32 only (the PC's video BIOS and frame
# buffer through ghal_dos).
geos_get_sources(_vidcom vidcom)
geos_geode(vga24 TREE SYSTEM/VIDEO ${_vidcom}
           vga24Admin.c vga24DevInfo.c vga24Output.c vga24Pointer.c
           vga24StringTab.c vga24Utils.c
           GP vga2432.gp PROTOCOL 5.3
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Video/VidCom
                    ${CMAKE_CURRENT_SOURCE_DIR})
