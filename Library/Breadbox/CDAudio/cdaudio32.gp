# The CD audio library (cdaudio.lib, Breadbox) on Port32: the exports under
# their C names, in the order of cdaudio.gp (Port32/ABI.md 13eh).
name cdaudio.lib
longname "CD Audio Library"
tokenchars "CDAL"
tokenid 16474
type library, single, c-api
library geos
library ansic
entry LibraryEntry
export CDLib_Reset_Valid_Flags
export MSCDEX_Get_Version
export MSCDEX_Get_Drives
export MSCDEX_Get_Drive_Letter
export CD_Drive_Set
export CD_Drive_Reset
export CD_Drive_Get_Status
export CD_Drive_Get_Change
export CD_Drive_Get_Volume
export CD_Drive_Set_Volume
export CD_Drive_Lock
export CD_Drive_Door
export CD_Drive_Dos_Open
export CD_Drive_Dos_Close
export CD_Get_UPC
export CD_Get_Length
export CD_Get_Tracks
export CD_Get_Track_Type
export CD_Get_Track_Start
export CD_Get_Play_Position
export CD_Get_Play_Status
export CD_Play_Position
export CD_Play_Stop
export CD_Play_Resume
