# The International module of Preferences (system/pref/prefintl.geo) in
# C beside the asm: prefintl.goc, prefintlDialog.goc and
# prefintlCustomSpin.goc for the asm files the build includes (the Gengo
# of prefintlGengo.asm is Japanese only, not built).  prefintl32.gp has
# the parameters; the 16-bit build keeps prefintl.gp.  prefintlInt.goh
# has the classes; the protocol is PREF_MODULE_PROTO (local.mk).
# Port32/ABI.md 13cm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefintl.ui and the monikers of Art/), uic -g.
geos_uic(prefintlObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefintl.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefintlUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(prefintl TREE SYSTEM/PREF GP prefintl32.gp PROTOCOL 2.0
           REV ${CMAKE_CURRENT_SOURCE_DIR}/prefintl.rev
           GOC prefintl.goc prefintlDialog.goc prefintlCustomSpin.goc
               ${prefintlObjs_UI_GOC}
           GOC_DEPENDS ${prefintlObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefintlInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefintlUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefintlObjs_UI_DIR})
add_dependencies(geode_prefintl geode_config)
