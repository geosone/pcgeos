# The configuration library (config.lib) in C, beside the asm: the Pref
# classes (Pref/), the device lists (Toc/) and Utils/.  config32.gp has
# the parameters; the 16-bit build keeps config.gp.  configInt.goh says
# what is built.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# PrefTimeDateControl's UI (TimeDateControlUI, StringData), uic -g; its
# classes PrefMonthList and PrefDayPicker are the library's own
# (configInt.goh).
geos_uic(prefTimeDateControlUI ${CMAKE_CURRENT_SOURCE_DIR}/Pref/prefTimeDateControl.ui
         PROLOG ${PROJECT_SOURCE_DIR}/CInclude/stdapp.goh
                ${CMAKE_CURRENT_SOURCE_DIR}/configInt.goh
         RESOURCES TimeDateControlUI StringData
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Pref ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(config TREE SYSTEM GP config32.gp
           GOC Pref/prefManager.goc Pref/prefBooleanGroup.goc
               Pref/prefClass.goc Pref/prefDialog.goc
               Pref/prefDynamicList.goc Pref/prefIniDynamicList.goc
               Pref/prefInitFile.goc Pref/prefInteraction.goc
               Pref/prefItemGroup.goc Pref/prefPortItem.goc
               Pref/prefStringItem.goc Pref/prefTocList.goc
               Pref/prefUtils.goc Pref/prefValue.goc Pref/prefTrigger.goc
               Pref/prefVideo.goc Pref/prefEC.goc Pref/prefTitledGlyph.goc
               Pref/prefContainer.goc Pref/prefControl.goc
               Pref/prefTimeDateControl.goc Pref/prefText.goc
               Pref/prefColorSelector.goc
               Toc/tocManager.goc Toc/tocCategory.goc Toc/tocDB.goc
               Toc/tocDisk.goc Toc/tocSortedNameArray.goc
               Toc/tocOpenClose.goc Toc/tocUtils.goc
               Utils/utilsManager.goc Utils/utilsPrefMgr.goc
               ${prefTimeDateControlUI_UI_GOC}
           GOC_DEPENDS ${prefTimeDateControlUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Pref
                    ${CMAKE_CURRENT_SOURCE_DIR}/Toc
                    ${prefTimeDateControlUI_UI_DIR})
