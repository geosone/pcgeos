# munch (munch.app), a game of C: its .goc files built as they are for 32 bits
# (Appl/Breadbox/CMakeLists.txt).
geos_c_game(munch)

# The levels: the game opens SP_USER_DATA/MunchData/Level.dat. In the 16-bit tree
# the directory MUNCHDAT.000 is a GEOS directory whose only file LEVEL_DA.000
# is "Level.dat" (DOS-mangled name).
install(FILES MUNCHDAT.000/LEVEL_DA.000
        DESTINATION USERDATA/MunchData RENAME Level.dat COMPONENT runtree)
