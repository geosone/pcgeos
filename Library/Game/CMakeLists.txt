# The game library (game.geo) in C, beside the asm: GameContentClass
# (Content/contentGame.goc), the game status controller
# (UI/uiStatus.goc), the high scores (UI/uiHighScore.goc), the random
# numbers (Utils/utilsRandom.goc), the entry (Main/mainManager.goc);
# UI/uiControl.goc has what the controllers share.  gameInt.goh has what
# the files share, CInclude/game.goh the API.  game32.gp has the
# parameters; the 16-bit build keeps game.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The objects and strings (UI/uiMain.ui, uic -g).
set(gm ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(gameUI ${gm}/UI/uiMain.ui
         PROLOG ${gm}/gameUIClasses.goh
         INCLUDES ${gm}/UI ${gm}
         RESOURCES GameStatusControlUI HighScoreUI StringsUI)
geos_geode(game TREE SYSTEM GP game32.gp REV game.rev
           GOC ${gm}/Main/mainManager.goc ${gm}/Utils/utilsRandom.goc
               ${gm}/Content/contentGame.goc ${gm}/UI/uiControl.goc
               ${gm}/UI/uiStatus.goc ${gm}/UI/uiHighScore.goc
               ${gameUI_UI_GOC}
           GOC_DEPENDS ${gameUI_UI_GOH} ${gm}/gameInt.goh
                       ${gm}/gameUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/game.goh
           INCLUDES ${gm} ${gameUI_UI_DIR})
