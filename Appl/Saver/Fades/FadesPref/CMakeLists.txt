# The options of the screen saver "Fades & Wipes" (fadespre.geo, SYSTEM/SAVERS) in
# C: fadespref.goc beside fadespref.asm, its tree from fadespref.ui (uic -g).
geos_uic(fadesprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/fadespref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/fadesprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(fadespre FILE fadespre TREE SYSTEM/SAVERS GP fadespref32.gp REV fadespref.rev
           PROTOCOL 2.0
           GOC fadespref.goc ${fadesprefObjs_UI_GOC}
           GOC_DEPENDS ${fadesprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/fadesprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../fadesInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${fadesprefObjs_UI_DIR})
