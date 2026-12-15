# The pager module of Preferences (prefpag.geo, SYSTEM/PREF) in C, beside
# the asm: prefpag.goc (the code) and prefpagManager.goc (the classes);
# prefpagInt.goh has the classes.  prefpag32.gp has the parameters; the
# 16-bit build keeps prefpag.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefpag.ui and the monikers of Art/), uic -g; the uic target
# is prefpagObjs, not to clash with prefpag.goc.
geos_uic(prefpagObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefpag.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefpagUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefpag TREE SYSTEM/PREF GP prefpag32.gp
           PROTOCOL 2.0
           GOC prefpag.goc prefpagManager.goc ${prefpagObjs_UI_GOC}
           GOC_DEPENDS ${prefpagObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefpagInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefpagUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefpagObjs_UI_DIR})
