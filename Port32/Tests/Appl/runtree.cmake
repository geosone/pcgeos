# runtree.cmake -- the runtree.boot test (CMakeLists.txt): the installed
# run tree TOP booted by its program geos.
#
#   cmake -DTOP=<run tree> -DRTCHECK=<rtcheck.geo> [-DEMULATOR=<prog;args>]
#         [-DDOSTREE=ON] -P runtree.cmake
#
# DOSTREE (dos32): EMULATOR is Port32/tools/dosrun.sh, which copies the
# whole tree to a DOS disk, runs geos.exe in it and copies it back
# (DOSRUN_TREE).
#
# The tree's geos.ini becomes tree.ini, the second init file of a
# geos.ini that adds rtcheck to "[ui] execOnStartup" (a merged list,
# Library/Kernel/Initfile/initfileHigh.c: GeoCalc and rtcheck start) and leaves the
# host's printers alone.  rtcheck goes to WORLD.  geos must end by
# itself (rtcheck shuts GEOS down) with 0, and DOCUMENT/rtcheck.txt must
# say that GeoCalc came up with its UI thread and its New/Open dialog and
# that the drivers were loaded.
foreach(v TOP RTCHECK)
  if(NOT ${v})
    message(FATAL_ERROR "runtree.cmake: ${v} not set")
  endif()
endforeach()
# (runtree.install has just put the tree's geos.ini there again)
file(RENAME ${TOP}/geos.ini ${TOP}/tree.ini)
string(CONCAT ini "[paths]\r\nini = tree.ini\r\n"
       "[ui]\r\nexecOnStartup.list = merged\r\n"
       "execOnStartup = rtcheck.geo\r\n"
       "[spool]\r\nhostPrinters = false\r\n")
file(WRITE ${TOP}/geos.ini "${ini}")
file(COPY ${RTCHECK} DESTINATION ${TOP}/WORLD)
# (DOS names it RTCHECK.TXT; the tree copied back from a DOS disk has
# its DOS names, CLIPBOAR.000 ...)
file(REMOVE ${TOP}/DOCUMENT/rtcheck.txt ${TOP}/DOCUMENT/RTCHECK.TXT
     ${TOP}/GEOS_ACT.IVE)
file(GLOB state ${TOP}/PRIVDATA/STATE/*)
if(state)
  file(REMOVE ${state})
endif()

set(prog ${TOP}/geos)
if(DOSTREE)
  set(prog ${TOP}/geos.exe)
  set(ENV{DOSRUN_TREE} ${TOP})
  set(ENV{DOSRUN_MEM} 64)
  set(ENV{DOSRUN_TIMEOUT} 280)
endif()
execute_process(COMMAND ${EMULATOR} ${prog}
                WORKING_DIRECTORY ${TOP}
                RESULT_VARIABLE rc
                OUTPUT_VARIABLE out ERROR_VARIABLE out
                TIMEOUT 300)
message("geos: ${rc}\n${out}")
set(result "")
foreach(f rtcheck.txt RTCHECK.TXT)
  if(EXISTS ${TOP}/DOCUMENT/${f})
    file(READ ${TOP}/DOCUMENT/${f} result)
  endif()
endforeach()
message("rtcheck.txt:\n${result}")
set(fail "")
string(REPLACE "\r" "" result "\n${result}")
if(NOT rc EQUAL 0)
  string(APPEND fail " exit")
endif()
foreach(k geocalc uithread focusable dialog video mouse keyboard)
  if(NOT result MATCHES "\n${k} 1\n")
    string(APPEND fail " ${k}")
  endif()
endforeach()
if(fail)
  message(FATAL_ERROR "runtree.boot failed:${fail}")
endif()
