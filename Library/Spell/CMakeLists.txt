# The spell check library (spell.lib) in C, beside the asm: the spell
# check (ICS) on the host's Hunspell (gapi_spell, ICS/icgeospl.goc).
# spell32.gp has the parameters; the 16-bit build keeps spell.gp.
# The controllers (UI/): the spell box (SpellControlClass with
# SuggestListClass), the user dictionary editor
# (EditUserDictionaryControlClass) and the thesaurus (ThesControlClass).
# Hyphenation (IH) on the host's libhyphen (gapi_hyphen, IH/ihCalls.goc),
# the thesaurus (ET/thes.goc) on the host's MyThes (gapi_thes).
add_subdirectory(Art)
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(sp ${CMAKE_CURRENT_SOURCE_DIR})
# The objects of the controllers' UI (UI/uiManager.ui, uic -g), GPC_SPELL
# as local.mk has it; the binary directory first: "Art/mkr*.ui" are then
# the pictures cvtpcx made (Art/CMakeLists.txt).
geos_uic(spellUI ${sp}/UI/uiManager.ui
         PROLOG ${sp}/spellInt.goh
         RESOURCES SpellControlUI SpellControlToolboxUI EditUserDictControlUI
                   AppTCMonikerResource ControlStrings Strings
                   ThesControlUI ThesControlToolboxUI
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${sp} ${sp}/UI
         DEFINITIONS GPC_SPELL
         DEPENDS spell_art
         # (the reply bar's wrap after two children on a vertical screen:
         # goc has the hint without data)
         OMIT_VARDATA GenInteraction:HINT_WRAP_AFTER_CHILD_COUNT_IF_VERTICAL_SCREEN)
geos_geode(spell GP spell32.gp REV spell.rev
           GOC ${sp}/ICS/spell.goc ${sp}/ICS/icsThread.goc
               ${sp}/ICS/geos_asmcalls.goc ${sp}/ICS/icgeospl.goc
               ${sp}/IH/ihCalls.goc ${sp}/ET/thes.goc
               ${sp}/UI/uiSuggestList.goc ${sp}/UI/uiSpell.goc
               ${sp}/UI/uiEditUserDict.goc ${sp}/UI/thesCtrl.goc
               ${spellUI_UI_GOC}
           GOC_DEPENDS ${spellUI_UI_GOH}
           INCLUDES ${sp} ${spellUI_UI_DIR})
