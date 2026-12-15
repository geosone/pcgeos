# The RabeSoft file tool library (rsftool.geo): paths, directories, file
# selector dialogs, buffered files.  rsftool32.gp has the parameters (the
# entries have the C names there); the 16-bit build keeps rsftool.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_m ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(rsftool TREE SYSTEM GP rsftool32.gp REV rsftool.rev
           GOC Main/dialogclass.goc Main/filebuf.goc Main/fselsup.goc
               Main/ftmodi.goc Main/ftpath.goc Main/rsftool.goc
               Main/rsftool2.goc UI/toolui.goc
           GOC_DEPENDS ${_m}/Main/ftlocals.goh ${_m}/Main/macros.goh
                       ${_m}/UI/toolui.goh
           INCLUDES ${_m} ${_m}/Main ${_m}/UI ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
