# GeoManager, the file manager (manager.app), in C beside the asm: the
# code is CommonDesktop's (shared with the other file managers of
# FileMgrs2), with GMGR as local.mk; the monikers of CommonGM.  One .goc
# per asm file of the modules of the 16-bit build (its Makefile's
# MODULES); each module's manager (<module>Manager.goc) has the
# @classdecl lines of its classes.  manager32.gp has the parameters; the
# 16-bit build keeps manager.gp.  Port32/ABI.md 13bw.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_cd ${CMAKE_CURRENT_SOURCE_DIR}/../CommonDesktop)
set(_gm ${CMAKE_CURRENT_SOURCE_DIR}/../CommonGM)

# The UI (CUI/cuiMain.ui and the files it includes), uic -g with GMGR.
geos_uic(managerObjs ${_cd}/CUI/cuiMain.ui
         PROLOG ${_cd}/cdesktopUIClasses.goh
         INCLUDES ${_gm}/CUI ${_gm} ${_cd}/CUI ${_cd}
         DEFINITIONS GMGR)

set(_manager_goc
    ${_cd}/CMain/cmainManager.goc
    ${_cd}/CDeskDisplay/cdeskdisplayManager.goc
    ${_cd}/CDeskVis/cdeskvisManager.goc
    ${_cd}/CFolder/cfolderManager.goc
    ${_cd}/CLauncher/cwFileSelectorClass.goc
    ${_cd}/CShObj/cshobjManager.goc
    ${_cd}/CTool/ctoolManager.goc
    ${_cd}/CTree/ctreeManager.goc
    ${_cd}/CUtil/cutilManager.goc
    ${_cd}/CMain/cmainInit.goc
    ${_cd}/CMain/cmainMonikers.goc
    ${_cd}/CMain/cmainZoomer.goc
    ${_cd}/CMain/cmainChangeDir.goc
    ${_cd}/CMain/cmainOpenClose.goc
    ${_cd}/CMain/cmainLoadApp.goc
    ${_cd}/CMain/cmainProcess.goc
    ${_cd}/CMain/cmainFileOps.goc
    ${_cd}/CMain/cmainLauncher.goc
    ${_cd}/CMain/cmainCreateLauncher.goc
    ${_cd}/CMain/cmainFolder.goc
    ${_cd}/CMain/cmainDiskOps.goc
    ${_cd}/CDeskDisplay/cdeskdisplayApplication.goc
    ${_cd}/CDeskDisplay/cdeskdisplayClass.goc
    ${_cd}/CDeskDisplay/cdeskdisplayDirTool.goc
    ${_cd}/CDeskDisplay/cdeskdisplayDriveLetter.goc
    ${_cd}/CDeskDisplay/cdeskdisplayDriveTool.goc
    ${_cd}/CDeskDisplay/cdeskdisplayFileOp.goc
    ${_cd}/CDeskDisplay/cdeskdisplayPathname.goc
    ${_cd}/CDeskDisplay/cdeskdisplayToolArea.goc
    ${_cd}/CDeskDisplay/cdeskdisplayTool.goc
    ${_cd}/CFolder/cfolderCode.goc
    ${_cd}/CFolder/cfolderRecord.goc
    ${_cd}/CFolder/cfolderEC.goc
    ${_cd}/CFolder/cfolderIcon.goc
    ${_cd}/CFolder/cfolderCursor.goc
    ${_cd}/CFolder/cfolderUtils.goc
    ${_cd}/CFolder/cfolderDisplay.goc
    ${_cd}/CFolder/cfolderPlacement.goc
    ${_cd}/CFolder/cfolderActionObscure.goc
    ${_cd}/CFolder/cfolderSelect.goc
    ${_cd}/CFolder/cfolderButton.goc
    ${_cd}/CFolder/cfolderKeyboard.goc
    ${_cd}/CFolder/cfolderFileChange.goc
    ${_cd}/CFolder/cfolderOperations.goc
    ${_cd}/CFolder/cfolderPrint.goc
    ${_cd}/CDeskVis/cdeskvisClass.goc
    ${_cd}/CTool/ctoolProcess.goc
    ${_cd}/CTool/ctoolToolMgr.goc
    ${_cd}/CTool/ctoolToolTrigger.goc
    ${_cd}/CShObj/cshobjDelete.goc
    ${_cd}/CShObj/cshobjMoveCopy.goc
    ${_cd}/CShObj/cshobjOpen.goc
    ${_cd}/CShObj/cshobjReceive.goc
    ${_cd}/CShObj/cshobjUtils.goc
    ${_cd}/CBitmap/cbitmapGeneric.goc
    ${_cd}/CTree/ctreeUtils.goc
    ${_cd}/CTree/ctreeOutline.goc
    ${_cd}/CTree/ctreeScan.goc
    ${_cd}/CTree/ctreeClass.goc
    ${_cd}/CFolder/cfolderMisc.goc
    ${_cd}/CUtil/cutilCommon.goc
    ${_cd}/CUtil/cutilUtil.goc
    ${_cd}/CUtil/cutilError.goc
    ${_cd}/CUtil/cutilFileOpLow.goc
    ${_cd}/CUtil/cutilFileOpMiddle.goc
    ${_cd}/CUtil/cutilFileOpHigh.goc
    ${_cd}/CUtil/cutilDummyObj.goc
    ${_cd}/CUtil/cutilEC.goc
    ${_cd}/CView/cviewManager.goc)

geos_geode(manager TREE SYSTEM/SYSAPPL GP manager32.gp REV geomanager.rev
           GOC ${_manager_goc} ${managerObjs_UI_GOC}
           GOC_DEPENDS ${managerObjs_UI_GOH}
                       ${_cd}/cdesktopInt.goh ${_cd}/cdesktopClasses.goh
                       ${_cd}/cdesktopGlobal.goh ${_cd}/cdesktopProto.goh
                       ${_cd}/cdesktopUIClasses.goh
           INCLUDES ${_cd} ${managerObjs_UI_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/../../Launcher)
