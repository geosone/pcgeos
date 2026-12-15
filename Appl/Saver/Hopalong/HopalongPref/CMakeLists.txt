# The options of the screen saver "Hopalong" (hopalongpref.geo, SYSTEM/SAVERS) in
# C: hopalongpref.goc beside hopalongpref.asm, its tree from hopalongpref.ui (uic -g).
geos_uic(hopalongprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/hopalongpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/hopalongprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(hopapf FILE hopapf TREE SYSTEM/SAVERS GP hopalongpref32.gp REV hopalongpref.rev
           PROTOCOL 2.0
           GOC hopalongpref.goc ${hopalongprefObjs_UI_GOC}
           GOC_DEPENDS ${hopalongprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/hopalongprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../hopalongInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${hopalongprefObjs_UI_DIR})
