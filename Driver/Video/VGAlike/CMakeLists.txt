# The drivers of VGA-class hardware (dos32): the C device parts beside
# their asm, on the C vidcom (Driver/Video/VidCom) and ghal_dos.
add_subdirectory(VGACom)
add_subdirectory(VGA)
add_subdirectory(VGA8)
add_subdirectory(SVGA)
add_subdirectory(VGA16)
add_subdirectory(VGA15)
add_subdirectory(VGA24)
add_subdirectory(EGA)
# the EGA monochrome driver, on Dumb/DumbCom's monochrome part
add_subdirectory(MEGA)
