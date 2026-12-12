##############################################################################
#
# dump32.gp -- the Screen Dumper in C (Port32), beside the asm (dump.gp
# for the 16-bit build).  One .goc per .asm file of dump.gp's build, the
# C halves of the GIF, JPEG and BMP formats (gif_c.goc, jpeg_c.goc,
# bmp_c.goc) and the color check (chkcol.goc) as in the 16-bit build.
# The UI, the strings and the monikers come from dump.ui (uic -g); the
# moniker resources are LMem blocks.  The libraries the asm took through
# UseLib (ui, spool) and the ones the C halves use (giflib, ijgjpeg,
# ansic) are named here.  Port32/ABI.md 13ci.
#
##############################################################################
name dump.app
longname "Screen Dumper"
type	process, single, appl
class	DumpClass
appobj	DumpApp
tokenchars "DUMP"
tokenid 0

# (as dump.gp)
heapspace 8000

library	geos
library	ui
library	spool
library	giflib
library	ijgjpeg
library	ansic

resource AppLCMonikerResource lmem read-only shared
resource AppLMMonikerResource lmem read-only shared
resource AppSCMonikerResource lmem read-only shared
resource AppSMMonikerResource lmem read-only shared
resource AppLCGAMonikerResource lmem read-only shared
resource AppSCGAMonikerResource lmem read-only shared
resource AppTCMonikerResource lmem read-only shared
resource AppTMMonikerResource lmem read-only shared
resource AppTCGAMonikerResource lmem read-only shared

resource Application object
resource Interface object
resource Annotation object
resource Postscript object
resource TiffUI object
resource Strings lmem read-only shared

export DumpApplicationClass
