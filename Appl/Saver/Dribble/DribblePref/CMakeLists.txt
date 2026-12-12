# The options of the screen saver "Dribble" (dribblep.geo, SYSTEM/SAVERS) in
# C: dribblepref.goc beside dribblepref.asm, its tree from dribblepref.ui (uic -g).
geos_uic(dribbleprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/dribblepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/dribbleprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(dribblep FILE dribblep TREE SYSTEM/SAVERS GP dribblepref32.gp REV dribblepref.rev
           PROTOCOL 2.0
           GOC dribblepref.goc ${dribbleprefObjs_UI_GOC}
           GOC_DEPENDS ${dribbleprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/dribbleprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../dribbleInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${dribbleprefObjs_UI_DIR})
