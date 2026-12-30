# The libraries (Library/): the UI, the specific UI, text, the PostScript
# translation library, the spooler with the printer drivers.  The geodes
# of the tests are in ../Geode.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
# the pictures cvtpcx makes at build time: the same as the .ui files
# checked in (which the 16-bit build uses), each Art directory's
# (geos_art, cmake/GeosCvtpcx.cmake)
get_property(_arts GLOBAL PROPERTY GEOS_ART_DIRS)
foreach(_art IN LISTS _arts)
  string(REPLACE "|" ";" _art "${_art}")
  list(GET _art 0 _name)
  list(GET _art 1 _src)
  list(GET _art 2 _gen)
  list(GET _art 3 _except)
  string(REPLACE "," ";" _except "${_except}")
  add_test(NAME library.art.${_name}
           COMMAND ${CMAKE_COMMAND} -D SRC=${_src} -D GEN=${_gen}
                   -D GLOB=*.ui "-DEXCEPT=${_except}" -D LOOSE=1
                   -P ${PROJECT_SOURCE_DIR}/Port32/tools/same-text.cmake)
endforeach()

# the visual classes of the UI library (Library/User/Vis) in a window
geos_test_program(test_ui_vis EMBED ui uivis)
geos_add_test(library.ui.vis test_ui_vis)

# the text library (Library/Text): text objects off the screen; a help
# file of the DOS16 product read and its structures written again
# (Port32/ABI.md 14.2)
geos_test_program(test_text EMBED ui ruler styles color text textobj berkeley
                  vidmem compress dirls11)
geos_add_test(library.text test_text)

# the ruler library (Library/Ruler) and the text ruler (Library/Text/Ruler):
# rulers drawn into bitmaps, the text ruler's mouse
geos_test_program(test_ruler EMBED ui ruler styles color text rulerobj berkeley
                  vidmem)
geos_add_test(library.ruler test_ruler)

# the spline library (Library/Spline): splines in a VM file, their points,
# bounds and attributes, drawn into bitmaps, the mouse, Blend, saved
geos_test_program(test_spline EMBED ui spline splineobj berkeley vidmem)
geos_add_test(library.spline test_spline)

# the bitmap library (Library/Bitmap): VisBitmaps in a VM file, the
# formats, the tools driven by the mouse, undo, the clipboard, format
# changes, the backup thread, fatbits, saved
geos_test_program(test_bitmap EMBED ui bitmap bitmapobj berkeley vidmem)
geos_add_test(library.bitmap test_bitmap)

# the graphic object library (Library/GrObj): a GrObjBody with its
# attribute manager in a VM file: shapes, attributes, geometry, the
# selection, the mouse, groups, undo, transfer, the guardians, saved
geos_test_program(test_grobj EMBED ui ruler styles color text spline bitmap
                  grobj grobjobj berkeley vidmem)
geos_add_test(library.grobj test_grobj)

# the 1.X document conversion library (Library/Convert): 1.X VM files
# made 2.0 ones in place, one made by the test and, where there are any,
# real ones ($GEOS12_DOCS, never in the repository)
geos_test_program(test_convert EMBED ui ruler styles color text spline bitmap
                  grobj convert berkeley vidmem)
geos_add_test(library.convert test_convert)

# the chart library (Library/Chart): a ChartBody with its attribute
# manager in a VM file, charts of every type made from chart data
# blocks, drawn, updated, changed, selected, copied, saved
geos_test_program(test_chart EMBED ui ruler styles color text spline bitmap
                  grobj math chart chartobj berkeley vidmem)
geos_add_test(library.chart test_chart)

# the spreadsheet library (Library/Spreadsheet): a spreadsheet object with
# its rulers and chart body in a VM file as GeoCalc's document: data,
# formulas, recalculation, formats, names, rows and columns, the
# clipboard, fill, sort, search, notes, drawing, printing, charts, saved
geos_test_program(test_ssheet EMBED ui ruler styles color text spline bitmap
                  grobj math chart cell parse ssmeta ssheet ssheetobj
                  berkeley vidmem)
geos_add_test(library.ssheet test_ssheet)

# the ink database of the pen library (Library/Pen/File): folders, notes,
# titles, keywords, pages of ink and text, searches, monikers, deletes
geos_test_program(test_inkdb EMBED ui ruler styles color text pen inkdbobj
                  berkeley)
geos_add_test(library.pen.inkdb test_inkdb)

# the flow object between the input manager and two geodes
geos_test_program(test_ui_flow EMBED ui uiflow)
geos_add_test(library.ui.flow test_ui_flow)

# the generic classes, built by a specific UI library of the test
geos_test_program(test_ui_gen EMBED ui uigen tspui)
geos_add_test(library.ui.gen test_ui_gen)

# the system, screen and field classes, on the memory video driver
geos_test_program(test_ui_system EMBED ui uisys tspui vidmem)
geos_add_test(library.ui.system test_ui_system)

# an application's life: GenProcessClass, GenApplicationClass
geos_test_program(test_ui_app EMBED ui uahost uiapp uaspace tspui vidmem)
geos_add_test(library.ui.app test_ui_app)

# the token database of the UI library; a file of DOS16 GEOS read and
# changed (not on dos32: the files stay inside the DOS machine)
geos_test_program(test_ui_token EMBED ui uitoken)
if(GEOS_HOST STREQUAL "dos32")
  geos_add_test(library.ui.token test_ui_token)
else()
  geos_add_test(library.ui.token test_ui_token
    ${PROJECT_SOURCE_DIR}/Installed/ProductFiles/Build/bbxensem/Misc/token_da.000)
endif()

# the shell library: the buffer, the paths, the file attributes, the
# dirinfo file in the DOS16 layout, the tokens
geos_test_program(test_shell EMBED ui math compress ansic shell shtest)
geos_add_test(library.shell test_shell)

# the Motif specific UI (Library/SpecUI) on the host video driver: the
# system, a screen and a field
geos_test_program(test_ui_motif EMBED ui uimotif motif hostvid ruler styles color
                  text)
geos_add_test(library.ui.motif test_ui_motif DISPLAY)

# the impex library (Library/Impex) with the Ascii translation library
# (Library/Trans/Text/Ascii): the temporary files and the metafile
# routines, the format lists of an import and an export controller, an
# import and exports through the impex thread, the error boxes, the
# thread ending with the application
geos_test_program(test_impex
                  EMBED ui impexobj impex ansic math ascii eps motif hostvid
                        vidmem
                        berkeley text styles ruler color
                  INCLUDES ${GEOS_TESTS_SRC}/Geode)
geos_add_test(library.impex test_impex DISPLAY)

# the UI booted with the Motif specific UI and an application of
# "[ui] execOnStartup" with a document window
geos_test_program(test_ui_boot
                  EMBED ui uiboot motif hostvid vidmem berkeley styles text ruler
                        color spell
                        sound stream tsnddrv truetype cooper bricks kbd thwr pen
                        spool pscript epson9 filestr eps compress math
                  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                           ${GEOS_TESTS_SRC}/Geode)
geos_add_test(library.ui.boot test_ui_boot DISPLAY)
# the same with the menu bar in the header of a maximized window
# (windowOptions UIWO_COMBINE_HEADER_AND_MENU_IN_MAXIMIZED_WINDOWS)
geos_add_test(library.ui.boot.menuhdr test_ui_boot DISPLAY menuhdr)
# the same with the task bar ([motif options] taskBarEnabled) at the
# bottom of the screen
geos_add_test(library.ui.boot.taskbar test_ui_boot DISPLAY taskbar)
# the same with a background picture on the field ([ui] background,
# tiled)
geos_add_test(library.ui.boot.bg test_ui_boot DISPLAY bg)
# the floating keyboard (GenPenInputControl) on the keyboard driver
geos_add_test(library.ui.boot.kbd test_ui_boot DISPLAY kbd)
# pen mode ([system] penBased): strokes of ink on a view whose presses
# are ink, without a handwriting library
geos_add_test(library.ui.boot.pen test_ui_boot DISPLAY pen)
# the same with a handwriting library ([ui] hwr, thwr.geo of the test):
# ink and a gesture on a text object
geos_add_test(library.ui.boot.hwr test_ui_boot DISPLAY hwr)
# the ink object of the pen library (InkClass) in a view of pen mode:
# strokes, the backspace gesture, the eraser and undo; the ink
# controller (InkControlClass), the selector, copy and the paste into an
# InkMPClass object, dragged
geos_add_test(library.ui.boot.ink test_ui_boot DISPLAY ink)
# the PageSizeControl of the spool library (PageSizeControlClass): the
# document's size from its GCN list (SpoolSetDocSize), a size of the
# list, the orientation, a custom width, an envelope, a margin, apply to
# the output, the UI's changes, the largest page
geos_add_test(library.ui.boot.pzc test_ui_boot DISPLAY pzc)
# the float format controller of the math library (Library/Math/UI):
# the list, a format applied, a format of the user made, edited and
# deleted, the date and time formats
geos_add_test(library.ui.boot.format test_ui_boot DISPLAY format)
# the print dialog of the spool library (SpoolSummonsClass) with two
# printers: the printer list, the qualities, the pages, copies and
# collating, the print mode, the options dialog (SpoolChangeClass),
# printing to a file, the paper announced, the margins
geos_add_test(library.ui.boot.summons test_ui_boot DISPLAY summons)
# the PrintControl of the spool library (PrintControlClass) with the
# same printers: its print dialog, a job printed to a file (verified,
# named, with the progress dialog), the SizeVerifyDialog (scaled, not
# printed), the application giving up, the PrintControl not usable
geos_add_test(library.ui.boot.printctrl test_ui_boot DISPLAY printctrl)
# the printer control panel of the spooler (Library/Spool/Process/
# processControlPanel.goc) with the same printers and three waiting jobs
# to a file: the printer list, the jobs, the triggers, make next, make
# last, cancel, a printer without jobs, closed
geos_add_test(library.ui.boot.spoolpanel test_ui_boot DISPLAY spoolpanel)
# the help controller (Library/User/Help) on a help file made the way
# GeoWrite makes one: normal help for a context, a link followed, gone
# back, closed; first aid through chapter and article, the TOC chosen,
# jumped back; the hints of both types
geos_add_test(library.ui.boot.help test_ui_boot DISPLAY help)
# the spell check controller (Library/Spell/UI) on the English (US)
# dictionary of the product (GEOS_TEST_DICTS_DIR)
geos_add_test(library.ui.boot.spell test_ui_boot DISPLAY spell
              ${GEOS_TEST_DICTS_DIR})
# the thesaurus controller on the English (US) thesaurus of the product
geos_add_test(library.ui.boot.thes test_ui_boot DISPLAY thes
              ${GEOS_TEST_DICTS_DIR})

# the PostScript translation library (Library/Trans/Graphics/Vector/EPS),
# with Berkeley for the metrics of its text; the TrueType font driver
# (Driver/Font) and a font for it: Cooper Black, which no printer has,
# downloaded as a Type 3 font
geos_test_program(test_eps EMBED eps berkeley truetype cooper)
geos_add_test(library.eps test_eps)

# the print spool library (Library/Spool) printing to files through the
# file stream driver (Driver/Stream/Filestr) with the printer drivers
set(_dotmatrix epmx9 eplx9 eprx9 bchip9 diconix9 star9 grpr9 nec24 epshi24
    epson48 prop9 propx24 ppds24 canon48 oki9 citoh9 tosh24)
# the color DeskJets (Driver/Printer/HP/Dj500c, Mercury): CMY, KCMY;
# the Canon BJC (Driver/Printer/DotMatrix/CanonBJC), the QuietJet,
# the Canon CaPSL lasers (Driver/Printer/HP/Lbp), the text only ones
# (Driver/Printer/Ascii)
set(_color dj500c mercury canonbjc quietjet lbp dumb diablo)
# the Nimbus TrueType fonts, which pdf.lib writes as the standard PDF
# fonts (Times, Helvetica, Courier): for driver.pdf
foreach(_f nromre nrombo nsansre nsansri nmonore)
  geos_test_embed(${_f} ${PROJECT_SOURCE_DIR}/FontData/Ttf/${_f}.ttf ${_f}_ttf)
endforeach()
geos_test_program(test_spool
  EMBED spool ui filestr tport eps pscript epson9 epson24 deskjet pcl4 testprdr
        ${_dotmatrix} ${_color} vidmem berkeley truetype cooper pdf pdfdrv
        ansic math nromre nrombo nsansre nsansri nmonore
  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
           ${GEOS_TESTS_SRC}/Common)
if(GEOS_HOST STREQUAL "linux")
  # and through the CUPS port driver to the stand-in for CUPS
  target_sources(test_spool PRIVATE ${GEOS_TESTS_SRC}/Common/fakecups.c)
  geos_test_embed(cups)
  target_link_libraries(test_spool PRIVATE embed_cups)
  target_compile_definitions(test_spool PRIVATE GEOS_TEST_CUPS)
  # and through the real serial and parallel drivers
  # (Driver/Stream/Serial, Parallel) to a pty and a file
  geos_test_embed(stream)
  geos_test_embed(serial)
  geos_test_embed(parallel)
  target_link_libraries(test_spool PRIVATE embed_stream embed_serial
                        embed_parallel util)
  target_compile_definitions(test_spool PRIVATE GEOS_TEST_REAL_PORTS)
endif()
geos_add_test(library.spool test_spool)
# the parallel and serial ports (Process/processParallel.c,
# processSerial.c) through a test port driver (Geode/tport.c)
geos_add_test(library.spool.ports test_spool ports)
# the same ports through the real drivers: LPT1 a file, COM1 a pty
if(GEOS_HOST STREQUAL "linux")
  geos_add_test(library.spool.realports test_spool realports)
endif()
# the DeskJet driver (Driver/Printer/HP/Deskjet) through the spooler
geos_add_test(driver.deskjet test_spool deskjet)
# the HP Test Printer driver (Driver/Printer/HP/Test)
geos_add_test(driver.testprdr test_spool testprdr)
foreach(_d ${_color})
  geos_add_test(driver.${_d} test_spool color ${_d})
endforeach()
# the native PDF driver (Driver/Printer/PDF, Library/Trans/Graphics/
# Vector/PDF): text, fonts, a bitmap, figures; qpdf and pdftotext on it
geos_add_test(driver.pdf test_spool pdf)
# the PCL 4 driver (Driver/Printer/HP/Pcl4): rasters, soft fonts
geos_add_test(driver.pcl4 test_spool pcl4)
# the other Epson style drivers (Driver/Printer/DotMatrix), a test each
foreach(_d ${_dotmatrix})
  geos_add_test(driver.${_d} test_spool dotmatrix ${_d})
endforeach()

# the sound library (Library/Sound) on the stream driver with a sound
# driver that logs what it is told (../Geode/tsnddrv.c)
geos_test_program(test_sound EMBED sound stream tsnddrv
  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal ${GEOS_TESTS_SRC}/Geode)
geos_add_test(library.sound test_sound)

# the wav library (Library/Wav) on it: RIFF/WAVE files of PCM, IMA and
# Microsoft ADPCM played into the logging DAC, WavPlayFile, WavPlayInitSound
geos_test_program(test_wav EMBED wav sound stream tsnddrv
  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal ${GEOS_TESTS_SRC}/Geode)
geos_add_test(library.wav test_wav)

# the CD-ROM library (Library/CDRom): MSCDEX through INT 2Fh; on dos32 against
# a stand-in for MSCDEX and a drive (../Common/fakemscdex.c), elsewhere no drive
geos_test_program(test_cdrom EMBED cdrom
  SOURCES ${GEOS_TESTS_SRC}/Common/fakemscdex.c)
geos_add_test(library.cdrom test_cdrom)

# the CD audio library (Library/Breadbox/CDAudio) and its driver (CDADOS) on a
# file-backed mock drive (GEOS_CDAUDIO_MOCK, cdados.h); on dos32 also through
# MSCDEX against the stand-in (../Common/fakemscdex.c)
if(TARGET geode_cdaudio AND TARGET geode_cdados)
  geos_test_program(test_cdaudio EMBED cdados cdaudio ansic math ui
    INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Breadbox/bbxcd/Lib
    SOURCES ${GEOS_TESTS_SRC}/Common/fakemscdex.c)
  geos_add_test(library.cdaudio test_cdaudio)
endif()

# the game library (Library/Game): GameContent status and ticks, HighScore
# files, the random numbers
geos_test_program(test_game
                  EMBED ui motif hostvid vidmem styles text ruler color
                        ansic math game wav sound stream gamobj berkeley
                  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                           ${GEOS_TESTS_SRC}/Geode)
geos_add_test(library.game test_game DISPLAY)

# the cards library (Library/Cards): the real Game, Deck, Hand and Card
# with the deck file mkdeck made, shuffled, dealt, drawn, dragged
if(TARGET embed_deck)
  geos_test_program(test_cards
                    EMBED ui motif hostvid vidmem styles text ruler color
                          ansic math cards cardobj berkeley deck
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                             ${GEOS_TESTS_SRC}/Geode)
  geos_add_test(library.cards test_cards DISPLAY)
endif()

# the compression library (Library/Compress): buffers and files
# compressed and decompressed, PKWARE data of another implementation,
# two threads at once
geos_test_program(test_compress EMBED compress)
geos_add_test(library.compress test_compress)
geos_test_program(test_accpnt EMBED accpnt ansic math ui)
geos_add_test(library.accpnt test_accpnt)

# the network utilities library (Library/NetUtils): HugeLMem, the queues,
# the random numbers
geos_test_program(test_netutils EMBED netutils accpnt ansic math ui)
geos_add_test(library.netutils test_netutils)
geos_test_program(test_zlib EMBED zlib ansic math ui)
geos_add_test(library.zlib test_zlib)
geos_test_program(test_minizip EMBED minizip zlib ansic math ui)
geos_add_test(library.minizip test_minizip)
geos_test_program(test_svglib EMBED svglib ansic math ui)
geos_add_test(library.svglib test_svglib)

# the translation library over it (Library/Trans/Graphics/Vector/Svg,
# Port32/ABI.md 13ew): an SVG file into a graphics string and back through
# impex's routines
if(TARGET geode_svg)
  geos_test_program(test_svg EMBED svg svglib ui impex dib ansic math vidmem)
  geos_add_test(library.svg test_svg)
endif()
geos_test_program(test_pnglib EMBED pnglib zlib extgraph dib ui impex ansic math vidmem)
geos_add_test(library.pnglib test_pnglib)
geos_test_program(test_png EMBED png pnglib zlib extgraph color dib ui impex ansic math vidmem)
geos_add_test(library.png test_png)

# the ANSI C library (Library/AnsiC): the string and memory routines and
# malloc, each by its entry number, with their edge cases
geos_test_program(test_ansic EMBED ansic math ui compress)
geos_add_test(library.ansic test_ansic)

# the spell check library (Library/Spell) on the dictionaries,
# hyphenation and thesauri of the product (GEOS_TEST_DICTS_DIR)
geos_test_program(test_spell EMBED ui ruler styles color text spell textobj
                  berkeley vidmem)
geos_add_test(library.spell test_spell ${GEOS_TEST_DICTS_DIR})
# the engine's own test (upstream's Library/Spell/Open/test_icgeos.test, a
# C89 program with stand-ins for GEOS): the spelling adapter on a
# fixture dictionary in a heap that moves every unlocked block, and the
# OLX2 format's bounds, here with the pointers of the host
add_executable(test_icgeos
               ${PROJECT_SOURCE_DIR}/Library/Spell/Open/test_icgeos.test)
set_source_files_properties(
  ${PROJECT_SOURCE_DIR}/Library/Spell/Open/test_icgeos.test PROPERTIES
  LANGUAGE C)
set_target_properties(test_icgeos PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${GEOS_TESTS_DIR} LINKER_LANGUAGE C)
target_compile_options(test_icgeos PRIVATE -std=c89 -Wno-unknown-pragmas)
target_include_directories(test_icgeos PRIVATE ${PROJECT_SOURCE_DIR}/CInclude)
geos_add_test(library.spell.engine test_icgeos)

# The cell library (cell.geo): cells, ranges, insertion, sorting, a VM
# file written and read again.
geos_test_program(test_cell EMBED cell)
geos_add_test(library.cell test_cell)

# The parse library (parse.geo): formulas parsed, formatted and
# evaluated (cells through the callback and cell.geo), the function
# list, error texts, the dependency lists of the cells in a VM file.
geos_test_program(test_parse EMBED parse math ui cell)
geos_add_test(library.parse test_parse)
# (GEOS's math.h declares its own cabs, which gcc knows as a builtin)
set_source_files_properties(test_parse.c PROPERTIES
                            COMPILE_OPTIONS -fno-builtin)

# The spreadsheet meta library (ssmeta.geo): a scrap's header block and
# data arrays in a VM file and on the clipboard, read as data records.
geos_test_program(test_ssmeta EMBED ssmeta math ui)
geos_add_test(library.ssmeta test_ssmeta)
set_source_files_properties(test_ssmeta.c PROPERTIES
                            COMPILE_OPTIONS -fno-builtin)

# The configuration library (config.geo): Pref objects of an application
# (Geode/cfgtest.goc) loaded from and saved to the ini file, reset, a
# PrefTimeDateControl, the device list's video driver category.
geos_test_program(test_config
                  EMBED ui motif hostvid vidmem styles text ruler color
                        config cfgtest ansic math berkeley epson9 pscript)
geos_add_test(library.config test_config DISPLAY)
# The preference modules video, mouse, lights out, computer and
# background (SYSTEM/PREF): each loaded by Geode/pfmbtest.goc as PrefMgr
# does, its dialog brought up, settings changed, applied (the ini file)
# and reset; one test per module (the argument).
geos_test_program(test_pref_mod
                  EMBED ui motif hostvid vidmem styles text ruler color
                        config pfmbtest ansic math berkeley stream serial
                        parallel prefcomp prefvid prefmous prefbg
                        preflo saver svtest sand sandpref hostmse msser prefsndn sound prefbrow prefint prefpag hprefcn preflvl prefuic
                        prefsock netutils loopback tcpip socket accpnt resolver
                        prefpm hostpwr nopower prefappl preflang preflink preflf prefspui tweakui)
geos_add_test(library.pref.prefcomp test_pref_mod DISPLAY prefcomp)
geos_add_test(library.pref.prefvid test_pref_mod DISPLAY prefvid)
geos_add_test(library.pref.prefmous test_pref_mod DISPLAY prefmous)
geos_add_test(library.pref.prefbg test_pref_mod DISPLAY prefbg)
geos_add_test(library.pref.preflo test_pref_mod DISPLAY preflo)
geos_add_test(library.pref.prefsndn test_pref_mod DISPLAY prefsndn)
geos_add_test(library.pref.prefbrow test_pref_mod DISPLAY prefbrow)
geos_add_test(library.pref.prefint test_pref_mod DISPLAY prefint)
geos_add_test(library.pref.prefpag test_pref_mod DISPLAY prefpag)
geos_add_test(library.pref.hprefcn test_pref_mod DISPLAY hprefcn)
geos_add_test(library.pref.preflvl test_pref_mod DISPLAY preflvl)
geos_add_test(library.pref.prefuic test_pref_mod DISPLAY prefuic)
geos_add_test(library.pref.prefsock test_pref_mod DISPLAY prefsock)
geos_add_test(library.pref.prefpm test_pref_mod DISPLAY prefpm)
geos_add_test(library.pref.prefspui test_pref_mod DISPLAY prefspui)
geos_add_test(library.pref.tweakui test_pref_mod DISPLAY tweakui)
geos_add_test(library.pref.preflf test_pref_mod DISPLAY preflf)
geos_add_test(library.pref.preflink test_pref_mod DISPLAY preflink)
geos_add_test(library.pref.preflang test_pref_mod DISPLAY preflang)
geos_add_test(library.pref.prefappl test_pref_mod DISPLAY prefappl)
# The screen saver library (saver.geo) and the way savers start: the UI
# turns the input manager's screen saver on ([ui] screenBlanker), the
# Lights Out Launcher (lol.geo) starts Geode/svtest.goc, a saver on the
# library, as the master saver; saved, drawn in, woken, locked and
# unlocked with the password.
geos_test_program(test_saver
                  EMBED ui motif hostvid vidmem styles text ruler color
                        ansic math berkeley saver lol svtest)
geos_add_test(library.saver test_saver DISPLAY)
# The parental control library (parentc.geo) and the KidGuard module
# (SYSTEM/PREF/prefpntc.geo): Geode/pctest.goc works the library's
# routines and dialogs, or brings the module up as PrefMgr does; the
# test answers the dialogs (UserDoDialog) from its own thread.
geos_test_program(test_parentc
                  EMBED ui motif hostvid vidmem styles text ruler color
                        config parentc pctest ansic math berkeley prefpntc)
geos_add_test(library.parentc test_parentc DISPLAY lib)
geos_add_test(library.pref.prefpntc test_parentc DISPLAY prefpntc)
# The screen savers of Appl/Saver, each on the saver library: started
# by the Lights Out Launcher as the master saver, the screen saved
# (drawn in, changing but for the still ones), woken by the pointer,
# quit; its options module (SYSTEM/SAVERS) loaded and its tree built as
# Lights Out's PrefContainer does.  <saver>:<module or ->:<still or ->
# for every saver the build has; test_savers_list.h names their geodes.
set(_savers_tests
    blank:-:still bobbin:bobbinpr:- circles:circlesp:- dribble:dribblep:-
    dust:dustpref:- "fades:fadespre:still:[fades]/type=16" flame:flamepre:-
    "lastword:lwpref:-:[lastwords]/message=Port32" maze:mazepref:- melt:meltpref:- noodle:noodlepr:-
    logosavr:-:- rotate:-:- blackhol:blackpf:- hopalong:hopapf:- palette:paletpf:still letter:ltrpref:- pith:pithpf:- eyes:eyespf:- spotligh:spotpf:- pieces:piecespr:- qix:qixpref:- sand:sandpref:- stars:starspre:-
    string:stringpr:- swarm:swarmpre:- tickerta:ttpref:-
    tiles:tilespre:- worms:wormspre:-)
set(_savers_embed)
set(_savers_list "/* made by CMake (Port32/Tests/Library) */\n#define SVS_SAVERS(X)")
set(_savers_run)
foreach(t IN LISTS _savers_tests)
  string(REPLACE ":" ";" t ${t})
  list(GET t 0 _s)
  list(GET t 1 _m)
  list(GET t 2 _still)
  set(_ini)
  list(LENGTH t _n)
  if(_n GREATER 3)
    list(GET t 3 _ini)
  endif()
  if(NOT TARGET geode_${_s})
    continue()
  endif()
  list(APPEND _savers_embed ${_s})
  string(APPEND _savers_list " X(${_s})")
  if(NOT _m STREQUAL "-" AND TARGET geode_${_m})
    list(APPEND _savers_embed ${_m})
    string(APPEND _savers_list " X(${_m})")
  else()
    set(_m -)
  endif()
  list(APPEND _savers_run "${_s}:${_m}:${_still}:${_ini}")
endforeach()
if(_savers_embed)
  file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/savers/test_savers_list.h
       CONTENT "${_savers_list}\n" @ONLY)
  geos_test_program(test_savers
                    EMBED ui motif hostvid vidmem styles text ruler color
                          ansic math config berkeley saver lol svdrv
                          ${_savers_embed}
                    INCLUDES ${CMAKE_CURRENT_BINARY_DIR}/savers)
  foreach(r IN LISTS _savers_run)
    string(REPLACE ":" ";" r "${r}")
    list(GET r 0 _s)
    list(GET r 1 _m)
    list(GET r 2 _still)
    list(GET r 3 _ini)
    geos_add_test(library.saver.${_s} test_savers DISPLAY ${_s} ${_m}
                  ${_still} ${_ini})
  endforeach()
endif()

# the bitmap metafile library (Library/Trans/Graphics/Bitmap/Dib) through
# the routines impex calls: DIB files into huge bitmaps and a huge bitmap
# and graphics strings into DIB files, on the memory video driver
geos_test_program(test_dib EMBED dib ui impex ansic math vidmem)
geos_add_test(library.dib test_dib)

# the Bmp translation library (Library/Trans/Graphics/Bitmap/Bmp) on the
# Dib library and impex: BMP files into huge bitmaps and a bitmap into
# BMP files of the formats of its export options
geos_test_program(test_bmp EMBED bmp dib ui impex ansic math vidmem)
geos_add_test(library.bmp test_bmp)

# the Pcx translation library: PCX files into huge bitmaps, a bitmap into a
# PCX file
geos_test_program(test_pcx EMBED pcx dib ui impex ansic math vidmem)
geos_add_test(library.pcx test_pcx)

# the Ico translation library: icon files into huge bitmaps, a bitmap into
# an icon file
geos_test_program(test_ico EMBED ico dib ui impex ansic math vidmem)
geos_add_test(library.ico test_ico)

# the Clp translation library: Windows clipboard files into huge bitmaps, a
# bitmap into a clipboard file
geos_test_program(test_clp EMBED clp dib ui impex ansic math vidmem)
geos_add_test(library.clp test_clp)

# the Gif translation library: GIF files into huge bitmaps, a bitmap into a
# GIF file
geos_test_program(test_gif EMBED gif dib ui impex ansic math vidmem)
geos_add_test(library.gif test_gif)
geos_test_program(test_jpeg EMBED jpeg ijgjpeg dib ui impex ansic math vidmem)
geos_add_test(library.jpeg test_jpeg)
# xjpeg: the import over the fast decoder (fjpeg)
if(TARGET geode_xjpeg)
  geos_test_program(test_xjpeg EMBED xjpeg fjpeg dib ui impex ansic math vidmem)
  geos_add_test(library.xjpeg test_xjpeg)
endif()

# the Tif translation library: TIFF files into huge bitmaps, a bitmap into a
# TIFF file
geos_test_program(test_tif EMBED tif dib ui impex ansic math vidmem)
geos_add_test(library.tif test_tif)

# the GString Owner Link library (Library/Breadbox/Gsol): gstrings marked
# with a creator's token and protocol, found again by check and identify
if(TARGET geode_gsol)
  geos_test_program(test_gsol EMBED gsol ansic math ui compress)
  geos_add_test(library.gsol test_gsol)
endif()

# the C stream library (Library/StreamC) over the C serial driver, COM1 a
# pseudo terminal of the host
if(GEOS_HOST STREQUAL "linux" AND TARGET geode_streamc)
  geos_test_program(test_streamc EMBED stream serial streamc LIBS geos_kernel util
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(library.streamc test_streamc)
endif()

# the RabeSoft tool libraries and icmtool through their entries
if(TARGET geode_bmptools AND TARGET geode_rsftool AND TARGET geode_icmtool)
  geos_test_program(test_rabesoft EMBED bmptools rsftool icmtool dib ui impex ansic math vidmem)
  geos_add_test(library.rabesoft test_rabesoft)
endif()

# the modem driver (Driver/Modem) over the serial driver, COM1 a pseudo terminal
# of the host with a thread as the Hayes modem
if(GEOS_HOST STREQUAL "linux" AND TARGET geode_modem AND TARGET geode_serial)
  geos_test_program(test_modem EMBED stream serial modem LIBS geos_kernel util
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(library.modem test_modem)
endif()

# the camera library (Library/PhotoPC) over streamc and the serial driver,
# COM1 a pseudo terminal of the host with a thread as the camera
if(GEOS_HOST STREQUAL "linux" AND TARGET geode_photopc AND TARGET geode_streamc)
  geos_test_program(test_photopc EMBED stream serial ui math ansic streamc photopc
    LIBS geos_kernel util
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(library.photopc test_photopc)
endif()

# the Breadbox GIF translator (bbgif.geo) over giflib and extgraph
if(TARGET geode_bbgif)
  geos_test_program(test_bbgif EMBED bbgif giflib extgraph dib ui impex ansic math vidmem)
  geos_add_test(library.bbgif test_bbgif)
endif()

# the access point library's UI (Library/AccPnt): an AccessPointControl with
# its list in an application (Geode/apuitest.goc): the type, selecting, a new
# and a deleted access point
geos_test_program(test_accpntui
                  EMBED ui motif hostvid vidmem styles text ruler color
                        accpnt apuitest ansic math berkeley)
geos_add_test(library.accpnt.ui test_accpntui DISPLAY)
# the small Breadbox libraries (n2txt, impdoc, ps2pdf, arabtool, sbarutil)
if(TARGET geode_n2txt AND TARGET geode_impdoc AND TARGET geode_ps2pdf AND
   TARGET geode_arabtool AND TARGET geode_text)
  geos_test_program(test_bbsmall EMBED n2txt impdoc ps2pdf arabtool text styles ruler color dib ui impex ansic math vidmem)
  geos_add_test(library.bbsmall test_bbsmall)
endif()
# the structured storage library (OLE2 compound files) of Breadbox
if(TARGET geode_sstor)
  geos_test_program(test_sstor EMBED sstor dib ui impex ansic math vidmem)
  geos_add_test(library.sstor test_sstor)
endif()
# the directory list support library of Breadbox (index arrays, icons)
if(TARGET geode_dirlist)
  geos_test_program(test_dirlist EMBED dirlist dib ui impex ansic math vidmem)
  geos_add_test(library.dirlist test_dirlist)
endif()
# the thumbnail database library of Breadbox
if(TARGET geode_thumbdb)
  geos_test_program(test_thumbdb EMBED thumbdb dib ui impex ansic math vidmem)
  geos_add_test(library.thumbdb test_thumbdb)
endif()

# the socket library with the loopback driver: datagram sockets
geos_test_program(test_socket EMBED socket netutils loopback ansic math ui config color)
geos_add_test(library.socket test_socket)
# the index based memory library of Breadbox (blocks, lists, trees by index)
if(TARGET geode_ibms)
  geos_test_program(test_ibms EMBED ibms dib ui impex ansic math vidmem)
  geos_add_test(library.ibms test_ibms)
endif()

# the resolver library (Library/Resolver): DNS over a socket data driver
# (Tests/Geode/dnsdrv), a name server thread of the test on port 53, the
# cache and its file
geos_test_program(test_resolver
                  EMBED resolver accpnt socket netutils dnsdrv ansic math ui
                        config color)
geos_add_test(library.resolver test_resolver)

# the TCP/IP socket driver (Driver/Socket/TCPIP) under the socket library:
# UDP datagrams over the loopback link
if(TARGET geode_tcpip)
  geos_test_program(test_tcpip
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color)
  geos_add_test(library.tcpip test_tcpip)
endif()

# the TCP/IP driver over a link driver that loses and cuts packets
# (Tests/Geode/lnkdrv): fragments and retransmission
if(TARGET geode_tcpip)
  geos_test_program(test_tcplink
                    EMBED socket netutils tcpip lnkdrv resolver accpnt ansic
                          math ui config color)
  geos_add_test(library.tcplink test_tcplink)
  geos_test_program(test_dhcp
                    EMBED socket netutils tcpip lnkdrv resolver accpnt ansic
                          math ui config color)
  geos_add_test(library.dhcp test_dhcp)
endif()

# the PPP protocol core against a software peer in memory
if(TARGET geode_ppp)
  geos_test_program(test_ppp
                    EMBED netutils ppp accpnt ansic math ui config color)
  geos_add_test(library.ppp test_ppp)
  if(GEOS_HOST STREQUAL "linux" AND TARGET geode_tcpip AND TARGET geode_serial AND TARGET geode_modem
     AND TARGET geode_stream)
    # the PPP driver as the link of tcpip over the serial driver, COM1 a
    # pseudo terminal of the host with a thread as the peer
    geos_test_program(test_pppsock
                      EMBED socket netutils tcpip ppp stream serial modem resolver
                            accpnt ansic math ui config color
                      LIBS geos_kernel util
                      INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
    geos_add_test(library.pppsock test_pppsock)
  endif()
endif()

# the FTP client library (Library/Breadbox/ftplib) against a small server
if(TARGET geode_ftplib AND TARGET geode_tcpip)
  geos_test_program(test_ftplib
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color ftplib ftptest lnkdrv)
  geos_add_test(library.ftplib test_ftplib)
endif()

# the mail client libraries (Library/Mail/MailPOP3, MailSMTP) against small
# POP3 and SMTP servers on the loopback
if(TARGET geode_mailpop3 AND TARGET geode_mailsmtp AND TARGET geode_tcpip
   AND TARGET geode_mailtest)
  geos_test_program(test_mailnet
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color mailhub mailpop3 mailsmtp mailtest
                          lnkdrv)
  geos_add_test(library.mailnet test_mailnet)
endif()

# the Breadbox mail library (Library/dil/bbxmail) against the same servers
if(TARGET geode_bbxmlib AND TARGET geode_tcpip AND TARGET geode_bbxmtest)
  geos_test_program(test_bbxmlib
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color bbxmlib bbxmtest lnkdrv)
  geos_add_test(library.bbxmlib test_bbxmlib)
endif()

# Crossword's engine (Appl/Games/CWord): a puzzle read from a source
# document the test builds, called through the entries of cword.geo
# (Port32/ABI.md 13dj)
# the profile point library (Library/ProfPnt): profpnt.log by its routines
# (Port32/ABI.md 13fq)
if(TARGET geode_profpnt)
  geos_test_program(test_profpnt EMBED profpnt ansic math ui)
  geos_add_test(library.profpnt test_profpnt)
endif()
# the hash library (Library/Hash): the string hash, the mini heap and the
# hash table, called through the entries of hash.geo (Port32/ABI.md 13fp)
if(TARGET geode_hash)
  geos_test_program(test_hash EMBED hash ansic math ui)
  geos_add_test(library.hash test_hash)
endif()
# the Internet message library (Library/Breadbox/INetMsg): the attachment
# encoder and the automatic decoder (Port32/ABI.md 13dq)
if(TARGET geode_inetmsg)
  geos_test_program(test_inetmsg EMBED inetmsg extui ansic math ui)
  geos_add_test(library.inetmsg test_inetmsg)
endif()
# the HTTP cookie library (Port32/ABI.md 13du): headers parsed, the cookies for
# a request found, written to cookies.txt and read again
if(TARGET geode_cookies)
  geos_test_program(test_cookies EMBED cookies netutils ansic math ui)
  geos_add_test(library.cookies test_cookies)
endif()

# the sample puzzles of the product (Installed/ProductFiles) as embedded data
set(cwsamples ${PROJECT_SOURCE_DIR}/Installed/ProductFiles/Build/Common/Appl/Data/Crossword)
foreach(s sample_c crossw_r housewor minced_w)
  geos_test_embed(${s} ${cwsamples}/${s}.000 ${s}_data)
endforeach()
geos_test_program(test_cword_engine
                  EMBED cwordeng ansic math ui compress sample_c crossw_r housewor minced_w)
geos_add_test(library.cword.engine test_cword_engine)

# the URL drivers of the Breadbox browser (Library/Breadbox/UrlDrv): the FTP
# driver through its entries against a small server (Port32/ABI.md 13dr)
if(TARGET geode_wmg3ftp AND TARGET geode_tcpip AND TARGET geode_html4par)
  geos_test_program(test_urldrv_ftp
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color styles ruler text extgraph html4par wmg3ftp lnkdrv)
  geos_add_test(library.urldrv.ftp test_urldrv_ftp)
endif()
# the HTTP URL driver (wmg3http, Port32/ABI.md 13du, https with the ssl library: 13el)
# against an in-test HTTP server: a page, the cookie the server
# sets sent with the next request (the cookies library), a chunked body, a
# redirect, a page that is not there, an https page (TLS 1.0 server of the
# test), a refused connection
if(TARGET geode_wmg3http AND TARGET geode_cookies AND TARGET geode_tcpip AND
   TARGET geode_ssl)
  geos_test_program(test_urldrv_http
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color styles ruler text cookies wmg3http ssl lnkdrv)
  geos_add_test(library.urldrv.http test_urldrv_http)
endif()

# the book reader library (Library/ConView): the context controller in an
# application
geos_test_program(test_conview
                  EMBED ui motif hostvid vidmem styles text ruler color
                        ansic math compress spool conview cvobj berkeley
                  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                           ${GEOS_TESTS_SRC}/Geode)
geos_add_test(library.conview test_conview DISPLAY)

# the navigation library (Library/Navigate): its controller in an application
if(TARGET geode_navigate AND TARGET geode_navtest)
  geos_test_program(test_navigate
                    EMBED ui motif hostvid vidmem styles text ruler color
                          ansic math navigate navtest berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                             ${GEOS_TESTS_SRC}/Geode)
  geos_add_test(library.navigate test_navigate DISPLAY)
endif()

# the hyperlink library (Library/Hyperlink): its two controllers in an
# application, their output a text
if(TARGET geode_hyprlnk AND TARGET geode_hyptest)
  geos_test_program(test_hyperlink
                    EMBED ui motif hostvid vidmem styles text ruler color
                          ansic math hyprlnk hyptest berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal
                             ${GEOS_TESTS_SRC}/Geode)
  geos_add_test(library.hyperlink test_hyperlink DISPLAY)
endif()

# the WebP library (Library/WebpLib, Port32/ABI.md 13ec): the lossy images
# of Library/WebpLib/tests/images (embedded) decoded row by row, against the
# CRC-32 of the reference pixels libwebp made
if(TARGET geode_webplib)
  set(_webpimg ${PROJECT_SOURCE_DIR}/Library/WebpLib/tests/images)
  set(_webpembed)
  file(GLOB _webpfiles ${_webpimg}/*.webp)
  foreach(_f ${_webpfiles})
    get_filename_component(_n ${_f} NAME_WE)
    string(REPLACE "-" "_" _s ${_n})
    geos_test_embed(webpimg_${_s} ${_f} img_${_s})
    list(APPEND _webpembed webpimg_${_s})
  endforeach()
  geos_test_program(test_webplib EMBED webplib ui impex dib ansic math vidmem ${_webpembed})
  geos_add_test(library.webplib test_webplib)

  # the translation library over it (Library/Trans/Graphics/Bitmap/Webp,
  # Port32/ABI.md 13ew): the same images imported through impex's routines
  if(TARGET geode_webp)
    geos_test_program(test_webp EMBED webp webplib ui impex dib ansic math vidmem ${_webpembed})
    geos_add_test(library.webp test_webp)
  endif()
endif()

# the meta drawing layer (Library/Breadbox/Meta): its commands, and the HPGL
# and CGM converters, into a gstring read back element by element
if(TARGET geode_meta)
  geos_test_program(test_meta EMBED ui ruler styles color text spline bitmap
                    grobj math ansic meta berkeley vidmem)
  geos_add_test(library.meta test_meta)
endif()

# the SSL library (Library/SSL, SSLeay 0.9.0b): known answer tests of its
# crypto code (MD5, SHA-1, RC4, RSA, the X.509 parser)
if(TARGET geode_ssl)
  geos_test_program(test_ssl EMBED ansic math color ui config netutils socket ssl)
  geos_add_test(library.ssl test_ssl)
endif()

# the TLS client of the SSL library against a TLS 1.0 server of the test over
# the loopback domain of the socket library (the handshake, the keys, the
# Finished messages, an HTTP request over the encrypted connection)
if(TARGET geode_ssl AND TARGET geode_loopback)
  geos_test_program(test_ssltls EMBED ansic math color ui config netutils
                    socket loopback ssl)
  geos_add_test(library.ssl.tls test_ssltls)
endif()

# the V-Convert translation library (Library/Breadbox/Impex/VCImpex): the
# format table and TR_IMPORT of a plotter file and a metafile
if(TARGET geode_vcimpex)
  geos_test_program(test_vcimpex EMBED ui ruler styles color text spline bitmap
                    grobj math ansic meta impex vcimpex berkeley vidmem)
  geos_add_test(library.vcimpex test_vcimpex)
endif()

# the CSV translation library (Library/Trans/Database/CSV, Port32/ABI.md
# 13ex) on ssmeta and impex: a comma separated file into a spreadsheet
# transfer item (cells, number fields, the field infos, a map of the
# fields) and back, the bytes of the files against files written out by hand
if(TARGET geode_csv)
  geos_test_program(test_csv EMBED csv ssmeta ui impex dib ansic math vidmem)
  geos_add_test(library.csv test_csv)
  set_source_files_properties(test_csv.c PROPERTIES
                              COMPILE_OPTIONS -fno-builtin)
endif()

# the dBase III translation library (Library/Trans/Database/DBase3,
# Port32/ABI.md 13ex) on ssmeta and impex: a dBase III file written out
# by hand into a spreadsheet transfer item and back
if(TARGET geode_dbase3)
  geos_test_program(test_dbase3 EMBED dbase3 ssmeta ui impex dib ansic math vidmem)
  geos_add_test(library.dbase3 test_dbase3)
  set_source_files_properties(test_dbase3.c PROPERTIES
                              COMPILE_OPTIONS -fno-builtin)
endif()

# the dBase IV translation library (Library/Trans/Database/DBase4,
# Port32/ABI.md 13ex): the same on a dBase IV file (float fields, MDX)
if(TARGET geode_dbase4)
  geos_test_program(test_dbase4 EMBED dbase4 ssmeta ui impex dib ansic math vidmem)
  geos_add_test(library.dbase4 test_dbase4)
  set_source_files_properties(test_dbase4.c PROPERTIES
                              COMPILE_OPTIONS -fno-builtin)
endif()

# the Windows metafile library (Library/Trans/Graphics/Vector/Wmf,
# Port32/ABI.md 13ez): a WMF file into a graphics string through impex's
# routine for metafile libraries
if(TARGET geode_wmf)
  geos_test_program(test_wmf EMBED wmf dib ui impex ansic math vidmem)
  geos_add_test(library.wmf test_wmf)
endif()

# the Lotus 1-2-3 translation library (Library/Trans/SSheet/Lotus123,
# Port32/ABI.md 13ey) on ssmeta and impex: a Lotus file written out by hand
# into a spreadsheet transfer item and back, the formulas in both
# directions, the bytes of the export against bytes written out by hand
if(TARGET geode_lot123ss)
  geos_test_program(test_lotus123 EMBED lot123ss ssmeta ui impex dib ansic math vidmem)
  geos_add_test(library.lotus123 test_lotus123)
  set_source_files_properties(test_lotus123.c PROPERTIES
                              COMPILE_OPTIONS -fno-builtin)
endif()

# The Gopher library (Library/Gopher): a GopherSocketClass object listens,
# the test connects as the server and sends a directory (ABI.md 13fl)
if(TARGET geode_gopher AND TARGET geode_tcpip AND TARGET geode_gophtest)
  geos_test_program(test_gopher
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color streamc gopher gophtest lnkdrv)
  geos_add_test(library.gopher test_gopher)
endif()

# the Gopher client (Appl/GClient, Port32/ABI.md 13fn) started by the UI
if(TARGET geode_gclient AND TARGET geode_tcpip)
  geos_test_program(test_gclient
                    EMBED ui motif hostvid vidmem styles text ruler color
                          ansic math streamc netutils socket tcpip resolver accpnt
                          config lnkdrv gopher navigate
                          gclient berkeley
                    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(app.gclient test_gclient DISPLAY)
endif()

# the DHCP library (Library/DHCP, Port32/ABI.md 13fo) over the mirror link:
# a DHCP server thread answers the request of DHCPConfigure
if(TARGET geode_dhcp AND TARGET geode_tcpip AND TARGET geode_dhtest)
  geos_test_program(test_dhcpcfg
                    EMBED socket netutils tcpip resolver accpnt ansic math ui
                          config color dhcp dhtest lnkdrv)
  geos_add_test(library.dhcpcfg test_dhcpcfg)
endif()

# the net library (Library/Net) with a test network driver (Tests/Geode/ntdrv)
# and the Standalone driver (Driver/Net/Standalone): the entries, the
# user, server, semaphore, messaging, print, property, text message and
# volume functions, the Standalone domain and a domain with no driver
# (Port32/ABI.md 13fx)
if(TARGET geode_net AND TARGET geode_ntdrv AND TARGET geode_standalone)
  geos_test_program(test_net EMBED net ntdrv standalone ansic math ui)
  geos_add_test(library.net test_net)
endif()

# the Mailbox library's driver map (Library/Mailbox/DMap, ABI 13fy): two
# mailbox drivers (Tests/Geode/dmdrv1, dmdrv2); the library's C file is
# built into the test, as the geode links only when all parts are done
if(TARGET geode_dmdrv1 AND TARGET geode_dmdrv2)
  geos_test_program(test_mbdmap
                    SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                    INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                    EMBED dmdrv1 dmdrv2)
  geos_add_test(library.mailbox.dmap test_mbdmap)
endif()

# the Mailbox library's admin file (Library/Mailbox/Admin, ABI 13fz): the
# parts above it are interim stubs until they are ported
geos_test_program(test_mbadmin
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/UI/uiNoApp.c ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/outboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/mediaInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_add_test(library.mailbox.admin test_mbadmin)

# the Mailbox library's VM store (Library/Mailbox/VMStore, ABI 13ga)
geos_test_program(test_mbvmstore
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/UI/uiNoApp.c ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/outboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/mediaInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_add_test(library.mailbox.vmstore test_mbvmstore)

# the Mailbox library's DBQ (Library/Mailbox/DBQ, ABI 13gb)
geos_test_program(test_mbdbq
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_add_test(library.mailbox.dbq test_mbdbq)

# the Mailbox library's utilities that need no UI (Library/Mailbox/Utils,
# ABI 13gc)
if(TARGET geode_dmdrv1 AND TARGET geode_dmdrv3)
  geos_test_program(test_mbutils
                    SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/UI/uiNoApp.c ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiInterim.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/outboxInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/mediaInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                    INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                    EMBED dmdrv1 dmdrv3)
  geos_add_test(library.mailbox.utils test_mbutils)
endif()

# the Mailbox library's messages (Library/Mailbox/Message, ABI 13gd)
if(TARGET geode_dmbody AND TARGET geode_dmtrans)
  geos_test_program(test_mbmessage
                    SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/UI/uiNoApp.c ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiInterim.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxMedia.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxNotify.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxReason.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxRegister.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxThread.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmitQ.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiProgressInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxUtils.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaTransport.c
                    INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                    EMBED dmbody dmtrans)
  geos_add_test(library.mailbox.message test_mbmessage)
endif()

# the Mailbox library's media status (Library/Mailbox/Media, ABI 13ge)
geos_test_program(test_mbmedia
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/UI/uiNoApp.c ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/outboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/mediaInterim.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_add_test(library.mailbox.media test_mbmedia)

# the Mailbox library's Main (Library/Mailbox/Main, ABI 13gf): the table of
# the transmit and receive threads, the client threads of the library
# entry, the notifications of the system through the hooks (the queue to
# the process is the test's: the process class is of the geode)
geos_test_program(test_mbmain
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/outboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/mediaInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainLibrary.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainNotify.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_add_test(library.mailbox.main test_mbmain)

# the Mailbox library's Inbox (Library/Mailbox/Inbox, ABI 13gh): the token
# array, messages by priority, acknowledge, retarget, the notifications of
# the system, a thread that fetches through a transport driver; what goes
# to the application object and the process is the test's
geos_test_program(test_mbinbox
                  SOURCES ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxMedia.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxNotify.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxReason.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxRegister.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxThread.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmitQ.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiProgressInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaTransport.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxAppToken.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxFetch.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxRegister.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                  EMBED dmbody dmtrans)
geos_add_test(library.mailbox.inbox test_mbinbox)

# the Mailbox library's Outbox (Library/Mailbox/Outbox, ABI 13gi): the
# addresses, the media block, the reasons, the marks, the repair; the
# application object is the test's
geos_test_program(test_mboutbox
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxMedia.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxNotify.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxReason.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxThread.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmitQ.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiProgressInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaTransport.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                  EMBED dmbody dmtrans)
geos_add_test(library.mailbox.outbox test_mboutbox)

# the Mailbox library's transmit thread (Library/Mailbox/Outbox/outboxTransmit*.c,
# ABI 13gj): messages through the mock transport driver dmtrans, what goes
# wrong, the queue; the application object is the test's
geos_test_program(test_mbtransmit
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiProgressInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxMedia.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxNotify.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxReason.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxThread.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmitQ.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaTransport.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                  EMBED dmbody dmtrans)
geos_add_test(library.mailbox.transmit test_mbtransmit)

# the Mailbox library's transport map (Library/Mailbox/Media/mediaTransport.c,
# ABI 13gk): which transports use a medium, asked of dmtrans
geos_test_program(test_mbmedtrans
                  SOURCES ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/inboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/outboxInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaTransport.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                  EMBED dmbody dmtrans)
geos_add_test(library.mailbox.mediatransport test_mbmedtrans)

# the File Data Driver (Driver/Mailbox/Data/FileDD, ABI 13gl), loaded with the
# mailbox library it imports from
if(TARGET geode_filedd AND TARGET geode_mailbox)
  geos_test_program(test_mbfiledd
                    INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                            ${PROJECT_SOURCE_DIR}/Driver/Mailbox/Data/FileDD
                    EMBED mailbox spool filedd ansic math ui)
  geos_add_test(library.mailbox.filedd test_mbfiledd)
endif()

# the VM Tree Data Driver (Driver/Mailbox/Data/VMTree, ABI 13gm), loaded with
# the mailbox library it imports from
if(TARGET geode_vmtree AND TARGET geode_mbtlib)
  geos_test_program(test_mbvmtree
                    INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                            ${PROJECT_SOURCE_DIR}/Driver/Mailbox/Data/VMTree
                    EMBED mbtlib vmtree ansic math ui)
  geos_add_test(library.mailbox.vmtree test_mbvmtree)
endif()

# the transmission windows (Inbox/inboxTransWin.c, Outbox/outboxTransWin.c, ABI 13go)
geos_test_program(test_mbtranswin
                  SOURCES ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiStringsInterim.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DMap/dmap.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsGlobal.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Utils/utilsC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Admin/adminFix.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/VMStore/vmstoreCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqCode.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/DBQ/dbqEC.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageInfo.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Message/messageRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxInit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxMedia.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxNotify.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxReason.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxRegister.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxThread.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmit.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransmitQ.c
                            ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles/uiProgressInterim.c
                            ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxUtils.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaStatus.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Media/mediaTransport.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Main/mainThread.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxAppToken.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxFetch.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxInit.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxRegister.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Inbox/inboxTransWin.c
                          ${PROJECT_SOURCE_DIR}/Library/Mailbox/Outbox/outboxTransWin.c
                  INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                  EMBED dmbody dmtrans)
geos_add_test(library.mailbox.transwin test_mbtranswin)
# the IrLMP library (Library/Irlmp): the IR object database so far
# (Port32/ABI.md 13hz)
if(TARGET geode_irlmp)
  geos_test_program(test_irlmp EMBED irlmp netutils ansic math ui)
  geos_add_test(library.irlmp test_irlmp)
  if(TARGET geode_irlap AND GEOS_HOST STREQUAL "linux")
    geos_test_program(test_irlmpstack EMBED irlmp irlap netutils ansic math ui config color stream serial
                      INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Socket/IRLAP)
    geos_add_test(library.irlmp.stack test_irlmpstack)
  endif()
endif()

# (these two talk to a pty: Linux hosts only)
# the IRLAP driver's wire layer and event dispatch (Port32/ABI.md 13ig)
if(TARGET geode_irlap AND GEOS_HOST STREQUAL "linux")
  geos_test_program(test_irlap EMBED netutils irlap ansic math ui config color stream serial
                    INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Socket/IRLAP)
  geos_add_test(library.irlap test_irlap)
endif()

# the IR port driver (Driver/Stream/IRPort, Port32/ABI.md 13ii): a port by
# discovery and IAS over the IrLMP library on a pseudo terminal (Linux hosts
# only)
if(TARGET geode_irport AND TARGET geode_irlmp AND TARGET geode_irlap
   AND GEOS_HOST STREQUAL "linux")
  geos_test_program(test_irport EMBED irport irlmp irlap netutils ansic math ui config color stream serial
                    INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Socket/IRLAP)
  geos_add_test(driver.irport test_irport)
endif()

# the IrCOMM driver (Driver/Stream/IrCOMM, Port32/ABI.md 13ii): a serial
# port over TinyTP on the IrLMP library and a pseudo terminal (Linux hosts
# only)
if(TARGET geode_ircomm AND TARGET geode_irlmp AND TARGET geode_irlap
   AND GEOS_HOST STREQUAL "linux")
  geos_test_program(test_ircomm EMBED ircomm irlmp irlap netutils ansic math ui config color stream serial
                    INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Socket/IRLAP)
  geos_add_test(driver.ircomm test_ircomm)
endif()
