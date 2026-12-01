# GAPI (Gapi/): the clock, the spelling dictionaries, hyphenation patterns and
# thesauri, and on Linux D-Bus and printing against a
# stand-in for CUPS (../Common/fakecups.c).
geos_test_program(test_gapi LIBS gapi)
geos_add_test(gapi.time test_gapi)
# the spelling dictionaries: the test's own (spell/)
geos_test_program(test_gapi_spell LIBS gapi)
geos_add_test(gapi.spell test_gapi_spell ${CMAKE_CURRENT_SOURCE_DIR}/spell)
# the hyphenation patterns: the test's own (hyphen/)
geos_test_program(test_gapi_hyphen LIBS gapi)
geos_add_test(gapi.hyphen test_gapi_hyphen ${CMAKE_CURRENT_SOURCE_DIR}/hyphen)
# the thesauri: the test's own (thes/)
geos_test_program(test_gapi_thes LIBS gapi)
geos_add_test(gapi.thes test_gapi_thes ${CMAKE_CURRENT_SOURCE_DIR}/thes)
if(GEOS_HOST STREQUAL "linux")
  geos_test_program(test_gapi_dbus LIBS gapi)
  geos_add_test(gapi.dbus test_gapi_dbus)
  geos_test_program(test_gapi_print LIBS gapi
                    SOURCES ${GEOS_TESTS_SRC}/Common/fakecups.c
                    INCLUDES ${GEOS_TESTS_SRC}/Common)
  geos_add_test(gapi.print test_gapi_print)
endif()
