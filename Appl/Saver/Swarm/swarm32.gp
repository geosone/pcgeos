#
# swarm32.gp -- the parameters of swarm.geo in C (swarm.goc); the 16-bit
# build keeps swarm.gp
#
name swarm.lib
type appl, process, single
longname "Swarm"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class SwarmProcessClass
appobj SwarmApp
export SwarmApplicationClass
resource AppResource object
