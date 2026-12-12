# The C sound drivers (Internal/soundDrv.h), each beside its asm.  The
# host's (Host/, on ghal_audio) everywhere; on dos32 the PC's own
# (GHAL-Concept.md section 5): the PC speaker (Standard/) and the Sound
# Blaster (SoundBlaster/, with the DMA driver of Driver/DMA), on the
# hardware through ghal_io and GHAL_IRQ_HW.  The protocol is
# SOUND_PROTO of soundDrv.def (3.0).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

add_subdirectory(Host)

if(GEOS_HOST STREQUAL "dos32")
  geos_geode(standard TREE SYSTEM/SOUND
             ${CMAKE_CURRENT_SOURCE_DIR}/Standard/standardStrategy.c
             ${CMAKE_CURRENT_SOURCE_DIR}/Standard/pcCode.c
             GP Standard/standard32.gp PROTOCOL 3.0
             INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Standard
                      ${PROJECT_SOURCE_DIR}/CInclude/Internal)

  # the instruments: sbigen (Tools/sbigen) on soundblasterVoice.asm
  set(sb_dir ${CMAKE_CURRENT_SOURCE_DIR}/SoundBlaster)
  set(sb_inst ${CMAKE_CURRENT_BINARY_DIR}/sbInstruments.c)
  add_custom_command(OUTPUT ${sb_inst}
    COMMAND ${GEOS_SBIGEN} -n sbInstruments -t SBIEnvelope -o ${sb_inst}
            ${sb_dir}/soundblasterVoice.asm
    DEPENDS ${sb_dir}/soundblasterVoice.asm ${GEOS_SBIGEN} geos_host_tools
    COMMENT "sbigen sblaster"
    VERBATIM)
  geos_geode(sblaster TREE SYSTEM/SOUND
             ${sb_dir}/soundblasterStrategy.c
             ${sb_dir}/soundblasterInit.c
             ${sb_dir}/soundblasterRegister.c
             ${sb_dir}/soundblasterTimeDelay.c
             ${sb_dir}/soundblasterInt.c
             ${sb_dir}/soundblasterVoice.c
             ${sb_dir}/soundblasterDAC.c
             ${sb_dir}/soundblasterStream.c
             ${sb_inst}
             GP SoundBlaster/sblaster32.gp PROTOCOL 3.0
             INCLUDES ${sb_dir} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
endif()
