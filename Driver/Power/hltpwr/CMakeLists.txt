# The HLT power management driver (hltpwr.geo): hltpwr.asm in hltpwr.c,
# on ../Common/powerCode.c.  dos32 only: it halts the CPU in real mode
# (ghal_dos_call).  Port32/ABI.md 7.7.
geos_geode(hltpwr TREE SYSTEM/POWER ../Common/powerCode.c hltpwr.c
           GP hltpwr32.gp PROTOCOL 3.0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/../Common)
