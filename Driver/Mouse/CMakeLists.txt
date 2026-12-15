# The C mouse drivers: the common part (mouseCommon.c, beside
# mouseCommon.asm) and a device part per driver.  The protocol is
# MOUSE_PROTO of mouseDr.def (3.2), as the DOS16 drivers have it.
#   Host/    the host's pointer (ghal_input), every host
#   PS2/     a PS/2 mouse (ps2.asm), dos32
#   imps2/   an IntelliMouse PS/2 wheel mouse (imps2.asm), dos32
#   MSSer/, LogiSer/, MSys/  serial mice (msser.asm, logiser.asm,
#            msys.asm) on the serial driver, every host
#   GenMouse/, ctm/, ctmabs/  on a DOS mouse driver (INT 33h: genmouse.asm,
#            ctm.asm, ctmabs.asm), dos32
# The PS/2 drivers share mousePS2Bios.c: the PS/2 services of the BIOS,
# which DOS16 called, on the keyboard controller; the serial ones
# mouseSerCommon.c (mouseSerCommon.asm), the INT 33h ones mouseInt33.c
# (the int calls and the event handler as a real-mode callback).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

add_subdirectory(Host)
add_subdirectory(MSSer)
add_subdirectory(LogiSer)
add_subdirectory(MSys)
add_subdirectory(Gazelle)
add_subdirectory(Scripen)
if(GEOS_HOST STREQUAL "dos32")
  add_subdirectory(PS2)
  add_subdirectory(imps2)
  add_subdirectory(GenMouse)
  add_subdirectory(ctm)
  add_subdirectory(ctmabs)
  add_subdirectory(Pqpen)
  add_subdirectory(GridPen)
  add_subdirectory(CandTPen)
  add_subdirectory(CasioPen)
  add_subdirectory(AlpsPen)
endif()
