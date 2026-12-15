# The PhotoPC camera library (photopc.geo): the serial protocol of the
# Epson PhotoPC cameras (the sources are Eugene Crosser's photopc).  The
# serial port is the stream driver's; nothing here opens real hardware in
# the tests.  photopc32.gp has the parameters; the 16-bit build keeps
# photopc.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(photopc TREE SYSTEM GP photopc32.gp REV photopc.rev
           eph_cmd.c eph_err.c eph_iob.c eph_io.c eph_open.c eph_read.c
           photopc.c
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
