# The Calculator (calc.app), in C beside the asm: calcMath.c for
# calcMath.asm (the 32.32 arithmetic, plain C), calcEngine.goc,
# calcDisplay.goc, calcProcess.goc and calcTrigger.goc for the asm files
# of those names, calcManager.goc for calcManager.asm and the variable of
# calcVariable.def.  calc32.gp has the parameters; the 16-bit build keeps
# calc.gp.  calcInt.goh has the classes of calc.def.
#
# The UI (calc.ui with infix.ui, rpn.ui and preferences.ui), uic -g: the
# prolog declares the classes and has the data chunks (CHUNKS) the .ui
# writes in assembly.  The pictures of the application's moniker
# (Calculator/mkrCalculator.ui) are not in the tree: CALC_NO_ART takes the
# text moniker.  The uic target is calcObjs, not to clash with calc.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(calcObjs ${CMAKE_CURRENT_SOURCE_DIR}/calc.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/calcUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS CALC_NO_ART
         CHUNKS InfixRegisters InfixOpStack InfixDisplayStyle
                RPNRegisters RPNDisplayStyle)

geos_geode(calc calcMath.c TREE "WORLD/Desk Accessories" GP calc32.gp
           REV calc.rev
           GOC calcManager.goc calcEngine.goc calcDisplay.goc
               calcProcess.goc calcTrigger.goc ${calcObjs_UI_GOC}
           GOC_DEPENDS ${calcObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/calcInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/calcMath.h
                       ${CMAKE_CURRENT_SOURCE_DIR}/calcUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${calcObjs_UI_DIR})
