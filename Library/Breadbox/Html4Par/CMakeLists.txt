# The HTML 4 parse library (html4par.lib, Breadbox): the parser, the HTML
# text class and the URL/name pool tools, the C of the 16-bit build (regular
# product: SBCS, no JavaScript, no AutoBrowse).  asmtools (the EC stack
# check of the Borland C build) is not needed.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_d ${CMAKE_CURRENT_SOURCE_DIR})
file(GLOB _goh ${_d}/*.goh ${_d}/*.h ${_d}/*/*.h)
geos_geode(html4par TREE SYSTEM GP html4par32.gp
           GOC htmlpars/awatcher.goc htmlpars/htmlpars.goc
               htmlpars/opentags.goc htmlpars/parsinit.goc
               htmlpars/parstags.goc htmlpars/stylesh.goc
               wwwtools/dialogt.goc wwwtools/namepool.goc
               wwwtools/wwwtools.goc
               htmlclas/htmlclas.goc htmlclas/htmlclrt.goc
               htmlclas/htmlcol.goc htmlclas/htmlfedi.goc
               htmlclas/htmlform.goc htmlclas/htmlfsiz.goc
               htmlclas/htmltabl.goc htmlclas/htmltcel.goc
               htmlclas/htmltdrw.goc htmlclas/htmltpos.goc
               htmlclas/htmltpre.goc htmlclas/htmlfdrw.goc
               htmlexpt/htmlexpt.goc
           GOC_DEPENDS ${_goh}
           INCLUDES ${_d} ${_d}/htmlclas ${_d}/htmlpars ${_d}/wwwtools
                    ${_d}/htmlexpt
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
                   # the original style, not 32-bit problems: Borland pragmas,
                   # signed/unsigned compares, empty if bodies, deliberate
                   # fall-through, const passed to non-const parameters, the
                   # callback casts of ProcCallFixedOrMovable_cdecl, one
                   # 17-char initializer of a char[16] (htmlform.goc:715)
                   -Wno-unknown-pragmas -Wno-sign-compare -Wno-empty-body
                   -Wno-implicit-fallthrough -Wno-discarded-qualifiers
                   -Wno-cast-function-type -Wno-address-of-packed-member
                   -Wno-unterminated-string-initialization)
