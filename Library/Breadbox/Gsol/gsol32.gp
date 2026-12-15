##############################################################################
#
# gsol32.gp -- the parameters of the GSOL library on Port32 (gsol.gp's; the
# 16-bit build keeps gsol.gp): the C names of the exports, in the same order,
# and the entry that makes the parser's thread lock (gsparse.c)
#
##############################################################################
name            gsol.lib
longname        "GString Owner Link library"
tokenchars      "GSOL"
tokenid         16424

type            library, single
platform        geos20

entry           GSOLEntry

library         geos
library         ansic

export          GSOLMarkGStringStart
export          GSOLMarkGStringEnd
export          GSOLCheckGString
export          GSOLIdentifyGString
