# The Print Spool Transport Driver of the Mailbox library (spooltd.drvr) in
# C, beside the asm (one C file for each asm file: the strategy and the table,
# the medium, the formats, the address controller and the transmission; the
# texts of spooltd.ui and the numbers of the two messages the transmission
# waits for are spooltdStrings.goc).  spooltd32.gp has the parameters; the
# 16-bit build keeps spooltd.gp.  Port32/ABI.md 13he.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(spooltd TREE SYSTEM/MBTRANS GP spooltd32.gp PROTOCOL 4.0
           spooltdEntry.c spooltdMedium.c spooltdMisc.c spooltdAddress.c
           spooltdTransmit.c
           GOC ${CMAKE_CURRENT_SOURCE_DIR}/spooltdStrings.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_geode_depends(spooltd geode_mailbox)
geos_geode_depends(spooltd geode_spool)
