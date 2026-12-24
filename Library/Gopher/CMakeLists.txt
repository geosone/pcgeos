# The Gopher client library (gopher.geo): GopherClass (the display and the
# parser), the serial and socket transports; gopher32.gp has the parameters.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(gopher TREE SYSTEM GP gopher32.gp
           GOC gopher.goc gopherParse.goc gopherRequest.goc gopherSerial.goc
               gopherSocket.goc gopherUtil.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode_depends(gopher geode_socket)
