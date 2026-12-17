##############################################################################
#
# tcpip32.gp -- the TCP/IP socket driver (tcpip.drvr) in C (Port32/ABI.md
# 13db): the parameters of tcpip.gp for gpgeode.  The 16-bit build keeps
# tcpip.gp.  The strategy is the driver table's.  The resolver is linked
# statically (STATIC_LINK_RESOLVER of local.mk); IPAddressControlClass is
# the driver table's class (tcpipAddrCtrl.goc).
#
##############################################################################

name tcpip.drvr

type driver, single

library geos
library netutils
library socket noload
library ansic
library accpnt
library ui
library resolver

longname "TCP/IP Driver"
tokenchars "SKDR"
tokenid 0
