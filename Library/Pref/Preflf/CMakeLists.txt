# The Look & Feel Module of Preferences (preflf.geo, SYSTEM/PREF) in C,
# beside the asm: preflf.goc (preflf.asm, preflfDialog.asm,
# preflfFontItemGroup.asm, preflfMinuteValue.asm,
# preflfSameBooleanGroup.asm and preflfWidthValue.asm); preflfInt.goh
# has the classes.  preflf32.gp has the parameters; the 16-bit build
# keeps preflf.gp.  Port32/ABI.md 13hw.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(preflfObjs ${CMAKE_CURRENT_SOURCE_DIR}/preflf.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/preflfUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(preflf TREE SYSTEM/PREF GP preflf32.gp REV preflf.rev
           PROTOCOL 2.0
           GOC preflf.goc ${preflfObjs_UI_GOC}
           GOC_DEPENDS ${preflfObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflfInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflfUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${preflfObjs_UI_DIR})
