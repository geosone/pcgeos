##############################################################################
#
# safari32.gp -- the GeoSafari library (safari.lib) in C (Port32/ABI.md
# 13ib): the parameters of safari.gp for gpgeode.  The 16-bit build keeps
# safari.gp.  SAFARIIMPORTBITMAP and SAFARIFREEBITMAP, the C entries of
# safariC.asm, are the same functions under their names.
#
##############################################################################
name safari.lib

longname "GeoSafari Library"
tokenchars "SAFL"
tokenid 0

type	library, single

library	geos
library ui
library ansic
library game

resource Bitmaps		shared lmem read-only
resource Strings		shared lmem read-only

entry SafariEntry

export IndicatorClass
export PlayerIndicatorClass
export SpacerClass
export GameCardClass
export IndicatorGroupClass

export SafariImportBitmap
export SafariImportBitmap as SAFARIIMPORTBITMAP
export SafariFreeBitmap
export SafariFreeBitmap as SAFARIFREEBITMAP

export SafariButtonClass
export SafariBackgroundClass
export SafariFeedbackClass
export SafariTimebarClass
export SafariGlyphClass
export SafariScoreClass
