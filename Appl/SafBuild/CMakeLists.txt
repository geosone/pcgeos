# GeoExplorer Builder (safbuild.app): the goc files of the 16-bit build as
# they are (they were C already), safbuild32.gp has the parameters; the
# 16-bit build keeps safbuild.gp.  Port32/ABI.md 13id.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(safbuild TREE "WORLD/Games" GP safbuild32.gp REV safbuild.rev
           GOC ${cd}/safbuildApp.goc ${cd}/safbuildDoc.goc
               ${cd}/safbuildGame.goc ${cd}/safbuildQuestion.goc
               ${cd}/safbuildQuiz.goc ${cd}/safbuildUI.goc
               ${cd}/safbuildUtils.goc ${cd}/safbuildVerify.goc
           GOC_DEPENDS ${cd}/safbuild.goh ${cd}/global.goh
           INCLUDES ${cd}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
if(TARGET geode_safari)
  geos_geode_depends(safbuild geode_safari)
endif()
