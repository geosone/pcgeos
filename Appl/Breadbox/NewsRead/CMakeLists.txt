# Breadbox News Reader (newsread.app, an NNTP client on the socket library,
# inetmsg, extui and parentc): its .goc files as they are
# (BreadboxApps.cmake; FOLLOW_IFDEF: the resources of options the product leaves out are none); local.mk has PRODUCT_GPC and GPC_ONLY.
geos_bb_app(newsread FOLLOW_IFDEF
  GOC Art/ActnBarM.goc Art/MListM.goc Art/NaviBarM.goc Localize/strings.goc Main/NDATA2.goc Main/NData3.goc Main/newsdata.goc Main/utils.goc Process/ActnBar.goc Process/AtrList.goc Process/MainList.goc Process/MainView.goc Process/NaviBar.goc Process/PickList.goc Process/PostWin.goc Process/procMain.goc Process/SaveFile.goc Sockets/sockGet.goc Sockets/sockGrps.goc Sockets/sockMain.goc Sockets/sockPost.goc UI/APPUI.goc UIClass/AddDlgC.goc UIClass/glbanim.goc UIClass/gTxtChgC.goc UIClass/HddnBtn.goc UIClass/NApp.goc UIClass/NCONTENT.goc UIClass/NewGrpC.goc UIClass/NTEXT.goc UIClass/ReszeLst.goc UIClass/SettDlgC.goc UIClass/shToolBr.goc UIClass/statdiag.goc UIClass/TitlMkrC.goc 
  C Main/BUCKETHA.c
  DEFINITIONS PRODUCT_GPC GPC_ONLY
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Art ${CMAKE_CURRENT_SOURCE_DIR}/Main
           ${CMAKE_CURRENT_SOURCE_DIR}/UI ${CMAKE_CURRENT_SOURCE_DIR}/Process
           ${CMAKE_CURRENT_SOURCE_DIR}/Sockets ${CMAKE_CURRENT_SOURCE_DIR}/UIClass
           ${CMAKE_CURRENT_SOURCE_DIR}/Localize ${CMAKE_CURRENT_SOURCE_DIR}/GlobeArt)
