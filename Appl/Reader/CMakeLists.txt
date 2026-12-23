# Book Reader (reader.app) in C, beside the asm: reader.goc for reader.asm,
# the UI by uic -g (reader.ui and the monikers of Art/).  reader32.gp has
# the parameters (no full-screen product); the 16-bit build keeps
# reader.gp.  Port32/ABI.md 13fb.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(readerObjs ${cd}/reader.ui
         PROLOG ${cd}/readerUIClasses.goh
         INCLUDES ${cd} ${cd}/Art ${PROJECT_SOURCE_DIR}/Include)

geos_geode(reader TREE WORLD GP reader32.gp REV reader.rev
           GOC ${cd}/reader.goc ${readerObjs_UI_GOC}
           GOC_DEPENDS ${readerObjs_UI_GOH} ${cd}/readerUIClasses.goh
           INCLUDES ${cd} ${readerObjs_UI_DIR})
