# The VM Tree Data Driver of the Mailbox library (vmtree.drvr) in C, beside
# the asm (one C file for each asm file).  vmtree32.gp has the parameters; the
# 16-bit build keeps vmtree.gp.  Port32/ABI.md 13gm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(vmtree TREE SYSTEM/MBDATA GP vmtree32.gp PROTOCOL 3.0
           vmtreeEntry.c vmtreeUtils.c vmtreeStack.c vmtreeCode.c
           vmtreeRead.c vmtreeWrite.c
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_geode_depends(vmtree geode_mailbox)
