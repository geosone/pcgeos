# The IrLMP library (irlmp.geo) in C, beside the asm: one .goc for each
# asm file (the Irdb, Main, Utils directories so far); irlmpInt.goh is what they
# share.  irlmp32.gp has the parameters; the 16-bit build keeps irlmp.gp.
# Port32/ABI.md 13hz.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(il ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(irlmp TREE SYSTEM GP irlmp32.gp
           GOC ${il}/Main/mainLibrary.goc
               ${il}/Irdb/irdbApi.goc ${il}/Irdb/irdbInternal.goc
               ${il}/Irdb/irdbUtils.goc
               ${il}/Utils/utilsEndpoint.goc ${il}/Utils/utilsSet.goc
               ${il}/Utils/utilsPDU.goc ${il}/Utils/utilsUtils.goc
           GOC_DEPENDS ${il}/irlmpInt.goh ${PROJECT_SOURCE_DIR}/Library/NetUtils/netutils32.h
           INCLUDES ${il})
