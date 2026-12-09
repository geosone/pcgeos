# The applications (Appl/), started as the UI starts them; their test
# drivers are geodes of ../Geode.
if(NOT GEOS_BUILD_GEODES OR NOT TARGET geode_geocalc)
  return()
endif()

# GeoCalc (Appl/GeoCalc) of "[ui] execOnStartup", driven by gctest: up
# with its menus, a new document, data, formulas and recalculation
# through the spreadsheet and the edit bar, a chart, saved, closed and
# opened again, printed to a file, quit
geos_test_program(test_geocalc
                  EMBED ui motif hostvid vidmem styles text ruler color spool
                        math cell parse ssmeta ssheet spline bitmap grobj
                        chart impex ansic geocalc gctest pscript filestr eps
                        compress berkeley
                  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
geos_add_test(app.geocalc test_geocalc DISPLAY)

# GeoDraw (Appl/GeoDraw) the same way, driven by gdtest: up, a new
# document, a rectangle drawn with the mouse, saved, closed and opened
# again, printed to a file (PostScript, then PDF), quit
if(TARGET geode_draw)
  geos_test_program(test_geodraw
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math spline bitmap grobj impex ansic spell
                          draw gdtest pscript filestr eps compress pdf
                          pdfdrv berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.geodraw test_geodraw DISPLAY)
endif()

# The run tree (Loader/CMakeLists.txt) as a user starts it: installed
# into RTTOP (runtree.install), then booted by the program geos in it
# with its geos.ini, which runtree.cmake layers under a geos.ini that
# adds rtcheck (../Geode) to "[ui] execOnStartup": everything loaded
# from the files of the tree.  On Linux, with a screen of its own where
# the display is X11 (else on the null surface of ghal_display).
if(GEOS_HOST STREQUAL "linux")
  set(_xserver)
  if(GEOS_TEST_XSERVER)
    set(_xserver ${PROJECT_SOURCE_DIR}/Port32/tools/geos-xserver.sh)
  endif()
  add_test(NAME runtree.install
           COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR}
                   --prefix ${GEOS_TESTS_DIR}/RTTOP --component runtree)
  set_tests_properties(runtree.install PROPERTIES FIXTURES_SETUP runtree)
  add_test(NAME runtree.boot
           COMMAND ${_xserver} ${CMAKE_COMMAND} -DTOP=${GEOS_TESTS_DIR}/RTTOP
                   -DRTCHECK=${rtcheck_GEO}
                   "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/runtree.cmake
           WORKING_DIRECTORY ${GEOS_TESTS_DIR})
  set_tests_properties(runtree.boot PROPERTIES FIXTURES_REQUIRED runtree
                       ENVIRONMENT GEOS_AUDIO=null)
endif()
