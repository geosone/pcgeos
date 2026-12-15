# The Word 8 translation library (winword8.geo, Breadbox): the import of a
# Word 97 document into a text transfer item, on wfwlib.  IMPTPROC.goc is
# the code of the 16-bit build; the asm main (Manager.asm) is
# winword8Main.goc.  winword832.gp has the parameters; the 16-bit build
# keeps winword8.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_w ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_w}/../../../Trans/TransCommon)
geos_geode(winword8 TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           GP winword832.gp REV ${_w}/winword8.rev
           PROTOCOL 4.0
           GOC winword8Main.goc IMPTPROC.goc
           INCLUDES ${_w} ${_w}/../WFWLib ${_trans_common}
                    ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=0
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_winword8 geode_wfwlib geode_sstor geode_impex)
