# The Specific UI Module of Preferences (prefspui.geo, SYSTEM/PREF) in C,
# beside the asm: prefspui.goc (prefspui.asm, prefspuiDialog.asm,
# prefspuiDynamicList.asm and psDescriptiveDL.asm); prefspuiInt.goh has
# the classes.  prefspui32.gp has the parameters; the 16-bit build keeps
# prefspui.gp.  Port32/ABI.md 13hx.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prefspuiObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefspui.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefspuiUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(prefspui TREE SYSTEM/PREF GP prefspui32.gp
           PROTOCOL 2.0
           GOC prefspui.goc ${prefspuiObjs_UI_GOC}
           GOC_DEPENDS ${prefspuiObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefspuiInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefspuiUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefspuiObjs_UI_DIR})
