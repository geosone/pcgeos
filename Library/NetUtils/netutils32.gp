##############################################################################
#
# netutils32.gp -- the network utilities library (netutils.lib) in C
# (Port32/ABI.md): the parameters of netutils.gp for gpgeode.  The 16-bit
# build keeps netutils.gp.  The entries are those of netutils.gp in its
# order; the native register entries and the C stubs are the same C
# functions (their parameters are C parameters), the queue entries have no
# C stubs in the asm and are defined by netutils32.h.
#
##############################################################################
name netutils.lib

type library, single

longname "Net library/driver utilities"
tokenchars "SKUT"
tokenid 0

library geos
library ui
library ansic

entry NetUtilsEntry

nosort

export SocketAddressControlClass

export HugeLMemCreate
export HugeLMemForceDestroy
export HugeLMemDestroy
export HugeLMemAllocLock
export HugeLMemFree
export HugeLMemLock
export HugeLMemUnlock

export QueueLMemCreate
export QueueLMemDestroy
export QueueMarkAsDead
export QueueEnqueueLock
export QueueEnqueueUnlock
export QueueAbortEnqueue
export QueueDequeueLock
export QueueDequeueUnlock
export QueueAbortDequeue
export QueueNumEnqueues
export QueueEnum

export NetGenerateRandom32
export NetGenerateRandom8
export NetGenerateRandom8 as NETGENERATERANDOM8
export NetGenerateRandom32 as NETGENERATERANDOM32
incminor
export HugeLMemReAlloc
incminor
export HugeLMemCreate as HUGELMEMCREATE
export HugeLMemForceDestroy as HUGELMEMFORCEDESTROY
export HugeLMemDestroy as HUGELMEMDESTROY
export HugeLMemAllocLock as HUGELMEMALLOCLOCK
export HugeLMemFree as HUGELMEMFREE
export HugeLMemLock as HUGELMEMLOCK
export HugeLMemUnlock as HUGELMEMUNLOCK
incminor
export HugeLMemWaitFreeSpace
