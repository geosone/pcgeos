# CWrite (cwrite.app, the word processor of Breadbox in C), plain goc:
# Document/, Main/ and Ui/ as the Installed/Appl/CWrite makefile has them.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cwrite TREE "WORLD/Extras" GP cwrite.gp
           GOC Document/Dataui.goc Document/Document.goc Document/OpenCl.goc
               Main/Process.goc Ui/uiMain.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-parentheses)
