# The Connect module of Preferences (hprefcn.geo, SYSTEM/PREF) in C, beside
# the asm: hprefcn.goc (hprefcn.asm and prefDriveList.asm) and
# hprefcnSerialValue.goc (prefcompSerialValue.asm); hprefcnInt.goh has the
# classes of hprefcn.def.  hprefcn32.gp has the parameters; the 16-bit
# build keeps hprefcn.gp.  The protocol is the preference modules'
# (PREF_MODULE_PROTO_MAJOR/MINOR of config.def, local.mk's PROTOCONST).
# Port32/ABI.md 13en.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (hprefcn.ui and the monikers of Art/), uic -g; the uic target is
# hprefcnObjs, not to clash with hprefcn.goc.
geos_uic(hprefcnObjs ${CMAKE_CURRENT_SOURCE_DIR}/hprefcn.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/hprefcnUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(hprefcn TREE SYSTEM/PREF GP hprefcn32.gp REV hprefcn.rev
           PROTOCOL 2.0
           GOC hprefcn.goc hprefcnSerialValue.goc ${hprefcnObjs_UI_GOC}
           GOC_DEPENDS ${hprefcnObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/hprefcnInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/hprefcnUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${hprefcnObjs_UI_DIR})
