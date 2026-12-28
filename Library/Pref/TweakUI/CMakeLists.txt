# The Tweak UI module of Preferences (tweakui.lib in SYSTEM/PREF), in C
# beside the asm: tweakui.goc for tweakui.asm, prefMinuteValue.goc for
# prefMinuteValue.asm (tweakuiProgList.asm is not in the 16-bit build
# either).  tweakui32.gp has the parameters; the 16-bit build keeps
# tweakui.gp.  tweakuiInt.goh has the classes of tweakui.def.
# Port32/ABI.md 13hy.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (tweakui.ui with its sections and the monikers of Art/), uic -g;
# the prolog declares the classes.  The uic target is tweakuiObjs, not to
# clash with tweakui.goc.
geos_uic(tweakuiObjs ${CMAKE_CURRENT_SOURCE_DIR}/tweakui.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/tweakuiUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(tweakui TREE "SYSTEM/PREF" GP tweakui32.gp
           PROTOCOL 2.0
           GOC tweakui.goc prefMinuteValue.goc ${tweakuiObjs_UI_GOC}
           GOC_DEPENDS ${tweakuiObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/tweakuiInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/tweakuiUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${tweakuiObjs_UI_DIR})
