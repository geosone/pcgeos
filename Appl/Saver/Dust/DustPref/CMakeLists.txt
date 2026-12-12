# The options of the screen saver "Dust" (dustpref.geo, SYSTEM/SAVERS) in
# C: dustpref.goc beside dustpref.asm, its tree from dustpref.ui (uic -g).
geos_uic(dustprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/dustpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/dustprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(dustpref FILE dustpref TREE SYSTEM/SAVERS GP dustpref32.gp REV dustpref.rev
           PROTOCOL 2.0
           GOC dustpref.goc ${dustprefObjs_UI_GOC}
           GOC_DEPENDS ${dustprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/dustprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../dustInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${dustprefObjs_UI_DIR})
