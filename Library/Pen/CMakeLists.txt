# The pen library (pen.lib) in C, beside the asm: the ink object
# (InkClass, Ink/), InkCompress and InkDecompress.  Not yet in C:
# InkControlClass, InkMPClass and the ink database routines (File/).
# pen32.gp has the parameters; the 16-bit build keeps pen.gp.  (The
# pictures of Art/ are still built from Library/CMakeLists.txt.)
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The strings: Strings (File/fileStrings.ui) and the undo titles and
# clipboard name of ControlStrings (Ink/inkControl.ui), uic -g.
geos_uic(penStrings ${CMAKE_CURRENT_SOURCE_DIR}/File/fileStrings.ui
         PROLOG ${PROJECT_SOURCE_DIR}/CInclude/stdapp.goh
         RESOURCES Strings
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(inkControlUI ${CMAKE_CURRENT_SOURCE_DIR}/Ink/inkControl.ui
         PROLOG ${PROJECT_SOURCE_DIR}/CInclude/stdapp.goh
         RESOURCES ControlStrings
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(pen GP pen32.gp
           GOC Ink/inkManager.goc Ink/inkCursors.goc Ink/inkClassCommon.goc
               Ink/inkClassEdit.goc Ink/inkMouse.goc Ink/inkSelection.goc
               Ink/inkBackspace.goc ${penStrings_UI_GOC}
               ${inkControlUI_UI_GOC}
           GOC_DEPENDS ${penStrings_UI_GOH} ${inkControlUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Ink ${penStrings_UI_DIR})
