# The Scrapbook (scrapbk.app), in C beside the asm: scrapbk.goc for
# scrapbk.asm, without GPC and SLIDE_SHOW_FEATURE as local.mk.
# scrapbk32.gp has the parameters; the 16-bit build keeps scrapbk.gp.
# Port32/ABI.md 13bz.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (scrapbk.ui and its monikers in Art/), uic -g.  The prolog
# declares the Scrapbook's classes and constants (scrapbkInt.goh) and
# the text chunks of ScrapText, whose element arrays uic cannot write
# in C (CHUNKS: label arithmetic across the macros of their headers and
# a C StyleElementHeader larger than the DOS16 one).  The uic target is
# scrapbkObjs, not to clash with scrapbk.goc.
geos_uic(scrapbkObjs ${CMAKE_CURRENT_SOURCE_DIR}/scrapbk.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/scrapbkUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         CHUNKS ScrapCharAttrElements ScrapParaAttrElements ScrapStyles)

geos_geode(scrapbk TREE "WORLD/Desk Accessories" GP scrapbk32.gp
           REV scrapbk.rev
           GOC scrapbk.goc ${scrapbkObjs_UI_GOC}
           GOC_DEPENDS ${scrapbkObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/scrapbkInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/scrapbkUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${scrapbkObjs_UI_DIR})
