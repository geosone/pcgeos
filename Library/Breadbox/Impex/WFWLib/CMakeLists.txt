# wfwlib.lib (Breadbox): the Word 8 core library, WFWImport reads a Word 97
# document file (an OLE2 docfile, through sstor) into a VisText object.  The
# code of the 16-bit build; wfwlib32.gp has the export under its C name.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_w ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(wfwlib TREE SYSTEM GP wfwlib32.gp REV ${_w}/WFWLib.rev
           ${_w}/import.c ${_w}/list.c ${_w}/sprm.c ${_w}/style.c
           ${_w}/wfwinput.c
           GOC charset.goc debug.goc font.goc global.goc text.goc
           INCLUDES ${_w} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
                   -Wno-unused-variable -Wno-unused-but-set-variable
                   -Wno-unused-parameter -Wno-sign-compare
                   -Wno-discarded-qualifiers)
add_dependencies(geode_wfwlib geode_sstor)
