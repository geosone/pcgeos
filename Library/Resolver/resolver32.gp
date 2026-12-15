##############################################################################
#
# resolver32.gp -- the resolver library (resolver.lib) in C (Port32/ABI.md):
# the parameters of resolver.gp for gpgeode.  The 16-bit build keeps
# resolver.gp.  The entries keep the numbers of resolver.gp: the register
# routines of the asm that have no C routine (ResolverGetHostByName,
# ResolverGetHostInfo) are skipped, the C routines have the native entries
# and the C stubs (RESOLVERX) as a second entry (export x as y).
#
##############################################################################
name resolver.lib

type library, single

longname "Resolver"
tokenchars "RSLV"
tokenid 0

library geos
library netutils
library ui noload
library socket
library accpnt
library ansic

entry ResolverEntryRoutine

nosort

export ResolverResolveAddress
skip 2

incminor
export ResolverDeleteCache

export ResolverResolveAddress as RESOLVERRESOLVEADDRESS
export ResolverDeleteCache as RESOLVERDELETECACHE

export ResolverStopResolve

incminor
export ResolverStopResolve as RESOLVERSTOPRESOLVE

incminor
export ResolverAddDhcpDnsServers

incminor
export ResolverRemoveDhcpDnsServers
