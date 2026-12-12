# The options of the screen saver "Swarm" (swarmpre.geo, SYSTEM/SAVERS) in
# C: swarmpref.goc beside swarmpref.asm, its tree from swarmpref.ui (uic -g).
geos_uic(swarmprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/swarmpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/swarmprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(swarmpre FILE swarmpre TREE SYSTEM/SAVERS GP swarmpref32.gp
           REV swarmpref.rev
           PROTOCOL 2.0
           GOC swarmpref.goc ${swarmprefObjs_UI_GOC}
           GOC_DEPENDS ${swarmprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/swarmprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../swarmInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${swarmprefObjs_UI_DIR})
