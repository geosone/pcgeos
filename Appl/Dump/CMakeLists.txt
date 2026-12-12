# The Screen Dumper (dump.app), in C beside the asm: one .goc per asm
# file of dump.gp's build (dump, input, clipboard, eps, epsTiff, fps,
# psc, tiff, pcx, gif, jpeg, jpegerr, bmp) and the goc files of the
# 16-bit build (gif_c, jpeg_c, bmp_c: the GIF, JPEG and BMP output over
# giflib and ijgjpeg; chkcol: the color check).  dump32.gp has the
# parameters; the 16-bit build keeps dump.gp.  Port32/ABI.md 13ci.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (dump.ui and its monikers in Art/, which it includes), uic -g.
# The uic target is dumpObjs, not to clash with dump.goc.
geos_uic(dumpObjs ${CMAKE_CURRENT_SOURCE_DIR}/dump.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/dumpUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

set(_dump_goc)
foreach(f dump input clipboard eps epsTiff fps psc tiff pcx gif jpeg
          jpegerr bmp gif_c jpeg_c bmp_c chkcol)
  list(APPEND _dump_goc ${f}.goc)
endforeach()
geos_geode(dump TREE "WORLD/Desk Accessories" GP dump32.gp REV dump.rev
           GOC ${_dump_goc} ${dumpObjs_UI_GOC}
           GOC_DEPENDS ${dumpObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/dumpInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/dumpUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${dumpObjs_UI_DIR})
add_dependencies(geode_dump geode_giflib geode_ijgjpeg)
