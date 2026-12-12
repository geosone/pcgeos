# The Clock (clock.app), in C beside the asm: one .goc per asm file
# (clock.goc for clock.asm, clockApplication.goc, clockLocationList.goc,
# clockRegion.goc and the vis*Clock.goc of the faces).  clock32.gp has
# the parameters; the 16-bit build keeps clock.gp.  clockInt.goh has
# the classes of clock.def and the .def files it includes.
# Port32/ABI.md 13ce.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (clock.ui, the faces' .ui files it includes and the monikers
# of Art/), uic -g.  The prolog declares the classes (clockInt.goh).
# The uic target is clockObjs, not to clash with clock.goc.
geos_uic(clockObjs ${CMAKE_CURRENT_SOURCE_DIR}/clock.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/clockUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(clock TREE "WORLD/Desk Accessories" GP clock32.gp REV clock.rev
           GOC clock.goc clockApplication.goc clockLocationList.goc
               clockRegion.goc visClock.goc visDigitalClock.goc
               visHermanClock.goc visAnalogClock.goc visSkeletonClock.goc
               ${clockObjs_UI_GOC}
           GOC_DEPENDS ${clockObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/clockInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/clockUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${clockObjs_UI_DIR})
