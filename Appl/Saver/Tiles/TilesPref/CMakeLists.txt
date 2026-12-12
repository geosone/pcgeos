# The options of the screen saver "Tiles" (tilespre.geo, SYSTEM/SAVERS) in
# C: tilespref.goc beside tilespref.asm, its tree from tilespref.ui (uic -g).
geos_uic(tilesprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/tilespref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/tilesprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(tilespre FILE tilespre TREE SYSTEM/SAVERS GP tilespref32.gp REV tilespref.rev
           PROTOCOL 2.0
           GOC tilespref.goc ${tilesprefObjs_UI_GOC}
           GOC_DEPENDS ${tilesprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/tilesprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../tilesInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${tilesprefObjs_UI_DIR})
