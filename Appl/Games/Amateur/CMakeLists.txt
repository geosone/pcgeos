# Amateur Night (amateur.app) in C, beside the asm: one .goc per asm file
# (amateurMain.goc for amateurMain.asm, ...; amateurRandom.asm and
# amateurHiScore.asm have no code).  amateur32.gp has the parameters; the
# 16-bit build keeps amateur.gp.  amateurInt.goh has the classes and the
# constants of amateurObjects.def and amateurConstants.def.
# Port32/ABI.md 13ep.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(amateurObjs ${cd}/amateur.ui
         PROLOG ${cd}/amateurUIClasses.goh
         INCLUDES ${cd} ${cd}/Art
         DEFINITIONS AMATEUR_PORT32=1)

geos_geode(amateur TREE "WORLD/Games" GP amateur32.gp REV amateur.rev
           GOC ${cd}/amateurMain.goc ${cd}/amateurProcess.goc
               ${cd}/amateurCommon.goc ${cd}/amateurSound.goc
               ${cd}/amateurDisplay.goc ${cd}/amateurPellet.goc
               ${cd}/amateurPeanut.goc ${cd}/amateurTomato.goc
               ${cd}/amateurCloud.goc ${cd}/amateurClown.goc
               ${cd}/amateurBlaster.goc ${cd}/amateurBitmap.goc
               ${cd}/amateurJoke.goc ${cd}/amateurContent.goc
               ${amateurObjs_UI_GOC}
           GOC_DEPENDS ${amateurObjs_UI_GOH} ${cd}/amateurInt.goh
                       ${cd}/amateurUIClasses.goh ${cd}/amateurCircles.goh
           INCLUDES ${cd} ${amateurObjs_UI_DIR})
