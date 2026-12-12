# The Preferences manager (prefmgr.app), in C beside the asm: one .goc per
# asm file prefmgr.asm includes (those with code), with the two of
# ../Common it includes (commonUtils.goc, prefPrinter.goc).  The build is
# local.mk's: PREFMGR and MULTIPLE_PRINTER_DRIVER_TYPES.  prefmgr32.gp
# has the parameters; the 16-bit build keeps prefmgr.gp.  prefmgrInt.goh
# has the classes of the .def files.  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_common ${CMAKE_CURRENT_SOURCE_DIR}/../Common)

# The UI (prefmgr.ui and its monikers in Art/), uic -g with PREFMGR and
# MULTIPLE_PRINTER_DRIVER_TYPES.  The uic target is prefmgrObjs, not to
# clash with prefmgr.goc.  OMIT_VARDATA: HandshakeList, an item group, has
# a GenBooleanGroup vardata (esp's number meant another vardata of an item
# group there; goc takes none of another class, and the process has no
# handler of MSG_SERIAL_SET_HANDSHAKE_MODE).
geos_uic(prefmgrObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefmgr.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefmgrUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Art
                  ${_common}
         DEFINITIONS PREFMGR MULTIPLE_PRINTER_DRIVER_TYPES
         OMIT_VARDATA HandshakeList:ATTR_GEN_BOOLEAN_GROUP_STATUS_MSG)

geos_geode(prefmgr TREE WORLD GP prefmgr32.gp REV prefmgr.rev
           GOC prefmgr.goc prefmgrApplication.goc prefmgrModule.goc
               prefmgrInitExit.goc prefmgrMtdHan.goc prefmgrUtils.goc
               prefmgrTitledSummons.goc prefmgrDynamic.goc
               prefmgrText.goc prefmgrModem.goc prefmgrSerial.goc
               prefmgrPrinter.goc
               ${_common}/commonUtils.goc ${_common}/prefPrinter.goc
               ${prefmgrObjs_UI_GOC}
           GOC_DEPENDS ${prefmgrObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefmgrInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefmgrUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${_common}
                    ${prefmgrObjs_UI_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal
           DEFINITIONS PREFMGR MULTIPLE_PRINTER_DRIVER_TYPES)
# WordLengthList's ATTR_PREF_ITEM_GROUP_ENABLE (prefmgr.ui) give
# PrefEnableData two of its three values, PED_flags 0 as in Esp.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(
    ${CMAKE_CURRENT_BINARY_DIR}/goc/prefmgr32/prefmgrObjs.c
    PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
endif()
