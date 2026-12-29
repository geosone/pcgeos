# The GeoSafari library (safari.geo) in C, beside the asm: one .goc per asm
# file (safari.goc for safari.asm, safariUtils.goc, safariBitmap.goc (and
# safariC.asm), safariIndicator.goc, safariGame.goc, safariOther.goc);
# safariInt.goh has what they share, CInclude/safari.goh the API.
# safari32.gp has the parameters; the 16-bit build keeps safari.gp.
# safari.ui (the bitmaps and the strings) by uic -g.  Port32/ABI.md 13ib.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(sf ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(safariObjs ${sf}/safari.ui
         PROLOG ${sf}/safariUIClasses.goh
         INCLUDES ${sf})
geos_geode(safari TREE SYSTEM GP safari32.gp REV safari.rev
           GOC ${sf}/safari.goc ${sf}/safariUtils.goc ${sf}/safariBitmap.goc
               ${sf}/safariIndicator.goc ${sf}/safariGame.goc
               ${sf}/safariOther.goc ${safariObjs_UI_GOC}
           GOC_DEPENDS ${safariObjs_UI_GOH} ${sf}/safariInt.goh
                       ${sf}/safariUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/safari.goh
           INCLUDES ${sf} ${safariObjs_UI_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
