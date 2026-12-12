# The options of the Sand screen saver (sandpref.geo, SYSTEM/SAVERS) in
# C: sandpref.goc beside sandpref.asm, its tree from sandpref.ui (uic -g).
geos_uic(sandprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/sandpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/sandprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(sandpref TREE SYSTEM/SAVERS GP sandpref32.gp REV sandpref.rev
           PROTOCOL 2.0
           GOC sandpref.goc ${sandprefObjs_UI_GOC}
           GOC_DEPENDS ${sandprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/sandprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../sandInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${sandprefObjs_UI_DIR})
