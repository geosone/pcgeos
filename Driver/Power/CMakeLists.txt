# The C power management drivers (Internal/powerDr.h), beside the asm:
#   Host/     the host's (on GAPI gapi_power_status), every host
#   NoPower/  the empty driver (nopower.asm), every host
#   hltpwr/   HLT when idle (hltpwr.asm), dos32
#   APM11/, APM10/  the APM BIOS (apmpwrManager.asm with APMCommon/),
#             dos32
# Common/ is the code they share (powerCode.asm, powerBattery.asm,
# powerUtils.asm).  The protocol is POWER_PROTO of powerDr.def (3.0).
# Geodes need gcc or clang (module loading).  Port32/ABI.md 7.7.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

add_subdirectory(Host)
add_subdirectory(NoPower)
if(GEOS_HOST STREQUAL "dos32")
  add_subdirectory(hltpwr)
  add_subdirectory(APM11)
  add_subdirectory(APM10)
endif()
