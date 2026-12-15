# GeoFrotz (frotz.app), the Z-machine interpreter: its C files (Highlev/,
# Lowlev/, Geos/) and goc files built as they are for 32 bits
# (BreadboxApps.cmake).
geos_bb_app(frotz
  GOC Geos/ui.goc Geos/ginput.goc Geos/gsample.goc Geos/gtext.goc
  C Geos/gmem.c Geos/gpic.c Geos/gscreen.c
    Highlev/input.c Highlev/math.c Highlev/object.c Highlev/random.c
    Highlev/redirect.c Highlev/sound.c Highlev/stream.c Highlev/table.c
    Highlev/text.c Highlev/variable.c
    Lowlev/buffer.c Lowlev/fastmem.c Lowlev/files.c Lowlev/hotkey.c
    Lowlev/main.c Lowlev/process.c Lowlev/screen.c
  DEFINITIONS __GEOS__ "far="
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Geos)
