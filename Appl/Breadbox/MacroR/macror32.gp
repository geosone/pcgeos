# macror32.gp -- macror.gp for the 32-bit build: no fixed code resource
# (the engine is plain code; its monitors are C functions), and the
# state the test (Port32/Tests/Appl/test_macror.c) reads: the macro buffer
# and MacroGetStatus.
name macror.app

longname "Macro Recorder"

tokenchars "MCRD"
tokenid 16431

type    appl, process, single
class   MonitorProcessClass
appobj  MonitorApp

export  MonitorApplicationClass
export  MacroGetStatus
export  macroBuffer

platform geos201

library geos
library	ui
library ansic

resource AppResource object
resource Interface object
resource DocumentResource object

stack 4000

usernotes "Copyright 1994-2002  Breadbox Computer Company LLC  All Rights Reserved"
