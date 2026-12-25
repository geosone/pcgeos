# The Standalone network driver (standal.drvr) in C, beside the asm: the
# driver table (standalone.c), the strategy (standaloneResident.c) and the
# user functions (standaloneUser.c).  standalone32.gp has the parameters;
# the 16-bit build keeps standalone.gp.  Port32/ABI.md 13fx.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(standalone TREE SYSTEM/NET GP standalone32.gp
           standalone.c standaloneResident.c standaloneUser.c)
geos_geode_depends(standalone geode_net)
