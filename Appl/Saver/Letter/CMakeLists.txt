# The screen saver "Letter" (letter.geo, SYSTEM/SAVERS) in C: letter.goc beside
# letter.asm, the application object of letter.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(letterObjs ${CMAKE_CURRENT_SOURCE_DIR}/letter.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/letterInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(letter TREE SYSTEM/SAVERS GP letter32.gp REV letter.rev
           GOC letter.goc ${letterObjs_UI_GOC}
           GOC_DEPENDS ${letterObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/letterInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${letterObjs_UI_DIR})

add_subdirectory(LetterPref)
