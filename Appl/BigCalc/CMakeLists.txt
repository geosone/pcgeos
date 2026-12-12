# Calculator ("Calculator", bigcalc.app), in C beside the asm: one .goc
# per asm file that bigcalcMainCode.asm includes in this build (the
# manager, bigcalcMainCode.goc, has the @classdecl lines of the classes
# and the @extern method lines of the files).  No C file for
# bigcalcDCtrl.asm (no code in this build).  bigcalc32.gp has the
# parameters; the 16-bit build keeps bigcalc.gp.  bigcalcInt.goh has
# the model.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (bigcalcMain.ui and the files it includes, the monikers of
# Art/), uic -g with the defines of the .ui itself.  The uic target is
# bigcalcObjs, not to clash with a ported file name.
geos_uic(bigcalcObjs ${CMAKE_CURRENT_SOURCE_DIR}/bigcalcMain.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bigcalcUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

set(_bc_goc)
foreach(f MainCode Process Calc Math Application FiniteState PCF Holder
          Memory UnaryCvt BuildPCF BuildFixedArgsPCF BuildVariableArgsPCF
          FixedArgsPCF VariableArgsPCF)
  list(APPEND _bc_goc bigcalc${f}.goc)
endforeach()

geos_geode(bigcalc TREE "WORLD/Desk Accessories" GP bigcalc32.gp
           REV bigcalc.rev
           GOC ${_bc_goc} ${bigcalcObjs_UI_GOC}
           GOC_DEPENDS ${bigcalcObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bigcalcInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/bigcalcUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${bigcalcObjs_UI_DIR})
