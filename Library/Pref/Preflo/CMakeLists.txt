# The Lights Out module of Preferences (preflo.geo, SYSTEM/PREF) in C,
# beside the asm: preflo.goc for preflo.asm; prefloInt.goh has the
# classes.  preflo32.gp has the parameters; the 16-bit build keeps
# preflo.gp.  The protocol is the preference modules'
# (PREF_MODULE_PROTO_MAJOR/MINOR, local.mk's PROTOCONST).  Not
# GPC_VERSION (local.mk).  Port32/ABI.md 13co.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (preflo.ui and the monikers of Art/), uic -g; the uic target is
# prefloObjs, not to clash with preflo.goc.  The prolog has the
# character attributes of the password texts (CHUNKS).  OMIT_VARDATA:
# vardata uic cannot write in C (the path, a character and a string;
# PrefEnableData without its flags); preflo.goc adds them at MSG_PREF_INIT.
geos_uic(prefloObjs ${CMAKE_CURRENT_SOURCE_DIR}/preflo.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefloUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art
         CHUNKS PrefLOPasswordStyle
         OMIT_VARDATA LOList:ATTR_GEN_PATH_DATA
                      LOEnableList:ATTR_PREF_ITEM_GROUP_ENABLE
                      UseNetPassword:ATTR_PREF_ITEM_GROUP_ENABLE)

geos_geode(preflo TREE SYSTEM/PREF GP preflo32.gp REV preflo.rev
           PROTOCOL 2.0
           GOC preflo.goc ${prefloObjs_UI_GOC}
           GOC_DEPENDS ${prefloObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefloInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefloUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefloObjs_UI_DIR})
