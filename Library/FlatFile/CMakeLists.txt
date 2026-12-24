# The flat file database library (ffile.lib) built from its goc files,
# beside the asm (ffmanagerManager.asm is the entry, in
# FFManager/ffmanagerManager.goc).  The tool monikers are the checked-in
# Art/mkr*.goh.  ffile32.gp has the parameters; the 16-bit build keeps
# ffile.gp.  Port32/ABI.md 13fi.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_ff ${CMAKE_CURRENT_SOURCE_DIR})
set(_ff_goc FFManager/ffmanagerManager.goc)
foreach(f ffDatabase ffDatabaseCreate ffDatabaseFieldOrder ffDatabaseFields
          ffDatabaseFloatController ffDatabaseImpex ffDatabaseLabels
          ffDatabaseLayout ffDatabaseMeta ffDatabaseParse ffDatabasePaste
          ffDatabaseRCP ffDatabaseSort ffDatabaseSubset ffDatabaseText
          ffPageLayoutRect)
  list(APPEND _ff_goc Database/${f}.goc)
endforeach()
list(APPEND _ff_goc ExprBuilder/ffExprBuilder.goc
     FieldProperties/ffFieldEdges.goc FieldProperties/ffFieldProperties.goc
     FieldProperties/ffFpText.goc GrObj/ffGrObjBody.goc
     Localization/ffStrings.goc RecordControl/ffRCPValue.goc
     RecordControl/ffRecordControl.goc RecordControl/ffRecordControlUI.goc
     TreasureChest/ffTreasureChest.goc)

geos_geode(ffile TREE SYSTEM GP ffile32.gp REV flatfile.rev
           GOC ${_ff_goc}
           GOC_DEPENDS ${_ff}/extern.h ${_ff}/ffFatal.h
                       ${_ff}/Database/ffdExtrn.h
           INCLUDES ${_ff} ${_ff}/Database)
geos_geode_depends(ffile geode_ssheet)
geos_geode_depends(ffile geode_ssmeta)
geos_geode_depends(ffile geode_grobj)
