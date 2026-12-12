# The options of the screen saver "Melt" (meltpref.geo, SYSTEM/SAVERS) in
# C: meltpref.goc beside meltpref.asm, its tree from meltpref.ui (uic -g).
geos_uic(meltprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/meltpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/meltprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(meltpref FILE meltpref TREE SYSTEM/SAVERS GP meltpref32.gp REV meltpref.rev
           PROTOCOL 2.0
           GOC meltpref.goc ${meltprefObjs_UI_GOC}
           GOC_DEPENDS ${meltprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/meltprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../meltInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${meltprefObjs_UI_DIR})
