# The Slide Show (slides.app), in C beside the asm: slides.goc for
# slides.asm, the UI by uic -g from slides.ui.  slides32.gp has the
# parameters; the 16-bit build keeps slides.gp.  Port32/ABI.md 13fh.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The prolog declares the classes and constants (slidesInt.goh) and the
# text chunks of ScrapText, as in Appl/ScrapBk.  The uic target is
# slidesObjs, not to clash with slides.goc.
geos_uic(slidesObjs ${CMAKE_CURRENT_SOURCE_DIR}/slides.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/slidesUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         CHUNKS ScrapCharAttrElements ScrapParaAttrElements ScrapStyles)

geos_geode(slides TREE "WORLD/Desk Accessories" GP slides32.gp
           GOC slides.goc ${slidesObjs_UI_GOC}
           GOC_DEPENDS ${slidesObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/slidesInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/slidesUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${slidesObjs_UI_DIR})
