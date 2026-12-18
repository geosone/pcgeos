# The third-party applications of Breadbox that are ported as they are
# (GPCBase, GPCBnkr, BBGrmt, Dose, frotz, ArabicWP): their .goc files are
# built for 32 bits unchanged where they can be (the 16-bit build's
# sources are shared; the fixes they needed are in them).
#
# The sources have the upper case names of DOS (BBOX.GOH, DOC_MTDS.GOC)
# and include lower case ones ("bbox.goh"): a symlink with the lower case
# name of every file of the directory goes to <build>/lc, which is on the
# include path.
#
# geos_bb_app(<name> [GP <file.gp>] GOC <file...> [TREE <dir>] [FILE <geode>]
#             [FOLLOW_IFDEF] [DEFINITIONS <d>...] [INCLUDES <dir>...] [C <file.c>...])
function(geos_bb_app name)
  cmake_parse_arguments(B "FOLLOW_IFDEF" "GP;TREE;FILE" "GOC;DEFINITIONS;INCLUDES;C" ${ARGN})
  set(_follow)
  if(B_FOLLOW_IFDEF)
    set(_follow FOLLOW_IFDEF)
  endif()
  if(NOT B_GP)
    set(B_GP ${name}.gp)
  endif()
  if(NOT B_TREE)
    set(B_TREE "WORLD")
  endif()
  if(NOT B_FILE)
    set(B_FILE ${name})
  endif()
  set(_lc ${CMAKE_CURRENT_BINARY_DIR}/lc)
  file(MAKE_DIRECTORY ${_lc})
  # <objects/gadgets.goh> and the like: the directory of DOS in lower case
  file(CREATE_LINK ${PROJECT_SOURCE_DIR}/CInclude/Objects ${_lc}/objects SYMBOLIC)
  file(GLOB_RECURSE _all RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
       ${CMAKE_CURRENT_SOURCE_DIR}/*.goh ${CMAKE_CURRENT_SOURCE_DIR}/*.GOH
       ${CMAKE_CURRENT_SOURCE_DIR}/*.goc ${CMAKE_CURRENT_SOURCE_DIR}/*.GOC)
  foreach(f ${_all})
    get_filename_component(_n ${f} NAME)
    string(TOLOWER ${_n} _l)
    if(NOT _n STREQUAL _l AND NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_l})
      file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/${f} ${_lc}/${_l} SYMBOLIC)
    endif()
  endforeach()
  file(GLOB_RECURSE _goh ${CMAKE_CURRENT_SOURCE_DIR}/*.goh
                        ${CMAKE_CURRENT_SOURCE_DIR}/*.GOH)
  set(_csrc)
  foreach(c ${B_C})
    list(APPEND _csrc ${CMAKE_CURRENT_SOURCE_DIR}/${c})
  endforeach()
  geos_geode(${name} FILE ${B_FILE} TREE "${B_TREE}" GP ${B_GP}
             ${_csrc}
             OPTIONS ${GEOS_OLD_GOC_OPTIONS}
                     -Wno-unknown-pragmas -Wno-parentheses -Wno-switch
                     -Wno-unused-parameter -Wno-missing-braces
                     -Wno-unused-value -Wno-implicit-fallthrough
                     -Wno-missing-field-initializers
                     -Wno-unused-but-set-variable -Wno-int-conversion -Wno-unterminated-string-initialization
                     -Wno-unused-but-set-parameter -Wno-dangling-pointer -Wno-unused-variable -Wno-comment
                     -Wno-incompatible-pointer-types
             GOC ${B_GOC}
             ${_follow}
             GOC_DEPENDS ${_goh}
             DEFINITIONS ${B_DEFINITIONS}
             GOC_DEFINES ${B_DEFINITIONS}
             INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${_lc} ${B_INCLUDES})
endfunction()
