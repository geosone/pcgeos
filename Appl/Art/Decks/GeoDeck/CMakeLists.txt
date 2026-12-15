# The default card deck (geodeck.vm): the VM file with the card bitmaps
# that the cards library (Library/Cards) opens.  mkdeck (Tools/mkdeck)
# reads geodeck.asm and the bitmaps it includes, as Esp and Glue did for
# the 16-bit build, and writes the same file (the block table's in-memory
# handles apart, which Glue left as they were: here 0).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
file(GLOB _deck_asm CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.asm)
set(GEODECK_VM ${CMAKE_CURRENT_BINARY_DIR}/geodeck.vm
    CACHE INTERNAL "the default card deck")
add_custom_command(OUTPUT ${GEODECK_VM}
  COMMAND ${GEOS_MKDECK} -l "Default Deck" -o ${GEODECK_VM}
          ${CMAKE_CURRENT_SOURCE_DIR}/geodeck.asm
  DEPENDS ${GEOS_MKDECK} geos_host_tools ${_deck_asm}
  COMMENT "mkdeck geodeck"
  VERBATIM)
add_custom_target(deck_geodeck ALL DEPENDS ${GEODECK_VM})
# the long name of the file is "Default Deck" (the header); the DOS tree
# has it as GEODECK.VM, the others by its name
if(GEOS_HOST STREQUAL "dos32")
  install(FILES ${GEODECK_VM} DESTINATION USERDATA/DECK COMPONENT runtree)
else()
  install(FILES ${GEODECK_VM} DESTINATION USERDATA/DECK
          RENAME "Default Deck" COMPONENT runtree)
endif()
