# The options of the screen saver "Spotlight" (spotlightpref.geo, SYSTEM/SAVERS) in
# C: spotlightpref.goc beside spotlightpref.asm, its tree from spotlightpref.ui (uic -g).
geos_uic(spotlightprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/spotlightpref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/spotlightprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(spotpf FILE spotpf TREE SYSTEM/SAVERS GP spotlightpref32.gp REV spotlightpref.rev
           PROTOCOL 2.0
           GOC spotlightpref.goc ${spotlightprefObjs_UI_GOC}
           GOC_DEPENDS ${spotlightprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/spotlightprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../spotlightInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${spotlightprefObjs_UI_DIR})
