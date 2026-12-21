# Macro Recorder (macror.app): the demo application (MACRODEM/macrodem.goc,
# built as it is for 32 bits) over its engine MACROENG/macroengManager.goc,
# the asm of the input monitors, the recording and the playback thread in C
# beside macroengManager.asm.  macror32.gp has the parameters for the port,
# macror.gp stays that of the 16-bit build.  Port32/ABI.md 13ej.
geos_bb_app(macror GP macror32.gp FOLLOW_IFDEF
  GOC MACRODEM/macrodem.goc MACROENG/macroengManager.goc
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/ART)
