#
# The parse library (parse.lib) in C, beside the asm (parse.gp for the
# 16-bit build).  The entries keep the numbers of parse.gp: the asm had
# routines with registers (ParserParseString, ...) and C stubs
# (PARSERPARSESTRING, ...); on Port32 both are the C routine of
# CInclude/parse.h, exported under the asm's names ("as").  The OLD
# variants of the foreach routines are the same routines.  The
# ErrorMessages and FunctionArgs resources are tables of strings in
# parseError.c and parseFunctionUtils.c.
#
name parse.lib

library geos
library cell
library math
library ui

type	library, single

longname	"Parse Library"
tokenchars	"PARS"
tokenid		0

entry LibraryEntry

export	ParserParseString
export	ParserEvalExpression
export	ParserFormatExpression
export	ParserErrorMessage
export	ParserEvalPushArgument
export	ParserEvalPopNArgs
export	ParserEvalForeachArg
export	ParserEvalPushNumericConstant
export	ParserEvalPushNumericConstantWord
export	ParserEvalPushStringConstant
export	ParserEvalPushCellReference
export	ParserEvalPushRange
export	ParserEvalRangeIntersection
export	ParserAddDependencies
export	ParserAddSingleDependency
export	ParserRemoveDependencies
export	ParserForeachReference as ParserForeachReferenceOLD
export	ParserForeachToken as ParserForeachTokenOLD
export	ParserForeachPrecedent
export	ParserEvalPropagateEvalError
export	ParserFormatColumnReference
export	ParserFormatRowReference
export	ParserFormatWordConstant
export	ParserGetNumberOfFunctions
export	ParserGetFunctionMoniker
export	ParserGetNumberOfFunctions as PARSERGETNUMBEROFFUNCTIONS
export	ParserGetFunctionMoniker as PARSERGETFUNCTIONMONIKER
export	ParserFormatColumnReference as PARSERFORMATCOLUMNREFERENCE
export	ParserParseString as PARSERPARSESTRING
export	ParserFormatExpression as PARSERFORMATEXPRESSION
export	ParserEvalExpression as PARSEREVALEXPRESSION
export	ParserFormatCellReference
export	ParserFormatRangeReference
export	ParserGetFunctionArgs
export	ParserGetFunctionDescription
export	ParserGetFunctionArgs as PARSERGETFUNCTIONARGS
export	ParserGetFunctionDescription as PARSERGETFUNCTIONDESCRIPTION
incminor
export	ParserLocalizeFormats
incminor
export	ParserForeachToken
export	ParserForeachReference
