##############################################################################
#
# ntdrv.gp -- a network driver for the net library's test (Library/Net):
# the domain TESTNET with users, servers, semaphores, a messaging port,
# print queues, properties, text messages and volumes of its own.
#
##############################################################################
name ntdrv.drvr

type driver, single

library geos
library ansic
library net

longname "Net test driver"
tokenchars "NTDR"
tokenid 0
