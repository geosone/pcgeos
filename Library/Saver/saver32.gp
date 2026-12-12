##############################################################################
#
# saver32.gp -- the generic screen saver library (saver.lib) in C
# (Port32/ABI.md 13co): the parameters of saver.gp for gpgeode.  The
# 16-bit build keeps saver.gp.  The entries are those of saver.gp, in
# its order: the routines under the asm's names, then the same routines
# under the names of its C stubs, then the classes.
#
# The net library (saver.gp: "library net noload") is not in the port:
# saverPassword.goc loads it by name when it checks for a network, as
# the asm did, and finds none.
#
##############################################################################
name saver.lib

type library, single

longname "Lights Out"
tokenchars "LOUT"
tokenid 0

library	geos
library	ui
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic

nosort
resource Interface	ui-object
resource SaverStrings	shared lmem read-only

export	SaverCryptInit
export	SaverCryptEncrypt
export 	SaverCryptDecrypt
export 	SaverCryptEnd

export	SaverSeedRandom
export	SaverRandom
export	SaverEndRandom

export	SaverVectorInit
export	SaverVectorUpdate

export	SaverDrawBGBitmap

export SaverFadePatternFade
export SaverFadeWipe

export SaverCreateLaunchBlock
export SaverDuplicateALB
export SaverApplicationGetOptions

export SaverCreateLaunchBlock as SAVERCREATELAUNCHBLOCK
export SaverDuplicateALB as SAVERDUPLICATEALB
export SaverSeedRandom as SAVERSEEDRANDOM
export SaverRandom as SAVERRANDOM
export SaverEndRandom as SAVERENDRANDOM
export SaverCryptInit as SAVERCRYPTINIT
export SaverCryptEncrypt as SAVERCRYPTENCRYPT
export SaverCryptDecrypt as SAVERCRYPTDECRYPT
export SaverCryptEnd as SAVERCRYPTEND
export SaverVectorInit as SAVERVECTORINIT
export SaverVectorUpdate as SAVERVECTORUPDATE
export SaverFadePatternFade as SAVERFADEPATTERNFADE
export SaverFadeWipe as SAVERFADEWIPE
export SaverDrawBGBitmap as SAVERDRAWBGBITMAP
export SaverApplicationGetOptions as SAVERAPPLICATIONGETOPTIONS

export	SaverApplicationClass
export	SaverContentClass	# internal use
