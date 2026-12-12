# The options of the screen saver "String Art" (stringpr.geo, SYSTEM/SAVERS) in
# C: stringpref.goc beside stringpref.asm, its tree from stringpref.ui (uic -g).
geos_uic(stringprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/stringpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/stringprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(stringpr FILE stringpr TREE SYSTEM/SAVERS GP stringpref32.gp REV stringpref.rev
           PROTOCOL 2.0
           GOC stringpref.goc ${stringprefObjs_UI_GOC}
           GOC_DEPENDS ${stringprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/stringprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../stringInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${stringprefObjs_UI_DIR})
