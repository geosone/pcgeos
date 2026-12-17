##############################################################################
#
# cword32.gp -- Crossword (cword) in C (Port32/ABI.md 13dj): the parameters
# for gpgeode; the 16-bit build keeps cword.gp.  Stage 1 is the engine
# (puzzle model and source reader) as a library geode, called through its
# entries by the test; the application (the Board, the file box, the
# clue list, the victory) comes in the later stages and makes this an
# appl geode with the process class.
#
##############################################################################
name cword.lib

type library, single

longname "Crossword"
tokenchars "CWRD"
tokenid 0

library geos
library ui
library ansic
library compress

nosort

export CwordHandleError
export EngineIsValidSolutionChar
export EngineIsEndOfLine
export EngineMapAGCToCellToken
export EngineGetCellAGC
export EngineMapCellTokenToClueToken
export EngineSetUserLetter
export EngineGetUserLetter
export EngineGetCellFlags
export EngineGetSolutionLetter
export EngineSetUserLetterHinted
export EngineClrUserLetterVerified
export EngineSetCellEmpty
export EngineMapClueTokenToFirstCellToken
export EngineGetPrevCellTokenInRow
export EngineGetNextCellTokenInRow
export EngineGetPrevCellTokenInColumn
export EngineGetNextCellTokenInColumn
export EngineGetOffsetOfSelectedCellInSelectedWord
export EngineGetCellTokenGivenOffsetAndDirection
export EngineGetCellNumber
export EngineGetFirstAndLastCellsInWord
export EngineMapClueToFirstEmptyCell
export EngineCleanUp
export EngineGetFirstClueTokenAcross
export EngineGetFirstClueTokenDown
export EngineGetNextClueTokenAcross
export EngineGetNextClueTokenDown
export EngineGetClueText
export EngineGetPuzzleDimensions
export EngineVerifyCell
export EngineVerifyAllCells
export EngineClearAllCells
export EngineClearWrongCells
export EngineCheckForAllCellsFilled
export EngineCheckForAllCellsCorrect
export EngineCheckForAllCellsEmpty
export EngineFindFirstWrongCell
export EngineFindFirstEmptyCell
export EngineCreateEngineToken
export EngineSetSolutionLetters
export EngineNotificationCluesToFollow
export EngineSetAcrossClues
export EngineSetDownClues
export EngineNotificationCluesDone
export EngineWriteCellData
export EngineReadCellData
export EngineGetFirstExistentNonHoleCell
export EngineMapCellNumberToCellToken
export EngineMapClueNumberToClueToken
export EngineMapClueTokenToClueNumber
export StringAsciiConvertToInteger
export cwordLastError
export FileGetCompressedFileBytes
export FileUncompressAndRead
export FileParseHeader
export FileReadSourceDocument
export FileLoadPuzzleSource
