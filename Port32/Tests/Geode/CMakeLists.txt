# The geodes the tests load, and the SDK samples.
if(NOT GEOS_HAVE_GOC)
  return()
endif()
# a geode of plain C, for ghal_module (../Ghal)
geos_geode(testgeode testgeode.c)
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The SDK_C samples of goc_sdk.txt must keep building through goc -cg,
# each as a geode in the module format of the host (ELF, DXE3 on dos32;
# cmake/GeosGeode.cmake).  Their imports are resolved only when a kernel
# loads them; test geode.hello does that for Hello.  Only errors count
# here; the samples are old code with many harmless warnings.
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/goc_sdk.txt _samples REGEX "^[^#]")
set(_sdk_geodes)
foreach(_s IN LISTS _samples)
  string(REPLACE "/" "_" _n ${_s})
  set(_dir ${PROJECT_SOURCE_DIR}/Appl/SDK_C/${_s})
  file(GLOB _gp ${_dir}/*.gp)
  file(GLOB _gocs ${_dir}/*.goc)
  if(_s STREQUAL "Benoit")
    # one application in sub directories (Main, UI, Document)
    file(GLOB_RECURSE _gocs ${_dir}/*.goc)
  endif()
  list(GET _gp 0 _gp)
  if(_s STREQUAL "GCNComm/Server")
    # its permanent name "server" is IACP/Server's too: the geode of the
    # sample under another name (a copy of its .gp in the build tree)
    file(READ ${_gp} _gptext)
    string(REGEX REPLACE "name[ \t]+server\\.app" "name     gcnsrv.app" _gptext "${_gptext}")
    set(_gp ${CMAKE_CURRENT_BINARY_DIR}/gcnsrv.gp)
    file(WRITE ${_gp} "${_gptext}")
  endif()
  geos_geode(sdk_${_n} GP ${_gp} GOC ${_gocs} INCLUDES ${_dir} OPTIONS -w)
  list(APPEND _sdk_geodes geode_sdk_${_n})
endforeach()
add_custom_target(goc_sdk DEPENDS ${_sdk_geodes})

# a real geode loaded and checked: Hello (no kernel yet: dummy imports)
geos_test_embed(sdk_Hello ${sdk_Hello_GEO} hello_geode)
geos_test_program(test_geode_hello SOURCES geode_hello_check.c LIBS ghal
                  EMBED sdk_Hello)
set_source_files_properties(geode_hello_check.c PROPERTIES
  COMPILE_DEFINITIONS GEOS_PORT32
  INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/CInclude")
geos_add_test(geode.hello test_geode_hello)

# for the kernel's loader (kernel.geode, kernel.boot): the process kgapp,
# its library kglib and a driver
geos_geode(kglib GP kglib.gp GOC kglib.goc)
geos_geode(kgapp GP kgapp.gp GOC kgapp.goc)
geos_geode(kgdrv kgdrv.c GP kgdrv.gp)
# for the sound library's test: a sound driver that logs what it is told
geos_geode(tsnddrv tsnddrv.c GP tsnddrv.gp PROTOCOL 3.0)
# for the TCP/IP driver's test: a link driver that mirrors, loses and cuts packets
geos_geode(lnkdrv lnkdrv.c GP lnkdrv.gp PROTOCOL 7.2
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/NetUtils)
# for the ftplib test: a process with an FtpClass object
if(TARGET geode_ftplib)
  geos_geode(ftptest GP ftptest.gp GOC ftptest.goc)
endif()
# for the resolver's test: a socket data driver with an openable medium
# for the net library's test: a network driver, the domain TESTNET
if(TARGET geode_net)
  geos_geode(ntdrv ntdrv.c GP ntdrv.gp)
  geos_geode_depends(ntdrv geode_net)
endif()
geos_geode(dnsdrv dnsdrv.c GP dnsdrv.gp PROTOCOL 7.2
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/NetUtils)

# for the tests of the libraries (../Library)
# the visual classes in a window
geos_geode(uivis GP uivis.gp GOC uivis.goc)
# text objects off the screen
geos_geode(textobj GP textobj.gp GOC textobj.goc)
# rulers drawn into bitmaps
geos_geode(rulerobj GP rulerobj.gp GOC rulerobj.goc)
geos_geode(gamobj GP gamobj.gp GOC gamobj.goc)
geos_geode(cvobj GP cvobj.gp GOC cvobj.goc)
if(TARGET geode_navigate)
  geos_geode(navtest GP navtest.gp GOC navtest.goc)
endif()
if(TARGET geode_hyprlnk)
  geos_geode(hyptest GP hyptest.gp GOC hyptest.goc)
endif()
geos_geode(cardobj GP cardobj.gp GOC cardobj.goc)
# splines in a VM file, drawn into bitmaps
geos_geode(splineobj GP splineobj.gp GOC splineobj.goc)
# VisBitmaps in a VM file, edited with the tools, drawn into bitmaps
geos_geode(bitmapobj GP bitmapobj.gp GOC bitmapobj.goc)
# a GrObjBody and its attribute manager in a VM file, drawn into bitmaps
geos_geode(grobjobj GP grobjobj.gp GOC grobjobj.goc)
# a ChartBody and its attribute manager in a VM file, charts drawn into
# bitmaps (looks into the chart objects through Library/Chart's header)
geos_geode(chartobj GP chartobj.gp GOC chartobj.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Chart)
# a spreadsheet object with its rulers and chart body in a VM file, as
# GeoCalc's document (looks into the cells through Library/Spreadsheet's
# header)
geos_geode(ssheetobj GP ssheetobj.gp GOC ssheetobj.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Spreadsheet)
# the driver of app.geocalc: GeoCalc's objects by the resource and chunk
# constants of its build directory, its messages by its header
if(TARGET geode_geocalc)
  geos_geode(gctest GP gctest.gp GOC gctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoCalc
                      ${CMAKE_BINARY_DIR}/Appl/GeoCalc/goc/geocalc32)
  geos_geode_depends(gctest geode_geocalc)
endif()
# the driver of app.geodraw, as gctest GeoCalc's
if(TARGET geode_draw)
  geos_geode(gdtest GP gdtest.gp GOC gdtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoDraw
                      ${CMAKE_BINARY_DIR}/Appl/GeoDraw/goc/draw32)
  geos_geode_depends(gdtest geode_draw)
endif()
# the driver of app.geowrite, as gdtest GeoDraw's
if(TARGET geode_write)
  geos_geode(gwtest GP gwtest.gp GOC gwtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoWrite
                      ${CMAKE_BINARY_DIR}/Appl/GeoWrite/goc/write32)
  geos_geode_depends(gwtest geode_write)
endif()
# the driver of app.bindery, as gwtest GeoWrite's
if(TARGET geode_bindery)
  geos_geode(bytest GP bytest.gp GOC bytest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Bindery
                      ${CMAKE_BINARY_DIR}/Appl/Bindery/goc/bindery32)
  geos_geode_depends(bytest geode_bindery)
endif()
# the driver of app.tlounge (with the IRC server it talks to)
if(TARGET geode_tlounge)
  geos_geode(irctest GP irctest.gp GOC irctest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/EduApps/TLounge/goc/TLOUNGE)
  geos_geode_depends(irctest geode_tlounge)
endif()
# the driver of app.bbxbrow.http (with the HTTP server it talks to)
if(TARGET geode_bbxbrow)
  geos_geode(bbxtest GP bbxtest.gp GOC bbxtest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Breadbox/BbxBrow/goc/bbxbrow)
  geos_geode_depends(bbxtest geode_bbxbrow)
endif()
# the driver of app.graphvwr (opens picture files through the document group)
if(TARGET geode_graphvwr)
  geos_geode(gvtest GP gvtest.gp GOC gvtest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Breadbox/Graphvwr/goc/graphvwr)
  geos_geode_depends(gvtest geode_graphvwr)
endif()
# the driver of app.wordmat (the Word Matcher)
if(TARGET geode_wordmat)
  geos_geode(wmtest GP wmtest.gp GOC wmtest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/WordMat/goc/wordmat)
  geos_geode_depends(wmtest geode_wordmat)
endif()
# the driver of app.ftpc.server (with the FTP server it talks to)
if(TARGET geode_ftpc AND TARGET geode_sitelist)
  geos_geode(ftpctest GP ftpctest.gp GOC ftpctest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Breadbox/ftpc/goc/ftpc
                      ${CMAKE_BINARY_DIR}/Library/Breadbox/sitelist/goc/sitelist)
  geos_geode_depends(ftpctest geode_ftpc)
  geos_geode_depends(ftpctest geode_sitelist)
endif()
# the driver of app.newsread.nntp (with the NNTP server it talks to)
if(TARGET geode_newsread)
  geos_geode(newstest GP newstest.gp GOC newstest.goc
             GOC_DEFINES PRODUCT_GPC GPC_ONLY
             DEFINITIONS PRODUCT_GPC GPC_ONLY
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Breadbox/NewsRead
                      ${PROJECT_SOURCE_DIR}/Appl/Breadbox/NewsRead/Main
                      ${PROJECT_SOURCE_DIR}/Appl/Breadbox/NewsRead/UI
                      ${PROJECT_SOURCE_DIR}/Appl/Breadbox/NewsRead/Process
                      ${PROJECT_SOURCE_DIR}/Appl/Breadbox/NewsRead/Sockets
                      ${PROJECT_SOURCE_DIR}/Appl/Breadbox/NewsRead/UIClass
                      ${CMAKE_BINARY_DIR}/Appl/Breadbox/NewsRead/goc/newsread)
  geos_geode_depends(newstest geode_newsread)
endif()
# the driver of app.scrapbook, as gwtest GeoWrite's
if(TARGET geode_scrapbk)
  geos_geode(sbtest GP sbtest.gp GOC sbtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/ScrapBk
                      ${CMAKE_BINARY_DIR}/Appl/ScrapBk/goc/scrapbk32)
  geos_geode_depends(sbtest geode_scrapbk)
endif()
# the driver of app.slides, as sbtest: the Slide Show (Appl/Slides)
if(TARGET geode_slides)
  geos_geode(sltest GP sltest.gp GOC sltest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Slides
                      ${CMAKE_BINARY_DIR}/Appl/Slides/goc/slides32)
  geos_geode_depends(sltest geode_slides)
endif()
# the driver of app.geodex, as sbtest the Scrapbook's
if(TARGET geode_geodex)
  geos_geode(dextest GP dextest.gp GOC dextest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoDex
                      ${CMAKE_BINARY_DIR}/Appl/GeoDex/goc/geodex32)
  geos_geode_depends(dextest geode_geodex)
endif()
# the driver of app.cdex, a copy of dextest for the CAddress Book
if(TARGET geode_cdex)
  geos_geode(cdextest GP cdextest.gp GOC cdextest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/CDex
                      ${CMAKE_BINARY_DIR}/Appl/CDex/goc/cdex32)
  geos_geode_depends(cdextest geode_cdex)
endif()
# the driver of app.calendar, as dextest GeoDex's
if(TARGET geode_geoplan)
  geos_geode(caltest GP caltest.gp GOC caltest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Calendar
                      ${CMAKE_BINARY_DIR}/Appl/Calendar/goc/calendar32)
  geos_geode_depends(caltest geode_geoplan)
endif()
# the driver of app.tedit, as caltest Calendar's
if(TARGET geode_tedit)
  geos_geode(tetest GP tetest.gp GOC tetest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/TEdit
                      ${CMAKE_BINARY_DIR}/Appl/TEdit/goc/tedit32)
  geos_geode_depends(tetest geode_tedit)
endif()
# the driver of app.clock, as tetest the Text File Editor's
if(TARGET geode_clock)
  geos_geode(clktest GP clktest.gp GOC clktest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Clock
                      ${CMAKE_BINARY_DIR}/Appl/Clock/goc/clock32)
  geos_geode_depends(clktest geode_clock)
endif()
# the driver of app.term, as clktest the Clock's
if(TARGET geode_term)
  geos_geode(termtest GP termtest.gp GOC termtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Term
                      ${CMAKE_BINARY_DIR}/Appl/Term/goc/term32)
  geos_geode_depends(termtest geode_term)
endif()
# the driver of app.bigcalc, as tetest the Text File Editor's
if(TARGET geode_bigcalc)
  geos_geode(bctest GP bctest.gp GOC bctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/BigCalc
                      ${CMAKE_BINARY_DIR}/Appl/BigCalc/goc/bigcalc32)
  geos_geode_depends(bctest geode_bigcalc)
endif()
# the driver of app.kerr (the Kernel Error Tester, Appl/Test/KernelErrorTest)
if(TARGET geode_kerr)
  geos_geode(kerrtest GP kerrtest.gp GOC kerrtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Test/KernelErrorTest
                      ${CMAKE_BINARY_DIR}/Appl/Test/KernelErrorTest/goc/kerr32)
  geos_geode_depends(kerrtest geode_kerr)
endif()
# the driver of app.calcui, as bctest the BigCalc one
if(TARGET geode_calc)
  geos_geode(calctest GP calctest.gp GOC calctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Calc
                      ${CMAKE_BINARY_DIR}/Appl/Calc/goc/calc32)
  geos_geode_depends(calctest geode_calc)
endif()
# the driver of app.charm, as tetest the Text File Editor's
if(TARGET geode_charm)
  geos_geode(chtest GP chtest.gp GOC chtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Charm
                      ${CMAKE_BINARY_DIR}/Appl/Charm/goc/charm32)
  geos_geode_depends(chtest geode_charm)
endif()
# the driver of app.banner, as tetest the Text File Editor's
if(TARGET geode_banner)
  geos_geode(bntest GP bntest.gp GOC bntest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Banner
                      ${CMAKE_BINARY_DIR}/Appl/Banner/goc/banner32)
  geos_geode_depends(bntest geode_banner)
endif()
# the driver of app.perf, as tetest the Text File Editor's
if(TARGET geode_perf)
  geos_geode(pftest GP pftest.gp GOC pftest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Perf
                      ${CMAKE_BINARY_DIR}/Appl/Perf/goc/perf32)
  geos_geode_depends(pftest geode_perf)
endif()
# the driver of app.dump, as tetest the Text File Editor's
if(TARGET geode_dump)
  geos_geode(dmptest GP dmptest.gp GOC dmptest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Dump
                      ${CMAKE_BINARY_DIR}/Appl/Dump/goc/dump32)
  geos_geode_depends(dmptest geode_dump)
endif()
# the driver of app.geomanager, as gdtest GeoDraw's
if(TARGET geode_manager)
  geos_geode(gmtest GP gmtest.gp GOC gmtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/FileMgrs2/CommonDesktop
                      ${CMAKE_BINARY_DIR}/Appl/FileMgrs2/GeoManager/goc/manager32)
  geos_geode_depends(gmtest geode_manager)
endif()
# the application of runtree.boot, started beside GeoCalc from the run tree
geos_geode(rtcheck GP rtcheck.gp GOC rtcheck.goc)
# the ink database of the pen library in a VM file
geos_geode(inkdbobj GP inkdbobj.gp GOC inkdbobj.goc)
# the application of library.config: Pref objects, a PrefTimeDateControl
geos_geode(cfgtest GP cfgtest.gp GOC cfgtest.goc)
geos_geode(apuitest GP apuitest.gp GOC apuitest.goc)
# the application of library.pref.<module>: a preference module of
# SYSTEM/PREF loaded as PrefMgr does (video, mouse, lights out, computer,
# background)
geos_geode(pfmbtest GP pfmbtest.gp GOC pfmbtest.goc)
# the saver of library.saver: a SaverApplicationClass that draws with the
# saver library's helpers (SYSTEM/SAVERS, token "SSAV")
geos_geode(svtest GP svtest.gp GOC svtest.goc)
# the driver of library.saver.<name>: watches a screen saver of
# Appl/Saver, saves and wakes the screen, builds its options module
geos_geode(svdrv GP svdrv.gp GOC svdrv.goc)
# the flow object between the input manager and two geodes
geos_geode(uiflow GP uiflow.gp GOC uiflow.goc)
# the generic classes, built by a specific UI library of the test
geos_geode(tspui GP tspui.gp GOC tspui.goc PROTOCOL 727.0)
geos_geode(uigen GP uigen.gp GOC uigen.goc)
# the system, screen and field classes
geos_geode(uisys GP uisys.gp GOC uisys.goc)
# an application's life: GenProcessClass, GenApplicationClass
geos_geode(uahost GP uahost.gp GOC uahost.goc)
geos_geode(uiapp GP uiapp.gp GOC uiapp.goc)
# the servers of the IACP launches of Crossword (a real file of the token
# each: the Word Matcher's, a Web Browser's)
geos_geode(glbisrv GP glbisrv.gp GOC iacpsrv.goc)
geos_geode(uaspace GP uaspace.gp GOC uaspace.goc)
# the token database
geos_geode(uitoken GP uitoken.gp GOC uitoken.goc)
geos_geode(shtest GP shtest.gp GOC shtest.goc)
# Motif: the system, a screen and a field
geos_geode(uimotif GP uimotif.gp GOC uimotif.goc)
# the application of "[ui] execOnStartup", with a document window
# (the "summons" variant: the SpoolSummons' messages and the spooler's
# resource numbers; the spooler first, which writes them)
geos_geode(uiboot GP uiboot.gp GOC uiboot.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Spool/UI
                    ${PROJECT_SOURCE_DIR}/Library/Spool
                    ${CMAKE_BINARY_DIR}/Library/Spool/goc/spool32)
if(TARGET geode_spool)
  geos_geode_depends(uiboot geode_spool)
endif()
# the application of library.impex: an import and an export controller
# (the impex library's private classes: Library/Impex)
geos_geode(impexobj GP impexobj.gp GOC impexobj.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Impex)
# the handwriting library of "[ui] hwr" in library.ui.boot.hwr
geos_geode(thwr thwr.c GP thwr.gp REV thwr.rev)
# the parallel and serial port driver of library.spool.ports
geos_geode(tport tport.c GP tport.gp)
# the application of library.pref.intl and .font: the International and
# Fonts modules of SYSTEM/PREF loaded as PrefMgr does, their dialogs
# worked
geos_geode(pmctest GP pmctest.gp GOC pmctest.goc)
# the application of library.pref.configui: the Configure UI module of
# SYSTEM/PREF loaded as PrefMgr does, its dialog worked
geos_geode(cfuitest GP cfuitest.gp GOC cfuitest.goc)
# the application of app.cgtest: the C gadgets of Library/CGadget
geos_geode(cgtest GP cgtest.gp GOC cgtest.goc)
# the application of app.wwtest: the Word 8 translation library
geos_geode(wwtest GP wwtest.gp GOC wwtest.goc)
if(TARGET geode_winword8)
  geos_geode_depends(wwtest geode_winword8)
endif()
# the application of app.hstest: the HotSpot library with its grobj/spline/text
geos_geode(hstest GP hstest.gp GOC hstest.goc)
# the application of app.sbutest: the Startbar utilities
geos_geode(sbutest GP sbutest.gp GOC sbutest.goc)
if(TARGET geode_sbarutil)
  geos_geode_depends(sbutest geode_sbarutil)
endif()
# the application of app.mktest: easyarr and plugcol (Meyer K.)
geos_geode(mktest GP mktest.gp GOC mktest.goc)
if(TARGET geode_plugcol AND TARGET geode_easyarr)
  geos_geode_depends(mktest geode_plugcol)
  geos_geode_depends(mktest geode_easyarr)
endif()
if(TARGET geode_hotspot)
  geos_geode_depends(hstest geode_hotspot)
endif()
if(TARGET geode_cgadget)
  geos_geode_depends(cgtest geode_cgadget)
endif()
# the application of app.h4ptest: a small HTML document through the HTML 4
# parse library (Library/Breadbox/Html4Par)
if(TARGET geode_html4par)
  geos_geode(h4ptest GP h4ptest.gp GOC h4ptest.goc)
  geos_geode_depends(h4ptest geode_html4par)
endif()
# the application of app.gadgtest: the Interface Gadgets (Library/Gadgets)
geos_geode(gadgtest GP gadgtest.gp GOC gadgtest.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Gadgets)
if(TARGET geode_gadgets)
  geos_geode_depends(gadgtest geode_gadgets)
endif()
# the application of library.parentc and library.pref.prefpntc: the
# parental control library's routines and dialogs, the KidGuard module of
# SYSTEM/PREF loaded as PrefMgr does
geos_geode(pctest GP pctest.gp GOC pctest.goc)
# the driver of app.prefmgr, as tetest the Text File Editor's: the
# Preferences manager's objects (prefmgr32) and the keyboard module's
# (prefkbd32)
if(TARGET geode_prefmgr AND TARGET geode_prefkbd)
  geos_geode(pmtest GP pmtest.gp GOC pmtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Preferences/PrefMgr
                      ${PROJECT_SOURCE_DIR}/CInclude/Internal
                      ${CMAKE_BINARY_DIR}/Appl/Preferences/PrefMgr/uic
                      ${CMAKE_BINARY_DIR}/Appl/Preferences/PrefMgr/goc/prefmgr32
                      ${CMAKE_BINARY_DIR}/Library/Pref/Prefkbd/goc/prefkbd32)
  geos_geode_depends(pmtest geode_prefmgr)
  geos_geode_depends(pmtest geode_prefkbd)
endif()
# the driver of app.setup: reads the Graphical Setup's screens
# (setup32) while the test presses the keys
if(TARGET geode_setup)
  geos_geode(sutest GP sutest.gp GOC sutest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Preferences/Setup/goc/setup32)
  geos_geode_depends(sutest geode_setup)
endif()
# the driver of app.bstartup: reads the Graphical Setup of the Bullet's
# screens (bstartup) while the test touches the screen
if(TARGET geode_bstartup)
  geos_geode(bstest GP bstest.gp GOC bstest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Startup/BStartup
                      ${CMAKE_BINARY_DIR}/Appl/Startup/BStartup/goc/bstartup32)
  geos_geode_depends(bstest geode_bstartup)
endif()
# the driver of app.ladder, as clktest the Clock's
if(TARGET geode_ladder)
  geos_geode(ladtest GP ladtest.gp GOC ladtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/GeoLadder
                      ${CMAKE_BINARY_DIR}/Appl/Games/GeoLadder/goc/geoladder32)
  geos_geode_depends(ladtest geode_ladder)
endif()
# the driver of app.trayapps: it looks at TrayApps and presses its trigger
if(TARGET geode_trayapps AND TARGET geode_reader)
  geos_geode(traytest GP traytest.gp GOC traytest.goc)
  geos_geode_depends(traytest geode_trayapps)
endif()
# the driver of app.reader: it looks at Book Reader and loads a book
if(TARGET geode_reader)
  geos_geode(rdtest GP rdtest.gp GOC rdtest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Reader/goc/reader32)
  geos_geode_depends(rdtest geode_reader)
endif()
# the driver of app.msweep, as clktest the Clock's
if(TARGET geode_msweep)
  geos_geode(mntest GP mntest.gp GOC mntest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Mine
                      ${CMAKE_BINARY_DIR}/Appl/Games/Mine/goc/mine32)
  geos_geode_depends(mntest geode_msweep)
endif()
# the driver of app.taipei: it plays Taipei Mahjongg
if(TARGET geode_taipei)
  geos_geode(taitest GP taitest.gp GOC taitest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Taipei
                      ${CMAKE_BINARY_DIR}/Appl/Games/Taipei/goc/taipei32)
  geos_geode_depends(taitest geode_taipei)
endif()
# the driver of app.cword.board: it works Crossword
if(TARGET geode_cword)
  geos_geode(cwordtest GP cwordtest.gp GOC cwordtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/CWord
                      ${CMAKE_BINARY_DIR}/Appl/Games/CWord/goc/cword32)
  geos_geode_depends(cwordtest geode_cword)
endif()
# the driver of app.sokoban: it plays Sokoban
if(TARGET geode_sokoban)
  geos_geode(sokotest GP sokotest.gp GOC sokotest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Sokoban
                      ${CMAKE_BINARY_DIR}/Appl/Games/Sokoban/goc/sokoban32)
  geos_geode_depends(sokotest geode_sokoban)
endif()
# the driver of app.pyramid, the same way
if(TARGET geode_pyramid)
  geos_geode(pyrtest GP pyrtest.gp GOC pyrtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Pyramid
                      ${CMAKE_BINARY_DIR}/Appl/Games/Pyramid/goc/pyramid32)
  geos_geode_depends(pyrtest geode_pyramid)
endif()
# the driver of app.freecell, the same way
if(TARGET geode_freecell)
  geos_geode(fctest GP fctest.gp GOC fctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/coop/FreeCell
                      ${CMAKE_BINARY_DIR}/Appl/coop/FreeCell/goc/freecell32)
  geos_geode_depends(fctest geode_freecell)
endif()
# the driver of app.amateur, the same way
if(TARGET geode_amateur)
  geos_geode(amatest GP amatest.gp GOC amatest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Amateur
                      ${CMAKE_BINARY_DIR}/Appl/Games/Amateur/goc/amateur32)
  geos_geode_depends(amatest geode_amateur)
endif()
# the driver of app.uki, the same way
if(TARGET geode_uki)
  geos_geode(ukitest GP ukitest.gp GOC ukitest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Uki
                      ${CMAKE_BINARY_DIR}/Appl/Games/Uki/goc/uki32)
  geos_geode_depends(ukitest geode_uki)
endif()
# the driver of app.solitaire, the same way
if(TARGET geode_solitaire)
  geos_geode(soltest GP soltest.gp GOC soltest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Solitaire
                      ${CMAKE_BINARY_DIR}/Appl/Games/Solitaire/goc/solitaire32)
  geos_geode_depends(soltest geode_solitaire)
endif()
# the generic driver of the app.<name> smoke tests of the small applications
# (Appl/test_apps.c)
geos_geode(apptest GP apptest.gp GOC apptest.goc)
# the driver of the app.<game> tests of the games (Appl/Games,
# Appl/Breadbox), one program for all of them (test_bbgames.c)
geos_geode(bbgtest GP bbgtest.gp GOC bbgtest.goc)
# the driver of app.cdplayer (the CD Player on a stand-in for MSCDEX)
if(TARGET geode_cdplay)
  geos_geode(cdptest GP cdptest.gp GOC cdptest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Calendar/CDPlayer
                      ${CMAKE_BINARY_DIR}/Appl/Calendar/CDPlayer/goc/cdplayer32)
  geos_geode_depends(cdptest geode_cdplay)
endif()
# the driver of app.bbxcd (the Breadbox CD Player on the mock drive)
if(TARGET geode_bbxcd)
  geos_geode(bcdtest GP bcdtest.gp GOC bcdtest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Breadbox/bbxcd/goc/bbxcd)
  geos_geode_depends(bcdtest geode_bbxcd)
endif()
# the driver of app.macror (the Breadbox Macro Recorder)
if(TARGET geode_macror)
  geos_geode(mcrtest GP mcrtest.gp GOC mcrtest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Breadbox/MacroR/goc/macror32)
  geos_geode_depends(mcrtest geode_macror)
endif()
# the driver of app.bjack (Black Jack), the same way
if(TARGET geode_bjack)
  geos_geode(bjatest GP bjatest.gp GOC bjatest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/BJack
                      ${CMAKE_BINARY_DIR}/Appl/Games/BJack/goc/bjack32)
  geos_geode_depends(bjatest geode_bjack)
endif()
# the driver of app.gwpoker (Poker), the same way
if(TARGET geode_gwpoker)
  geos_geode(gwptest GP gwptest.gp GOC gwptest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/GWPoker
                      ${CMAKE_BINARY_DIR}/Appl/Games/GWPoker/goc/gwpoker32)
  geos_geode_depends(gwptest geode_gwpoker)
endif()
# the driver of app.hearts, the same way
if(TARGET geode_hearts)
  geos_geode(heartest GP heartest.gp GOC heartest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Games/Hearts
                      ${CMAKE_BINARY_DIR}/Appl/Games/Hearts/goc/hearts32)
  geos_geode_depends(heartest geode_hearts)
endif()
# the application of app.ipactest: the TCP/IP driver's address controller
# (Driver/Socket/TCPIP), with the address controller of the test link
# driver (lnkdrv) as its child
geos_geode(ipactest GP ipactest.gp GOC ipactest.goc)
# the application of app.pppactest: the PPP driver's address controller
# (Driver/Socket/PPP), as the link controller of the TCP/IP controller
geos_geode(pppactest GP pppactest.gp GOC pppactest.goc)
# the application of app.irlapact: the IRLAP driver's address controller
# (Driver/Socket/IRLAP), as the socket library hands it out for the domain irlap
geos_geode(irlapactest GP irlapactest.gp GOC irlapactest.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Driver/Socket/IRLAP)
# the application of app.mctest: the message composer of the Internet
# message library (Library/Breadbox/INetMsg)
geos_geode(mctest GP mctest.gp GOC mctest.goc)
# the application of app.arabsr: the Arabic search/replace controller
# (Library/Breadbox/arabtool)
geos_geode(arabsrtest GP arabsrtest.gp GOC arabsrtest.goc)
# the application of app.idialc: the Internet dialup shortcut controller
# (Library/IDialC)
geos_geode(idialctest GP idialctest.gp GOC idialctest.goc)
# the application of app.mhtest: the mail hub library (Library/Mail/MailHub)
geos_geode(mhtest GP mhtest.gp GOC mhtest.goc)
# the driver of app.vconvert (V-Convert: CGM and HPGL to a graphics string)
if(TARGET geode_vconvert AND TARGET geode_meta)
  geos_geode(vctest GP vctest.gp GOC vctest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Breadbox/VConvert/goc/vconvert)
  geos_geode_depends(vctest geode_vconvert)
  geos_geode_depends(vctest geode_meta)
endif()
# the driver of app.prntscrn (Print to Screen), as caltest Calendar's
if(TARGET geode_prntscrn)
  geos_geode(prsctest GP prsctest.gp GOC prsctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Tools/PrntScrn
                      ${CMAKE_BINARY_DIR}/Appl/Tools/PrntScrn/goc/prntscrn32
                      ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_geode_depends(prsctest geode_prntscrn)
endif()
# the driver of app.resedit.build, as tetest the Text File Editor's
if(TARGET geode_resedit)
  geos_geode(restest GP restest.gp GOC restest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Tools/Localize
                      ${CMAKE_BINARY_DIR}/Appl/Tools/Localize/goc/localize32)
  geos_geode_depends(restest geode_resedit)
endif()
# the application of app.htmltest: the HTML translation library
# (Library/Trans/Web/HtmlImpx)
if(TARGET geode_htmlimpx)
  geos_geode(htmltest GP htmltest.gp GOC htmltest.goc)
  geos_geode_depends(htmltest geode_htmlimpx)
endif()
# the driver of app.sclock: it looks at SysTray Clock, clicks the clock
if(TARGET geode_sclock)
  geos_geode(sctest GP sctest.gp GOC sctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/SysTray/SClock
                      ${CMAKE_BINARY_DIR}/Appl/SysTray/SClock/goc/sclock32)
  geos_geode_depends(sctest geode_sclock)
endif()
# the driver of app.wclock: it reads the monikers of the times of World Clock
if(TARGET geode_wclock)
  geos_geode(wctest GP wctest.gp GOC wctest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/WClock/goc/wclock32)
  geos_geode_depends(wctest geode_wclock)
endif()
# for the mail libraries' test: a process that calls POP3 and SMTP
if(TARGET geode_mailpop3 AND TARGET geode_mailsmtp)
  geos_geode(mailtest GP mailtest.gp GOC mailtest.goc)
endif()
# the same process against the Breadbox mail library (bbxmlib)
if(TARGET geode_bbxmlib)
  geos_geode(bbxmtest GP bbxmtest.gp GOC bbxmtest.goc)
  geos_geode_depends(bbxmtest geode_bbxmlib)
endif()
if(TARGET geode_gopher)
  geos_geode(gophtest GP gophtest.gp GOC gophtest.goc)
endif()
# for the DHCP library's test: an access point and a DHCP server thread
if(TARGET geode_dhcp)
  geos_geode(dhtest GP dhtest.gp GOC dhtest.goc)
endif()
# the driver of app.geofile: GeoFile's objects by the resource and chunk
# constants of its build directory, its document's class by its header
if(TARGET geode_geofile)
  geos_geode(gftest GP gftest.gp GOC gftest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoFile
                      ${PROJECT_SOURCE_DIR}/Library/FlatFile
                      ${CMAKE_BINARY_DIR}/Appl/GeoFile/goc/geofile32)
  geos_geode_depends(gftest geode_geofile)
endif()
# the driver of app.pdfvu.docs: the PDF Viewer's objects by the resource
# and chunk constants of its build directory
if(TARGET geode_pdfvu)
  geos_geode(pdftest GP pdftest.gp GOC pdftest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/PDFViewer/goc/pdfvu32)
  geos_geode_depends(pdftest geode_pdfvu)
endif()
# the driver of app.instf.install
if(TARGET geode_instf)
  geos_geode(iftest GP iftest.gp GOC iftest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Install/Shared
                      ${PROJECT_SOURCE_DIR}/Appl/Install/Instf
                      ${PROJECT_SOURCE_DIR}/CInclude/Ansi
                      ${CMAKE_BINARY_DIR}/Appl/Install/Instf/goc/instf32)
  geos_geode_depends(iftest geode_instf)
endif()
# the driver of app.icreat.open
if(TARGET geode_icreat)
  geos_geode(ictest GP ictest.gp GOC ictest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Install/Shared
                      ${PROJECT_SOURCE_DIR}/Appl/Install/Instc
                      ${PROJECT_SOURCE_DIR}/CInclude/Ansi
                      ${CMAKE_BINARY_DIR}/Appl/Install/Instc/goc/instc32)
  geos_geode_depends(ictest geode_icreat)
endif()
# the driver of app.ntaker, as dextest GeoDex's
if(TARGET geode_ntaker)
  geos_geode(ntktest GP ntktest.gp GOC ntktest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/NTaker
                      ${CMAKE_BINARY_DIR}/Appl/NTaker/goc/ntaker32
                      ${CMAKE_BINARY_DIR}/Appl/NTaker/uic)
  geos_geode_depends(ntktest geode_ntaker)
endif()


# for the test of the Mailbox library's driver map: two mailbox drivers
geos_geode(dmdrv1 dmdrv1.c GP dmdrv1.gp PROTOCOL 7.2)
geos_geode(dmdrv2 dmdrv2.c GP dmdrv2.gp PROTOCOL 7.2)
geos_geode(dmdrv3 dmdrv3.c GP dmdrv3.gp PROTOCOL 7.2)
geos_geode(dmbody dmbody.c GP dmbody.gp PROTOCOL 3.0
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
geos_geode(dmtrans dmtrans.c GP dmtrans.gp PROTOCOL 4.0
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)

# the headless harness of the Mailbox library geode (the C parts of Library/Mailbox with
# an entry that opens the admin file, the doubles of the UI: the real library
# opens it in its process, which needs a started UI) for the tests of the drivers
# that need its VM files
set(mbl ${PROJECT_SOURCE_DIR}/Library/Mailbox)
set(mbld ${PROJECT_SOURCE_DIR}/Port32/Tests/Library/mbdoubles)
geos_geode(mbtlib mbtlib.c GP mbtlib.gp
           ${mbl}/Admin/adminCode.c ${mbl}/Admin/adminFix.c ${mbl}/Admin/adminInit.c
           ${mbl}/UI/uiNoApp.c ${mbld}/uiInterim.c ${mbld}/uiProgressInterim.c ${mbld}/uiStringsInterim.c
           ${mbl}/DBQ/dbqCode.c ${mbl}/DBQ/dbqEC.c
           ${mbl}/DMap/dmap.c
           ${mbl}/Main/mainLibrary.c ${mbl}/Main/mainNotify.c ${mbl}/Main/mainThread.c
           ${mbl}/Media/mediaInit.c ${mbl}/Media/mediaStatus.c ${mbl}/Media/mediaTransport.c
           ${mbl}/Message/messageInfo.c ${mbl}/Message/messageRegister.c ${mbl}/Message/messageUtils.c
           ${mbl}/Outbox/outboxInit.c ${mbl}/Outbox/outboxMedia.c ${mbl}/Outbox/outboxNotify.c
           ${mbl}/Outbox/outboxReason.c ${mbl}/Outbox/outboxRegister.c ${mbl}/Outbox/outboxThread.c
           ${mbl}/Outbox/outboxTransmit.c ${mbl}/Outbox/outboxTransmitQ.c ${mbl}/Outbox/outboxUtils.c
           ${mbl}/Utils/utilsC.c ${mbl}/Utils/utilsCode.c ${mbl}/Utils/utilsGlobal.c
           ${mbl}/VMStore/vmstoreCode.c
           ${mbl}/Inbox/inboxAppToken.c ${mbl}/Inbox/inboxFetch.c ${mbl}/Inbox/inboxInit.c
           ${mbl}/Inbox/inboxRegister.c
           INCLUDES ${mbl})

# the transport driver of the display test of the Mailbox library's progress
# boxes (Tests/Appl/test_mbui.c): reports progress, waits for the test
if(TARGET geode_mailbox)
  geos_geode(dmprog dmprog.c GP dmprog.gp PROTOCOL 4.0
             INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox)
  geos_geode_depends(dmprog geode_mailbox)
endif()
if(TARGET geode_mailbox)
  geos_geode(mbuitest GP mbuitest.gp GOC mbuitest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Library/Mailbox
                       ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_geode_depends(mbuitest geode_mailbox)
endif()
# the application of app.saftest: the objects of the GeoSafari library
# (Library/Safari)
geos_geode(saftest GP saftest.gp GOC saftest.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Safari
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
if(TARGET geode_safari)
  geos_geode_depends(saftest geode_safari)
endif()
