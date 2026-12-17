# Crossword (cword) in C, beside the asm: one .goc per asm file.
# cword32.gp has the parameters; the 16-bit build keeps cword.gp.
# Stage 1 (Port32/ABI.md 13dj): the engine (cwordEngine, cwordEngineFile)
# with the number reader of cwordFile and CwordHandleError of cwordObscure,
# as a library geode for the test; the application follows.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(cword TREE SYSTEM GP cword32.gp REV cword.rev
           GOC ${cd}/cwordEngine.goc ${cd}/cwordEngineFile.goc
               ${cd}/cwordFile.goc ${cd}/cwordObscure.goc
           GOC_DEPENDS ${cd}/cwordInt.goh
           INCLUDES ${cd})
