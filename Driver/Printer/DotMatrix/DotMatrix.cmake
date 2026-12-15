# The dot matrix printer drivers in C: the common printer driver code of
# PrintCom/ (beside its asm) and the driver's own files.  The device and
# font tables come from the asm (dmdevinfo2c, Tools/dmdevinfo2c).
#
# geos_dotmatrix_driver(<name> GP <gp> REV <rev> [FONTS <font info asm>...]
#                       [INFOS <info asm>...] [PREFIX <prefix>]
#                       PRINTCOM <PrintCom files> SOURCES <own files>)
# The driver's directory holds <prefix>DriverInfo.asm, its *Info.asm (or
# INFOS) and <prefix>Constant.def (the prefix is the name but where the
# asm files are named otherwise: toshiba24 for tosh24); the PCL drivers have no FONTS (their
# fonts are the printer's).  The result is ${<name>_GEO}.  The raster PCL drivers (Driver/Printer/HP) are built the same
# way.
# Included once by Driver/Printer/CMakeLists.txt, before the drivers.

function(geos_dotmatrix_driver name)
  cmake_parse_arguments(D "" "GP;REV;PREFIX" "FONTS;INFOS;PRINTCOM;SOURCES"
                        ${ARGN})
  if(NOT GEOS_BUILD_GEODES)
    return()
  endif()
  # kept for geos_dotmatrix_variant(): the variant drivers build the same code
  set_property(GLOBAL PROPERTY GDM_ARGS_${name} "${ARGN}")
  set_property(GLOBAL PROPERTY GDM_DIR_${name} "${CMAKE_CURRENT_SOURCE_DIR}")
  set(pc ${PROJECT_SOURCE_DIR}/Driver/Printer/PrintCom)
  set(pre ${name})			# the asm files' prefix
  if(D_PREFIX)
    set(pre ${D_PREFIX})
  endif()
  set(dir ${CMAKE_CURRENT_SOURCE_DIR})

  if(D_INFOS)
    list(TRANSFORM D_INFOS PREPEND ${dir}/ OUTPUT_VARIABLE infos)
  else()
    file(GLOB infos ${dir}/${pre}*Info.asm)
    list(REMOVE_ITEM infos ${dir}/${pre}DriverInfo.asm)
    list(SORT infos)
  endif()
  set(fonts)
  set(fontdep)
  foreach(f ${D_FONTS})
    list(APPEND fonts --fonts ${pc}/${f})
    list(APPEND fontdep ${pc}/${f})
  endforeach()
  set(devices ${CMAKE_CURRENT_BINARY_DIR}/${name}Devices.c)
  add_custom_command(OUTPUT ${devices}
    COMMAND ${GEOS_DMDEVINFO2C}
            -o ${devices} -D ${dir}/${pre}Constant.def
            ${fonts} ${dir}/${pre}DriverInfo.asm ${infos}
    DEPENDS ${dir}/${pre}DriverInfo.asm ${infos} ${dir}/${pre}Constant.def
            ${fontdep} ${GEOS_DMDEVINFO2C} geos_host_tools
    COMMENT "dmdevinfo2c ${name}"
    VERBATIM)

  list(TRANSFORM D_PRINTCOM PREPEND ${pc}/)
  list(TRANSFORM D_SOURCES PREPEND ${dir}/)
  # protocol: PRINT_PROTO (printDr.def), DRIVER_EXT_PROTO + 2.0
  geos_geode(${name} TREE SYSTEM/PRINTER ${D_PRINTCOM} ${D_SOURCES} ${devices}
             GP ${D_GP} REV ${D_REV} PROTOCOL 5.0
             INCLUDES ${dir} ${pc} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
endfunction()

# the PrintCom files of the dot matrix drivers, in the groups of the asm's
# printcom*.asm: what they all share (entry, info, the DotMatrix page,
# cursor basics, text, stream, buffer, the graphics' common part and the
# low resolution)
set(DOTMATRIX_CORE
    printcomEntry.c printcomInfo.c printcomAdmin.c printcomNoEscapes.c
    Cursor/cursorDotMatrixCommon.c
    Text/textPrintText.c Text/textPrintRaw.c
    Text/textSetFont.c Text/textGetLineSpacing.c Text/textSetLineSpacing.c
    Text/textSetSymbolSet.c
    Styles/stylesGet.c Styles/stylesSet.c Styles/stylesTest.c
    printcomStream.c
    Buffer/bufferCreate.c Buffer/bufferDestroy.c Buffer/bufferLoadBand.c
    Buffer/bufferScanBand.c Buffer/bufferClearOutput.c
    Graphics/graphicsCommon.c)
# the output as it is, three resolutions, the 8-pin low one
set(DOTMATRIX_STD
    Buffer/bufferSendOutput.c Graphics/graphics3Resolutions.c
    Graphics/graphicsLo8.c Graphics/Rotate/rotate8.c)
set(DOTMATRIX_PAGE
    Page/pageStartSetLength.c Page/pageEndLFSetLength.c)
set(DOTMATRIX_BASE
    ${DOTMATRIX_CORE} ${DOTMATRIX_STD} ${DOTMATRIX_PAGE}
    Graphics/graphicsEpsonCommon.c)
# printcomEpsonJob.asm, printcomIBMJob.asm
set(DOTMATRIX_EPSON_JOB
    Job/jobStartDefeatPaperout.c Job/jobEndDotMatrix.c
    Job/jobPaperPathASFControl.c Job/jobPaperInfo.c
    Job/jobResetPrinterAndWait.c)
set(DOTMATRIX_IBM_JOB
    Job/jobStartDotMatrix.c Job/jobEndDotMatrix.c
    Job/jobPaperPathNoASFControl.c Job/jobPaperInfo.c
    Job/jobResetPrinterAndWait.c)
# printcomEpsonColor.asm, printcomNoColor.asm
set(DOTMATRIX_EPSON_COLOR
    Color/colorSetNextCMYK.c Color/colorSetFirstCMYK.c
    Color/colorGetFormat.c Color/colorSet.c Color/colorMapRGBToCMYK.c
    Color/colorSetRibbon.c)
set(DOTMATRIX_NO_COLOR
    Color/colorSetNextMono.c Color/colorSetFirstMono.c
    Color/colorGetFormat.c Color/colorSetNone.c)
# the Epson 9-pin cursors (printcomEpson{FX,MX,RX}Cursor.asm): all but
# the X positioning and the units
set(DOTMATRIX_9PIN_CURSOR
    Cursor/cursorPrLineFeedExe.c Cursor/cursorPrFormFeed72.c
    Cursor/cursor1ScanlineFeed.c)
# the Epson 9-pin graphics: printcomEpsonFXGraphics.asm (240 x 216 dpi
# in two passes), printcomEpsonMXGraphics.asm (120 x 216)
set(DOTMATRIX_FX_GRAPHICS
    Graphics/graphicsPrintSwath216.c Graphics/graphicsHi8IntXY.c
    Graphics/Rotate/rotate2pass8.c Graphics/graphicsMed8Int3Y.c
    Graphics/Rotate/rotate3x4.c)
set(DOTMATRIX_MX_GRAPHICS
    Graphics/graphicsPrintSwath216.c Graphics/graphicsHi8IntY.c
    Graphics/graphicsMed8Int3Y.c Graphics/Rotate/rotate3x4.c)

# what the Epson drivers share (printcomEpsonJob, CountryDialog,
# DotMatrixPage, the FX cursor's X, the text, styles, stream, buffer and
# color files)
set(DOTMATRIX_EPSON_COMMON
    ${DOTMATRIX_BASE} ${DOTMATRIX_EPSON_JOB} ${DOTMATRIX_EPSON_COLOR}
    printcomCountryDialog.c
    Cursor/cursorSetCursorAbs72.c Cursor/cursorPrLineFeedExe.c
    Text/textPrintStyleRun.c Text/textLoadEpsonSymbolSet.c
    printcomEpsonStyles.c)

# the late model 24-pin and the 48-pin drivers: the Epson job, color,
# styles and text, the LQ2 cursor (printcomEpsonLQ2Cursor.asm: X
# absolute, line feeds by the spacing, 1/360") and the swath in 1/360";
# printcomEpsonLQ2Graphics.asm (360 dpi down in two interleaves of 24
# pins, each in two passes across)
set(DOTMATRIX_LQ2_COMMON
    ${DOTMATRIX_BASE} ${DOTMATRIX_EPSON_JOB} ${DOTMATRIX_EPSON_COLOR}
    printcomCountryDialog.c
    Cursor/cursorSetCursorAbs72.c Cursor/cursorPrLineFeedSet.c
    Cursor/cursorPrFormFeed60.c Cursor/cursorConvert360.c
    Text/textPrintStyleRun.c Text/textLoadEpsonSymbolSet.c
    printcomEpsonStyles.c
    Graphics/graphicsPrintSwath360.c)
set(DOTMATRIX_LQ2_GRAPHICS
    Graphics/graphicsHi24IntXY.c Graphics/Rotate/rotate2pass24.c
    Graphics/graphicsMed24.c Graphics/Rotate/rotate24.c)

# the IBM style drivers: the IBM job (custom entry and exit routines) and
# styles (overline), the graphics code ESC [ g with its byte count
# (graphicsIBMX24Common.c); the dialogs are printcomPaperOnlyDialog.c
set(DOTMATRIX_IBM_COMMON
    ${DOTMATRIX_CORE} ${DOTMATRIX_STD} ${DOTMATRIX_IBM_JOB}
    printcomPaperOnlyDialog.c
    Text/textPrintStyleRun.c Text/textLoadNoISOSymbolSet.c)
set(DOTMATRIX_IBMX24_GRAPHICS
    Graphics/graphicsIBMX24Common.c
    Graphics/graphicsMed24.c Graphics/Rotate/rotate24.c)

# The .gp of a variant driver: the parent's with the variant's name and long
# name, written to the build directory with the variant's local.mk (the
# notice of the geode) beside it.  <out> gets its path.
function(geos_printer_variant_gp out vname parent_gp variant_gp)
  file(READ ${variant_gp} vgp)
  string(REGEX MATCH "\nname[ \t]+([^ \t\r\n]+)" _ "${vgp}")
  set(gpname ${CMAKE_MATCH_1})
  string(REGEX MATCH "\nlongname[ \t]+\"([^\"]*)\"" _ "${vgp}")
  set(gplong ${CMAKE_MATCH_1})
  file(READ ${parent_gp} pgp)
  string(REGEX REPLACE "\nname[ \t]+[^ \t\r\n]+" "\nname\t${gpname}" pgp
         "${pgp}")
  string(REGEX REPLACE "\nlongname[ \t]+\"[^\"]*\"" "\nlongname \"${gplong}\""
         pgp "${pgp}")
  set(gp ${CMAKE_CURRENT_BINARY_DIR}/${vname}.gp)
  file(WRITE ${gp}.new "${pgp}")
  execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different ${gp}.new ${gp})
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
               ${variant_gp} ${parent_gp})
  get_filename_component(vdir ${variant_gp} DIRECTORY)
  if(EXISTS ${vdir}/local.mk)
    execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${vdir}/local.mk ${CMAKE_CURRENT_BINARY_DIR}/local.mk)
  endif()
  set(${out} ${gp} PARENT_SCOPE)
endfunction()

# The variant drivers of the Zoomer, JEDI and Pizza (Japanese) devices: the
# same printer driver code as the desktop driver, with its own device list
# (<variant>DriverInfo.asm and the *Info.asm its Manager includes), its own
# .gp (a name and a long name) and .rev.  A Pizza driver has its own
# constants and control codes too (SOURCES, CONSTANT).
#
# geos_dotmatrix_variant(<parent> <variant name> VARIANT_GP <variant .gp>
#     [SOURCES <own files>] [PRINTCOM <more PrintCom files>]
#     [CONSTANT <variant .def>] [TREE <tree>] [FILE <geode file name>])
# is called from the CMakeLists.txt in the variant's directory, after the
# parent's geos_dotmatrix_driver(); <parent> is that driver's name.  The
# result is ${<variant name>_GEO}.  The geode takes the .gp of the parent's
# Port32 build with the name and long name of the variant's .gp.
function(geos_dotmatrix_variant parent vname)
  cmake_parse_arguments(V "" "VARIANT_GP;CONSTANT;TREE;FILE"
                        "SOURCES;PRINTCOM" ${ARGN})
  if(NOT GEOS_BUILD_GEODES)
    return()
  endif()
  get_property(pargs GLOBAL PROPERTY GDM_ARGS_${parent})
  get_property(pdir GLOBAL PROPERTY GDM_DIR_${parent})
  cmake_parse_arguments(D "" "GP;REV;PREFIX" "FONTS;INFOS;PRINTCOM;SOURCES"
                        ${pargs})
  set(pc ${PROJECT_SOURCE_DIR}/Driver/Printer/PrintCom)
  set(vdir ${CMAKE_CURRENT_SOURCE_DIR})
  set(ppre ${parent})
  if(D_PREFIX)
    set(ppre ${D_PREFIX})
  endif()

  geos_printer_variant_gp(gp ${vname} ${pdir}/${D_GP} ${vdir}/${V_VARIANT_GP})

  # its devices: the DriverInfo and the *Info.asm its Manager includes
  # (in its own directory or the parent's)
  file(GLOB mgr ${vdir}/*Manager.asm)
  file(STRINGS ${mgr} incs REGEX "^[ \t]*include[ \t]+[A-Za-z0-9_]+Info\\.asm")
  set(infos)
  set(vinfo)
  foreach(l ${incs})
    string(REGEX REPLACE "^[ \t]*include[ \t]+([A-Za-z0-9_]+Info\\.asm).*" "\\1"
           f "${l}")
    if(f MATCHES "^printcom")
      # the common code (printcomInfo.asm), not a device
    elseif(f MATCHES "DriverInfo\\.asm$")
      set(vinfo ${vdir}/${f})
    elseif(EXISTS ${vdir}/${f})
      list(APPEND infos ${vdir}/${f})
    else()
      list(APPEND infos ${pdir}/${f})
    endif()
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${mgr})
  if(V_CONSTANT)
    set(const ${vdir}/${V_CONSTANT})
  else()
    set(const ${pdir}/${ppre}Constant.def)
  endif()
  set(fonts)
  set(fontdep)
  foreach(f ${D_FONTS})
    list(APPEND fonts --fonts ${pc}/${f})
    list(APPEND fontdep ${pc}/${f})
  endforeach()
  set(devices ${CMAKE_CURRENT_BINARY_DIR}/${vname}Devices.c)
  add_custom_command(OUTPUT ${devices}
    COMMAND ${GEOS_DMDEVINFO2C}
            -o ${devices} -D ${const} ${fonts} ${vinfo} ${infos}
    DEPENDS ${vinfo} ${infos} ${const} ${fontdep} ${GEOS_DMDEVINFO2C}
            geos_host_tools
    COMMENT "dmdevinfo2c ${vname}"
    VERBATIM)

  # the code: the parent's, or the variant's own SOURCES in place of its
  set(printcom ${D_PRINTCOM} ${V_PRINTCOM})
  list(TRANSFORM printcom PREPEND ${pc}/)
  set(own)
  if(V_SOURCES)
    list(TRANSFORM V_SOURCES PREPEND ${vdir}/ OUTPUT_VARIABLE own)
  else()
    list(TRANSFORM D_SOURCES PREPEND ${pdir}/ OUTPUT_VARIABLE own)
  endif()
  set(rev ${pdir}/${D_REV})
  file(GLOB vrev ${vdir}/*.rev)
  if(vrev)
    list(GET vrev 0 rev)
  endif()
  set(tree SYSTEM/PRINTER)
  if(V_TREE)
    set(tree ${V_TREE})
  endif()
  set(file ${vname})
  if(V_FILE)
    set(file ${V_FILE})
  endif()
  geos_geode(${vname} TREE ${tree} FILE ${file} ${printcom} ${own} ${devices}
             GP ${gp} REV ${rev} PROTOCOL 5.0
             INCLUDES ${vdir} ${pdir} ${pc} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
endfunction()
