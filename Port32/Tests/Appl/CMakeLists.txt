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
                          pdfdrv convert berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.geodraw test_geodraw DISPLAY)
endif()

# GeoWrite (Appl/GeoWrite) the same way, driven by gwtest: up, a new
# document, its text replaced and typed, saved, closed and opened again,
# printed to a PostScript file, a 1.X document converted, quit
if(TARGET geode_write)
  geos_test_program(test_geowrite
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math spline bitmap grobj impex ansic spell
                          write gwtest pscript filestr eps compress convert
                          ssmeta berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.geowrite test_geowrite DISPLAY)
endif()

# the Scrapbook (Appl/ScrapBk) the same way, driven by sbtest: up with
# its default document, text pasted from the clipboard (paste, paste at
# end), next, a scrap renamed, previous, copy, delete, saved, closed and
# opened again, quit
if(TARGET geode_scrapbk)
  geos_test_program(test_scrapbook
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math impex ansic scrapbk sbtest compress
                          convert berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.scrapbook test_scrapbook DISPLAY)
endif()

# GeoManager (Appl/FileMgrs2/GeoManager) the same way, driven by gmtest:
# up, quit
if(TARGET geode_manager)
  geos_test_program(test_geomanager
                    EMBED ui motif hostvid vidmem styles text ruler color spool
                          math compress ansic shell
                          manager gmtest foldered openwith linktool cvttool
                          berkeley
                          university tokenseed
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.geomanager test_geomanager DISPLAY)
endif()

# The run tree (Loader/CMakeLists.txt) as a user starts it: installed
# into RTTOP (runtree.install), then booted by the program geos in it
# with its geos.ini, which runtree.cmake layers under a geos.ini that
# adds rtcheck (../Geode) to "[ui] execOnStartup": everything loaded
# from the files of the tree.  On Linux, with a screen of its own where
# the display is X11 (else on the null surface of ghal_display).  On
# dos32 (DJGPP: geos.exe, the DXE geodes) the tree goes to a DOS disk
# and geos.exe runs in it in DOS (Port32/tools/dosrun.sh, DOSRUN_TREE),
# on the null surface.
if(GEOS_HOST STREQUAL "linux" OR GEOS_HOST STREQUAL "dos32")
  set(_xserver)
  if(GEOS_TEST_XSERVER)
    set(_xserver ${PROJECT_SOURCE_DIR}/Port32/tools/geos-xserver.sh)
  endif()
  set(_dostree OFF)
  if(GEOS_HOST STREQUAL "dos32")
    set(_dostree ON)
  endif()
  add_test(NAME runtree.install
           COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR}
                   --prefix ${GEOS_TESTS_DIR}/RTTOP --component runtree)
  set_tests_properties(runtree.install PROPERTIES FIXTURES_SETUP runtree)
  add_test(NAME runtree.boot
           COMMAND ${_xserver} ${CMAKE_COMMAND} -DTOP=${GEOS_TESTS_DIR}/RTTOP
                   -DRTCHECK=${rtcheck_GEO}
                   "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
                   -DDOSTREE=${_dostree}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/runtree.cmake
           WORKING_DIRECTORY ${GEOS_TESTS_DIR})
  set_tests_properties(runtree.boot PROPERTIES FIXTURES_REQUIRED runtree
                       ENVIRONMENT GEOS_AUDIO=null)
endif()
# GeoDex (Appl/GeoDex) the same way, driven by dextest: up with its
# document, two records typed and saved with New, sorted, Previous and
# Next, View > Both, exported and imported into a new document, saved,
# closed and opened again, quit
if(TARGET geode_geodex)
  # an empty document of the 16-bit GeoDex (app.geodex.doc16)
  geos_test_embed(contacts16 ${CMAKE_CURRENT_SOURCE_DIR}/Data/contacts16.000
                  contacts16_doc)
  geos_test_program(test_geodex
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math impex ansic geodex dextest ssmeta
                          compress convert berkeley
                          contacts16
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.geodex test_geodex DISPLAY)
  # the same from an empty document of the 16-bit GeoDex
  geos_add_test(app.geodex.doc16 test_geodex DISPLAY doc16)
endif()
# Calendar (Appl/Calendar) the same way, driven by caltest: up with its
# document, the year on today and the day plan, an event typed and
# written, saved, closed and opened again, quit
if(TARGET geode_geoplan)
  # an empty document of the 16-bit Calendar (app.calendar.doc16)
  geos_test_embed(schedule16 ${CMAKE_CURRENT_SOURCE_DIR}/Data/schedule16.000
                  schedule16_doc)
  geos_test_program(test_calendar
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic config geoplan caltest compress
                          berkeley university
                          schedule16)
  geos_add_test(app.calendar test_calendar DISPLAY)
  # the same from an empty document of the 16-bit Calendar
  geos_add_test(app.calendar.doc16 test_calendar DISPLAY doc16)
endif()
# The Text File Editor (Appl/TEdit) the same way, driven by tetest: up,
# a DOS text file opened, a line typed, saved as DOS text, closed, quit
if(TARGET geode_tedit)
  geos_test_program(test_tedit
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic spell tedit tetest compress
                          berkeley)
  geos_add_test(app.tedit test_tedit DISPLAY)
endif()
# The Clock (Appl/Clock) the same way, driven by clktest: up with the
# digital clock, the faces switched, seconds shown, the options
# banished, quit
if(TARGET geode_clock)
  # URW Sans of the digital faces: the Nimbus TrueType fonts, as the
  # product has them
  foreach(_f nsansre nsansbo)
    geos_test_embed(${_f} ${PROJECT_SOURCE_DIR}/FontData/Ttf/${_f}.ttf
                    ${_f}_ttf)
  endforeach()
  geos_test_program(test_clock
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic clock clktest compress
                          berkeley truetype nsansre nsansbo)
  geos_add_test(app.clock test_clock DISPLAY)
endif()
# GeoComm (Appl/Term) the same way, driven by termtest; its COM1 a
# pseudo terminal of the host, the test the far end of the line: text
# shown, VT100 sequences, the cursor report, a key typed, quit
if(TARGET geode_term AND GEOS_HOST STREQUAL "linux")
  geos_test_embed(vt100tc ${PROJECT_SOURCE_DIR}/Appl/Term/Termcap/vt100.tc
                  vt100_tc)
  geos_test_program(test_term
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic term termtest compress stream
                          serial berkeley vt100tc
                    LIBS geos_kernel util)
  geos_add_test(app.term test_term DISPLAY)
endif()
# The Calculator (Appl/BigCalc) the same way, driven by bctest: up,
# sums typed and clicked, percent, the memory, the paper tape, RPN,
# quit; its displays in the LED font, its paper tape in Bison
if(TARGET geode_bigcalc)
  geos_test_embed(led ${PROJECT_SOURCE_DIR}/FontData/LED.fnt led_fnt)
  geos_test_embed(bison ${PROJECT_SOURCE_DIR}/FontData/Bison.fnt bison_fnt)
  geos_test_program(test_bigcalc
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math parse cell ansic bigcalc bctest compress
                          berkeley led bison)
  geos_add_test(app.bigcalc test_bigcalc DISPLAY)
endif()
# The Character Map (Appl/Charm) the same way, driven by chtest: up,
# a character typed, the cursor moved, a box clicked, multiple
# characters picked with Enter, copied to the clipboard, quit; the map
# in URW Mono, the Nimbus TrueType font as the product has it
if(TARGET geode_charm)
  geos_test_embed(nmonore ${PROJECT_SOURCE_DIR}/FontData/Ttf/nmonore.ttf
                  nmonore_ttf)
  geos_test_program(test_charm
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic charm chtest compress berkeley
                          truetype nmonore)
  geos_add_test(app.charm test_charm DISPLAY)
endif()
# The Performance Meter (Appl/Perf) the same way, driven by pftest: up
# with eleven meters, the meters updated, three chosen, captions and
# values off, the meters off, quit; its captions and values in URW
# Roman, the Nimbus TrueType font as the product has it
if(TARGET geode_perf)
  geos_test_embed(nromre ${PROJECT_SOURCE_DIR}/FontData/Ttf/nromre.ttf
                  nromre_ttf)
  geos_test_program(test_perf
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic perf pftest compress berkeley
                          truetype nromre)
  geos_add_test(app.perf test_perf DISPLAY)
endif()
# GeoBanner (Appl/Banner) the same way, driven by bntest: up, a message
# typed, a border, the effects, bold, another font, printed into a
# gstring, quit; in URW Roman and URW Sans, the Nimbus TrueType fonts as
# the product has them
if(TARGET geode_banner)
  foreach(_f nromre nrombo nsansre nsansbo)
    geos_test_embed(${_f} ${PROJECT_SOURCE_DIR}/FontData/Ttf/${_f}.ttf
                    ${_f}_ttf)
  endforeach()
  geos_test_program(test_banner
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic banner bntest compress berkeley
                          truetype nromre nrombo nsansre nsansbo)
  geos_add_test(app.banner test_banner DISPLAY)
endif()
# The Screen Dumper (Appl/Dump) the same way, driven by dmptest: up,
# Print Screen to the clipboard, the screen dumped as GIF and JPEG, a
# rectangle of the frozen screen as BMP (the files checked), quit
if(TARGET geode_dump)
  geos_test_program(test_dump
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic extgraph giflib ijgjpeg dump
                          dmptest compress berkeley)
  geos_add_test(app.dump test_dump DISPLAY)
endif()
# The preference modules International and Fonts (Library/Pref/Prefintl,
# Preffont): each loaded from SYSTEM/PREF by Geode/pmctest.goc as PrefMgr
# does, formats edited and applied (the localization, the ini file), an
# edit cancelled; a font put on the font menu, applied, deleted, reset
if(TARGET geode_prefintl AND TARGET geode_preffont)
  geos_test_program(test_pref_intlfont
                    EMBED ui motif hostvid vidmem styles text ruler color
                          config pmctest ansic math berkeley truetype
                          cooper prefintl preffont)
  geos_add_test(library.pref.intl test_pref_intlfont DISPLAY intl)
  geos_add_test(library.pref.font test_pref_intlfont DISPLAY font)
endif()
# The preference module Configure UI (Library/Pref/ConfigUI): loaded from
# SYSTEM/PREF by Geode/cfuitest.goc as PrefMgr does, the launch model,
# autosave, startup programs and file associations changed, applied (the
# ini file), changed again and cancelled
if(TARGET geode_configui)
  geos_test_program(test_pref_configui
                    EMBED ui motif hostvid vidmem styles text ruler color
                          config cfuitest ansic math berkeley configui)
  geos_add_test(library.pref.configui test_pref_configui DISPLAY)
endif()
# The Preferences manager (Appl/Preferences/PrefMgr) the same way,
# driven by pmtest: up with the modules of SYSTEM/PREF (Keyboard, Geos,
# Sound, Date & Time, Task Switcher) among the built-in triggers; each
# module opened and freed; the keyboard delay changed and applied, the
# .ini checked; a change reset; the Text dialog; quit
if(TARGET geode_pmtest)
  geos_test_program(test_prefmgr
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic spell config prefmgr pmtest
                          prefkbd prefos prefsnd preftd prefts compress
                          berkeley)
  geos_add_test(app.prefmgr test_prefmgr DISPLAY)
endif()
# The Graphical Setup (Appl/Preferences/Setup) started as the system
# starts it ("[system] continueSetup", the UI loads setup.geo from
# SYSTEM/SYSAPPL), its screens walked with the keys by Geode/sutest.goc
# to the end: the UI goes on, continueSetup false, setup started again
# goes by itself
if(TARGET geode_sutest)
  geos_test_program(test_setup
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic spell config setup sutest
                          compress berkeley hostmse epson9)
  geos_add_test(app.setup test_setup DISPLAY)
endif()
