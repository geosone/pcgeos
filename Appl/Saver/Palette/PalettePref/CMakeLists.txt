# The options of the screen saver "Palette" (palettepref.geo, SYSTEM/SAVERS) in
# C: palettepref.goc beside palettepref.asm, its tree from palettepref.ui (uic -g).
geos_uic(paletteprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/palettepref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/paletteprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(paletpf FILE paletpf TREE SYSTEM/SAVERS GP palettepref32.gp REV palettepref.rev
           PROTOCOL 2.0
           GOC palettepref.goc ${paletteprefObjs_UI_GOC}
           GOC_DEPENDS ${paletteprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/paletteprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../paletteInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${paletteprefObjs_UI_DIR})
