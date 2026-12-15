# gzipinst: not built.  Its product's geodes are not in the tree: RES*.GOC, the
# resource files of the installer, are made from them by segment2.exe
# (Release/SEG.BAT) and none is checked in, so INSTALL.GOC cannot link
# (arrayA ... arrayI are undefined), in the 16-bit build too.  It waits for
# the product (and a C segment2 in Tools/).
