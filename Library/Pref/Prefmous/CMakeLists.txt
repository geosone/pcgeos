# The Mouse module of Preferences (prefmous.geo, SYSTEM/PREF) in C, beside
# the asm: prefmous.goc, prefmousDialog.goc, prefmousTrigger.goc,
# prefmousList.goc, prefmousPortList.goc and prefmousDriverDialog.goc,
# one per asm file; prefmousInt.goh has the classes.  prefmous32.gp has
# the parameters; the 16-bit build keeps prefmous.gp.  The protocol is
# the preference modules' (PREF_MODULE_PROTO_MAJOR/MINOR, local.mk's
# PROTOCONST).  Port32/ABI.md 13cl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefmous.ui and the monikers of Art/), uic -g; the uic target
# is prefmousObjs, not to clash with prefmous.goc.
geos_uic(prefmousObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefmous.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefmousUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefmous TREE SYSTEM/PREF GP prefmous32.gp REV prefmous.rev
           PROTOCOL 2.0
           GOC prefmous.goc prefmousDialog.goc prefmousTrigger.goc
               prefmousList.goc prefmousPortList.goc
               prefmousDriverDialog.goc ${prefmousObjs_UI_GOC}
           GOC_DEPENDS ${prefmousObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefmousInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefmousUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefmousObjs_UI_DIR})
