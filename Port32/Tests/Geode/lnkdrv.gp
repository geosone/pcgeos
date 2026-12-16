##############################################################################
#
# lnkdrv.gp -- a socket link driver for the TCP/IP driver's test
# (Port32/Tests/Library/test_tcplink.c): a link that hands every packet
# back to the stack with the two IP addresses swapped, and that loses,
# reorders and cuts packets as the test says.
#
##############################################################################
name lnkdrv.drvr

type driver, single

library geos
library netutils

longname "TCP/IP test link driver"
tokenchars "SKDR"
tokenid 0
