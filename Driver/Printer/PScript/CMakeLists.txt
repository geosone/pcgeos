# The PostScript printer driver (pscript.geo) in C: the common printer
# driver code of PrintCom/ (beside its asm) and this driver's own.  The
# device tables come from the asm (psdevinfo2c, Tools/psdevinfo2c).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(pc ${PROJECT_SOURCE_DIR}/Driver/Printer/PrintCom)
set(ps ${CMAKE_CURRENT_SOURCE_DIR})

# The driver: <name> with the devices of <driverinfo> and <infos> and the
# .gp <gp> (a variant gets its .gp from geos_printer_variant_gp()).
function(geos_pscript_geode name gp driverinfo)
  cmake_parse_arguments(P "" "REV;TREE;FILE" "INFOS" ${ARGN})
  set(devices ${CMAKE_CURRENT_BINARY_DIR}/${name}Devices.c)
  add_custom_command(OUTPUT ${devices}
    COMMAND ${GEOS_PSDEVINFO2C} -o ${devices} ${driverinfo} ${P_INFOS}
    DEPENDS ${driverinfo} ${P_INFOS} ${GEOS_PSDEVINFO2C} geos_host_tools
    COMMENT "psdevinfo2c ${name}"
    VERBATIM)
  set(tree SYSTEM/PRINTER)
  if(P_TREE)
    set(tree ${P_TREE})
  endif()
  set(file ${name})
  if(P_FILE)
    set(file ${P_FILE})
  endif()
  # protocol: PRINT_PROTO (printDr.def), DRIVER_EXT_PROTO + 2.0
  geos_geode(${name} TREE ${tree} FILE ${file}
             ${pc}/printcomEntry.c ${pc}/printcomInfo.c ${pc}/printcomStream.c
             ${pc}/printcomNoText.c ${pc}/printcomNoStyles.c
             ${pc}/Color/colorGetFormat.c ${pc}/Color/colorSetNone.c
             ${pc}/printcomPScriptJob.c ${pc}/printcomPScriptDialog.c
             ${pc}/Job/jobPaperInfo.c ${pc}/Job/jobPaperPathNoASFControl.c
             ${ps}/pscriptAdmin.c ${ps}/pscriptControlCodes.c
             ${ps}/pscriptCursor.c ${ps}/pscriptGraphics.c ${ps}/pscriptPage.c
             ${ps}/pscriptPDL.c ${ps}/pscriptTables.c ${ps}/pscriptUtils.c
             ${devices}
             GP ${gp} REV ${P_REV} PROTOCOL 5.0
             INCLUDES ${ps} ${pc} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
endfunction()

# the devices: pscriptDriverInfo.asm and the info resources
file(GLOB pscript_infos ${ps}/*Info.asm)
list(REMOVE_ITEM pscript_infos ${ps}/pscriptDriverInfo.asm)
list(SORT pscript_infos)
geos_pscript_geode(pscript pscript32.gp ${ps}/pscriptDriverInfo.asm
                   INFOS ${pscript_infos} REV pscript.rev)

# The variants for the Zoomer and the JEDI: the same code, the device list
# of <variant>DriverInfo.asm and the *Info.asm its Manager includes.
# Called from the CMakeLists.txt in the variant's directory.
function(geos_pscript_variant vname)
  cmake_parse_arguments(V "" "VARIANT_GP" "" ${ARGN})
  set(vdir ${CMAKE_CURRENT_SOURCE_DIR})
  geos_printer_variant_gp(gp ${vname} ${ps}/pscript32.gp ${vdir}/${V_VARIANT_GP})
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
    else()
      list(APPEND infos ${ps}/${f})
    endif()
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${mgr})
  file(GLOB vrev ${vdir}/*.rev)
  set(rev ${ps}/pscript.rev)
  if(vrev)
    list(GET vrev 0 rev)
  endif()
  geos_pscript_geode(${vname} ${gp} ${vinfo} INFOS ${infos} REV ${rev})
endfunction()

add_subdirectory(Zoomer)
add_subdirectory(JEDI)
