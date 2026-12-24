# dhcp32.gp -- the DHCP library (dhcp.lib) in C (Port32/ABI.md 13fo): the
# parameters of dhcp.gp for gpgeode.  The 16-bit build keeps dhcp.gp.

name dhcp.lib

type library, single

library geos
library ui
library socket
library accpnt
library netutils
library ansic

entry DHCPEntry

longname "DHCP Library"
tokenchars "DHCP"
tokenid 0

nosort

export DHCPConfigure
