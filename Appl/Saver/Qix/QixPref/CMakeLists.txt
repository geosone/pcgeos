# The options of the screen saver "Qix" (qixpref.geo, SYSTEM/SAVERS) in
# C: qixpref.goc beside qixpref.asm, its tree from qixpref.ui (uic -g).
geos_uic(qixprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/qixpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/qixprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(qixpref FILE qixpref TREE SYSTEM/SAVERS GP qixpref32.gp REV qixpref.rev
           PROTOCOL 2.0
           GOC qixpref.goc ${qixprefObjs_UI_GOC}
           GOC_DEPENDS ${qixprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/qixprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../qixInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${qixprefObjs_UI_DIR})
