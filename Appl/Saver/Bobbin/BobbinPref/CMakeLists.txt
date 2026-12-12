# The options of the screen saver "Bobbin" (bobbinpr.geo, SYSTEM/SAVERS) in
# C: bobbinpref.goc beside bobbinpref.asm, its tree from bobbinpref.ui (uic -g).
geos_uic(bobbinprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/bobbinpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bobbinprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(bobbinpr FILE bobbinpr TREE SYSTEM/SAVERS GP bobbinpref32.gp REV bobbinpref.rev
           PROTOCOL 2.0
           GOC bobbinpref.goc ${bobbinprefObjs_UI_GOC}
           GOC_DEPENDS ${bobbinprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bobbinprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../bobbinInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${bobbinprefObjs_UI_DIR})
