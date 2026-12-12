# The KidGuard module of Preferences (prefpntc.geo, SYSTEM/PREF) in C,
# beside the asm: prefpntc.goc, as prefpntc.asm; prefpntcInt.goh has the
# classes.  It works through the parental control library
# (Library/ParentC).  prefpntc32.gp has the parameters; the 16-bit build
# keeps prefpntc.gp.  The protocol is the preference modules'
# (PREF_MODULE_PROTO_MAJOR/MINOR, local.mk's PROTOCONST).
# Port32/ABI.md 13cp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefpntc.ui and the monikers of Art/), uic -g; GPC_ONLY stays
# off as local.mk has it commented out.  The uic target is prefpntcObjs.
geos_uic(prefpntcObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefpntc.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefpntcUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefpntc TREE SYSTEM/PREF GP prefpntc32.gp REV prefpntc.rev
           PROTOCOL 2.0
           GOC prefpntc.goc ${prefpntcObjs_UI_GOC}
           GOC_DEPENDS ${prefpntcObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefpntcInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefpntcUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefpntcObjs_UI_DIR})
