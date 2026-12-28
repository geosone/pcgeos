# The Power Module of Preferences (prefpm.geo, SYSTEM/PREF) in C,
# beside the asm: prefpm.goc, as prefpm.asm; prefpmInt.goh has the
# classes.  prefpm32.gp has the parameters; the 16-bit build keeps
# prefpm.gp.  The pictures (Art/mkrPrefPM.ui) are the 16-bit
# build's (its PCX file is not in the repository).  Port32/ABI.md 13hs.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prefpmObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefpm.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefpmUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(prefpm TREE SYSTEM/PREF GP prefpm32.gp
           PROTOCOL 2.0
           GOC prefpm.goc ${prefpmObjs_UI_GOC}
           GOC_DEPENDS ${prefpmObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefpmInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefpmUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefpmObjs_UI_DIR})
