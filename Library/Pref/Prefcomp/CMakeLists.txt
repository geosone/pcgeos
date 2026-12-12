# The Computer module of Preferences (prefcomp.geo, SYSTEM/PREF) in C,
# beside the asm: prefcomp.goc and prefcompSerialValue.goc, one per asm
# file; prefcompInt.goh has the classes of prefcomp.def.  prefcomp32.gp
# has the parameters; the 16-bit build keeps prefcomp.gp.  The protocol
# is the preference modules' (PREF_MODULE_PROTO_MAJOR/MINOR of
# config.def, local.mk's PROTOCONST).  Port32/ABI.md 13cl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefcomp.ui and the monikers of Art/), uic -g; the uic target
# is prefcompObjs, not to clash with prefcomp.goc.
geos_uic(prefcompObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefcomp.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefcompUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefcomp TREE SYSTEM/PREF GP prefcomp32.gp REV prefcomp.rev
           PROTOCOL 2.0
           GOC prefcomp.goc prefcompSerialValue.goc ${prefcompObjs_UI_GOC}
           GOC_DEPENDS ${prefcompObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefcompInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefcompUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefcompObjs_UI_DIR})
