# The Internet dialup shortcut library (idialc.lib) in C, beside the asm:
# IDialControlClass, the controller with the CONNECT / DISCONNECT trigger
# for a title bar, and IDialTriggerClass (idialControl.goc, the classes in
# idialcManager.goc); idialControl.ui has the trigger and the monikers
# (uic -g), the pictures are made in Art/.  idialc32.gp has the
# parameters; the 16-bit build keeps idialc.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(ic ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(idialcObjs ${ic}/idialControl.ui
         PROLOG ${ic}/idialcUIClasses.goh
         DEFINITIONS GPC_ONLY GEOS_PORT32
         INCLUDES ${ic} ${ic}/Art
         RESOURCES IDialControlUI AUIMonikers CUIMonikers HelpStrings)
geos_geode(idialc TREE SYSTEM GP idialc32.gp REV idialc.rev
           GOC ${ic}/idialcManager.goc ${ic}/idialControl.goc
               ${idialcObjs_UI_GOC}
           GOC_DEPENDS ${idialcObjs_UI_GOH} ${ic}/idialcInt.goh
                       ${ic}/idialcUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/Objects/iDialCC.goh
           INCLUDES ${ic} ${idialcObjs_UI_DIR})
