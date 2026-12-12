# The empty power management driver (nopower.geo): nopower.asm in
# nopower.c and nopowerStrings.goc, on the common power code of
# ../Common (powerCode.c, powerBattery.c, powerUtils.goc).  Every host:
# it touches no hardware.  Port32/ABI.md 7.7.
geos_geode(nopower TREE SYSTEM/POWER
           ../Common/powerCode.c ../Common/powerBattery.c nopower.c
           GOC ../Common/powerUtils.goc nopowerStrings.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../Common/powerCommon.h
                       ${CMAKE_CURRENT_SOURCE_DIR}/nopower.h
           GP nopower32.gp PROTOCOL 3.0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/../Common)
