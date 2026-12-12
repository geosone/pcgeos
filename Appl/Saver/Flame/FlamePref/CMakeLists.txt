# The options of the screen saver "Flame Fractal" (flamepre.geo, SYSTEM/SAVERS) in
# C: flamepref.goc beside flamepref.asm, its tree from flamepref.ui (uic -g).
geos_uic(flameprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/flamepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/flameprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(flamepre FILE flamepre TREE SYSTEM/SAVERS GP flamepref32.gp REV flamepref.rev
           PROTOCOL 2.0
           GOC flamepref.goc ${flameprefObjs_UI_GOC}
           GOC_DEPENDS ${flameprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/flameprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../flameInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${flameprefObjs_UI_DIR})
