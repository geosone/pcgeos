# The Interface Gadgets library (gadgets.lib) in C, one .goc per asm file
# (Library/Gadgets/*/*.asm); gadgets32.gp has the parameters and exports
# the classes ported so far (the 16-bit build keeps gadgets.gp).  Stages
# done: the vis-moniker utilities, the repeat trigger, uiCommon (the
# routines the classes share), the strings, TimeInput, DateInput,
# DateSelector, Timer and BatteryIndicator.  uiStopwatch is dead code in
# the original (if 0) and not ported.  UI/uiManager.ui (uic -g) is the
# objects and the strings; the stopwatch .ui stays out through
# GADGETS_SKIP_STOPWATCH (undefined in the 16-bit build).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(gadgetsObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/gadgetsUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI
         DEFINITIONS GADGETS_SKIP_STOPWATCH
         # (goc takes no VisText vardata on a GenText: the generate-UI
         # methods add it to the text objects)
         OMIT_VARDATA TimeInputText:ATTR_VIS_TEXT_DONT_BEEP_ON_INSERTION_ERROR)

geos_geode(gadgets TREE SYSTEM GP gadgets32.gp
           GOC Main/mainVisMonikerUtil.goc UI/uiRepeatTrigger.goc
               UI/uiCommon.goc UI/uiTimeInputParse.goc UI/uiTimeInputText.goc UI/uiTimeInput.goc UI/uiDateInput.goc UI/uiDateSelector.goc UI/uiTimer.goc UI/uiBatteryIndicator.goc ${gadgetsObjs_UI_GOC}
           GOC_DEPENDS ${gadgetsObjs_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Ansi
                    ${gadgetsObjs_UI_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
