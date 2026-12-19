if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# Word Matcher (wordmat.app, Breadbox) on the library wmlib: its .goc files as
# they are (BreadboxApps.cmake).
geos_bb_app(wordmat
  GOC wordmat.goc password.goc
  DEFINITIONS WORDMAT_PORT32
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
