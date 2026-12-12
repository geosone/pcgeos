# The parental control library (parentc.geo, SYSTEM; "KidGuard") in C,
# beside the asm: parentcManager.goc (the classes), parentControl.goc and
# parentcURLs.goc, one per asm file; parentcInt.goh has what they share,
# CInclude/parentc.goh the API.  parentc32.gp has the parameters; the
# 16-bit build keeps parentc.gp.  The pictures (Art/) are made by the
# Art loop of Library/CMakeLists.txt.  Port32/ABI.md 13cp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The dialogs (parentControl.ui, GPC_ONLY as local.mk for every product
# but NDO2000), uic -g; the uic target is parentcObjs.
geos_uic(parentcObjs ${CMAKE_CURRENT_SOURCE_DIR}/parentControl.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/parentcUIClasses.goh
         DEFINITIONS GPC_ONLY
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(parentc TREE SYSTEM GP parentc32.gp REV ParentC.rev
           GOC parentcManager.goc parentControl.goc parentcURLs.goc
               ${parentcObjs_UI_GOC}
           GOC_DEPENDS ${parentcObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/parentcInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/parentcUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/parentc.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${parentcObjs_UI_DIR})
