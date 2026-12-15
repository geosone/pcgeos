# The options of the screen saver "Pith" (pithpref.geo, SYSTEM/SAVERS) in
# C: pithpref.goc beside pithpref.asm, its tree from pithpref.ui (uic -g).
geos_uic(pithprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/pithpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/pithprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(pithpf FILE pithpf TREE SYSTEM/SAVERS GP pithpref32.gp
           PROTOCOL 2.0
           GOC pithpref.goc ${pithprefObjs_UI_GOC}
           GOC_DEPENDS ${pithprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/pithprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../pithInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${pithprefObjs_UI_DIR})
