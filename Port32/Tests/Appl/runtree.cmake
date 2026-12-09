# runtree.cmake -- the runtree.boot test (CMakeLists.txt): the installed
# run tree TOP booted by its program geos.
#
#   cmake -DTOP=<run tree> -DRTCHECK=<rtcheck.geo> [-DEMULATOR=<prog;args>]
#         -P runtree.cmake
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
file(REMOVE ${TOP}/DOCUMENT/rtcheck.txt ${TOP}/GEOS_ACT.IVE)
file(GLOB state ${TOP}/PRIVDATA/STATE/*)
if(state)
  file(REMOVE ${state})
endif()

execute_process(COMMAND ${EMULATOR} ${TOP}/geos
                WORKING_DIRECTORY ${TOP}
                RESULT_VARIABLE rc
                OUTPUT_VARIABLE out ERROR_VARIABLE out
                TIMEOUT 300)
message("geos: ${rc}\n${out}")
set(result "")
if(EXISTS ${TOP}/DOCUMENT/rtcheck.txt)
  file(READ ${TOP}/DOCUMENT/rtcheck.txt result)
endif()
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
