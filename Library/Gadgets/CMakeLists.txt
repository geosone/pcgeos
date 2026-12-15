# The Interface Gadgets library (gadgets.lib) in C, one .goc per asm file
# (Library/Gadgets/*/*.asm); gadgets32.gp has the parameters and exports
# the classes ported so far (the 16-bit build keeps gadgets.gp).  Stages
# done: the vis-moniker utilities, the repeat trigger, uiCommon (the
# routines the classes share) and the strings (uiStrings.ui, uic -g).
# Still asm only: uiDateSelector, uiDateInput, uiTimeInputParse,
# uiTimeInputText, uiTimeInput, uiStopwatch, uiTimer, uiBatteryIndicator
# and their .ui files (the objects, the monikers).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(gadgetsStrings ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiStrings.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/gadgetsUIClasses.goh)

geos_geode(gadgets TREE SYSTEM GP gadgets32.gp
           GOC Main/mainVisMonikerUtil.goc UI/uiRepeatTrigger.goc
               UI/uiCommon.goc UI/uiTimeInputParse.goc UI/uiTimeInputText.goc UI/uiTimeInput.goc ${gadgetsStrings_UI_GOC}
           GOC_DEPENDS ${gadgetsStrings_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Ansi
                    ${gadgetsStrings_UI_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
