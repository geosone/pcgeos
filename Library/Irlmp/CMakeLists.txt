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
               ${il}/Main/mainProcess.goc ${il}/Main/mainUtils.goc
               ${il}/Isap/isapInitExit.goc ${il}/Isap/isapRequest.goc
               ${il}/Isap/isapCallback.goc ${il}/Isap/isapUtils.goc
               ${il}/IrlapFsm/irlapfsmCode.goc ${il}/IrlapFsm/irlapfsmActions.goc
               ${il}/IrlapFsm/irlapfsmUtils.goc
               ${il}/StationFsm/stationfsmCode.goc ${il}/StationFsm/stationfsmEvents.goc
               ${il}/StationFsm/stationfsmActions.goc ${il}/StationFsm/stationfsmUtils.goc
               ${il}/LsapFsm/lsapfsmUtils.goc ${il}/LsapFsm/lsapfsmCode.goc
               ${il}/LsapFsm/lsapfsmEvents.goc ${il}/LsapFsm/lsapfsmActions.goc
               ${il}/Irlmp/irlmpInitExit.goc ${il}/Irlmp/irlmpUtils.goc
               ${il}/Irlmp/irlmpCallback.goc ${il}/Irlmp/irlmpC.goc
               ${il}/Irlmp/irlmpApi.goc
               ${il}/Ttp/ttpApi.goc ${il}/Ttp/ttpCallback.goc ${il}/Ttp/ttpC.goc
               ${il}/Ttp/ttpQueue.goc ${il}/Ttp/ttpUtils.goc
               ${il}/Ias/iasCode.goc ${il}/Ias/iasClientEvents.goc
               ${il}/Ias/iasClientActions.goc ${il}/Ias/iasConfirm.goc
               ${il}/Ias/iasIrlmp.goc ${il}/Ias/iasUtils.goc
               ${il}/Ias/iasServerEvents.goc ${il}/Ias/iasServerActions.goc
               ${il}/Ias/iasServerCallback.goc ${il}/Ias/iasServerProcess.goc
               ${il}/Ias/iasServerSend.goc ${il}/Irlmp/irlmpIas.goc
               ${il}/Irdb/irdbGetValueInternal.goc
           GOC_DEPENDS ${il}/irlmpInt.goh ${PROJECT_SOURCE_DIR}/Driver/Socket/IRLAP/irlapClient.h ${PROJECT_SOURCE_DIR}/Library/NetUtils/netutils32.h
           INCLUDES ${il})
