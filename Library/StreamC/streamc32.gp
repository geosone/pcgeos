##############################################################################
#
# streamc32.gp -- the C Stream Driver Library (streamc.lib) in C
# (Port32/ABI.md): the parameters of streamc.gp for gpgeode.  The 16-bit
# build keeps streamc.gp.  The entries have the C names, in the order of
# streamc.gp; the Serial... names that are macros of streamC.h on the
# Stream... routines (SerialRead, SerialGetError ...) have no entry of
# their own.
#
##############################################################################
name streamc.app
longname "C Stream Driver Library"
tokenchars "CSDL"
tokenid 0
type	library, single
entry	StreamCEntry
library	geos

export	DriverCallEntryPoint
export	StreamGetDeviceMap
export	StreamOpen
export	StreamClose
export	StreamSetNotify
export	StreamGetError
export	StreamSetError
export	StreamFlush
export	StreamSetThreshold
export	StreamRead
export	StreamReadByte
export	StreamWrite
export	StreamWriteByte
export	StreamQuery
export	StreamEscLoadOptions
export	SerialOpen
export	SerialClose
export	SerialSetNotify
export	SerialFlush
export	SerialSetFormat
export	SerialGetFormat
export	SerialSetModem
export	SerialGetModem
export	SerialOpenForDriver
export	SerialSetFlowControl
export	SerialDefinePort
export	SerialStatPort
export	SerialCloseWithoutReset
incminor
export	StreamSetMessageNotify
export	StreamSetNoNotify
export	SerialLoadDriver
export	StreamSetRoutineNotify
export	StreamSetDataRoutineNotify
export	ParallelLoadDriver
export	ParallelOpen
export	ParallelMaskError
export	ParallelQuery
export	ParallelTimeout
export	ParallelRestart
export	ParallelVerify
export	ParallelSetInterrupt
export	ParallelStatPort
incminor
export	SerialSetRole
