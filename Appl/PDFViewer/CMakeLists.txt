# PDF Viewer (pdfvu.app, the xpdf port of GlobalPC/FreeGEOS), in C beside
# the asm: its goc and C files built for 32 bits as they are (the fixes
# they needed are in them), JpegErr/jpegerrManager.asm after
# JpegErr/jpegerrManager.goc (the setjmp of the IJG error exit is
# JPEG_SET_ERROR_HANDLER in jpeglib.h, as for the Screen Dumper).
# pdfvu32.gp has the parameters (no code resources: those are 16-bit
# segments); the 16-bit build keeps pdfvu.gp.  Port32/ABI.md 13hn.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_cd ${CMAKE_CURRENT_SOURCE_DIR})
set(_pdf_c main/array.c main/catalog.c main/cidFont.c main/dctStream.c
    main/dict.c main/gfxState.c main/lexer.c main/obj.c main/page.c
    main/parser.c main/pdfEngine.c main/xref.c util/gmem.c util/gstr.c)
set(_pdf_goc JpegErr/jpegerrManager.goc main/crypt.goc main/gfx.goc
    main/gfxFont.goc main/stream.goc ui/pdfvu.goc)
set(_pdf_c_abs)
foreach(c ${_pdf_c})
  list(APPEND _pdf_c_abs ${_cd}/${c})
endforeach()
file(GLOB _pdf_hdr ${_cd}/*.h ${_cd}/*.goh ${_cd}/art/*.goh)

geos_geode(pdfvu TREE WORLD GP pdfvu32.gp REV pdfviewer.rev
           ${_pdf_c_abs}
           GOC ${_pdf_goc}
           GOC_DEPENDS ${_pdf_hdr}
           GOC_DEFINES COPY_PAGE USE_FULL_PAGE_ATTRS
           DEFINITIONS COPY_PAGE USE_FULL_PAGE_ATTRS
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
                   -Wno-unknown-pragmas -Wno-parentheses
                   -Wno-implicit-fallthrough -Wno-unused-variable
                   -Wno-comment -Wno-incompatible-pointer-types
                   -Wno-int-conversion
           INCLUDES ${_cd} ${_cd}/art)
geos_geode_depends(pdfvu geode_zlib geode_ijgjpeg)
