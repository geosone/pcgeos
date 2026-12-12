# The screen savers (SYSTEM/SAVERS) in C, beside the asm: each saver is
# an application on the saver library (Library/Saver), its options a
# Preferences module beside it (<Name>/<Name>Pref) that Lights Out's
# module (Library/Pref/Preflo) shows.  Only the directories with a
# CMakeLists.txt are built; the 16-bit build keeps its own.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

foreach(s Blank Bobbin Circles Dribble Dust Fades Flame LastWords LWPref
          Maze Melt Noodle Pieces Qix Sand Stars String Swarm Tickertape
          Tiles Worms)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${s}/CMakeLists.txt)
    add_subdirectory(${s})
  endif()
endforeach()
