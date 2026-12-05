#
# The math library (math.lib) in C, beside the asm (math.gp for the 16-bit
# build).  The entries keep the numbers of math.gp ("must be in the given
# order"): each C routine is exported under the asm's name ("as").  The
# asm had a far routine (FloatCompFar, ...), a C stub (FLOATCOMP, ...) and
# for the coprocessor libraries an "Internal" one; on Port32 they are all
# the C routine of CInclude/math.h.  The "publish"ed entry is a plain
# export here.
#
# Port32/ABI.md 13bg: the coprocessor library hooks (FloatHardware*, the
# stack depth and handle of mainThread.asm) are left out, there are no
# coprocessor libraries.
#
# The formats (Port32/ABI.md 13bh): FloatFormatClass, its UI (UI/,
# FloatFormatUI and ControlStrings, uic -g) and the names of the
# pre-defined formats (FloatFormatStrings) need the ui library, as in
# math.gp.  The asm's far routine and C stub of a format routine are one
# C routine (CInclude/math.goh).
#
name math.lib

longname "Math Library"
tokenchars "MATH"
tokenid 0

type	library, single

entry	MathLibraryEntry

library	geos
library	ui

resource FloatFormatUI		ui-object read-only shared
resource ControlStrings		lmem read-only shared
resource FloatFormatStrings	lmem read-only shared


export	FloatInit
export	FloatExit
export	FloatSetStackSize
export	FloatMinus1 as FLOATMINUS1
export	FloatMinusPoint5 as FLOATMINUSPOINT5
export	Float0 as FLOAT0
export	FloatPoint5 as FLOATPOINT5
export	Float1 as FLOAT1
export	Float2 as FLOAT2
export	Float5 as FLOAT5
export	Float10 as FLOAT10
export	Float3600 as FLOAT3600
export	Float16384 as FLOAT16384
export	Float86400 as FLOAT86400
export	FloatAbs as FLOATABS
export	FloatAdd as FLOATADD
export	FloatArcCos as FLOATARCCOS
export	FloatArcCosh as FLOATARCCOSH
export	FloatArcSin as FLOATARCSIN
export	FloatArcSinh as FLOATARCSINH
export	FloatArcTan as FLOATARCTAN
export	FloatArcTan2 as FLOATARCTAN2
export	FloatArcTanh as FLOATARCTANH
export	FloatCompAndDrop
export	FloatComp
export	FloatCompESDI
export	FloatCos as FLOATCOS
export	FloatCosh as FLOATCOSH
export	FloatDepth as FLOATDEPTH
export	FloatDIV as FLOATDIV
export	FloatDivide as FLOATDIVIDE
export	FloatDivide2 as FLOATDIVIDE2
export	FloatDivide10 as FLOATDIVIDE10
export	FloatDrop as FLOATDROP
export	FloatDup as FLOATDUP
export	FloatDwordToFloat
export	FloatEpsilon as FLOATEPSILON
export	FloatEq0
export	FloatExp as FLOATEXP
export	FloatExponential as FLOATEXPONENTIAL
export	FloatFloatToAscii
export	FloatFloatToAscii_StdFormat
export	FloatFactorial as FLOATFACTORIAL
export	FloatFrac as FLOATFRAC
export	FloatGetNumDigitsInIntegerPart as FLOATGETNUMDIGITSININTEGERPART
export	FloatGt0
export	FloatInt as FLOATINT
export	FloatIntFrac as FLOATINTFRAC
export	FloatInverse as FLOATINVERSE
export	FloatLg as FLOATLG
export	FloatLg10 as FLOATLG10
export	FloatLn as FLOATLN
export	FloatLn1plusX as FLOATLN1PLUSX
export	FloatLn2 as FLOATLN2
export	FloatLn10 as FLOATLN10
export	FloatLog as FLOATLOG
export	FloatLt0
export	FloatMax as FLOATMAX
export	FloatMin as FLOATMIN
export	FloatMod as FLOATMOD
export	FloatMultiply as FLOATMULTIPLY
export	FloatMultiply2 as FLOATMULTIPLY2
export	FloatMultiply10 as FLOATMULTIPLY10
export	FloatNegate as FLOATNEGATE
export	FloatOver as FLOATOVER
export	FloatPi as FLOATPI
export	FloatPiDiv2 as FLOATPIDIV2
export	FloatPick
export	FloatPopNumber
export	FloatPushNumber
export	FloatRandom as FLOATRANDOM
export	FloatRandomize
export	FloatRandomN as FLOATRANDOMN
export	FloatRoll
export	FloatRollDown
export	FloatRot as FLOATROT
export	FloatRound
export	FloatSin as FLOATSIN
export	FloatSinh as FLOATSINH
export	FloatSqr as FLOATSQR
export	FloatSqrt as FLOATSQRT
export	FloatSqrt2 as FLOATSQRT2
export	FloatAsciiToFloat
export	FloatSub as FLOATSUB
export	FloatSwap as FLOATSWAP
export	FloatTan as FLOATTAN
export	FloatTanh as FLOATTANH
export	Float10ToTheX as FLOAT10TOTHEX
export	FloatTrunc as FLOATTRUNC
export	FloatFloatToDword as FLOATFLOATTODWORD
export	FloatWordToFloat
export	FloatGetStackPointer as FLOATGETSTACKPOINTER
export	FloatSetStackPointer
export	FloatGetDateNumber
export	FloatDateNumberGetYear as FLOATDATENUMBERGETYEAR
export	FloatDateNumberGetMonthAndDay
export	FloatDateNumberGetWeekday as FLOATDATENUMBERGETWEEKDAY
export	FloatGetTimeNumber
export	FloatStringGetDateNumber
export	FloatStringGetTimeNumber
export	FloatTimeNumberGetHour as FLOATTIMENUMBERGETHOUR
export	FloatTimeNumberGetMinutes as FLOATTIMENUMBERGETMINUTES
export	FloatTimeNumberGetSeconds as FLOATTIMENUMBERGETSECONDS
export	FloatGetDaysInMonth
export	FloatGeos80ToIEEE64
export	FloatIEEE64ToGeos80
export	FloatGeos80ToIEEE32
export	FloatIEEE32ToGeos80
export	FloatAsciiToFloat as FLOATASCIITOFLOAT
export	FloatFloatToAscii as FLOATFLOATTOASCII_OLD
export	FloatFloatToAscii_StdFormat as FLOATFLOATTOASCII_STDFORMAT
export	FloatFloatIEEE64ToAscii_StdFormat as FLOATFLOATIEEE64TOASCII_STDFORMAT
export	FloatComp as FLOATCOMP
export	FloatCompAndDrop as FLOATCOMPANDDROP
export	FloatCompESDI as FLOATCOMPESDI
export	FloatEq0 as FLOATEQ0
export	FloatLt0 as FLOATLT0
export	FloatGt0 as FLOATGT0
export	FloatPushNumber as FLOATPUSHNUMBER
export	FloatPopNumber as FLOATPOPNUMBER
export	FloatRound as FLOATROUND
export	FloatStringGetDateNumber as FLOATSTRINGGETDATENUMBER
export	FloatStringGetTimeNumber as FLOATSTRINGGETTIMENUMBER
export	FloatInit as FLOATINIT
export	FloatExit as FLOATEXIT
export	FloatSetStackSize as FLOATSETSTACKSIZE
export	FloatGeos80ToIEEE64 as FLOATGEOS80TOIEEE64
export	FloatGeos80ToIEEE32 as FLOATGEOS80TOIEEE32
export	FloatIEEE64ToGeos80 as FLOATIEEE64TOGEOS80
export	FloatIEEE32ToGeos80 as FLOATIEEE32TOGEOS80
export	FloatWordToFloat as FLOATWORDTOFLOAT
export	FloatDwordToFloat as FLOATDWORDTOFLOAT
export	FloatGetDaysInMonth as FLOATGETDAYSINMONTH
export	FloatGetDateNumber as FLOATGETDATENUMBER
export	FloatGetTimeNumber as FLOATGETTIMENUMBER
export	FloatDateNumberGetMonthAndDay as FLOATDATENUMBERGETMONTHANDDAY
export	FloatSetStackPointer as FLOATSETSTACKPOINTER
export	FloatRoll as FLOATROLL
export	FloatRollDown as FLOATROLLDOWN
export	FloatPick as FLOATPICK
export	FloatFSTSW
export	FloatRandomize as FLOATRANDOMIZE
export	FloatGenerateFormatStr
export	FloatFormatNumber
export	FloatFormatNumber as FLOATFORMATNUMBER
export	FloatFormatInit
export	FloatFormatGetFormatParamsWithListEntry
export	FloatFormatInitFormatList
export	FloatFormatProcessFormatSelected
export	FloatFormatInvokeUserDefDB
export	FloatFormatUserDefOK
export	FloatFormatGetFormatTokenWithName
export	FloatFormatGetFormatParamsWithToken
export	FloatFormatDelete
export	FloatFormatIsFormatTheSame
export	FloatFormatAddFormat
export	FloatFormatInit as FLOATFORMATINIT
export	FloatFormatGetFormatParamsWithListEntry as FLOATFORMATGETFORMATPARAMSWITHLISTENTRY
export	FloatFormatInitFormatList as FLOATFORMATINITFORMATLIST
export	FloatFormatProcessFormatSelected as FLOATFORMATPROCESSFORMATSELECTED
export	FloatFormatInvokeUserDefDB as FLOATFORMATINVOKEUSERDEFDB
export	FloatFormatUserDefOK as FLOATFORMATUSERDEFOK
export	FloatFormatGetFormatTokenWithName as FLOATFORMATGETFORMATTOKENWITHNAME
export	FloatFormatGetFormatParamsWithToken as FLOATFORMATGETFORMATPARAMSWITHTOKEN
export	FloatFormatDelete as FLOATFORMATDELETE
export	FloatFormatIsFormatTheSame as FLOATFORMATISFORMATTHESAME
export	FloatFormatAddFormat as FLOATFORMATADDFORMAT
export	FloatPushNumber as FloatPushNumberInternal
export	FloatPopNumber as FloatPopNumberInternal
export	FloatSetStackSize as FloatSetStackSizeInternal
export	FloatPick as FloatPickInternal
export	FloatRandom as FloatRandomInternal
export	FloatRandomize as FloatRandomizeInternal
export	FloatRandomN as FloatRandomNInternal
export	FloatRoll as FloatRollInternal
export	FloatRollDown as FloatRollDownInternal
export	FloatFloatToAscii as FloatFloatToAsciiInternal
export	FloatFloatToAscii_StdFormat as FloatFloatToAscii_StdFormatInternal
export	FloatAsciiToFloat as FloatAsciiToFloatInternal
export	FloatGetNumDigitsInIntegerPart as FloatGetNumDigitsInIntegerPartInternal
export	FloatCompPtr
# the coprocessor library hooks (mainThread.asm): no coprocessor libraries
skip 7
export	FloatGetDateNumber as GetDateNumber
export	FloatDateNumberGetYear as DateNumberGetYear
export	FloatDateNumberGetMonthAndDay as DateNumberGetMonthAndDay
export	FloatDateNumberGetWeekday as DateNumberGetWeekday
export	FloatGetTimeNumber as GetTimeNumber
export	FloatTimeNumberGetHour as TimeNumberGetHour
export	FloatTimeNumberGetMinutes as TimeNumberGetMinutes
export	FloatTimeNumberGetSeconds as TimeNumberGetSeconds
export	FloatStringGetDateNumber as StringGetDateNumber
export	FloatStringGetTimeNumber as StringGetTimeNumber
export	FloatGetDaysInMonth as GetDaysInMonth
export	FloatFormatClass
incminor
export	FloatLocalizeFormats
incminor
export	FloatFloatToAscii as FLOATFLOATTOASCII
incminor GetModifiedFormat
export	FloatFormatGetModifiedFormat
export	FloatFormatGetModifiedFormat as FLOATFORMATGETMODIFIEDFORMAT
incminor
export	FloatUnsignedToFloat
export	FloatFloatToUnsigned as FLOATFLOATTOUNSIGNED
export	FloatUnsignedToFloat as FLOATUNSIGNEDTOFLOAT
skip 7
