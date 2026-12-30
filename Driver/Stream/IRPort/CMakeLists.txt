# The IR port driver (irport.geo) in C, beside irportMain.asm: the IrLPT
# printer port (Port32/ABI.md 13ii).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# protocol: IRPORT_PROTO (irportDr.def): STREAM_PROTO + 1.0
geos_geode(irport TREE SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/irportMain.c
           GP irport32.gp PROTOCOL 4.0
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/NetUtils)
