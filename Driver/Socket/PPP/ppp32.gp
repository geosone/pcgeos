##############################################################################
#
# ppp32.gp -- the PPP socket driver (ppp.drvr) in C (Port32/ABI.md 13dm): the
# parameters of ppp.gp for gpgeode.  The 16-bit build keeps ppp.gp.  Stage 1:
# the protocol core (fsm, lcp, ipcp, pap, chap, md5) and the frame layer
# (ppp.goc) over a thin glue (pppGlue.c) in place of pppMain.asm and
# pppUtils.asm; no serial driver, no UI yet.
#
##############################################################################

name ppp.drvr

type driver, single

library geos
library netutils
library ansic
library accpnt
library ui

longname "PPP Driver"
tokenchars "SKDR"
tokenid 0
