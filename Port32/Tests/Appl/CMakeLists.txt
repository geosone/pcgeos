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
