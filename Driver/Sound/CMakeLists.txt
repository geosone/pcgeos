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

  # the BestSound drivers of Breadbox (Dirk Lausecker) on the same
  # hardware: the Sound Blaster 16 (BSD16), with mixer, recording and
  # NewWave play beside the sound library's DAC; instruments from
  # bsvoice.asm
  set(bs16_dir ${CMAKE_CURRENT_SOURCE_DIR}/BSD16)
  set(bs16_inst ${CMAKE_CURRENT_BINARY_DIR}/bsd16Instruments.c)
  add_custom_command(OUTPUT ${bs16_inst}
    COMMAND ${GEOS_SBIGEN} -n bsInstruments -t SBIEnvelope -o ${bs16_inst}
            ${bs16_dir}/bsvoice.asm
    DEPENDS ${bs16_dir}/bsvoice.asm ${GEOS_SBIGEN} geos_host_tools
    COMMENT "sbigen bsd16"
    VERBATIM)
  geos_geode(bsd16 TREE SYSTEM/SOUND
             ${bs16_dir}/bsstrate.c
             ${bs16_dir}/bsinit.c
             ${bs16_dir}/bsregs.c
             ${bs16_dir}/bsdelay.c
             ${bs16_dir}/bsint.c
             ${bs16_dir}/bsvoice.c
             ${bs16_dir}/bsdac.c
             ${bs16_dir}/bsstream.c
             ${bs16_dir}/bswav.c
             ${bs16_dir}/bsmixer.c
             ${bs16_dir}/bsrecord.c
             ${bs16_dir}/bsnwav.c
             ${bs16_inst}
             GP BSD16/bsd16_32.gp PROTOCOL 3.0
             INCLUDES ${bs16_dir} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
endif()
