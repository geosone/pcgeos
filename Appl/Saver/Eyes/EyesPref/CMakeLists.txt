# The options of the screen saver "Eyes" (eyespref.geo, SYSTEM/SAVERS) in
# C: eyespref.goc beside eyespref.asm, its tree from eyespref.ui (uic -g).
geos_uic(eyesprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/eyespref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/eyesprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(eyespf FILE eyespf TREE SYSTEM/SAVERS GP eyespref32.gp
           PROTOCOL 2.0
           GOC eyespref.goc ${eyesprefObjs_UI_GOC}
           GOC_DEPENDS ${eyesprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/eyesprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../eyesInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${eyesprefObjs_UI_DIR})
