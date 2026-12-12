# The options of the screen saver "Maze" (mazepref.geo, SYSTEM/SAVERS) in
# C: mazepref.goc beside mazepref.asm, its tree from mazepref.ui (uic -g).
geos_uic(mazeprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/mazepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/mazeprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(mazepref FILE mazepref TREE SYSTEM/SAVERS GP mazepref32.gp
           REV mazepref.rev
           PROTOCOL 2.0
           GOC mazepref.goc ${mazeprefObjs_UI_GOC}
           GOC_DEPENDS ${mazeprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/mazeprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../mazeInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${mazeprefObjs_UI_DIR})
