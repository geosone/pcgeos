# The options of the screen saver "Letter" (letterpref.geo, SYSTEM/SAVERS) in
# C: letterpref.goc beside letterpref.asm, its tree from letterpref.ui (uic -g).
geos_uic(letterprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/letterpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/letterprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(ltrpref FILE ltrpref TREE SYSTEM/SAVERS GP letterpref32.gp REV letterpref.rev
           PROTOCOL 2.0
           GOC letterpref.goc ${letterprefObjs_UI_GOC}
           GOC_DEPENDS ${letterprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/letterprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../letterInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${letterprefObjs_UI_DIR})
