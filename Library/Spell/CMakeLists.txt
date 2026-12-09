# The spell check library (spell.lib) in C, beside the asm. The engine
# is upstream's OpenSpellGEOS (Open/spellopen.c, plain C with its .inc
# files) on its OLX2 data in USERDATA\DICTS, as in the 16-bit build:
# the spell check (ICS), hyphenation (IH/ihCalls.goc) and the thesaurus
# (ET/thes.goc) call it as the asm does. spell32.gp has the parameters;
# the 16-bit build keeps spell.gp. The controllers (UI/): the spell box
# (SpellControlClass with SuggestListClass), the user dictionary editor
# (EditUserDictionaryControlClass) and the thesaurus (ThesControlClass).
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
geos_geode(spell TREE SYSTEM
           ${sp}/Open/spellopen.c GP spell32.gp REV spell.rev
           GOC ${sp}/ICS/spell.goc ${sp}/ICS/icsThread.goc
               ${sp}/ICS/geos_asmcalls.goc
               ${sp}/IH/ihCalls.goc ${sp}/ET/thes.goc
               ${sp}/UI/uiSuggestList.goc ${sp}/UI/uiSpell.goc
               ${sp}/UI/uiEditUserDict.goc ${sp}/UI/thesCtrl.goc
               ${spellUI_UI_GOC}
           GOC_DEPENDS ${spellUI_UI_GOH}
           INCLUDES ${sp} ${spellUI_UI_DIR})
# the engine as the Watcom build compiles it (__GEOS__: the GEOS parts,
# not those of its host test); its Watcom pragmas (code segments,
# symbol names) mean nothing here
set_source_files_properties(${sp}/Open/spellopen.c PROPERTIES
  COMPILE_DEFINITIONS __GEOS__
  COMPILE_OPTIONS -Wno-unknown-pragmas)
