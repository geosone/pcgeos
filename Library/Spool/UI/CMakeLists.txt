# The spooler, UI/: the PrintControl, the SpoolSummons, the
# PageSizeControl.  Ported so far: the PageSizeControl
# (uiPageSizeCtrl.goc), the SpoolSummons and SpoolChange
# (uiSpoolSummons*.goc), the PrintControl and the SizeVerifyDialog
# (uiPrintControl*.goc); the rest: the include list and the C stub file.
geos_sources(spool uiC.c uiManager.c)
geos_sources(spool_goc uiPageSizeCtrl.goc uiSpoolSummons.goc
             uiSpoolSummonsExternal.goc uiSpoolSummonsPrint.goc
             uiSpoolSummonsUtils.goc uiPrintControl.goc
             uiPrintControlUtils.goc)
# (its resources: uic -g of uiMain.ui in ../CMakeLists.txt, beside the
# geode, whose rules need the generated files in their directory)
