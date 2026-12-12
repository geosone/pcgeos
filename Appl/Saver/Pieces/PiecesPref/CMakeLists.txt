# The options of the screen saver "Pieces" (piecespr.geo, SYSTEM/SAVERS) in
# C: piecespref.goc beside piecespref.asm, its tree from piecespref.ui (uic -g).
geos_uic(piecesprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/piecespref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/piecesprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(piecespr FILE piecespr TREE SYSTEM/SAVERS GP piecespref32.gp REV piecespref.rev
           PROTOCOL 2.0
           GOC piecespref.goc ${piecesprefObjs_UI_GOC}
           GOC_DEPENDS ${piecesprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/piecesprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../piecesInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${piecesprefObjs_UI_DIR})
