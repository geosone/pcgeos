# The Video module of Preferences (prefvid.geo, SYSTEM/PREF) in C, beside
# the asm: prefvid.goc, prefvidDeviceList.goc and prefvidDialog.goc, one
# per asm file (prefvidGadgets.asm is GPC_VERSION only); prefvidInt.goh
# has the classes.  prefvid32.gp has the parameters; the 16-bit build
# keeps prefvid.gp.  The protocol is the preference modules'
# (PREF_MODULE_PROTO_MAJOR/MINOR, local.mk's PROTOCONST).
# Port32/ABI.md 13cl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefvid.ui and the monikers of Art/), uic -g; the uic target
# is prefvidObjs, not to clash with prefvid.goc.
geos_uic(prefvidObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefvid.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefvidUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefvid TREE SYSTEM/PREF GP prefvid32.gp REV prefvid.rev
           PROTOCOL 2.0
           GOC prefvid.goc prefvidDeviceList.goc prefvidDialog.goc
               ${prefvidObjs_UI_GOC}
           GOC_DEPENDS ${prefvidObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefvidInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefvidUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefvidObjs_UI_DIR})
