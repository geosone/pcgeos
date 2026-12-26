# The File Data Driver of the Mailbox library (filedd.drvr) in C, beside the
# asm (one C file for each asm file: the strategy and the table,
# the utilities, the body functions, the read side and the write side).
# filedd32.gp has the parameters; the 16-bit build keeps filedd.gp.
# Port32/ABI.md 13gl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(filedd TREE SYSTEM/MBDATA GP filedd32.gp PROTOCOL 3.0
           fileddEntry.c fileddUtils.c fileddBody.c fileddRead.c fileddWrite.c
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_geode_depends(filedd geode_mailbox)
