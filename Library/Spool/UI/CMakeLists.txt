# The spooler, UI/: the PrintControl, the SpoolSummons, the
# PageSizeControl.  Ported so far: the PageSizeControl
# (uiPageSizeCtrl.goc); the rest:
# the include list and the C stub file.
geos_sources(spool uiC.c uiManager.c)
geos_sources(spool_goc uiPageSizeCtrl.goc)
# (its resources: uic -g of uiMain.ui in ../CMakeLists.txt, beside the
# geode, whose rules need the generated files in their directory)
