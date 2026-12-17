##############################################################################
#
# modem32.gp -- the modem driver, Port32 (C) build.
#
# The C port of modem.gp (modemStrategy.goc, modemAdmin.goc,
# modemSend.goc, modemParse.goc, modemEC.goc): the Hayes dialer on the
# serial driver, every host (the serial driver brings the host's port).
# The protocol is MODEM_PROTO_MAJOR.MINOR of modemDr.def.
#
##############################################################################
name	modem.drvr
type	driver, single
library	geos
longname	"Modem Driver"
tokenchars	"MODM"
tokenid		0
