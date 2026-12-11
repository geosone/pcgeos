# Calendar ("Calendar", geoplanner.app), in C beside the asm: one .goc per
# asm file that the module managers include in this build (geoplan.gp and
# local.mk: NO_PEN_SUPPORT).  Each module's manager (<module>Manager.goc)
# has the module's variables, the @classdecl lines of its classes and the
# @extern method lines of the module's files.  No C file for the files
# whose code is all under switches this build leaves off: the mailbox
# and SMS files (HANDLE_MAILBOX_MSG), the Calendar API (CALAPI), the
# main menu (MAIN_MENU), DayPlan/dayplanUtils.asm, the Holiday module
# (PZ_PCGEOS), the Week module and CDPlayer (no code in this build, not
# in the geode).  calendar32.gp has the parameters; the 16-bit build
# keeps geoplan.gp.  calendarInt.goh has the model, calendarProto.goh the
# routines that cross the modules.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (UI/uiManager.ui and the files it includes, the monikers of
# Art/), uic -g with the defines of local.mk.  The prolog declares the
# classes and constants (calendarInt.goh) and the chunks uic does not
# write itself: three EventTableHeaders and the error table (its
# CustomDialogBoxFlags records).  Omitted: a GenItemGroup attribute the
# asm put on MonthValueObject (a GenValue; goc refuses it), the alarm
# box's layer ID (a handle, AlarmTemplate: added at run time).  The
# uic target is calendarObjs, not to clash with a ported file name.
geos_uic(calendarObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/calendarUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS NO_PEN_SUPPORT
         CHUNKS EventTable EmptyBT SearchTable ErrorArray
         OMIT_VARDATA
           MonthValueObject:ATTR_GEN_ITEM_GROUP_SET_MODIFIED_ON_REDUNDANT_SELECTION
           AlarmBox:ATTR_GEN_WINDOW_CUSTOM_LAYER_ID)

set(_cal_goc)
foreach(f Manager Alarm Reminder)
  list(APPEND _cal_goc Alarm/alarm${f}.goc)
endforeach()
foreach(f Manager Alarm Draw Main Misc)
  list(APPEND _cal_goc DayEvent/dayevent${f}.goc)
endforeach()
foreach(f Manager Init Buffer Main Range Print Preference)
  list(APPEND _cal_goc DayPlan/dayplan${f}.goc)
endforeach()
foreach(f Manager App Calc Calendar Database File Geometry Undo Utils Api)
  list(APPEND _cal_goc Main/main${f}.goc)
endforeach()
foreach(f Manager CustomSpin DateArrows MonthValue Print Search)
  list(APPEND _cal_goc Misc/misc${f}.goc)
endforeach()
foreach(f Manager Create Database Dynamic Generate Table Utils)
  list(APPEND _cal_goc Repeat/repeat${f}.goc)
endforeach()
foreach(f Manager Month YearMain YearMouse YearPrint)
  list(APPEND _cal_goc Year/year${f}.goc)
endforeach()

geos_geode(geoplan TREE WORLD GP calendar32.gp REV calendar.rev
           GOC ${_cal_goc} ${calendarObjs_UI_GOC}
           GOC_DEPENDS ${calendarObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/calendarInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/calendarProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/calendarUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${calendarObjs_UI_DIR})
