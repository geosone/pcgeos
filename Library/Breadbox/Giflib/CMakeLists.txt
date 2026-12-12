# The GIF library (giflib.geo, Breadbox): GIF import and export of
# bitmaps, over extgraph.  The goc of the 16-bit build; the GIF file's
# own structures (GifHeader, GifPicDescriptor in giflib.goh) are packed.
# giflib32.gp has the parameters; the 16-bit build keeps giflib.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(giflib TREE SYSTEM GP giflib32.gp
           REV ${CMAKE_CURRENT_SOURCE_DIR}/giflib.rev
           GOC Main/IMPFILE.goc Main/EXPFILE.goc Main/EXPSTR.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
add_dependencies(geode_giflib geode_extgraph)
