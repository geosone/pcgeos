# The Change UI Module of Preferences (prefuic.geo, SYSTEM/PREF) in C,
# beside the asm: prefuic.goc, as prefuic.asm; prefuicInt.goh has the
# classes.  prefuic32.gp has the parameters; the 16-bit build keeps
# prefuic.gp.  Port32/ABI.md 13hq.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prefuicObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefuic.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefuicUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefuic TREE SYSTEM/PREF GP prefuic32.gp
           PROTOCOL 2.0
           GOC prefuic.goc ${prefuicObjs_UI_GOC}
           GOC_DEPENDS ${prefuicObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefuicInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefuicUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefuicObjs_UI_DIR})
