# Sokoban (sokoban.app) in C, beside the asm: one .goc per asm file.
# sokoban32.gp has the parameters; the 16-bit build keeps sokoban.gp.
# Stage 1 (Port32/ABI.md 13cv): the game itself.  The level editor, the
# document control (saved games), the high scores, the sounds and the
# levels of files come in later stages (the .ui's flags are defined 0).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# the features of this build (0: not ported yet, or off); switched on one by
# one with their tests (Port32/ABI.md 13cy)
set(sokoFeatures SOKOBAN_PORT32=1 LEVEL_EDITOR=1 EXTERNAL_LEVELS=1 HIGH_SCORES=1
                 SOKOBAN_DOCUMENT_PROTO_MAJOR=2 SOKOBAN_DOCUMENT_PROTO_MINOR=0
                 PLAY_SOUNDS=1 DOCUMENT_CONTROL=1)
geos_uic(sokobanObjs ${cd}/sokoban.ui
         PROLOG ${cd}/sokobanUIClasses.goh
         INCLUDES ${cd} ${cd}/Art
         DEFINITIONS ${sokoFeatures})

geos_geode(sokoban TREE "WORLD/Games" GP sokoban32.gp REV sokoban.rev
           GOC ${cd}/sokobanManager.goc ${cd}/sokoban.goc
               ${cd}/sokobanMove.goc ${cd}/sokobanSolve.goc
               ${cd}/sokobanUI.goc ${cd}/sokobanApplication.goc
               ${cd}/sokobanBitmaps.goc ${cd}/sokobanSounds.goc ${cd}/sokobanDocument.goc ${cd}/sokobanScores.goc ${cd}/sokobanLevels.goc ${cd}/sokobanEditor.goc ${sokobanObjs_UI_GOC}
           GOC_DEFINES ${sokoFeatures}
           DEFINITIONS ${sokoFeatures}
           GOC_DEPENDS ${sokobanObjs_UI_GOH} ${cd}/sokobanInt.goh
                       ${cd}/sokobanUIClasses.goh
           INCLUDES ${cd} ${sokobanObjs_UI_DIR})
