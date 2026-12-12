# The generic screen saver library (saver.geo, SYSTEM) in C, beside the
# asm: one .goc per asm file (saverApplication, saverBitmap, saverCrypt,
# saverFades, saverInput, saverPassword, saverRandom, saverStrings,
# saverUtils, saverVector; saverManager.asm only includes them, saverC.asm
# has the C stubs, which are the routines themselves here).  saverInt.goh
# has what they share, CInclude/saver.goh the API.  saver32.gp has the
# parameters; the 16-bit build keeps saver.gp.  The product is GPC
# (local.mk).  Port32/ABI.md 13co.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The password dialog (saver.ui), uic -g; the uic target is saverObjs.
geos_uic(saverObjs ${CMAKE_CURRENT_SOURCE_DIR}/saver.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/saverUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS GPC
         CHUNKS SaverPasswordStyle)

geos_geode(saver TREE SYSTEM GP saver32.gp REV saver.rev
           GOC saverApplication.goc saverBitmap.goc saverCrypt.goc
               saverFades.goc saverInput.goc saverPassword.goc
               saverRandom.goc saverStrings.goc saverUtils.goc
               saverVector.goc ${saverObjs_UI_GOC}
           GOC_DEPENDS ${saverObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/saverInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/saverUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${saverObjs_UI_DIR})
