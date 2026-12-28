# The preference modules (system/pref/*.geo) in C, each beside its asm.
# A module joins once it has its own CMakeLists.txt; its pictures stay
# in the Art loop of Library/CMakeLists.txt.
foreach(_mod ConfigUI HPrefCN Prefbg Prefcomp Preffont Prefintl Prefkbd Preflo
             Prefmous Prefos PrefPntC Prefsnd Prefsndn Prefbrow Prefint Prefpag Preftd Prefts Prefvid
             Preflvl Prefsock PrefPM PrefAppl Preflang Preflf Preflink Prefspui Prefuic TweakUI)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_mod}/CMakeLists.txt)
    add_subdirectory(${_mod})
  endif()
endforeach()
