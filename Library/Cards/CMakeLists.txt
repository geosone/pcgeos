# The cards library (cards.geo) in C, beside the asm: CardClass
# (card.goc), HandClass (hand.goc), the entry with the deck's VM file
# (cardsMain.goc); the .ui files have the objects and strings.
# cardsInt.goh has what the files share, CInclude/cards.goh the API.
# cards32.gp has the parameters; the 16-bit build keeps cards.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(cardsUI ${cd}/cards.ui
         PROLOG ${cd}/cardsUIClasses.goh
         INCLUDES ${cd}
         RESOURCES CardBackSelectorUI ErrorTextResource ControlStrings)
geos_geode(cards TREE SYSTEM GP cards32.gp REV cards.rev
           GOC ${cd}/cardsMain.goc ${cd}/card.goc ${cd}/hand.goc
               ${cd}/deck.goc ${cd}/game.goc
               ${cd}/uiCardBackSelector.goc
               ${cardsUI_UI_GOC}
           GOC_DEPENDS ${cardsUI_UI_GOH} ${cd}/cardsInt.goh
                       ${cd}/cardsUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/cards.goh
           INCLUDES ${cd} ${cardsUI_UI_DIR})
