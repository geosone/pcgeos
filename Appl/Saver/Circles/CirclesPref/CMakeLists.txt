# The options of the screen saver "Circles" (circlesp.geo, SYSTEM/SAVERS) in
# C: circlespref.goc beside circlespref.asm, its tree from circlespref.ui (uic -g).
geos_uic(circlesprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/circlespref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/circlesprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(circlesp FILE circlesp TREE SYSTEM/SAVERS GP circlespref32.gp REV circlespref.rev
           PROTOCOL 2.0
           GOC circlespref.goc ${circlesprefObjs_UI_GOC}
           GOC_DEPENDS ${circlesprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/circlesprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../circlesInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${circlesprefObjs_UI_DIR})
