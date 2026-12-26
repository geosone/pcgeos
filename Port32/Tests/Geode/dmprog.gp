##############################################################################
#
# dmprog.gp, dmdrv2.gp -- mailbox test drivers with the token chars "MBTD"
# (Library/Mailbox/DMap's test).
#
##############################################################################
name dmprog.drvr

type driver, single

library geos

longname "Mailbox test transport driver with progress"
tokenchars "MBTD"
tokenid 0
library mailbox
