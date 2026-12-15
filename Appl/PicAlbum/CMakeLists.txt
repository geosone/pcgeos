# Photo Album (picalbum.app): the pictures of a folder as thumbnails, the
# slide show, import from a PhotoPC camera.  picalbum32.gp has the
# parameters (the entries have the C names there); the 16-bit build keeps
# picalbum.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_p ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(picalbum TREE WORLD GP picalbum32.gp
           GOC Class/cThumbV.goc Class/popups.goc Main/mAlbum.goc
               Main/mImport.goc Process/awatcher.goc Process/pBmpOp.goc
               Process/pCamera.goc Process/pMain.goc Process/pPrint.goc
               Process/pSlide.goc Process/pUtils.goc UI/uiMain.goc
               UIClass/uicVDLC.goc
           GOC_DEPENDS ${_p}/PicAlbum.goh ${_p}/Art/patool.goh
           INCLUDES ${_p} ${_p}/Art ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
