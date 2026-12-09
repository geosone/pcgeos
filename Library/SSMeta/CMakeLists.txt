# The spreadsheet meta library (ssmeta.geo, "SSheet Meta Library") in C,
# beside the asm: one file per asm file (.goc for the clipboard's types).
# A scrap is a header block and five huge arrays of entries in a VM file
# (the clipboard's or a document's), DOS16 data (Port32/ABI.md 13bk).
# ssmeta32.gp has the parameters; the 16-bit build keeps ssmeta.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ssmeta TREE SYSTEM
           GP ssmeta32.gp REV ssmeta.rev
           GOC ssmetaManager.goc ssmetaInitAndExitCode.goc ssmetaMain.goc
               ssmetaUtils.goc ssmetaDataRecord.goc ssmetaC.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ssmetaInt.h
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
