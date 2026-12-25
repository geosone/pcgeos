# The profile point library (profpnt.lib): named timing points and tally
# counters written to profpnt.log in the document directory.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(profpnt TREE SYSTEM GP profpnt32.gp REV profpnt.rev
           GOC ProfPnt.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
