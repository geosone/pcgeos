#
# Port32: the native PDF printer driver in C; pdf.gp is the 16-bit
# build's.  The PDF itself comes from pdf.lib.
#
name pdf.drvr
longname "Native PDF Printer Driver"
tokenchars "PRDR"
tokenid 0
type driver, single
library geos
library spool
library pdf
