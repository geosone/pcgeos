# The FTP client library (ftplib.lib, Breadbox): FtpClass over the socket
# library, the C of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ftplib TREE SYSTEM GP ftplib.gp GOC Classes/FTP.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
