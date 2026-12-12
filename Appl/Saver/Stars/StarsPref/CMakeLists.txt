# The options of the screen saver "Stars" (starspre.geo, SYSTEM/SAVERS) in
# C: starspref.goc beside starspref.asm, its tree from starspref.ui (uic -g).
geos_uic(starsprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/starspref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/starsprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(starspre FILE starspre TREE SYSTEM/SAVERS GP starspref32.gp REV starspref.rev
           PROTOCOL 2.0
           GOC starspref.goc ${starsprefObjs_UI_GOC}
           GOC_DEPENDS ${starsprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/starsprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../starsInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${starsprefObjs_UI_DIR})
