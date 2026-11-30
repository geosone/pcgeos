# The spell check library (spell.lib) in C, beside the asm: the spell
# check (ICS) on the host's Hunspell (gapi_spell, ICS/icgeospl.goc).
# spell32.gp has the parameters; the 16-bit build keeps spell.gp.
# Not in C yet: hyphenation (IH), the thesaurus (ET), the controllers (UI).
add_subdirectory(Art)
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(sp ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(spell GP spell32.gp REV spell.rev
           GOC ${sp}/ICS/spell.goc ${sp}/ICS/icsThread.goc
               ${sp}/ICS/geos_asmcalls.goc ${sp}/ICS/icgeospl.goc
           INCLUDES ${sp})
