# The native PDF printer driver (pdf.geo in SYSTEM/PRINTER) in C: the
# common printer driver code of PrintCom/ that pdfManager.asm includes
# and the driver's own; pdf.lib (Library/Trans/Graphics/Vector/PDF)
# writes the PDF.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(pc ${PROJECT_SOURCE_DIR}/Driver/Printer/PrintCom)
set(pdf ${CMAKE_CURRENT_SOURCE_DIR})

# protocol: PRINT_PROTO (printDr.def), DRIVER_EXT_PROTO + 2.0, as pscript
geos_geode(pdfdrv TREE SYSTEM/PRINTER FILE pdf
           ${pc}/printcomEntry.c ${pc}/printcomInfo.c
           ${pc}/printcomNoStyles.c
           ${pc}/Color/colorGetFormat.c ${pc}/Color/colorSetNone.c
           ${pdf}/pdfManager.c ${pdf}/pdfJob.c ${pdf}/pdfPDL.c
           ${pdf}/pdfInfo.c ${pdf}/pdfDriverInfo.c
           GP pdf32.gp REV pdf.rev PROTOCOL 5.0
           INCLUDES ${pdf} ${pc} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
add_dependencies(geode_pdfdrv geode_pdf)
