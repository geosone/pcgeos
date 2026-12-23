# SysTray Clock (sclock.app) in C, beside the asm: sclock.goc for
# sclock.asm, the UI by uic -g (sclock.ui).  sclock32.gp has the
# parameters; the 16-bit build keeps sclock.gp.  Port32/ABI.md 13fd.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(sclockObjs ${cd}/sclock.ui
         PROLOG ${cd}/sclockUIClasses.goh
         INCLUDES ${cd})

geos_geode(sclock TREE WORLD GP sclock32.gp REV sclock.rev
           GOC ${cd}/sclock.goc ${sclockObjs_UI_GOC}
           GOC_DEPENDS ${sclockObjs_UI_GOH} ${cd}/sclockInt.goh
                       ${cd}/sclockUIClasses.goh
           INCLUDES ${cd} ${sclockObjs_UI_DIR})
