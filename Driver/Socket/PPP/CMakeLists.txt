# The PPP socket driver (ppp.drvr) in C, beside the asm.  Stage 1 (Port32/
# ABI.md 13dm): the protocol core (fsm.goc, lcp.c, ipcp.c, pap.c, chap.c,
# md5.c, the MS-CHAP files), the frame layer and driver logic (ppp.goc) and
# the glue that stands where pppMain.asm and pppUtils.asm were (pppGlue.c:
# buffers, timer, send).  Not yet: the serial driver, modem, PAD, the address
# controller's UI, compression (CCP).  ppp32.gp has the parameters; the
# 16-bit build keeps ppp.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(pp ${CMAKE_CURRENT_SOURCE_DIR})
# the address controller's box and the password dialog (pppAddrCtrl.ui; the
# PPPSpecialText class is in pppAddrCtrl.goc)
geos_uic(pppUI ${pp}/pppAddrCtrl.ui
         PROLOG ${pp}/pppUIClasses.goh
         INCLUDES ${pp}
         DEFINITIONS MAX_PHONE_NUMBER_LENGTH=99 MAX_PASSWORD_LENGTH=50
                     MAX_PASSWORD_TEXT_WIDTH=25 MAX_TEXT_OBJ_WIDTH=29
         RESOURCES PPPAddrCtrlUI PPPPasswordUI CHUNKS PhoneTextFilter PPPPasswordStyle)
geos_geode(ppp TREE SYSTEM/SOCKET
           data.c lcp.c ipcp.c pap.c chap.c chap_ms.c des.c md4.c md5.c ip.c slcompress.c ccp.c c_predictor.c
           pppGlue.c pppEntry.c
           GP ppp32.gp PROTOCOL 7.2
           GOC ${pp}/fsm.goc ${pp}/ppp.goc ${pp}/pppDriver.goc ${pp}/pppAddrCtrl.goc
               ${pppUI_UI_GOC}
           GOC_DEPENDS ${pp}/ppp.h ${pp}/pppInt.goh ${pp}/pppUIClasses.goh
                       ${pppUI_UI_GOH}
           GOC_DEFINES CONFIG_ALLOWED MSCHAP USE_CCP PRED_1
           DEFINITIONS CONFIG_ALLOWED MSCHAP USE_CCP PRED_1
           OPTIONS -std=gnu11 -fno-strict-aliasing -Wno-sign-compare -Wno-dangling-else
                   -Wno-incompatible-pointer-types -Wno-unused-label -Wno-missing-braces -Wno-unused-variable -Wno-unused-parameter
                   -Wno-unused-value -Wno-pointer-sign
           INCLUDES ${pp} ${pppUI_UI_DIR} ${PROJECT_SOURCE_DIR}/Library/NetUtils)
