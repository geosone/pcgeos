##############################################################################
#
# cards32.gp -- the cards library (cards.lib) in C (Port32/ABI.md): the
# parameters of cards.gp for gpgeode.  The 16-bit build keeps cards.gp.
# The entries are those of cards.gp in its order.
#
##############################################################################
name cards.lib

type library, single

longname "Card Library"
tokenchars "CARD"
tokenid 0

library	geos
library	ui
library	ansic

entry CardsLibraryEntry

nosort
resource CardBackSelectorUI	ui-object read-only shared
resource ControlStrings		lmem

export	GameClass
export	DeckClass
export	HandClass
export	CardClass
export	CardBackSelectorClass
export	CardBackDynamicListClass
export	CardBackListItemClass
export	VisSendToChildrenWithTest
export	VisSendToChildrenWithTest as VISSENDTOCHILDRENWITHTEST
export	WriteNum
export	WriteNum as WRITENUM
export	WriteTime
export	WriteTime as WRITETIME
export	ScoreToTextObject
export	ScoreToTextObject as SCORETOTEXTOBJECT
