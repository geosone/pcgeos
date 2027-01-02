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

# Bindery (Appl/Bindery, "Studio") the same way, driven by bytest: up, a
# new document, its text replaced and typed, saved, closed and opened
# again, quit
if(TARGET geode_bindery)
  geos_test_program(test_bindery
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math spline bitmap grobj impex ansic spell
                          hyprlnk hotspot bindery bytest pscript filestr eps
                          compress convert ssmeta berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.bindery test_bindery DISPLAY)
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

# the Slide Show (Appl/Slides) the same way, driven by sltest: a picture and
# a text pasted as slides, the show started (the window over the screen,
# its pixels read back), the keys of the show through the input manager,
# the transitions, a slide renamed and deleted, saved, closed, opened, quit
if(TARGET geode_slides)
  geos_test_program(test_slides
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math impex ansic saver slides sltest
                          compress convert berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.slides test_slides DISPLAY)
endif()

# GeoManager (Appl/FileMgrs2/GeoManager) the same way, driven by gmtest:
# up, quit; the launcher made in it (Create Launcher, Edit Launcher) is
# opened again: the launcher application runs the command interpreter
# ($SHELL: dxshell) with the arguments of the launcher file (not on
# dos32: no DosExec run there yet)
if(TARGET geode_manager)
  set(_gm_launch "")
  if(TARGET geode_launcher AND NOT GEOS_HOST STREQUAL "dos32")
    set(_gm_launch launcher)
  endif()
  geos_test_program(test_geomanager
                    EMBED ui motif hostvid vidmem styles text ruler color spool
                          math compress ansic shell
                          manager gmtest foldered openwith linktool cvttool
                          berkeley
                          university tokenseed ${_gm_launch}
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                              ${PROJECT_SOURCE_DIR}/Appl/Launcher)
  geos_add_test(app.geomanager test_geomanager DISPLAY)
  if(_gm_launch)
    target_compile_definitions(test_geomanager PRIVATE GM_LAUNCH
      "LAUNCHER16_FIXTURE=\"${PROJECT_SOURCE_DIR}/Port32/Tests/Data/launcher16.geo\"")
    if(NOT TARGET dxshell)
      add_executable(dxshell dxshell.c)
      set_target_properties(dxshell PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
    endif()
    add_dependencies(test_geomanager dxshell)
    set(_gmmark ${GEOS_TESTS_DIR}/dxshell-gm.mark)
    set(_gmenv "SHELL=$<TARGET_FILE:dxshell>;DXSHELL_MARK=${_gmmark}")
    list(FIND CMAKE_CROSSCOMPILING_EMULATOR -L _gmi)
    if(NOT _gmi EQUAL -1)
      math(EXPR _gmi "${_gmi} + 1")
      list(GET CMAKE_CROSSCOMPILING_EMULATOR ${_gmi} _gmroot)
      list(APPEND _gmenv "QEMU_LD_PREFIX=${_gmroot}")
    endif()
    add_test(NAME app.geomanager.prepare
             COMMAND ${CMAKE_COMMAND} -E remove -f ${_gmmark})
    set_tests_properties(app.geomanager.prepare PROPERTIES
      FIXTURES_SETUP gmmark)
    set_tests_properties(app.geomanager PROPERTIES
      FIXTURES_REQUIRED gmmark ENVIRONMENT "${_gmenv}")
  endif()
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
# CDex (Appl/CDex, the CAddress Book) the same way, driven by cdextest
if(TARGET geode_cdex AND TARGET geode_cdextest)
  geos_test_program(test_cdex
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math impex ansic cdex cdextest ssmeta
                          compress convert berkeley
                          contacts16
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.cdex test_cdex DISPLAY)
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
  # the manual login of PPP: the PPP driver hands its line to GeoComm as
  # the login terminal; the far end of the pseudo terminal is the provider
  if(TARGET geode_ppp AND TARGET geode_tcpip AND TARGET geode_modem)
    geos_test_program(test_termlogin
                      EMBED ui motif hostvid vidmem styles text ruler color
                            spool math ansic term termtest compress stream
                            serial berkeley vt100tc socket netutils tcpip ppp
                            modem resolver accpnt config
                      LIBS geos_kernel util
                      INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
    geos_add_test(app.term.login test_termlogin DISPLAY)
  endif()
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
# The older Calculator (Appl/Calc) driven by calctest: sums typed and
# clicked, the decimal places, the memory, RPN, quit
if(TARGET geode_calc)
  geos_test_program(test_calc
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic calc calctest compress berkeley)
  geos_add_test(app.calcui test_calc DISPLAY)
endif()
# The arithmetic of the Calculator (Appl/Calc/calcMath.c, plain C) alone,
# against known values
if(TRUE)
  geos_test_program(test_calcmath
                    SOURCES ${PROJECT_SOURCE_DIR}/Appl/Calc/calcMath.c
                    INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Calc)
  geos_add_test(app.calcmath test_calcmath)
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
# The Graphical Setup of the Bullet (Appl/Startup/BStartup) started as
# the system starts it ("[system] continueSetup"; the file is the UI's
# setup.geo), its pen calibration and date and time walked through the
# input manager by Geode/bstest.goc to the end: the UI goes on,
# continueSetup false, penCalibrated true; and with the pen calibrated
# before, the welcome touch ends it at once
if(TARGET geode_bstest)
  geos_test_program(test_bstartup
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic spell config bstartup bstest
                          compress berkeley hostmse)
  geos_add_test(app.bstartup test_bstartup DISPLAY)
  geos_add_test(app.bstartup.calibrated test_bstartup DISPLAY calibrated)
endif()
# GeoLadder (Appl/Games/GeoLadder) the same way, driven by ladtest: up
# with the menu, the difficulty and the instructions, a game played
# (Lad runs, pause, stop), the ranking list saved and loaded, quit
if(TARGET geode_ladder)
  geos_test_embed(bison ${PROJECT_SOURCE_DIR}/FontData/Bison.fnt bison_fnt)
  geos_test_program(test_ladder
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic sound stream ladder ladtest compress
                          berkeley bison)
  geos_add_test(app.ladder test_ladder DISPLAY)
endif()
# TrayApps (Appl/SysTray/TrayApps) in the system tray of the express menu,
# driven by traytest: the folder TRAYAPPS, the application in it as a
# trigger of the tray interaction, a press starting the application
if(TARGET geode_trayapps AND TARGET geode_reader)
  geos_test_program(test_trayapps
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress conview reader trayapps
                          traytest berkeley)
  geos_add_test(app.trayapps test_trayapps DISPLAY)
  # without a task bar (no system tray) TrayApps ends by itself after the
  # timer of three seconds
  geos_add_test(app.trayapps.notray test_trayapps DISPLAY notray)
endif()
# Book Reader (Appl/Reader) the same way, driven by rdtest: the view and
# controllers up, the token of the book files, a book of two pages loaded,
# the history, the classed event of the special hyperlinks, the state, quit
if(TARGET geode_reader)
  geos_test_program(test_reader
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress conview reader rdtest
                          berkeley)
  geos_add_test(app.reader test_reader DISPLAY)
endif()
# Mine Sweeper (Appl/Games/Mine) the same way, driven by mntest: the
# field, flags, clicks against a model of the game, a mine, a win, the
# levels, quit
if(TARGET geode_msweep)
  geos_test_program(test_msweep
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game wav sound stream msweep
                          mntest compress berkeley)
  geos_add_test(app.msweep test_msweep DISPLAY)
endif()
# Taipei Mahjongg (Appl/Games/Taipei) the same way, driven by taitest: the
# board, the free tiles, clicks on the tiles, pairs, undo, hint, cheat, a
# new and the same game, a game won
if(TARGET geode_taipei)
  geos_test_program(test_taipei
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game wav sound stream taipei taitest
                          compress
                          berkeley)
  geos_add_test(app.taipei test_taipei DISPLAY)
endif()
# Sokoban (Appl/Games/Sokoban) the same way, driven by sokotest: the map of
# a level, steps and pushes, undo, a position saved, the long moves, the
# mouse, a level finished
if(TARGET geode_sokoban)
  geos_test_program(test_sokoban
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game wav sound stream sokoban sokotest compress berkeley)
  geos_add_test(app.sokoban test_sokoban DISPLAY)
endif()
# Crossword (Appl/Games/CWord) the same way, driven by cwordtest: the real
# sample puzzles of the product given to the Board, which draws them into a
# bitmap (whole and clipped) that is compared with what the engine says of
# each cell, a letter written (Port32/ABI.md 13dj)
if(TARGET geode_cword AND TARGET geode_cwordtest AND TARGET embed_sample_c
   AND TARGET geode_wordmat AND TARGET geode_wmlib AND TARGET geode_glbisrv)
  geos_test_program(test_cword
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic wav sound stream cword cwordtest
                          compress berkeley sample_c crossw_r housewor
                          minced_w wordmat wmlib glbisrv)
  geos_add_test(app.cword.board test_cword DISPLAY)
  # the pen of it: a handwriting library (thwr) and strokes on the cells
  geos_test_program(test_cword_pen
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic wav sound stream cword cwordtest
                          compress berkeley sample_c thwr pen
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.cword.pen test_cword_pen DISPLAY)
endif()
# Pyramid (Appl/Games/Pyramid) the same way, driven by pyrtest: the deal,
# the hand, pairs that sum to 13 and 14, the undo, the Options menu, a win
if(TARGET geode_pyramid AND TARGET geode_cards AND TARGET embed_deck)
  geos_test_program(test_pyramid
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game cards deck wav sound stream
                          pyramid
                          pyrtest compress berkeley)
  geos_add_test(app.pyramid test_pyramid DISPLAY)
endif()
# FreeCell (Appl/coop/FreeCell) the same way, driven by fctest: the deal, the
# geometry, every move by the rules of the game, the undo, the sound, the
# full drag, Redeal and New Game with their questions, a win
if(TARGET geode_freecell AND TARGET geode_cards AND TARGET embed_deck)
  geos_test_program(test_freecell
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game cards deck wav sound stream
                          freecell
                          fctest compress berkeley)
  geos_add_test(app.freecell test_freecell DISPLAY)
endif()
# Uki (Appl/Games/Uki, Othello) the same way, driven by ukitest: the
# position, moves by the mouse and keys against a model of Othello, the
# hint, the computer, obstacles and board sizes, the end of the game,
# passes, two computers
if(TARGET geode_uki)
  geos_test_program(test_uki
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic wav sound stream uki ukitest
                          compress berkeley)
  geos_add_test(app.uki test_uki DISPLAY)
endif()
# Amateur Night (Appl/Games/Amateur) the same way, driven by amatest: the
# places of the clowns and blasters, the joke file, the flight of a pellet,
# the shooting by mouse and keys, the clouds that kill a peanut or a tomato,
# the end of an act, the game over, the abort and the starting act
if(TARGET geode_amateur)
  geos_test_program(test_amateur
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game wav sound stream amateur
                          amatest compress berkeley)
  geos_add_test(app.amateur test_amateur DISPLAY)
endif()
# Solitaire (Appl/Games/Solitaire) the same way, driven by soltest: the
# deal, the hand and the talon, the foundations and the undo, the
# options (user level, draw number, scoring, sound) with the box that asks
# with a game in progress, vegas, the countdown, the auto finish and the
# win, the options saved
if(TARGET geode_solitaire AND TARGET geode_cards AND TARGET embed_deck)
  geos_test_program(test_solitaire
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game cards deck wav sound stream
                          solitaire
                          soltest compress berkeley)
  geos_add_test(app.solitaire test_solitaire DISPLAY)
endif()
# the Breadbox CD Player (Appl/Breadbox/bbxcd) on the CD audio library and its
# driver, on the file-backed mock drive (Library/Breadbox/CDADOS/cdados.h)
if(TARGET geode_bbxcd AND TARGET geode_cdaudio AND TARGET geode_cdados AND
   TARGET geode_bcdtest)
  geos_test_program(test_bbxcd
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress sound stream cdados
                          cdaudio bbxcd bcdtest berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Breadbox/bbxcd/Lib
                             ${PROJECT_SOURCE_DIR}/Library/Breadbox/CDADOS)
  geos_add_test(app.bbxcd test_bbxcd DISPLAY)
endif()
# the Breadbox Macro Recorder (Appl/Breadbox/MacroR): its hotkeys, a macro
# recorded off the input manager and played back, aborted, overflowing
if(TARGET geode_macror AND TARGET geode_mcrtest)
  geos_test_program(test_macror
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress macror mcrtest berkeley)
  geos_add_test(app.macror test_macror DISPLAY)
endif()
if(TARGET geode_cdplay AND TARGET geode_cdrom AND TARGET geode_cdptest)
  geos_test_program(test_cdplayer
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic cdrom cdplay cdptest compress berkeley
                    SOURCES ${GEOS_TESTS_SRC}/Common/fakemscdex.c)
  geos_add_test(app.cdplayer test_cdplayer DISPLAY)
endif()
# The small applications (the EduApps, TicTac, FFinder, ...): started as
# the UI starts an application, looked at by the generic driver apptest
# (up: the application object attached, its primary built and on the
# screen with a window; quit), one test program of test_apps.c each.
# <app>:<geode name>:<the libraries beyond the UI's, separated by +>
if(TARGET geode_apptest)
  # the installers of the Breadbox products (Appl/Installers): the same smoke
  # test; <target>:<permanent name>:
  set(_apps_inst
    bginst:bginst: bmlinst:bmlinst: cvt1xins:cvt1xins: dtpvinst:dtpvinst:
    fcinst:tpinst: fmrinst:tginst: fntinst:tginst: fsinst:tginst:
    gfrinst:gfrinst: gpinst:olinst: gpoldm:olinst:
    hainst:hminst: hainstorig:hainst: hminst:hminst:
    kninst:kninst: llinst:ttinst: mfinst:mfinst: olinst:olinst: p1inst:p1inst::sysver
    tainst:tainst::sysver tginst:tginst: tpinst:tpinst: ttinst:ttinst:
    ttkinst:tginst: ttoolins:ttoolins: wmatinst:wmatinst: wsminst:wsminst:
    wspinst:wsminst: xwminst:xwminst:)
  # the third-party applications of Breadbox (Appl/Breadbox/BreadboxApps.cmake)
  set(_apps_bb
    gpcbase:gpcbase: bbgrmt:bbg10: frotz:frotz:
    bbxmail:bbxmail:socket+netutils+bbxmlib+parentc+spell+config
    email:email:socket+netutils+mailhub+mailpop3+mailsmtp+parentc+impex+idialc+spell+config)
  set(_apps
    tictac:tictac: cword:cword:ansic+compress+wav+sound+stream calc:calc: firstrun:firstrun::selfquit laserl:laserl::enter ffinder:FFinder: ctedit:ctedit:spell
    wavplay:wavplay:wav+sound+stream flash:flash: hangman:hangman:wmlib
    mflash:mflash:treplib numbers:numbers: pvault:pvault: thinker:thinker:
    ttkr:ttkr:basicdb wsm:wsm: wsplay:wsplay: xwplay:xwplay: xwm:xwm:
    oliner:oliner:basicdb+treplib+spell ttype:ttype:treplib
    tgen:tgen:basicdb+treplib bkrt:bkrt:bckrst bounce:bounce: cwrite:cwrite:spline+bitmap+grobj+impex arabicwp:arabicwp:spline+bitmap+grobj+impex+arabtool iconed:iconed:spline+bitmap+grobj+impex+bmptools+rsftool+icmtool picalbum:picalbum:extgraph+streamc+photopc cgtest:cgtest:cgadget gadgtest:gadgtest:ansic+gadgets h4ptest:h4ptest:ansic+extgraph+text+html4par dose:dose:ansic+gadgets+math+text ipactest:ipactest:ansic+socket+netutils+tcpip+lnkdrv+resolver+accpnt+config:sockini  pppactest:pppactest:ansic+socket+netutils+tcpip+ppp+resolver+accpnt+config:pppini irlapactest:irlapact:ansic+socket+netutils+irlap:irlapini dirlapp:dirls11:ansic+text ffind:ffind:ansic+text arabsrtest:arabsr:ansic+text+arabtool idialctest:idialct:ansic+socket+netutils+idialc:idialcui mhtest:mhtest:ansic+socket+netutils+mailhub geozip:geozip:ansic+minizip+zlib+dirlist+extui geocon3:geocon3:ansic+color bbxbrow:bbxbrow:socket+netutils+extgraph+html4par+ibms+cookies+config+parentc+idialc+sound+stream+wav+mailhub newsread:newsread:socket+netutils+inetmsg+extui+parentc+idialc+spool+spell+config webbox:bw97:spool+spell bbxchat:bbxchat:socket+netutils+accpnt+config+parentc ftpc:ftpc:config+extui+socket+netutils+ftplib+flllib+sitelist+parentc sbarp:sbar:ansic+text+sbarutil hmbase:hmbase:ansic+text+spool+math hinv10:hinv10:ansic+text+spool mctest:mctest:ansic+extui+inetmsg idialup:IDialup:ansic+socket+netutils+tcpip+ppp+resolver+accpnt+config:idialini sbutest:sbutest:sbarutil mktest:mktest:easyarr+plugcol+text+styles+ruler+color+ansic+math wwtest:wwtest:winword8+wfwlib+sstor+impex+ansic+math hstest:hstest:spline+bitmap+grobj+hotspot+ansic+math fontmgck:FontMgck:gsol taide:taide:basicdb+treplib+gridlib oliner_old:oliner:basicdb+extui docui:docui: talk:talk:ansic+socket+netutils+tcpip+lnkdrv+resolver+accpnt+config:sockini ttextdir:ttextdir:text wccfloat:wccfloat:ansic+math saftest:saftest:ansic+wav+sound+stream+game+safari+impex+dib+math+pcx+bmp:impexfiles safari2:safari2:ansic+wav+sound+stream+game+safari safbuild:safbuild:ansic+wav+sound+stream+game+safari)
  # Appl/GeoPoint (Breadbox)
  list(APPEND _apps geopoint:geopoint: grafcalc:grafcalc:math+cell+parse)
  # Appl/PDFViewer (xpdf)
  list(APPEND _apps pdfvu:pdfvu:zlib+ijgjpeg)
  # Appl/Install (RABE-Soft): the Install Creator and the Universal Installer
  list(APPEND _apps icreat:ICreat:ansic+math instf:install:ansic)
  # Appl/Tools
  list(APPEND _apps sngen:sngen: wlgen:wlgen:wmlib prntscrn:prntscrn:ansic+spool resedit:resedit:bitmap htmltest:htmltest:htmlimpx+html4par+extgraph+impex+ansic)
  # the DOS launcher: the default launcher runs the command interpreter
  # ($SHELL: dxshell, a program that leaves a mark) through DosExec and
  # quits; the test checks the mark afterwards (app.launcher.ran).  Not on
  # dos32: the command interpreter would wait for the keyboard there (no DOS
  # run of DosExec yet)
  if(NOT GEOS_HOST STREQUAL "dos32")
    list(APPEND _apps launcher:launcher::quickquit)
  endif()
  # the SDK_C samples (Port32/Tests/Geode/goc_sdk.txt): every one that is an
  # application, started as the UI starts it (smoke test, ABI.md 13ik).  Its
  # permanent name and the libraries beyond the UI's come from its .gp; a
  # sample whose library is not built here gets no test.
  option(GEOS_SDK_SMOKE_ALL "also the SDK_C samples that are still open (ABI.md 13ik)" OFF)
  set(_sdk_base geos ui motif hostvid vidmem styles text ruler color spool math
                ansic compress apptest berkeley)
  set(_apps_sdk)
  file(STRINGS ${PROJECT_SOURCE_DIR}/Port32/Tests/Geode/goc_sdk.txt _sdk_list REGEX "^[^#]")
  foreach(_s IN LISTS _sdk_list)
    string(REPLACE "/" "_" _sn ${_s})
    file(GLOB _sgp ${PROJECT_SOURCE_DIR}/Appl/SDK_C/${_s}/*.gp)
    list(GET _sgp 0 _sgp)
    file(STRINGS ${_sgp} _sgl)
    set(_sname "")
    set(_sappl FALSE)
    set(_slibs "")
    foreach(_l IN LISTS _sgl)
      if(_l MATCHES "^name[ \t]+([A-Za-z0-9_]+)\\.")
        set(_sname ${CMAKE_MATCH_1})
      elseif(_l MATCHES "^type[ \t]+(.*)")
        if(CMAKE_MATCH_1 MATCHES "appl")
          set(_sappl TRUE)
        endif()
      elseif(_l MATCHES "^library[ \t]+([A-Za-z0-9_]+)")
        list(FIND _sdk_base ${CMAKE_MATCH_1} _sk)
        if(_sk EQUAL -1)
          list(APPEND _slibs ${CMAKE_MATCH_1})
        endif()
      endif()
    endforeach()
    if(_s STREQUAL "GCNComm/Server")
      set(_sname gcnsrv)
    endif()
    # (the libraries those libraries need, as the .gp files of the libraries say)
    if(_s STREQUAL "Parser")
      list(APPEND _slibs cell chart ssmeta spline bitmap grobj impex)
    elseif(_s STREQUAL "Wavsamp")
      list(APPEND _slibs sound stream)
    elseif(_s STREQUAL "GrObj/DupGrObj")
      list(APPEND _slibs bitmap spline impex)
    elseif(_s STREQUAL "Talk")
      list(APPEND _slibs socket netutils tcpip lnkdrv resolver accpnt config)
    elseif(_s STREQUAL "MyEmail")
      list(APPEND _slibs netutils)
    endif()
    list(REMOVE_DUPLICATES _slibs)
    # (open, ABI.md 13ik: the samples that stop with a fatal error or hang)
    if(NOT GEOS_SDK_SMOKE_ALL AND _s MATCHES "^(Dictionary|TokenDel|Serial|Serial2|TextInk|IrFaxMod)$")
      continue()
    endif()
    # (Hello is embedded by Geode/CMakeLists.txt under its own symbol name: geode.hello)
    if(_sappl AND _sname AND NOT _s STREQUAL "Hello")
      string(SUBSTRING "${_sname}" 0 8 _sname)
      string(REPLACE ";" "+" _slibs "${_slibs}")
      if(_s STREQUAL "Talk")
        # the socket domain it asks for: the TCP/IP driver on the link driver, as app.talk
        list(APPEND _apps_sdk sdk_${_sn}:${_sname}:${_slibs}:sockini)
      elseif(_s STREQUAL "Mailbox/SongList")
        # the Mailbox application (a library with an application part) stays
        # on the field when the sample quits, as in the system: the UI goes
        # with the system shutdown (ABI.md 13il)
        list(APPEND _apps_sdk sdk_${_sn}:${_sname}:${_slibs}:shutdown)
      else()
        list(APPEND _apps_sdk sdk_${_sn}:${_sname}:${_slibs})
      endif()
    endif()
  endforeach()
  set(_sdk_top 0)
  foreach(_a IN LISTS _apps _apps_inst _apps_bb _apps_sdk)
    string(REPLACE ":" ";" _p "${_a}")
    list(GET _p 0 _t)
    list(GET _p 1 _n)
    list(LENGTH _p _len)
    if(NOT _n)
      set(_n ${_t})
    endif()
    set(_defs "")
    if(_len GREATER 3)
      list(GET _p 3 _sq)
      string(TOUPPER "APP_${_sq}" _sqd)
      list(APPEND _defs ${_sqd})
    endif()
    set(_embed "")
    if(_len GREATER 2)
      list(GET _p 2 _l)
      string(REPLACE "+" ";" _l "${_l}")
      foreach(_e ${_l})
        list(LENGTH _embed _k)
        math(EXPR _k "${_k}+1")
        list(APPEND _defs "APP_E${_k}=${_e}")
        list(APPEND _embed ${_e})
      endforeach()
    endif()
    set(_ok TRUE)
    foreach(_e ${_t} ${_embed})
      if(NOT TARGET geode_${_e})
        set(_ok FALSE)
      endif()
    endforeach()
    if(NOT _ok AND _t MATCHES "^sdk_")
      message(STATUS "SDKDBG notok ${_a} tgt=${_t}")
    endif()
    if(_ok)
      geos_test_embed(${_t})
      # (the run tree: 8 characters, for DOS)
      string(SUBSTRING "AT${_t}" 0 8 _top)
      if(_t MATCHES "^sdk_")
        # (many samples share the first characters: a number instead)
        math(EXPR _sdk_top "${_sdk_top} + 1")
        set(_top "ATSDK${_sdk_top}")
      endif()
      set(_prog test_app_${_t})
      add_executable(${_prog} test_apps.c)
      set_target_properties(${_prog} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
      target_link_libraries(${_prog} PRIVATE geos_kernel)
      target_compile_definitions(${_prog} PRIVATE APP_NAME=${_t}
        ${_defs} "APP_GEODE_NAME=\"${_n}\"" "APP_TOPDIR=\"${_top}\"")
      foreach(_e ui motif hostvid vidmem styles text ruler color spool math
                 ansic compress apptest berkeley ${_t} ${_embed})
        geos_test_embed(${_e})
        target_link_libraries(${_prog} PRIVATE embed_${_e})
      endforeach()
      geos_add_test(app.${_t} ${_prog} DISPLAY)
    endif()
  endforeach()
  if(TARGET test_app_launcher AND NOT GEOS_HOST STREQUAL "dos32")
    if(NOT TARGET dxshell)
      add_executable(dxshell dxshell.c)
      set_target_properties(dxshell PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
    endif()
    set(_dxmark ${GEOS_TESTS_DIR}/dxshell.mark)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/dxshell.expected "dxshell ran\n")
    set(_dxenv "GEOS_AUDIO=null;GEOS_HANG_DUMP=60;SHELL=$<TARGET_FILE:dxshell>;DXSHELL_MARK=${_dxmark}")
    list(FIND CMAKE_CROSSCOMPILING_EMULATOR -L _dxi)
    if(NOT _dxi EQUAL -1)
      math(EXPR _dxi "${_dxi} + 1")
      list(GET CMAKE_CROSSCOMPILING_EMULATOR ${_dxi} _dxroot)
      list(APPEND _dxenv "QEMU_LD_PREFIX=${_dxroot}")
    endif()
    add_test(NAME app.launcher.prepare
             COMMAND ${CMAKE_COMMAND} -E remove -f ${_dxmark})
    set_tests_properties(app.launcher.prepare PROPERTIES FIXTURES_SETUP dxmark)
    set_tests_properties(app.launcher PROPERTIES FIXTURES_REQUIRED dxmark
      FIXTURES_SETUP dxran ENVIRONMENT "${_dxenv}")
    add_test(NAME app.launcher.ran
             COMMAND ${CMAKE_COMMAND} -E compare_files ${_dxmark}
                     ${CMAKE_CURRENT_BINARY_DIR}/dxshell.expected)
    set_tests_properties(app.launcher.ran PROPERTIES FIXTURES_REQUIRED dxran)
  endif()
endif()
# The games of Appl/Breadbox (and the like), one program for all of them
# (test_bbgames.c, driven by bbgtest): the game started as the UI starts
# it, its application and its primary on the screen, keys pressed, quit.
# Each entry: <geode>:<geode target>:<permanent name>:<key>,<key>...
set(_bbg_games
    noid:noid:noid:32 paddle:paddle:paddle:32 munch:munch:munch:32
    vacman:vacman:vacman:32 battle:battle:battle:32 column:column:column:32
    follow:follow:follow:32 mine:mine:mine:32 treas:treas:treas:32
    blkbox:blkbox:blkbox:32 hiho:hiho:hiho:32 magic:magic:magic:32
    row4:row4:row4:32 scode:scode:scode:32 snake:snake:snake:32
    maze:bbmaze:maze:32 frcell:frcell:frcell:32 spider:spider:spider:32,display=800x600)
set(_bbg_list)
set(_bbg_embed)
foreach(_g IN LISTS _bbg_games)
  string(REPLACE ":" ";" _p "${_g}")
  list(GET _p 0 _file)
  list(GET _p 1 _target)
  if(TARGET geode_${_target})
    list(APPEND _bbg_list ${_g})
    list(APPEND _bbg_embed ${_target})
  endif()
endforeach()
if(_bbg_list)
  set(_h "#define BBG_GAMES(X)")
  foreach(_g IN LISTS _bbg_list)
    string(REPLACE ":" ";" _p "${_g}")
    list(GET _p 1 _target)
    list(GET _p 0 _gfile)
    string(APPEND _h " X(${_target}, ${_gfile})")
  endforeach()
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/bbgames.h "${_h}\n")
  geos_test_embed(bison ${PROJECT_SOURCE_DIR}/FontData/Bison.fnt bison_fnt)
  geos_test_embed(munchlevel ${PROJECT_SOURCE_DIR}/Appl/Breadbox/Arcade/munch/MUNCHDAT.000/LEVEL_DA.000 munchlevel_dat)
  # the cards library and its default deck, for the card games
  set(_bbg_cards)
  set(_bbg_defs)
  if(TARGET geode_cards AND TARGET embed_deck)
    set(_bbg_cards cards deck)
    set(_bbg_defs BBG_HAVE_CARDS)
  endif()
  geos_test_program(test_bbgames
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic sound stream wav game compress bbgtest
                          berkeley bison munchlevel ${_bbg_cards} ${_bbg_embed}
                    INCLUDES ${CMAKE_CURRENT_BINARY_DIR}
                    DEFINITIONS ${_bbg_defs})
  foreach(_g IN LISTS _bbg_list)
    string(REPLACE ":" ";" _p "${_g}")
    list(GET _p 0 _file)
    list(GET _p 2 _perm)
    list(GET _p 3 _keys)
    string(REPLACE "," ";" _keys "${_keys}")
    geos_add_test(app.breadbox.${_file} test_bbgames DISPLAY ${_file} ${_perm}
                  ${_keys})
  endforeach()
endif()
# Hearts (Appl/Games/Hearts) the same way, driven by heartest
if(TARGET geode_hearts AND TARGET geode_cards AND TARGET embed_deck)
  geos_test_program(test_hearts
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game cards deck wav sound stream
                          hearts
                          heartest compress berkeley)
  geos_add_test(app.hearts test_hearts DISPLAY)
  # a whole hand takes the computers' and the tricks' delays (about a
  # minute on the host, three on qemu)
  set_property(TEST app.hearts APPEND PROPERTY ENVIRONMENT DOSRUN_TIMEOUT=400)
endif()
# Black Jack (Appl/Games/BJack) the same way, driven by bjatest
if(TARGET geode_bjack AND TARGET geode_cards AND TARGET embed_deck)
  geos_test_program(test_bjack
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game cards deck wav sound stream
                          bjack
                          bjatest compress berkeley)
  geos_add_test(app.bjack test_bjack DISPLAY)
  # the dealer's play waits a second between the cards; ten games
  set_property(TEST app.bjack APPEND PROPERTY ENVIRONMENT DOSRUN_TIMEOUT=900)
endif()
# Poker (Appl/Games/GWPoker) the same way, driven by gwptest: the rating of
# hands (every category, random hands, three wild-card games) against a model
# of poker, the payoffs, the wager and the cash, rounds of the game, the
# flashing, the loan, going broke, cashing out
if(TARGET geode_gwpoker AND TARGET geode_cards AND TARGET embed_deck)
  geos_test_program(test_gwpoker
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic game cards deck wav sound stream
                          gwpoker gwptest compress berkeley)
  geos_add_test(app.gwpoker test_gwpoker DISPLAY)
  set_property(TEST app.gwpoker APPEND PROPERTY ENVIRONMENT DOSRUN_TIMEOUT=900)
endif()
# The Teacher's Lounge (Appl/EduApps/TLounge, an IRC client) started as the
# UI starts an application, the TCP/IP domain over the test link driver;
# the driver irctest has a small IRC server it talks to over the loopback,
# fills the connect box, looks at what the server saw and the Lounge shows,
# types a line, quits (it says QUIT)
if(TARGET geode_tlounge AND TARGET geode_irctest AND TARGET geode_tcpip
   AND TARGET geode_lnkdrv AND TARGET geode_resolver AND TARGET geode_accpnt)
  foreach(_e ui motif hostvid vidmem styles text ruler color spool math ansic
             compress irctest tlounge socket netutils tcpip lnkdrv resolver
             accpnt config berkeley)
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_tlounge test_tlounge.c)
  set_target_properties(test_tlounge PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_tlounge PRIVATE geos_kernel)
  foreach(_e ui motif hostvid vidmem styles text ruler color spool math ansic
             compress irctest tlounge socket netutils tcpip lnkdrv resolver
             accpnt config berkeley)
    target_link_libraries(test_tlounge PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.tlounge test_tlounge DISPLAY)
endif()
# WebMagick (Appl/Breadbox/BbxBrow, the Breadbox web browser) started as
# the UI starts an application, the TCP/IP domain over the test link
# driver, the HTTP URL driver in SYSTEM/www; the driver bbxtest has a small
# HTTP server it talks to over the loopback, types an address and looks at
# what the server saw and the browser shows (Port32/ABI.md 13dz)
set(_bbx_geodes ui motif hostvid vidmem styles text ruler color spool math
    ansic compress bbxtest bbxbrow socket netutils tcpip lnkdrv resolver
    accpnt config extgraph html4par ibms cookies parentc idialc sound stream
    wav mailhub ssl wmg3http berkeley)
set(_bbx_ok TRUE)
foreach(_e ${_bbx_geodes})
  if(NOT _e STREQUAL "berkeley" AND NOT TARGET geode_${_e})
    set(_bbx_ok FALSE)
  endif()
endforeach()
if(_bbx_ok)
  foreach(_e ${_bbx_geodes})
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_bbxbrow test_bbxbrow.c)
  set_target_properties(test_bbxbrow PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_bbxbrow PRIVATE geos_kernel)
  foreach(_e ${_bbx_geodes})
    target_link_libraries(test_bbxbrow PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.bbxbrow.http test_bbxbrow DISPLAY)
endif()
# the Graphics Viewer (Appl/Breadbox/Graphvwr) started as the UI starts an
# application; the driver gvtest opens picture files (WebP, PNG, BMP, PCX, GIF,
# JPEG) through the document group and the test looks for their pixels on the
# screen (Port32/ABI.md 13ec)
set(_gv_geodes ui motif hostvid vidmem styles text ruler color spool math
    ansic compress gvtest graphvwr extui extgraph zlib svglib giflib pnglib
    webplib thumbdb ijgjpeg berkeley)
set(_gv_ok TRUE)
foreach(_e ${_gv_geodes})
  if(NOT _e STREQUAL "berkeley" AND NOT TARGET geode_${_e})
    set(_gv_ok FALSE)
  endif()
endforeach()
if(_gv_ok)
  set(_gvdata ${PROJECT_SOURCE_DIR}/Port32/Tests/Data/Graphvwr)
  set(_gvweb ${PROJECT_SOURCE_DIR}/Library/WebpLib/tests/images)
  # (name of the embed, file)
  geos_test_embed(gvimg_apple_webp ${_gvweb}/real-apple-128x96.webp gv_apple_webp)
  geos_test_embed(gvimg_apple_webp_rgb ${_gvweb}/real-apple-128x96.rgb gv_apple_webp_rgb)
  geos_test_embed(gvimg_duck_webp ${_gvweb}/real-duck-160x120.webp gv_duck_webp)
  geos_test_embed(gvimg_duck_webp_rgb ${_gvweb}/real-duck-160x120.rgb gv_duck_webp_rgb)
  geos_test_embed(gvimg_lighthouse_webp ${_gvweb}/real-lighthouse-192x128.webp gv_lighthouse_webp)
  geos_test_embed(gvimg_lighthouse_webp_rgb ${_gvweb}/real-lighthouse-192x128.rgb gv_lighthouse_webp_rgb)
  geos_test_embed(gvimg_apple_png ${_gvdata}/apple.png gv_apple_png)
  geos_test_embed(gvimg_apple_bmp ${_gvdata}/apple.bmp gv_apple_bmp)
  geos_test_embed(gvimg_apple_pcx ${_gvdata}/apple.pcx gv_apple_pcx)
  geos_test_embed(gvimg_apple_pcx_rgb ${_gvdata}/apple-pcx.rgb gv_apple_pcx_rgb)
  geos_test_embed(gvimg_apple_gif ${_gvdata}/apple.gif gv_apple_gif)
  geos_test_embed(gvimg_apple_gif_rgb ${_gvdata}/apple-gif.rgb gv_apple_gif_rgb)
  geos_test_embed(gvimg_apple_jpg ${_gvdata}/apple.jpg gv_apple_jpg)
  geos_test_embed(gvimg_apple_jpg_rgb ${_gvdata}/apple-jpg.rgb gv_apple_jpg_rgb)
  set(_gv_images gvimg_apple_webp gvimg_apple_webp_rgb gvimg_duck_webp
      gvimg_duck_webp_rgb gvimg_lighthouse_webp gvimg_lighthouse_webp_rgb
      gvimg_apple_png gvimg_apple_bmp gvimg_apple_pcx gvimg_apple_pcx_rgb gvimg_apple_gif
      gvimg_apple_gif_rgb gvimg_apple_jpg gvimg_apple_jpg_rgb)
  foreach(_e ${_gv_geodes})
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_graphvwr test_graphvwr.c)
  set_target_properties(test_graphvwr PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_graphvwr PRIVATE geos_kernel)
  foreach(_e ${_gv_geodes} ${_gv_images})
    target_link_libraries(test_graphvwr PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.graphvwr.pictures test_graphvwr DISPLAY)
endif()
# the Word Matcher (Appl/WordMat, on wmlib) started as the UI starts an
# application; the driver wmtest enters words (added after the question),
# searches with question marks, deletes and renames (Port32/ABI.md 13eb)
set(_wm_geodes ui motif hostvid vidmem styles text ruler color spool math
    ansic compress wmtest wordmat wmlib berkeley)
set(_wm_ok TRUE)
foreach(_e ${_wm_geodes})
  if(NOT _e STREQUAL "berkeley" AND NOT TARGET geode_${_e})
    set(_wm_ok FALSE)
  endif()
endforeach()
if(_wm_ok)
  foreach(_e ${_wm_geodes})
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_wordmat test_wordmat.c)
  set_target_properties(test_wordmat PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_wordmat PRIVATE geos_kernel)
  foreach(_e ${_wm_geodes})
    target_link_libraries(test_wordmat PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.wordmat test_wordmat DISPLAY)
endif()
# the FTP client (Appl/Breadbox/ftpc) started as the UI starts an application,
# the TCP/IP domain over the test link driver; the driver ftpctest has a small
# FTP server it talks to over the loopback, adds a site, connects, lists,
# downloads, uploads and closes (Port32/ABI.md 13eb)
set(_ftc_geodes ui motif hostvid vidmem styles text ruler color spool math
    ansic compress ftpctest ftpc socket netutils tcpip lnkdrv resolver accpnt
    config extui ftplib flllib sitelist parentc berkeley)
set(_ftc_ok TRUE)
foreach(_e ${_ftc_geodes})
  if(NOT _e STREQUAL "berkeley" AND NOT TARGET geode_${_e})
    set(_ftc_ok FALSE)
  endif()
endforeach()
if(_ftc_ok)
  foreach(_e ${_ftc_geodes})
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_ftpc test_ftpc.c)
  set_target_properties(test_ftpc PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_ftpc PRIVATE geos_kernel)
  foreach(_e ${_ftc_geodes})
    target_link_libraries(test_ftpc PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.ftpc.server test_ftpc DISPLAY)
endif()
# the News Reader (Appl/Breadbox/NewsRead) started as the UI starts an
# application, the TCP/IP domain over the test link driver; the driver
# newstest has a small NNTP server it talks to over the loopback: group list,
# subscribing, headers (XOVER and HEAD), reading, posting (Port32/ABI.md 13eg)
set(_nws_geodes ui motif hostvid vidmem styles text ruler color spool math
    ansic compress newstest newsread socket netutils tcpip lnkdrv resolver
    accpnt config extui inetmsg parentc idialc spell berkeley)
set(_nws_ok TRUE)
foreach(_e ${_nws_geodes})
  if(NOT _e STREQUAL "berkeley" AND NOT TARGET geode_${_e})
    set(_nws_ok FALSE)
  endif()
endforeach()
if(_nws_ok)
  foreach(_e ${_nws_geodes})
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_newsread test_newsread.c)
  set_target_properties(test_newsread PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_newsread PRIVATE geos_kernel)
  foreach(_e ${_nws_geodes})
    target_link_libraries(test_newsread PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.newsread.nntp test_newsread DISPLAY)
endif()
# V-Convert (Appl/Breadbox/VConvert) started as the UI starts an application;
# the driver vctest picks a CGM and an HPGL file in its file selector, presses
# Convert, copies the image to the clipboard and counts it against the same
# file converted directly on the meta layer, as a graphics string and as GrObj
# objects (Port32/ABI.md 13ek)
if(TARGET geode_vconvert AND TARGET geode_vctest AND TARGET geode_meta)
  geos_test_program(test_vconvert
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress spline bitmap grobj meta
                          vctest vconvert berkeley)
  geos_add_test(app.vconvert test_vconvert DISPLAY)
endif()
# Print to Screen (Appl/Tools/PrntScrn) started as the UI starts an
# application, driven by prsctest: a spool file of three pages written,
# chosen in the Open Spool File box, opened, page 2 shown, closed; the
# pages' colors checked on the screen (Port32/ABI.md 13en)
if(TARGET geode_prntscrn AND TARGET geode_prsctest)
  geos_test_program(test_prntscrn
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress prntscrn prsctest
                          berkeley)
  geos_add_test(app.prntscrn.view test_prntscrn DISPLAY)
endif()
# ResEdit (Appl/Tools/Localize) builds a geode from a translation file: a
# translation file is made of the 16-bit banner.geo and the banner.vm of
# loc (Data/banner16.geo, banner16.vm), the geode built from it (unchanged, then
# with a string changed) is checked, driven by restest
if(TARGET geode_resedit AND TARGET geode_restest)
  geos_test_embed(banner16geo ${CMAKE_CURRENT_SOURCE_DIR}/Data/banner16.geo
                  banner16_geo)
  geos_test_embed(banner16vm ${CMAKE_CURRENT_SOURCE_DIR}/Data/banner16.vm
                  banner16_vm)
  geos_test_embed(scrapbk16geo ${CMAKE_CURRENT_SOURCE_DIR}/Data/scrapbk16.geo
                  scrapbk16_geo)
  geos_test_embed(scrapbk16vm ${CMAKE_CURRENT_SOURCE_DIR}/Data/scrapbk16.vm
                  scrapbk16_vm)
  geos_test_program(test_resedit
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic bitmap resedit restest compress
                          berkeley banner16geo banner16vm scrapbk16geo scrapbk16vm)
  geos_add_test(app.resedit.build test_resedit DISPLAY)
  # the shortcuts of the objects of TEdit (the 16-bit geode and its loc file)
  # through the ATF
  geos_add_test(app.resedit.objects test_resedit objects DISPLAY)
endif()
# SysTray Clock (Appl/SysTray/SClock): the clock the express menu makes in
# the system tray, driven by sctest: the moniker, a click that opens the menu
# with the date, the focus, quit; with "notray" (no task bar) the application
# ends by itself after its timer of three seconds
if(TARGET geode_sclock)
  geos_test_program(test_sclock
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress sclock sctest berkeley)
  geos_add_test(app.sclock test_sclock DISPLAY)
  geos_add_test(app.sclock.notray test_sclock DISPLAY notray)
endif()
# World Clock (Appl/WClock) the same way, driven by wctest: the data file
# (world.wcm of the product files) read and checked against an independent
# parser, the time zone of places of the map against a polygon test of its
# own, the date arithmetic against a calendar, the times of the cities
if(TARGET geode_wclock AND TARGET geode_wctest)
  geos_test_embed(worldwcm
                  ${PROJECT_SOURCE_DIR}/Installed/ProductFiles/Build/Common/Appl/Data/WorldClock/world.wcm
                  world_wcm)
  geos_test_program(test_wclock
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic compress wclock wctest berkeley
                          worldwcm)
  geos_add_test(app.wclock test_wclock DISPLAY)
endif()

# GeoFile (Appl/GeoFile) with the FlatFile library under it, driven by
# gftest: up, a document with its database object, fields created,
# records entered and read back, sort, search, saved, closed and opened
# again, quit
if(TARGET geode_geofile)
  geos_test_program(test_geofile
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math cell parse ssmeta ssheet spline bitmap
                          grobj chart impex ansic ffile geofile gftest
                          pscript filestr eps compress convert berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.geofile test_geofile DISPLAY)
endif()

# PDF Viewer (Appl/PDFViewer) driven by pdftest: the PDF test documents
# of Appl/PDFViewer/testdocs opened one after the other from the DOCUMENT
# directory (the names of 8.3), the page count of Document Info, the page
# drawn, the document closed, quit
if(TARGET geode_pdfvu AND TARGET geode_pdftest)
  set(_pdf_embeds)
  foreach(_d 01_text 02_cid_fonts 03_graphics 04_color 05_images 06_filters
             07_pages_links 08_file_structure 09_rc4_no_password
             10_rc4_password)
    string(SUBSTRING ${_d} 0 2 _n)
    geos_test_embed(pdfdoc${_n}
                    ${PROJECT_SOURCE_DIR}/Appl/PDFViewer/testdocs/${_d}.pdf
                    pdfdoc${_n})
    list(APPEND _pdf_embeds pdfdoc${_n})
  endforeach()
  geos_test_program(test_pdfvu
                    EMBED ui motif hostvid vidmem styles text ruler color spool math
                          ansic compress convert zlib ijgjpeg pdfvu pdftest
                          berkeley ${_pdf_embeds})
  geos_add_test(app.pdfvu.docs test_pdfvu DISPLAY)
endif()
# The Universal Installer (Appl/Install/Instf) driven by iftest: an install
# document of the DOS16 layout opened, Install pressed, the installed DOS and
# GEOS file looked at (through the GEOS file system and on the host)
if(TARGET geode_instf AND TARGET geode_iftest)
  geos_test_program(test_instf
                    EMBED ui motif hostvid vidmem styles text ruler color spool
                          math ansic instf iftest berkeley)
  geos_add_test(app.instf.install test_instf DISPLAY)
  # the Install Creator opening such a document
  if(TARGET geode_icreat AND TARGET geode_ictest)
    geos_test_program(test_icreat
                      EMBED ui motif hostvid vidmem styles text ruler color
                            spool math ansic icreat ictest berkeley)
    geos_add_test(app.icreat.open test_icreat DISPLAY)
  endif()
endif()
# Note Taker (Appl/NTaker) the same way, driven by ntktest: up with its
# document, a note made with New, text typed, saved, closed, opened again,
# the note checked through the Pen library, quit
if(TARGET geode_ntaker AND TARGET geode_ntktest)
  geos_test_program(test_ntaker
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic pen ntaker ntktest compress berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.ntaker test_ntaker DISPLAY)
endif()

# the display test of the Mailbox library's user interface: the progress box
# of a transmit thread (test_mbui.c, driver mbuitest, transport dmprog)
if(TARGET geode_mailbox AND TARGET geode_mbuitest AND TARGET geode_dmprog AND TARGET geode_dmbody)
  foreach(_e ui motif hostvid vidmem styles text ruler color spool math ansic
             compress mailbox mbuitest dmbody dmprog berkeley)
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_mbui test_mbui.c)
  set_target_properties(test_mbui PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_mbui PRIVATE geos_kernel)
  foreach(_e ui motif hostvid vidmem styles text ruler color spool math ansic
             compress mailbox mbuitest dmbody dmprog berkeley)
    target_link_libraries(test_mbui PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.mbui test_mbui DISPLAY)
endif()

# the display test of the Print Spool Transport Driver of the Mailbox library
# (test_mbspool.c: a message to the print transport, printed into a file
# through the spooler and the PostScript driver; no real printer)
if(TARGET geode_mailbox AND TARGET geode_mbuitest AND TARGET geode_spooltd AND
   TARGET geode_filedd AND TARGET geode_pscript AND TARGET geode_filestr AND TARGET geode_eps)
  foreach(_e ui motif hostvid vidmem styles text ruler color spool math ansic
             compress mailbox mbuitest filedd spooltd filestr pscript eps berkeley)
    geos_test_embed(${_e})
  endforeach()
  add_executable(test_mbspool test_mbspool.c)
  set_target_properties(test_mbspool PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR})
  target_link_libraries(test_mbspool PRIVATE geos_kernel)
  foreach(_e ui motif hostvid vidmem styles text ruler color spool math ansic
             compress mailbox mbuitest filedd spooltd filestr pscript eps berkeley)
    target_link_libraries(test_mbspool PRIVATE embed_${_e})
  endforeach()
  geos_add_test(app.mbspool test_mbspool DISPLAY)
endif()
# The Kernel Error Tester (Appl/Test/KernelErrorTest) driven by kerrtest:
# a trigger's message, and what the kernel does: its fatal error
# (kernelFatalHook), the processor exception the GHAL reports
# (ghal_fault_set_handler), the SysNotify it asks (kernelSysNotifyHook).
# One run per trigger: <step> <fatal|fault|notify> <expected> [strings]
# (ABI.md 13im)
if(TARGET geode_kerrtest)
  geos_test_program(test_kerr
                    EMBED ui motif hostvid vidmem styles text ruler color
                          spool math ansic kerr kerrtest compress berkeley)
  geos_add_test(app.kerr.illegalhandle test_kerr DISPLAY 1 fatal ILLEGAL_HANDLE)
  geos_add_test(app.kerr.fatalerror test_kerr DISPLAY 2 fatal C_FATAL_ERROR)
  geos_add_test(app.kerr.unrecoverable test_kerr DISPLAY 3 fatal
                FILE_ERROR_NOT_EXPECTED)
  geos_add_test(app.kerr.notify1 test_kerr DISPLAY 4 notify a400 1)
  geos_add_test(app.kerr.notify2 test_kerr DISPLAY 5 notify 5000 2)
  geos_add_test(app.kerr.noexception test_kerr DISPLAY 10 notify 1000 9)
  geos_add_test(app.kerr.nobreakpoint test_kerr DISPLAY 11 notify 1000 9)
  # a division by zero faults only on the x86 hosts
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86|i[3-6]86|AMD64|amd64")
    geos_add_test(app.kerr.divide test_kerr DISPLAY 6 fault DIVIDE)
  endif()
  geos_add_test(app.kerr.illegal test_kerr DISPLAY 7 fault ILLEGAL|BREAKPOINT)
  geos_add_test(app.kerr.protection test_kerr DISPLAY 8 fault ACCESS)
  # a stack overflow is caught by a guard page (posix); DPMI 0.9 has none: the
  # thread stack runs down into the heap and the DJGPP exception handler then
  # writes its state below the null page (ABI.md 13ip)
  if(NOT GEOS_HOST STREQUAL "dos32")
    geos_add_test(app.kerr.stack test_kerr DISPLAY 9 fault ACCESS)
  endif()
  geos_add_test(app.kerr.emulatedprotection test_kerr DISPLAY 12 fault ACCESS)
endif()
