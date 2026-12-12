# The screen saver "Swarm" (swarm.geo, SYSTEM/SAVERS) in C: swarm.goc
# beside swarm.asm, the application object of swarm.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(swarmObjs ${CMAKE_CURRENT_SOURCE_DIR}/swarm.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/swarmInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(swarm TREE SYSTEM/SAVERS GP swarm32.gp REV swarm.rev
           GOC swarm.goc ${swarmObjs_UI_GOC}
           GOC_DEPENDS ${swarmObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/swarmInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${swarmObjs_UI_DIR})

add_subdirectory(SwarmPref)
