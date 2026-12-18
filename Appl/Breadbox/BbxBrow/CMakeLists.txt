# WebMagick (bbxbrow.app, the Breadbox web browser: HTML on html4par, the
# cookies, parental control, the dial-up shortcut, mail): its .goc files as
# they are (BreadboxApps.cmake; FOLLOW_IFDEF: the resources of options not
# on are none); local.mk has COMPILE_OPTION_FAVORITES and
# GLOBAL_INTERNET_BUILD.  ASMTOOLS/asmtoolsManager.asm has only the Watcom
# stack check (F_CHKSTK) and the progress display queue routines (off).
geos_bb_app(bbxbrow FOLLOW_IFDEF
  GOC ASMTOOLS/asmtoolsManager.goc htmlview/AWATCHER.goc htmlview/GLBANIM.goc htmlview/HTMLVIEW.goc htmlview/ImportG.goc htmlview/LoadURL.goc htmlview/OpenClos.goc htmlview/scrapbk.goc htmlview/StatText.goc htmlview/UIAction.goc htmlview/UIOften.goc htmlview/UIRare.goc init/INIT.goc navigate/BOOKCLAS.goc navigate/BOOKMARK.goc navigate/FAVORCLS.goc navigate/FAVORITE.goc navigate/NAVCACHE.goc navigate/NAVIGATE.goc urldocct/URLDOCCT.goc urldoc/LOCALPAG.goc urldoc/URLDOC.goc urlfetch/URLFETCH.goc urlframe/FRFETCH.goc urlframe/URLFRAME.goc urltext/URLTEXT2.goc urltext/URLTEXT.goc urltext/URLTEXTP.goc 
  DEFINITIONS COMPILE_OPTION_FAVORITES GLOBAL_INTERNET_BUILD
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/htmlview ${CMAKE_CURRENT_SOURCE_DIR}/navigate
           ${CMAKE_CURRENT_SOURCE_DIR}/init ${CMAKE_CURRENT_SOURCE_DIR}/UI
           ${CMAKE_CURRENT_SOURCE_DIR}/urldocct ${CMAKE_CURRENT_SOURCE_DIR}/urldoc
           ${CMAKE_CURRENT_SOURCE_DIR}/urlfetch ${CMAKE_CURRENT_SOURCE_DIR}/urlframe
           ${CMAKE_CURRENT_SOURCE_DIR}/urltext ${CMAKE_CURRENT_SOURCE_DIR}/Art)
