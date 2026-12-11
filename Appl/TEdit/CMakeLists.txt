# The Text File Editor (tedit.app), in C beside the asm: tedit.goc for
# tedit.asm, with SPELL_CONTROL and without FAX_SUPPORT, as local.mk and
# prodFeatures.  tedit32.gp has the parameters; the 16-bit build keeps
# tedit.gp.  Port32/ABI.md 13cd.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (tedit.ui and its monikers in Art/), uic -g with SPELL_CONTROL.
# The prolog declares the editor's classes (teditInt.goh) and the
# region array of TETextEdit, a chunk uic does not write in C (CHUNKS).
# The uic target is teditObjs, not to clash with tedit.goc.
geos_uic(teditObjs ${CMAKE_CURRENT_SOURCE_DIR}/tedit.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/teditUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS SPELL_CONTROL
         CHUNKS TETextRegionArray)

geos_geode(tedit TREE "WORLD/Desk Accessories" GP tedit32.gp REV tedit.rev
           GOC tedit.goc ${teditObjs_UI_GOC}
           GOC_DEPENDS ${teditObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/teditInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/teditUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${teditObjs_UI_DIR})
