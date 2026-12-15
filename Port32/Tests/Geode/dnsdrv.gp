##############################################################################
#
# dnsdrv.gp -- a socket data driver for the resolver's test (Library/
# Resolver): the loopback driver's datagrams, a medium that can be opened
# (DR_SOCKET_MEDIUM_CONNECT_REQUEST, as the TCP/IP driver's) and addresses
# of the size of its ones.
#
##############################################################################
name dnsdrv.drvr

type driver, single

library geos
library netutils

longname "DNS test driver"
tokenchars "SKDR"
tokenid 0
