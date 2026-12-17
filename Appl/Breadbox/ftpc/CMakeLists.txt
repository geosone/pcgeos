# FTP Client (ftpc.app) on the libraries ftplib, flllib, sitelist and
# parentc: its .goc files as they are (BreadboxApps.cmake); local.mk has
# -DALLOW_SHOW_LOGGING.
geos_bb_app(ftpc
  GOC Classes/FTPPROC.goc UI/EXPIRE.goc UI/FTPUI.goc
  DEFINITIONS ALLOW_SHOW_LOGGING
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI ${CMAKE_CURRENT_SOURCE_DIR}/Classes)
