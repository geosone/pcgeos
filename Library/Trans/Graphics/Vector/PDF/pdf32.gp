#
# Port32: the native PDF backend (pdf.lib) in C; pdf.gp is the 16-bit
# build's.  pdfStream.c stands for pdfStream.asm.
#
name pdf.lib

longname "Native PDF Translation"
tokenchars "TLPD"
tokenid 0

type library, single

library geos
library ansic

export PDFCREATE
export PDFSTARTPAGE
export PDFSETTRANSFORM
export PDFGSTRING
export PDFENDPAGE
export PDFDESTROY
