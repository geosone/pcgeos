# The drivers of simple frame buffers.
add_subdirectory(VidMem)
# the monochrome drivers of the PC's video hardware, where GEOS is the
# system (dos32); DumbCom's sources are taken by VGAlike/MEGA too
add_subdirectory(DumbCom)
if(GEOS_HOST STREQUAL "dos32")
  add_subdirectory(CGA)
  add_subdirectory(MCGA)
  add_subdirectory(HGC)
  add_subdirectory(ATT6300)
  add_subdirectory(DSCGA)
endif()
