# GeoPoint (geopoint.app, Breadbox): the slide show application of SlideShow,
# its .goc files built as they are for 32 bits (BreadboxApps.cmake).
# Port32/ABI.md 13fe.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
include(${PROJECT_SOURCE_DIR}/Appl/Breadbox/BreadboxApps.cmake)
geos_bb_app(geopoint GOC proc.goc functs.goc show.goc ui.goc)
