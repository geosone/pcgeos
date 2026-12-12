# The options of the screen saver "Worms" (wormspre.geo, SYSTEM/SAVERS) in
# C: wormspref.goc beside wormspref.asm, its tree from wormspref.ui (uic -g).
geos_uic(wormsprefObjs ${CMAKE_CURRENT_SOURCE_DIR}/wormspref.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/wormsprefUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)

geos_geode(wormspre FILE wormspre TREE SYSTEM/SAVERS GP wormspref32.gp
           REV wormspref.rev
           PROTOCOL 2.0
           GOC wormspref.goc ${wormsprefObjs_UI_GOC}
           GOC_DEPENDS ${wormsprefObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/wormsprefUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../wormsInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..
                    ${wormsprefObjs_UI_DIR})
