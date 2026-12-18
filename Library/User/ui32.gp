##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	User Interface library
# FILE:		ui32.gp
#
# DESCRIPTION:	The parameters of ui.geo in C (Port32).  The 16-bit build
#		keeps ui.gp.  Port32 imports by name, so the exports here
#		grow with the port, in the order of ui.gp.
#
##############################################################################
name ui.lib
type	appl, library, process, single
class	UserClass
appobj	UIApp
entry	UILibraryEntry
library	geos
longname	"Generic User Interface"
tokenchars	"UI00"
tokenid		0

export VisEmptyClass
export VisClass
export VisCompClass
export VisContentClass
export FlowClass
export GenClass
export GenApplicationClass
export GenFieldClass
export GenScreenClass
export GenSystemClass
export GenTriggerClass
export GenInteractionClass
export GenDisplayClass
export GenDisplayGroupClass
export GenPrimaryClass
export GenBooleanGroupClass
export GenItemGroupClass
export GenDynamicListClass
export GenItemClass
export GenBooleanClass
export GenViewClass
export GenContentClass
export GenValueClass
export GenGlyphClass
export GenProcessClass
export UserClass
export UIApplicationClass

# the Vis routines in C (visC.goh, GEOS_PORT32)
export VisCheckIfVisGrown
export VisCheckIfSpecBuilt
export VisGetSize
export VisGetBounds
export VisGetBoundsInsideMargins
export VisSetSize
export VisSetPosition
export VisGetCenter
export VisTestPointInBounds
export VisFindParent
export VisFindParentOfVisType
export VisQueryWindow
export VisQueryParentWin
export VisGetParentGeometry
export VisCallParent
export VisSendToChildren
export VisIfFlagSetCallVisChildren
export VisIfFlagSetCallGenChildren
export VisMarkInvalid
export VisMarkInvalidOnParent
export VisMarkFullyInvalid
export VisRemove
export VisCallChildUnderPoint
export VisCallChildrenInBounds
export VisObjectHandlesInkReply
export VisGrabMouse
export VisForceGrabMouse
export VisGrabLargeMouse
export VisForceGrabLargeMouse
export VisReleaseMouse
export VisGrabKbd
export VisForceGrabKbd
export VisReleaseKbd
export VisTakeGadgetExclAndGrab
export VisDrawMoniker
export VisGetMonikerPos
export VisGetMonikerSize
export VisConvertSpecVisSize
export VisSetupSizeArgs
export VisApplyInitialSizeArgs
export VisApplySizeArgsToWidth
export VisApplySizeArgsToHeight
export VisApplySizeHints
export VisSpecBuildSetEnabledState
export VisGetVisParent
export VisAddChildRelativeToGen
export VisNavigateCommon
export VisCheckMnemonic
export VisFindMoniker
export VisConvertRatioToCoords
export VisRecalcSizeAndInvalIfNeeded
export VisSendPositionAndInvalIfNeeded
export VisSendCenter
export VisGetParentCenter
export VisCompRecalcSize
export VisCompPosition
export VisCompGetCenter

# the Flow routines (uiInputC.goh)
export FlowForceGrab
export FlowRequestGrab
export FlowReleaseGrab
export FlowAlterHierarchicalGrab
export FlowUpdateHierarchicalGrab
export FlowGetTargetAtTargetLevel
export FlowDestroyMessage
export FlowMessageClassedEvent
export FlowDispatchSendOnOrDestroyClassedEvent
export MetaGrabFocusExclLow
export MetaReleaseFocusExclLow
export MetaGrabTargetExclLow
export MetaReleaseTargetExclLow
export MetaGrabModelExclLow
export MetaReleaseModelExclLow
export MetaReleaseFTExclLow
export FlowTranslatePassiveButton
export FlowCheckKbdShortcut
export FlowGetUIButtonFlags

# the Gen routines (genC.goh, GEOS_PORT32)
export GenCopyChunk
export GenInsertChild
export GenSetUpwardLink
export GenRemoveDownwardLink
export GenSpecShrink
export GenProcessGenAttrsBeforeAction
export GenProcessGenAttrsAfterAction
export GenFindObjectInTree
export GenCheckIfSpecGrown
export GenCallParent
export GenSendToChildren
export GenSpecShrinkBranch
export GenSpecGrowParents
export GenCheckIfFullyUsable
export GenCheckIfFullyEnabled
export GenCheckKbdAccelerator
export GenQueryUICallSpecificUI
# token DB routines (the C ones of tokenC.asm)
export TokenDefineToken
export TokenGetTokenInfo
export TokenLookupMoniker
export TokenLoadMonikerBlock
export TokenLoadMonikerChunk
export TokenLoadMonikerBuffer
export TokenRemoveToken
export TokenGetTokenStats
export TokenLoadTokenBlock
export TokenLoadTokenChunk
export TokenLoadTokenBuffer
export TokenLockTokenMoniker
export TokenUnlockTokenMoniker
export TokenListTokens
export TokenOpenLocalTokenDB
export TokenCloseLocalTokenDB
export UserGetSpecificUI
export UserFreeSpecificUI
export UserCallSystem

# the system object and the UI's state (gSysC.goh, ui.goh)
export UserCreateSystemObject
export UserDestroySystemObject
export UserGetDisplayType
export UserLoadExtendedDriver
export UserGetOverstrikeMode
export UserSetOverstrikeMode
export ClipboardRegisterItem
export ClipboardQueryItem
export ClipboardRequestItemFormat
export ClipboardDoneWithItem
export ClipboardUnregisterItem
export ClipboardGetNormalItemInfo
export ClipboardGetQuickItemInfo
export ClipboardGetUndoItemInfo
export ClipboardGetClipboardFile
export ClipboardAddToNotificationList
export ClipboardRemoveFromNotificationList
export ClipboardGetItemInfo
export ClipboardTestItemFormat
export ClipboardEnumItemFormats
export ClipboardFreeItem
export ClipboardFreeItemsNotInUse
export ClipboardOpenClipboardFile
export ClipboardCloseClipboardFile
export ClipboardStartQuickTransfer
export ClipboardEndQuickTransfer
export ClipboardAbortQuickTransfer
export ClipboardGetQuickTransferStatus
export ClipboardSetQuickTransferFeedback
export ClipboardClearQuickTransferNotification
export ClipboardHandleEndMoveCopy
export UserGetDefaultUILevel
export UserGetHWRLibraryHandle
export UserCreateInkDestinationInfo
export UserGetDefaultLaunchLevel
export UserGetLaunchModel
export UserGetSystemShutdownStatus
export UserGetLaunchOptions
export UserGetInterfaceOptions

# the UI's process (userMain.goc, userScreen.goc, userUtils.goc)
export UserLoadApplication
export UserAllocObjBlock
export UserScreenRegister
export UserGetFlowObject
export UserGetSystemObject
export UserSetDefaultMonikerFont
export UserGetDefaultMonikerFont
export UserGetInitFileCategory
export UserCreateItem
export UserAddItemToGroup
export UserSendToApplicationViaProcess
export UserGetKbdAcceleratorMode
export VisGetSpecificVisObject
export GenSetupTrackingArgs
export GenReturnTrackingArgs
export UserCheckAcceleratorChar
export UserCheckInsertableCtrlChar
export UserStandardSound
export GenTextClass
export GenGadgetClass
export UserDoDialog
export UserCreateDialog
export UserDestroyDialog
export UserStandardDialog
export UserStandardDialogOptr
export UserGetLoadedSpecificUI

# the paths of a generic object (genPathUtils.goc)
export GenPathInitPathData
export GenPathFetchDiskHandleAndDerefPath
export GenPathSetObjectPath
export GenPathGetObjectPath
export GenPathConstructFullObjectPath
export GenPathSetCurrentPathFromObjectPath
export GenPathUnrelocObjectPath
export GenPathDiskRestoreError
export UserDiskRestore

# the undo mechanism of GenProcessClass (procUndo.goc)
export GenProcessUndoGetFile
export GenProcessUndoCheckIfIgnoring
export GenFileSelectorClass
export GenControlClass
export GenControlSendToOutput
export GenControlOutputAction
export GenControlOutputActionEvent
export GenEditControlClass
export GenPageControlClass
export GenDisplayControlClass
export GenPenInputControlClass
export GenViewControlClass
export GenToolControlClass
export ExpressMenuControlClass
export EMCInteractionClass
export EMCPanelInteractionClass
export EMCTriggerClass
export GenToolGroupClass
export GenDocumentClass
export GenDocumentControlClass
export GenDocumentGroupClass
export GenAddChildUpwardLinkOnly
export IACPGetDocumentID
export IACPRegisterServer
export IACPUnregisterServer
export IACPRegisterDocument
export IACPUnregisterDocument
export IACPConnect
export IACPConnectToDocumentServer
export IACPFinishConnect
export IACPSendMessage
export IACPSendMessageAndWait
export IACPSendMessageToServer
export IACPShutdown
export IACPShutdownAll
export IACPProcessMessage
export IACPLostConnection
export IACPShutdownConnection
export UserStoreDocFileName
export UserGetRecentDocFileName
export UserCreateIconTextMoniker
export UserEncryptPassword
export UserConfirmFieldChange
# the floating keyboard (genAppMisc.goc, genAppCommonIACP.goc)
export GenAppCloseKeyboard
export UserGetFloatingKbdEnabledStatus
export IACPCreateDefaultLaunchBlock
export IACPGetServerNumber
# the text context (userUtils.goc)
export UserRegisterForTextContext
export UserUnregisterForTextContext
export UserCheckIfContextUpdateDesired
export IACPLocateServer
export IACPBindToken
export IACPUnbindToken
# the express menu object manager (UI/uiEMOM.goc, UI/uiEMTrigger.goc)
export EMObjectManagerClass
export EMTriggerClass
export UserStopStandardSound
export UserAddAutoExec
export UserRemoveAutoExec
export VisConvertCoordsToRatio
export VisSetNotRealized
export VisSendSpecBuild
export HelpControlClass
export HelpTextClass
export HelpSendHelpNotification
export HelpSendFocusNotification

resource ApplicationUI object
resource SystemFieldUI object
resource HelpObjectUI object
resource Strings lmem read-only shared
resource ControlStrings lmem read-only shared
resource AppTCMonikerResource lmem shared read-only
resource AppSCMonikerResource lmem
resource GenEditControlUI object read-only shared
resource GenEditControlToolboxUI object read-only shared
resource GenPageControlUI object read-only shared
resource GenPageControlToolboxUI object read-only shared
resource GenDisplayControlUI object read-only shared
resource GenDisplayControlToolboxUI object read-only shared
resource GenViewControlUI object read-only shared
resource GenViewControlToolboxUI object read-only shared
resource GenToolControlNormalUI object read-only shared
resource ExpressMenuControlUI object read-only shared
resource HelpControlUI object read-only shared
resource HelpControlStrings lmem read-only shared
resource PointerImages lmem read-only shared
