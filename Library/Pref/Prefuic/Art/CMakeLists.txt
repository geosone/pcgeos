# The pictures of Library/Pref/Prefuic (the .ui files) made of the PCX
# files here by cvtpcx at build time, into the binary directory: convert
# in CMake (cmake/GeosCvtpcx.cmake).  The .ui file checked in is the
# 16-bit build's; the ctest library.art.pref_prefuic checks that both are
# the same.  The convert script names uicolor.pcx, but the file checked
# in was made of GRID.PCX with pixel 13 masked out (its comment says so;
# the picture is checked in as grid.pcx and renamed here to the upper
# case name, which goes into the comment as given).
include(GeosCvtpcx)

geos_cvtpcx(mkrPrefUIC.ui GRID.PCX -dSM -dSC -dSCGA -f -m13 -t -l -2 -w64
            -y0 -h40 -nPrefUIC)

geos_art(pref_prefuic)
