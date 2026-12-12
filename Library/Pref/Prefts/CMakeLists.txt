# The Task Switcher Module of Preferences (prefts.geo, SYSTEM/PREF) in C, beside the
# asm: one .goc per asm file with code; preftsInt.goh has the classes of
# prefts.def.  prefts32.gp has the parameters; the 16-bit build keeps
# prefts.gp.  The protocol is the preference modules' (PREF_MODULE_PROTO
# of config.def).  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefts.ui and the monikers of Art/), uic -g; the uic target is
# preftsObjs, not to clash with prefts.goc.
geos_uic(preftsObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefts.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/preftsUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefts TREE SYSTEM/PREF GP prefts32.gp REV prefts.rev
           PROTOCOL 2.0
           GOC prefts.goc ${preftsObjs_UI_GOC}
           GOC_DEPENDS ${preftsObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/preftsInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/preftsUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${preftsObjs_UI_DIR})
