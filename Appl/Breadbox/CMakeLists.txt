# The games of Breadbox (Arcade, FunPak, EntPak, Cards) in C: their .goc
# files are built as they are for 32 bits (the 16-bit sources are
# shared; the fixes they needed are in them).  Each game has its
# CMakeLists.txt, which calls geos_c_game().  Port32/ABI.md.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# geos_c_game(<name> [GP <file.gp>] [GOC <file.goc>...] [TREE <dir>]
#             [FILE <geode file name>])
# The geode <name> of the .goc files of the directory (or GOC) and its
# .gp file (<name>.gp): the .goh files of the directory and of Art/ are
# the dependencies, the directory and Art/ the include paths.  The
# sources are the 16-bit build's, so the style warnings of their C are
# off.
function(geos_c_game name)
  cmake_parse_arguments(G "" "GP;TREE;FILE" "GOC" ${ARGN})
  if(NOT G_GP)
    set(G_GP ${name}.gp)
  endif()
  if(NOT G_TREE)
    set(G_TREE "WORLD/Games")
  endif()
  if(NOT G_GOC)
    file(GLOB G_GOC RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
         ${CMAKE_CURRENT_SOURCE_DIR}/*.goc)
    list(SORT G_GOC)
  endif()
  file(GLOB _goh ${CMAKE_CURRENT_SOURCE_DIR}/*.goh
                 ${CMAKE_CURRENT_SOURCE_DIR}/Art/*.goh
                 ${CMAKE_CURRENT_SOURCE_DIR}/art/*.goh)
  if(NOT G_FILE)
    set(G_FILE ${name})
  endif()
  geos_geode(${name} FILE ${G_FILE} TREE "${G_TREE}" GP ${G_GP}
             OPTIONS -Wno-unknown-pragmas -Wno-parentheses -Wno-switch
                     -Wno-unused-parameter -Wno-missing-braces
                     -Wno-unused-value -Wno-implicit-fallthrough
                     -Wno-missing-field-initializers
                     -Wno-unused-but-set-variable
             GOC ${G_GOC}
             GOC_DEPENDS ${_goh}
             INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                      ${CMAKE_CURRENT_SOURCE_DIR}/Art
                      ${CMAKE_CURRENT_SOURCE_DIR}/art)
endfunction()

add_subdirectory(Arcade/noid)
add_subdirectory(Arcade/paddle)
add_subdirectory(Arcade/munch)
add_subdirectory(Arcade/vacman)
add_subdirectory(FunPak/Battle)
add_subdirectory(FunPak/Column)
add_subdirectory(FunPak/Follow)
add_subdirectory(FunPak/Mine)
add_subdirectory(FunPak/Treas)
add_subdirectory(Dose)
add_subdirectory(ArabicWP)
add_subdirectory(EntPak/BlkBox)
add_subdirectory(EntPak/Hiho)
add_subdirectory(EntPak/Magic)
add_subdirectory(EntPak/Row4)
add_subdirectory(EntPak/SCode)
add_subdirectory(FunPak/Maze)
add_subdirectory(Cards/frcell)
add_subdirectory(Cards/spider)

# the third-party applications (geos_bb_app): BreadboxApps.cmake
include(${CMAKE_CURRENT_LIST_DIR}/BreadboxApps.cmake)
add_subdirectory(GPCBase)
add_subdirectory(BBGrmt)
add_subdirectory(frotz)

add_subdirectory(snake)
add_subdirectory(bbxcd)
add_subdirectory(DirList)
add_subdirectory(FFind)
add_subdirectory(GEOZIP)
add_subdirectory(HmBase)
add_subdirectory(Hinv10)
add_subdirectory(SBarP)
add_subdirectory(GeoCon3)
add_subdirectory(ftpc)
add_subdirectory(BbxChat)
add_subdirectory(Webbox)
add_subdirectory(NewsRead)
add_subdirectory(BbxBrow)
add_subdirectory(Graphvwr)
add_subdirectory(MacroR)
add_subdirectory(VConvert)
