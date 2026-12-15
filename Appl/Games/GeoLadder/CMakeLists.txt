# GeoLadder (ladder.app), a game of C: goc files of Main/ and UI/ built
# as they are for 32 bits, with geoladder32.gp.  The 16-bit build keeps
# geoladder.gp.  Port32/ABI.md.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ladder TREE "WORLD/Games" GP geoladder32.gp REV geoladder.rev
           OPTIONS -Wno-unknown-pragmas -Wno-parentheses -Wno-switch -Wno-unused-parameter -Wno-missing-braces -Wno-unused-value -Wno-implicit-fallthrough
           GOC Main/ladgame.goc Main/process.goc Main/sndwork.goc
               Main/visobj.goc UI/appui.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ladder.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Main/sndwork.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/UI/appui.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Art/appmon.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Art/songs.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/Main
                    ${CMAKE_CURRENT_SOURCE_DIR}/UI
                    ${CMAKE_CURRENT_SOURCE_DIR}/Art)

# the directory of the game's ranking list (SP_USER_DATA, "Game")
install(DIRECTORY DESTINATION USERDATA/Game COMPONENT runtree)
