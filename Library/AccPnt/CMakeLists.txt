# The access point library (accpnt.geo) in C, beside the asm: the database
# in the init file (Utils/Api/CApi), the controller (Control) and its list
# (List), the entry (Manager); accpnt.ui has the objects and strings (the
# selector list, uic -g).  accpntInt.goh has what the files share,
# CInclude/accpnt.goh the API.  accpnt32.gp has the parameters; the 16-bit
# build keeps accpnt.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(ap ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(accpntUI ${ap}/accpnt.ui
         PROLOG ${ap}/accpntUIClasses.goh
         INCLUDES ${ap}
         RESOURCES AccessPointTemplate AccessPointStrings)
geos_geode(accpnt TREE SYSTEM GP accpnt32.gp REV accpnt.rev
           GOC ${ap}/accpntManager.goc ${ap}/accpntUtils.goc
               ${ap}/accpntApi.goc ${ap}/accpntCApi.goc
               ${ap}/accpntControl.goc ${ap}/accpntList.goc
               ${accpntUI_UI_GOC}
           GOC_DEPENDS ${accpntUI_UI_GOH} ${ap}/accpntInt.goh
                       ${ap}/accpntUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/accpnt.goh
           INCLUDES ${ap} ${accpntUI_UI_DIR})
