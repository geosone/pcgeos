##############################################################################
#
# wav32.gp -- the wav library (wav.lib) in C (Port32/ABI.md): the
# parameters of wav.gp for gpgeode.  The 16-bit build keeps wav.gp.  The
# entries are those of wav.gp in its order: the routines under the asm's
# names, then under the names of its C stubs.  The asm had the register
# routines and their C stubs apart; in C they are one routine, which
# serves both names.
#
# The BestSound library of the NDO2000 build is not in the port.
#
##############################################################################
name wav.lib

type library, single

longname "Wav Library"
tokenchars "WAV "
tokenid 0

library	geos
library	sound

nosort

export	WavPlayFile
export	PlaySoundFromFile
export	WavPlayFile as WAVPLAYFILE
export	PlaySoundFromFile as PLAYSOUNDFROMFILE
export	WavPlayInitSound
export	WavPlayInitSound as WAVPLAYINITSOUND
export	WavLockExclusive
export	WavUnlockExclusive
