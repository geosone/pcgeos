# The mailbox library (mailbox.geo) in C, beside the asm: one C file for
# each asm file (the plain C parts), the goc files for the classes.  The
# layers are ported bottom-up (Port32/ABI.md 13fy on); the geode builds
# from what there is, with the interim files (*Interim.c: "Port32: no X
# yet") for what is missing, and is not part of "all" until the last layer
# is there.  mailbox32.gp has the parameters; the 16-bit build keeps
# mailbox.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(mb ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(mailbox TREE SYSTEM GP mailbox32.gp
           Admin/adminCode.c Admin/adminFix.c Admin/adminInit.c Admin/adminInterim.c UI/uiInterim.c UI/uiProgressInterim.c
           DBQ/dbqCode.c DBQ/dbqEC.c
           DMap/dmap.c
           Main/mainInterim.c Main/mainLibrary.c Main/mainNotify.c
           Main/mainThread.c
           Media/mediaInit.c Media/mediaStatus.c Media/mediaTransport.c
           Message/messageInfo.c Outbox/outboxInit.c Outbox/outboxMedia.c Outbox/outboxNotify.c Outbox/outboxReason.c Outbox/outboxRegister.c Outbox/outboxThread.c Outbox/outboxTransmit.c Outbox/outboxTransmitQ.c Outbox/outboxUtils.c
           Message/messageRegister.c Message/messageUtils.c
           Utils/utilsC.c Utils/utilsCode.c Utils/utilsFormat.c Utils/utilsGlobal.c
           VMStore/vmstoreCode.c
           Inbox/inboxAppToken.c Inbox/inboxFetch.c Inbox/inboxInit.c
           Inbox/inboxRegister.c Inbox/inboxTransWin.c Outbox/outboxTransWin.c
           GOC ${mb}/Main/mainProcess.goc ${mb}/UI/uiStrings.goc ${mb}/UI/uiApplication.goc ${mb}/Message/messageMoniker.goc ${mb}/Message/messageGlyph.goc ${mb}/UI/uiProgress.goc ${mb}/UI/uiOutDialogs.goc ${mb}/UI/uiConfirm.goc ${mb}/UI/uiSendable.goc ${mb}/UI/uiMessageList.goc ${mb}/UI/uiMessagePanel.goc ${mb}/Outbox/outboxPanel.goc ${mb}/Outbox/outboxControlMessageList.goc ${mb}/UI/uiOutboxControl.goc ${mb}/UI/uiAddressControl.goc ${mb}/UI/uiSendDialog.goc
    ${mb}/UI/uiSendControl.goc ${mb}/UI/uiSpoolAddress.goc ${mb}/Outbox/outboxTransportMenu.goc ${mb}/Inbox/inboxPanel.goc ${mb}/Outbox/outboxMessageList.goc ${mb}/UI/uiProgressBox.goc ${mb}/UI/uiProgressGauge.goc ${mb}/Outbox/outboxProgress.goc
           GOC_DEPENDS ${mb}/mailboxInt.goh ${mb}/mailboxInt.h
                       ${mb}/mailboxTypes.h
                       ${PROJECT_SOURCE_DIR}/CInclude/mailbox.goh
           INCLUDES ${mb})
