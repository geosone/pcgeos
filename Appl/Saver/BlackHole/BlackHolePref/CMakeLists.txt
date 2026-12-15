# The options of the screen saver "BlackHole" (blackholepref.geo, SYSTEM/SAVERS) in
# C: blackholepref.goc beside blackholepref.asm, its tree from blackholepref.ui (uic -g).
geos_uic(blackholeprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/blackholepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/blackholeprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(blackpf FILE blackpf TREE SYSTEM/SAVERS GP blackholepref32.gp REV blackholepref.rev
           PROTOCOL 2.0
           GOC blackholepref.goc ${blackholeprefObjs_UI_GOC}
           GOC_DEPENDS ${blackholeprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/blackholeprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../blackholeInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${blackholeprefObjs_UI_DIR})
