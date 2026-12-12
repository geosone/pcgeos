# The Lights Out Launcher (lol.geo, SYSTEM/SYSAPPL) in C, beside the asm:
# lol.goc for lol.asm.  "[ui] execOnStartup" starts it; it starts the
# screen saver of "[Lights Out] specific" and quits.  lol32.gp has the
# parameters; the 16-bit build keeps lol.gp.  Port32/ABI.md 13co.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The application object (lol.ui), uic -g; the uic target is lolObjs.
geos_uic(lolObjs ${CMAKE_CURRENT_SOURCE_DIR}/lol.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/lolUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(lol TREE SYSTEM/SYSAPPL GP lol32.gp REV lol.rev
           GOC lol.goc ${lolObjs_UI_GOC}
           GOC_DEPENDS ${lolObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/lolUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${lolObjs_UI_DIR})
