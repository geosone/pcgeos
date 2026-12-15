##############################################################################
#
# game32.gp -- the game library (game.lib) in C (Port32/ABI.md): the
# parameters of game.gp for gpgeode.  The 16-bit build keeps game.gp.  The
# entries are those of game.gp in its order.
#
# (The wav library is the sound of a high score: game.gp's HIGH_SCORE_SOUND.)
#
##############################################################################
name game.lib

type library, single

longname "Game Library"
tokenchars "GAME"
tokenid 0

library	geos
library	ui
library	wav

entry GameLibraryEntry

nosort
resource GameStatusControlUI	ui-object read-only shared
resource HighScoreUI		ui-object read-only shared
resource StringsUI		lmem

export	GameContentClass
export	GameStatusControlClass
export	HighScoreClass
export	GameRandom
export	GameRandom as GAMERANDOM
export	UnderlinedGlyphClass
