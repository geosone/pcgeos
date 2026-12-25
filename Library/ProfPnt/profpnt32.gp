# The Port32 parameters of the profile point library (profpnt.lib): the
# routines under their C names (the 16-bit build exports them upper-cased
# for the c-api), the entry routine as the library entry.
name            profpnt.lib
longname        "Profile Point Tool"
tokenchars      "PfPt"
tokenid         0
type            library, single, c-api
entry           PROFPNT_ENTRY
library         geos
library         ansic
export          ProfPointRoutine
export          ProfilePointStart
export          ProfilePointEnd
export          ProfilePointTally
export          ProfilePointDumpTallies
usernotes "Copyright 2000 MyTurn.com company.  All Rights Reserved."
