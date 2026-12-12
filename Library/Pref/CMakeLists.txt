# The preference modules (system/pref/*.geo) in C, each beside its asm.
# A module joins once it has its own CMakeLists.txt; its pictures stay
# in the Art loop of Library/CMakeLists.txt.
foreach(_mod ConfigUI Prefbg Prefcomp Preffont Prefintl Prefkbd Preflo
             Prefmous Prefos PrefPntC Prefsnd Preftd Prefts Prefvid)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_mod}/CMakeLists.txt)
    add_subdirectory(${_mod})
  endif()
endforeach()
