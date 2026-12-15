# The CD Player (cdplay.app) in C, beside the asm: cdplayer.goc for
# cdplayer.asm.  cdplayer32.gp has the parameters; the 16-bit build keeps
# cdplayer.gp (the app is not in that build, no Makefile has it).
# cdplayerInt.goh has the process class of cdplayer.def.  It needs the
# CD-ROM library (Library/CDRom).  Port32/ABI.md 13cz.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (cdplayer.ui and the monikers of mkr*.ui), uic -g.
geos_uic(cdplayerObjs ${cd}/cdplayer.ui
         PROLOG ${cd}/cdplayerUIClasses.goh
         INCLUDES ${cd})

geos_geode(cdplay TREE "WORLD/Desk Accessories" GP cdplayer32.gp REV cdplayer.rev
           GOC ${cd}/cdplayer.goc ${cdplayerObjs_UI_GOC}
           GOC_DEPENDS ${cdplayerObjs_UI_GOH} ${cd}/cdplayerInt.goh
                       ${cd}/cdplayerUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/cdrom.h
           INCLUDES ${cd} ${cdplayerObjs_UI_DIR})
add_dependencies(geode_cdplay geode_cdrom)
