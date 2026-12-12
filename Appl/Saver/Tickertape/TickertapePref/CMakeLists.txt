# The options of the screen saver "Ticker Tape" (ttpref.geo,
# SYSTEM/SAVERS) in C: tickertapepref.goc beside tickertapepref.asm, its
# tree from tickertapepref.ui (uic -g).
geos_uic(tickertapeprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/tickertapepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/tickertapeprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(ttpref TREE SYSTEM/SAVERS GP ttpref32.gp REV tickertapepref.rev
           PROTOCOL 2.0
           GOC tickertapepref.goc ${tickertapeprefObjs_UI_GOC}
           GOC_DEPENDS ${tickertapeprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/tickertapeprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../tickertapeInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${tickertapeprefObjs_UI_DIR})
