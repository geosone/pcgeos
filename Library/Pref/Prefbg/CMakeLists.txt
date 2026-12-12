# The Background module of Preferences (prefbg.geo, SYSTEM/PREF) in C, beside
# the asm: prefbg.goc, prefbgChooseList.goc and prefbgDialog.goc, one
# per asm file; prefbgInt.goh has the classes.  prefbg32.gp has the parameters; the 16-bit build
# keeps prefbg.gp.  The protocol is the preference modules'
# (PREF_MODULE_PROTO_MAJOR/MINOR, local.mk's PROTOCONST).
# Port32/ABI.md 13cl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefbg.ui and the monikers of Art/), uic -g; the uic target
# is prefbgObjs, not to clash with prefbg.goc.
geos_uic(prefbgObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefbg.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefbgUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefbg TREE SYSTEM/PREF GP prefbg32.gp REV prefbg.rev
           PROTOCOL 2.0
           GOC prefbg.goc prefbgChooseList.goc prefbgDialog.goc
               ${prefbgObjs_UI_GOC}
           GOC_DEPENDS ${prefbgObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefbgInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefbgUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefbgObjs_UI_DIR})
