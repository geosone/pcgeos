# The file list library (flllib.lib, Breadbox): GenFileListClass,
# GenLocalFileListClass, FileListTableClass and the DirPath routines, the C
# of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(flllib TREE SYSTEM GP flllib.gp
           GOC filelist.goc fl_local.goc fl_path.goc fl_vol.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
