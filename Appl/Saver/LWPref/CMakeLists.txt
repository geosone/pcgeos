# The options of the Last Words screen saver (lwpref.geo, SYSTEM/SAVERS):
# already C (lwpref.goc).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(lwpref TREE SYSTEM/SAVERS GP lwpref32.gp REV lwpref.rev
           PROTOCOL 2.0 GOC lwpref.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lwpref.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/../LastWords/lastwords.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/../LastWords)
