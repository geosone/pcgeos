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
  set(_dir ${PROJECT_SOURCE_DIR}/Appl/SDK_C/${_s})
  file(GLOB _gp ${_dir}/*.gp)
  file(GLOB _gocs ${_dir}/*.goc)
  list(GET _gp 0 _gp)
  geos_geode(sdk_${_s} GP ${_gp} GOC ${_gocs} OPTIONS -w)
  list(APPEND _sdk_geodes geode_sdk_${_s})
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

# for the tests of the libraries (../Library)
# the visual classes in a window
geos_geode(uivis GP uivis.gp GOC uivis.goc)
# text objects off the screen
geos_geode(textobj GP textobj.gp GOC textobj.goc)
# rulers drawn into bitmaps
geos_geode(rulerobj GP rulerobj.gp GOC rulerobj.goc)
geos_geode(gamobj GP gamobj.gp GOC gamobj.goc)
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
  add_dependencies(geode_gctest geode_geocalc)
endif()
# the driver of app.geodraw, as gctest GeoCalc's
if(TARGET geode_draw)
  geos_geode(gdtest GP gdtest.gp GOC gdtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoDraw
                      ${CMAKE_BINARY_DIR}/Appl/GeoDraw/goc/draw32)
  add_dependencies(geode_gdtest geode_draw)
endif()
# the driver of app.geowrite, as gdtest GeoDraw's
if(TARGET geode_write)
  geos_geode(gwtest GP gwtest.gp GOC gwtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoWrite
                      ${CMAKE_BINARY_DIR}/Appl/GeoWrite/goc/write32)
  add_dependencies(geode_gwtest geode_write)
endif()
# the driver of app.scrapbook, as gwtest GeoWrite's
if(TARGET geode_scrapbk)
  geos_geode(sbtest GP sbtest.gp GOC sbtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/ScrapBk
                      ${CMAKE_BINARY_DIR}/Appl/ScrapBk/goc/scrapbk32)
  add_dependencies(geode_sbtest geode_scrapbk)
endif()
# the driver of app.geodex, as sbtest the Scrapbook's
if(TARGET geode_geodex)
  geos_geode(dextest GP dextest.gp GOC dextest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/GeoDex
                      ${CMAKE_BINARY_DIR}/Appl/GeoDex/goc/geodex32)
  add_dependencies(geode_dextest geode_geodex)
endif()
# the driver of app.calendar, as dextest GeoDex's
if(TARGET geode_geoplan)
  geos_geode(caltest GP caltest.gp GOC caltest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Calendar
                      ${CMAKE_BINARY_DIR}/Appl/Calendar/goc/calendar32)
  add_dependencies(geode_caltest geode_geoplan)
endif()
# the driver of app.tedit, as caltest Calendar's
if(TARGET geode_tedit)
  geos_geode(tetest GP tetest.gp GOC tetest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/TEdit
                      ${CMAKE_BINARY_DIR}/Appl/TEdit/goc/tedit32)
  add_dependencies(geode_tetest geode_tedit)
endif()
# the driver of app.clock, as tetest the Text File Editor's
if(TARGET geode_clock)
  geos_geode(clktest GP clktest.gp GOC clktest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Clock
                      ${CMAKE_BINARY_DIR}/Appl/Clock/goc/clock32)
  add_dependencies(geode_clktest geode_clock)
endif()
# the driver of app.term, as clktest the Clock's
if(TARGET geode_term)
  geos_geode(termtest GP termtest.gp GOC termtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Term
                      ${CMAKE_BINARY_DIR}/Appl/Term/goc/term32)
  add_dependencies(geode_termtest geode_term)
endif()
# the driver of app.bigcalc, as tetest the Text File Editor's
if(TARGET geode_bigcalc)
  geos_geode(bctest GP bctest.gp GOC bctest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/BigCalc
                      ${CMAKE_BINARY_DIR}/Appl/BigCalc/goc/bigcalc32)
  add_dependencies(geode_bctest geode_bigcalc)
endif()
# the driver of app.charm, as tetest the Text File Editor's
if(TARGET geode_charm)
  geos_geode(chtest GP chtest.gp GOC chtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Charm
                      ${CMAKE_BINARY_DIR}/Appl/Charm/goc/charm32)
  add_dependencies(geode_chtest geode_charm)
endif()
# the driver of app.banner, as tetest the Text File Editor's
if(TARGET geode_banner)
  geos_geode(bntest GP bntest.gp GOC bntest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Banner
                      ${CMAKE_BINARY_DIR}/Appl/Banner/goc/banner32)
  add_dependencies(geode_bntest geode_banner)
endif()
# the driver of app.perf, as tetest the Text File Editor's
if(TARGET geode_perf)
  geos_geode(pftest GP pftest.gp GOC pftest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Perf
                      ${CMAKE_BINARY_DIR}/Appl/Perf/goc/perf32)
  add_dependencies(geode_pftest geode_perf)
endif()
# the driver of app.dump, as tetest the Text File Editor's
if(TARGET geode_dump)
  geos_geode(dmptest GP dmptest.gp GOC dmptest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/Dump
                      ${CMAKE_BINARY_DIR}/Appl/Dump/goc/dump32)
  add_dependencies(geode_dmptest geode_dump)
endif()
# the driver of app.geomanager, as gdtest GeoDraw's
if(TARGET geode_manager)
  geos_geode(gmtest GP gmtest.gp GOC gmtest.goc
             INCLUDES ${PROJECT_SOURCE_DIR}/Appl/FileMgrs2/CommonDesktop
                      ${CMAKE_BINARY_DIR}/Appl/FileMgrs2/GeoManager/goc/manager32)
  add_dependencies(geode_gmtest geode_manager)
endif()
# the application of runtree.boot, started beside GeoCalc from the run tree
geos_geode(rtcheck GP rtcheck.gp GOC rtcheck.goc)
# the ink database of the pen library in a VM file
geos_geode(inkdbobj GP inkdbobj.gp GOC inkdbobj.goc)
# the application of library.config: Pref objects, a PrefTimeDateControl
geos_geode(cfgtest GP cfgtest.gp GOC cfgtest.goc)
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
  add_dependencies(geode_uiboot geode_spool)
endif()
# the application of library.impex: an import and an export controller
# (the impex library's private classes: Library/Impex)
geos_geode(impexobj GP impexobj.gp GOC impexobj.goc
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/Impex)
# the handwriting library of "[ui] hwr" in library.ui.boot.hwr
geos_geode(thwr thwr.c GP thwr.gp)
# the parallel and serial port driver of library.spool.ports
geos_geode(tport tport.c GP tport.gp)
# the application of library.pref.intl and .font: the International and
# Fonts modules of SYSTEM/PREF loaded as PrefMgr does, their dialogs
# worked
geos_geode(pmctest GP pmctest.gp GOC pmctest.goc)
# the application of library.pref.configui: the Configure UI module of
# SYSTEM/PREF loaded as PrefMgr does, its dialog worked
geos_geode(cfuitest GP cfuitest.gp GOC cfuitest.goc)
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
  add_dependencies(geode_pmtest geode_prefmgr geode_prefkbd)
endif()
# the driver of app.setup: reads the Graphical Setup's screens
# (setup32) while the test presses the keys
if(TARGET geode_setup)
  geos_geode(sutest GP sutest.gp GOC sutest.goc
             INCLUDES ${CMAKE_BINARY_DIR}/Appl/Preferences/Setup/goc/setup32)
  add_dependencies(geode_sutest geode_setup)
endif()
