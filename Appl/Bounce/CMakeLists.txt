# Bounce (bounce.app), in C beside the asm: bounce.goc for bounce.asm.
# bounce32.gp has the parameters; the 16-bit build keeps bounce.gp.
# bounceInt.goh has the process class and the constants of bounce.asm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (bounce.ui and its monikers in Art/), uic -g.  The prolog
# declares the class (bounceInt.goh).  The uic target is bounceObjs, not
# to clash with bounce.goc.
geos_uic(bounceObjs ${CMAKE_CURRENT_SOURCE_DIR}/bounce.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bounceUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(bounce TREE "WORLD/Games" GP bounce32.gp REV bounce.rev
           GOC bounce.goc ${bounceObjs_UI_GOC}
           GOC_DEPENDS ${bounceObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bounceInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/bounceUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${bounceObjs_UI_DIR})
