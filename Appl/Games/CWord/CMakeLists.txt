# Crossword (cword) in C, beside the asm: one .goc per asm file.
# cword32.gp has the parameters of the application, cwordeng32.gp those of
# the engine as a library (the test of the engine calls its entries); the
# 16-bit build keeps cword.gp.
# Stage 1 (Port32/ABI.md 13dj): the engine (cwordEngine, cwordEngineFile)
# with the number reader of cword File and CwordHandleError of cwordObscure;
# stage 2 the application: its UI (cword.ui), the process class, the
# Board, the view, ...
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# the engine as a library: the entries of the test
geos_geode(cwordeng TREE SYSTEM GP cwordeng32.gp REV cword.rev
           GOC ${cd}/cwordEngine.goc ${cd}/cwordEngineFile.goc
               ${cd}/cwordFile.goc ${cd}/cwordObscure.goc
               ${cd}/cwordBoardBounds.goc ${cd}/cwordGenView.goc
           GOC_DEPENDS ${cd}/cwordInt.goh
           INCLUDES ${cd})

# the application
set(cwordFeatures CWORD_PORT32=1
    BOARD_DEF_DOC_RIGHT=1252 BOARD_DEF_DOC_BOTTOM=1252)
geos_uic(cwordObjs ${cd}/cword.ui
         PROLOG ${cd}/cwordUIClasses.goh
         INCLUDES ${cd} ${cd}/Art
         DEFINITIONS ${cwordFeatures})
geos_geode(cword TREE "WORLD/Games" GP cword32.gp REV cword.rev
           GOC_DEFINES CWORD_APP=1
           GOC ${cd}/cwordManager.goc
               ${cd}/cwordEngine.goc ${cd}/cwordEngineFile.goc
               ${cd}/cwordFile.goc ${cd}/cwordObscure.goc
               ${cd}/cwordBoardBounds.goc ${cd}/cwordGenView.goc
               ${cd}/cwordBoard.goc ${cd}/cwordBoardKbd.goc
               ${cd}/cwordClueList.goc ${cd}/cwordBoardClueList.goc
               ${cd}/cwordBoardOpenClose.goc ${cd}/cwordVictory.goc
               ${cd}/cwordFileSel.goc ${cd}/cwordHWR.goc ${cd}/cwordBoardHWR.goc
               ${cd}/cwordVisContent.goc
               ${cwordObjs_UI_GOC}
           GOC_DEPENDS ${cwordObjs_UI_GOH} ${cd}/cwordInt.goh
                       ${cd}/cwordClasses.goh ${cd}/cwordUIClasses.goh
           OPTIONS -Wno-missing-braces -Wno-missing-field-initializers
           INCLUDES ${cd} ${cwordObjs_UI_DIR})
