# Breadbox CD Player (bbxcd.app): the .goc files built as they are for 32
# bits (BreadboxApps.cmake), with the CD audio library cdaudio.lib and its
# driver cdados.drvr (Library/Breadbox/CDAudio, CDADOS).  Port32/ABI.md 13eh.
geos_bb_app(bbxcd FOLLOW_IFDEF
  GOC Main/bbxcd.goc Main/display.goc Main/key.goc Main/pcode.goc
      Main/process.goc Main/subcode.goc Main/timevent.goc Main/txt_strs.goc
      Ui/uimain.goc Ui/uimax.goc)
