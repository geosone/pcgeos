# The pen library (pen.lib) in C, beside the asm: the ink object
# (InkClass, Ink/), its controller (InkControlClass), the ink object
# that pastes as a bitmap to drag (InkMPClass), InkCompress and
# InkDecompress; the ink database routines (File/).
# pen32.gp has the parameters; the 16-bit build keeps pen.gp.  Art/: the
# controller's tool pictures (cvtpcx).
add_subdirectory(Art)
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The strings: Strings (File/fileStrings.ui), uic -g.  The objects of
# the controller's UI, its tool monikers and ControlStrings
# (Ink/inkControl.ui), uic -g; the binary directory first: "Art/mkr*.ui"
# are then the pictures cvtpcx made (Art/CMakeLists.txt).
geos_uic(penStrings ${CMAKE_CURRENT_SOURCE_DIR}/File/fileStrings.ui
         PROLOG ${PROJECT_SOURCE_DIR}/CInclude/stdapp.goh
         RESOURCES Strings
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(inkControlUI ${CMAKE_CURRENT_SOURCE_DIR}/Ink/inkControl.ui
         PROLOG ${PROJECT_SOURCE_DIR}/CInclude/stdapp.goh
                ${PROJECT_SOURCE_DIR}/CInclude/pen.goh
         RESOURCES InkControlUI InkControlToolboxUI AppTCMonikerResource
                   AppTMMonikerResource AppTCGAMonikerResource
                   ControlStrings
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
         DEPENDS pen_art)
geos_geode(pen TREE SYSTEM GP pen32.gp
           GOC Ink/inkManager.goc Ink/inkCursors.goc Ink/inkClassCommon.goc
               Ink/inkClassEdit.goc Ink/inkMouse.goc Ink/inkSelection.goc
               Ink/inkBackspace.goc Ink/inkControlClass.goc Ink/inkMP.goc
               File/fileManager.goc File/fileAccess.goc File/fileC.goc
               ${penStrings_UI_GOC}
               ${inkControlUI_UI_GOC}
           GOC_DEPENDS ${penStrings_UI_GOH} ${inkControlUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Ink ${CMAKE_CURRENT_SOURCE_DIR}/File
                    ${penStrings_UI_DIR})
