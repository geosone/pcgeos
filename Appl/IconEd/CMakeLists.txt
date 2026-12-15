# Icon Editor (iconed.app, RabeSoft): icon databases and their icons,
# the fat bits editor, token import and export, source code export.
# iconed32.gp has the parameters (the entries have the C names there; the
# palette class of icmtool is no export of the application); the 16-bit
# build keeps iconed.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_i ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(iconed TREE WORLD GP iconed32.gp REV iconed.rev
           GOC Classes/control.goc Classes/fatbits.goc Classes/iconSet.goc
               Classes/otherContent.goc Classes/visIcon.goc
               Classes/visListItem.goc Document/database.goc
               Document/dbViewer.goc Document/dbViewerISet.goc
               Document/document.goc Document/newIcons.goc
               Document/undo.goc Edit/crop.goc Edit/edit2.goc Edit/edit.goc
               Edit/floodfill.goc Edit/pointerImage.goc Edit/resize.goc
               Main/animation.goc Main/debug.goc Main/drawBitmapFix.goc
               Main/impex.goc Main/impexISet.goc Main/palette.goc
               Main/preview.goc Main/process.goc Main/tokenExport.goc
               Main/tokenImport.goc Main/tokenSource.goc UI/appui.goc
           GOC_DEPENDS ${_i}/iconed.goh ${_i}/lmacros.goh
                       ${_i}/Document/iconFile.goh ${_i}/Main/config.goh
                       ${_i}/UI/appui.goh
           INCLUDES ${_i} ${_i}/Art ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-implicit-fallthrough
                   -fcommon)
