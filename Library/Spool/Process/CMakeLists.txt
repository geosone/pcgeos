# The spooler, Process/: the queues and their threads, the ports, the
# application object.
geos_sources(spool
  processLockQueue.c processUtils.c processQueue.c processLoop.c
  processThread.c processPDL.c processPort.c processFile.c
  processCustom.c processNothing.c processError.c processRestart.c
  processGraphics.c processText.c processTables.c processParallel.c
  processSerial.c processC.c processManager.c processLabel.c
  processDualThread.c)
geos_sources(spool_goc processApp.goc processControlPanel.goc)
