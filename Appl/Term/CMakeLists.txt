# GeoComm (term.app), in C beside the asm: one .goc per asm file of the
# PC build (term.gp, local.mk: READ_CHECK, WRITE_CHECK; no TELNET, DOVE,
# RESPONDER, _CHAR_SET, _SPECIAL_KEY, _MODEM_STATUS, _VSER, DBCS, PZ).
# Each module's manager (<module>Manager.goc) has the module's variables
# and @classdecl lines.  No C file for Main/dove.asm, Main/doveDs.asm,
# Main/mainEci.asm, Main/mainConnection.asm (all of them _TELNET,
# _ACCESS_POINT or RESPONDER code),
# Script/scriptEdit.asm and Main/termKeyMacro.asm (none in the PC
# build).
# term32.gp has the parameters; the 16-bit build keeps term.gp.
# termInt.goh has the model.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(termObjs ${CMAKE_CURRENT_SOURCE_DIR}/termui.ui
         DEFINITIONS _LOGIN_SERVER=1
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/termUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

set(_term_goc)
foreach(f Manager Main MakeTables)
  list(APPEND _term_goc FSM/fsm${f}.goc)
endforeach()
foreach(f Manager Main Local)
  list(APPEND _term_goc Screen/screen${f}.goc)
endforeach()
foreach(f Manager Main Local)
  list(APPEND _term_goc Utils/utils${f}.goc)
endforeach()
foreach(f Manager Main In Script)
  list(APPEND _term_goc Serial/serial${f}.goc)
endforeach()
foreach(f Manager Main Local Protocol TimedDialog)
  list(APPEND _term_goc Main/main${f}.goc)
endforeach()
foreach(f Manager Main Local)
  list(APPEND _term_goc File/file${f}.goc)
endforeach()
foreach(f Manager Main Local)
  list(APPEND _term_goc Script/script${f}.goc)
endforeach()

geos_geode(term TREE "WORLD/Extras" GP term32.gp REV term.rev
           GOC ${_term_goc} ${termObjs_UI_GOC}
           GOC_DEPENDS ${termObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/termInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/termProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/termUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/FSM/fsmInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Screen/screenInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Screen/screenMethods.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Utils/utilsInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Serial/serialInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Serial/serialMethods.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Main/mainMethods.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/File/fileInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Script/scriptInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${termObjs_UI_DIR})

# the terminal descriptions GeoComm loads (USERDATA/TERMCAP)
install(FILES Termcap/ansi.tc Termcap/ibm3101.tc Termcap/tty.tc
              Termcap/tvi950.tc Termcap/vt100.tc Termcap/vt52.tc
              Termcap/wyse50.tc
        DESTINATION USERDATA/TERMCAP COMPONENT runtree)
