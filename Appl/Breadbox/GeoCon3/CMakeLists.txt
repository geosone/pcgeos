# GeoCon 3.0 (geocon3.app, the configuration editor of GEOS.INI): the .goc
# files built as they are for 32 bits (BreadboxApps.cmake).  The sources
# include "source\geocon.goh" (DOS, lower case): build/lc/source has the
# lower case names of Source/.
set(_src ${CMAKE_CURRENT_BINARY_DIR}/lc/source)
file(MAKE_DIRECTORY ${_src})
file(GLOB _files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/Source
     ${CMAKE_CURRENT_SOURCE_DIR}/Source/*)
foreach(f ${_files})
  string(TOLOWER ${f} _l)
  file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/Source/${f} ${_src}/${_l} SYMBOLIC)
endforeach()
set(_art ${CMAKE_CURRENT_BINARY_DIR}/lc/art)
file(MAKE_DIRECTORY ${_art})
file(GLOB _files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/ART ${CMAKE_CURRENT_SOURCE_DIR}/ART/*.GOH)
foreach(f ${_files})
  string(TOLOWER ${f} _l)
  file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/ART/${f} ${_art}/${_l} SYMBOLIC)
endforeach()
geos_bb_app(geocon3 GP Geocon3.gp
  GOC Source/MAIN.GOC Source/GUARDS.GOC Source/INIGUARD.GOC
      Source/STARTLST.GOC Source/TITEMC.GOC Source/TITEMSC.GOC
      Source/TOKENLST.GOC Source/UI.GOC
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Source)
