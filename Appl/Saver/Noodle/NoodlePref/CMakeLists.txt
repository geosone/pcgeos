# The options of the screen saver "Noodle" (noodlepr.geo, SYSTEM/SAVERS) in
# C: noodlepref.goc beside noodlepref.asm, its tree from noodlepref.ui (uic -g).
geos_uic(noodleprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/noodlepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/noodleprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(noodlepr FILE noodlepr TREE SYSTEM/SAVERS GP noodlepref32.gp REV noodlepref.rev
           PROTOCOL 2.0
           GOC noodlepref.goc ${noodleprefObjs_UI_GOC}
           GOC_DEPENDS ${noodleprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/noodleprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../noodleInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${noodleprefObjs_UI_DIR})
