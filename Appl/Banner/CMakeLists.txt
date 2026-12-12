# GeoBanner (banner.app), in C beside the asm: one .goc per asm file
# (banner.goc for banner.asm, bannerUI.goc, bannerDraw.goc,
# bannerPrint.goc).  banner32.gp has the parameters; the 16-bit build
# keeps banner.gp.  bannerInt.goh has the classes of bannerConstants.def.
# Port32/ABI.md 13cj.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (banner.ui and its monikers in Art/), uic -g.  The prolog
# declares the classes (bannerInt.goh) and the character attributes of
# the text, a chunk uic does not write in C (CHUNKS).  The uic target is
# bannerObjs, not to clash with banner.goc.
geos_uic(bannerObjs ${CMAKE_CURRENT_SOURCE_DIR}/banner.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bannerUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         CHUNKS TUICharAttr)

geos_geode(banner TREE "WORLD/Extras" GP banner32.gp REV banner.rev
           GOC banner.goc bannerUI.goc bannerDraw.goc bannerPrint.goc
               ${bannerObjs_UI_GOC}
           GOC_DEPENDS ${bannerObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bannerInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/bannerUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${bannerObjs_UI_DIR})
