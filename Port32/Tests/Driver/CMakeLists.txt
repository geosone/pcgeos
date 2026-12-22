# The drivers (Driver/), each loaded by the C kernel.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
# the C keyboard driver (Driver/Keyboard): every layout, against tables read
# from the asm maps by Port32/tools/kmaprows.awk
set(KBD_LAYOUTS kbd kbd_dvrk t1000 kbdb_cf kbd_csa kbde_cf kbde_df kbdn_df kbde_be
    kbde_fr kbdn_fr kps1_fr kbde_sf kbde_gr kbdn_gr kbde_sg kbdn_sg kbde_it
    kbdn_it kbde_no kbdn_no kbde_po kbde_sp kbdn_sp kbde_sv kbdn_sv kbdt_sv
    kbde_uk kbdn_uk)
geos_test_program(test_kbd EMBED ${KBD_LAYOUTS})
geos_add_test(driver.keyboard test_kbd)

# the C host mouse driver (Driver/Mouse) through the input manager
geos_test_program(test_mouse EMBED hostmse)
geos_add_test(driver.mouse test_mouse)

# dos32: the PS/2 mouse drivers (Driver/Mouse/PS2, imps2) on the 8042
if(GEOS_HOST STREQUAL "dos32")
  geos_test_program(test_ps2mouse EMBED ps2 imps2)
  geos_add_test(driver.mouse.ps2 test_ps2mouse)
  # the INT 33h drivers (GenMouse, ctm, ctmabs) on dosrun's MOUSE.EXE
  geos_test_program(test_int33mouse EMBED genmouse ctm ctmabs)
  geos_add_test(driver.mouse.int33 test_int33mouse)
  # the pen digitizer drivers (Pqpen, GridPen, CandTPen, CasioPen, AlpsPen):
  # loading, tables, the Alps calibration; their hardware is not there
  geos_test_program(test_penmouse EMBED pqpen gridpen candtpen casiopen alpspen)
  geos_add_test(driver.mouse.pens test_penmouse)
endif()

# the serial mouse drivers (Driver/Mouse/MSSer, LogiSer, MSys) on the C
# serial driver, COM1 a pseudo terminal of the host, the test the mouse
if(GEOS_HOST STREQUAL "linux")
  geos_test_program(test_sermouse EMBED stream serial msser logiser msys gazelle scripen
    LIBS geos_kernel util pthread)
  geos_add_test(driver.mouse.serial test_sermouse)
endif()

# the C host power driver (Driver/Power) on GAPI, the notifications
geos_test_program(test_power EMBED hostpwr)
geos_add_test(driver.power test_power)

# the C ports of the DOS power drivers (Driver/Power: NoPower; dos32
# also hltpwr, APM11, APM10 on QEMU's SeaBIOS, APM 1.2)
if(GEOS_HOST STREQUAL "dos32")
  geos_test_program(test_pwrdrv EMBED nopower hltpwr apm11 apm10)
  geos_add_test(driver.power.hltpwr test_pwrdrv hltpwr)
  geos_add_test(driver.power.apm11 test_pwrdrv apm11)
  geos_add_test(driver.power.apm10 test_pwrdrv apm10)
else()
  geos_test_program(test_pwrdrv EMBED nopower)
endif()
geos_add_test(driver.power.nopower test_pwrdrv nopower)

# the stream driver (Driver/Stream/stream.c): buffers, notifiers, threads
geos_test_program(test_stream EMBED stream)
geos_add_test(driver.stream test_stream)

# the C host video driver (Driver/Video) on ghal_display
geos_test_program(test_video EMBED hostvid)
geos_add_test(driver.video test_video DISPLAY)
if(TARGET geode_vga)
  geos_test_program(test_vga EMBED vga)
  geos_add_test(driver.video.vga test_vga)
endif()
if(TARGET geode_svga)
  geos_test_program(test_svga EMBED svga)
  geos_add_test(driver.video.svga test_svga)
endif()
if(TARGET geode_vga8)
  geos_test_program(test_vga8 EMBED vga8)
  geos_add_test(driver.video.vga8 test_vga8)
  geos_test_program(test_vga8_win EMBED vga8)
  geos_add_test(driver.video.vga8.window test_vga8_win)
endif()
# the monochrome drivers (Driver/Video/Dumb, VGAlike/MEGA) on QEMU's
# VGA: its BIOS sets the CGA, MCGA and EGA monochrome modes
foreach(_mono cga mcga mega)
  if(TARGET geode_${_mono})
    geos_test_program(test_${_mono} EMBED ${_mono})
    geos_add_test(driver.video.${_mono} test_${_mono})
  endif()
endforeach()
if(TARGET geode_vga16)
  # the VESA 64K-color driver (Driver/Video/VGAlike/VGA16) on QEMU's VGA
  geos_test_program(test_vga16 EMBED vga16)
  geos_add_test(driver.video.vga16 test_vga16)
  # and through the VESA window, as on a VBE 1.2 BIOS (the S3 ViRGE)
  geos_test_program(test_vga16_win EMBED vga16)
  geos_add_test(driver.video.vga16.window test_vga16_win)
endif()
if(TARGET geode_vga15)
  # the VESA 32K-color driver (Driver/Video/VGAlike/VGA15)
  geos_test_program(test_vga15 EMBED vga15)
  geos_add_test(driver.video.vga15 test_vga15)
endif()
if(TARGET geode_vga24)
  # the VESA TrueColor driver (Driver/Video/VGAlike/VGA24), and through
  # the window, where three-byte pixels cross its end
  geos_test_program(test_vga24 EMBED vga24)
  geos_add_test(driver.video.vga24 test_vga24)
  geos_test_program(test_vga24_win EMBED vga24)
  geos_add_test(driver.video.vga24.window test_vga24_win)
endif()
if(TARGET geode_ega)
  # the EGA driver (Driver/Video/VGAlike/EGA): 640x350 on the planes
  geos_test_program(test_ega EMBED ega)
  geos_add_test(driver.video.ega test_ega)
endif()

# the CUPS port driver (Driver/Stream/Cups) against a stand-in for CUPS
if(GEOS_HOST STREQUAL "linux")
  geos_test_program(test_cups EMBED cups
                    SOURCES ${GEOS_TESTS_SRC}/Common/fakecups.c
                    INCLUDES ${GEOS_TESTS_SRC}/Common
                             ${PROJECT_SOURCE_DIR}/Driver/Stream/Cups)
  geos_add_test(driver.cups test_cups)
endif()

# the PostScript printer driver (Driver/Printer/PScript, PrintCom) with
# the translation library
geos_test_program(test_pscript EMBED eps pscript
                  INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
geos_add_test(driver.pscript test_pscript)
# (the other printer drivers print through the spooler: ../Library)

# the printer drivers of the Zoomer, JEDI and Pizza devices (the code of the
# desktop drivers, their own devices): their device tables and info
if(TARGET geode_pscriptz AND TARGET geode_pcl4z AND TARGET geode_epson24p)
  geos_test_program(test_printvariants
    EMBED spool ui canon48j canon48z eplx9z epshi24p epshi24z epson24j epson24p
          epson24z epson48j epson48p epson48z epson9j epson9z grpr9j grpr9z
          nec24z ppds24z prop9z propx24j propx24z deskjetj deskjetz dj500cp
          lbpz pcl4j pcl4z pscriptj pscriptz
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.printvariants test_printvariants)
endif()

# the host sound driver (Driver/Sound/Host) under the sound library,
# heard through the tap of ghal_audio "null"
if(GEOS_HOST STREQUAL "linux")
  geos_test_program(test_hostsnd EMBED sound stream hostsnd LIBS geos_kernel m
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.hostsnd test_hostsnd)
endif()

# the PC's sound drivers of dos32 (Driver/Sound/SoundBlaster with the DMA
# driver Driver/DMA/DOSReal, Driver/Sound/Standard) on QEMU's Sound
# Blaster 16, OPL2 and PC speaker (dosrun.sh DOSRUN_SB16: no audio
# backend, never heard)
if(GEOS_HOST STREQUAL "dos32")
  geos_test_program(test_sblaster EMBED sound stream sblaster standard dosreal
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.sblaster test_sblaster)
  set_tests_properties(driver.sblaster PROPERTIES
                       ENVIRONMENT "GEOS_AUDIO=null;DOSRUN_SB16=1")

  # the BestSound Sound Blaster 16 driver (Driver/Sound/BSD16): the
  # same hardware, with mixer, recording and NewWave play
  geos_test_program(test_bsd16 EMBED sound stream bsd16 dosreal
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.bsd16 test_bsd16)
  set_tests_properties(driver.bsd16 PROPERTIES
                       ENVIRONMENT "GEOS_AUDIO=null;DOSRUN_SB16=1")

  # the Sound Blaster Pro one (Driver/Sound/BSD8ST), on the DSP 3.02 of a
  # Pro: its mixer, stereo in the high speed mode
  geos_test_program(test_bsd8st EMBED sound stream bsd8st dosreal
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.bsd8st test_bsd8st)
  set_tests_properties(driver.bsd8st PROPERTIES
                       ENVIRONMENT
                       "GEOS_AUDIO=null;DOSRUN_SB16=1;DOSRUN_SB16_VERSION=0x302")
endif()

# the C serial driver (Driver/Stream/Serial) with a pseudo terminal of
# the host as COM1 ([serial] device1), the test at its far end
if(GEOS_HOST STREQUAL "linux")
  geos_test_program(test_serial EMBED stream serial LIBS geos_kernel util
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.serial test_serial)
endif()

# the C parallel driver (Driver/Stream/Parallel) with a file of the host
# as LPT1 ([parallel] device1)
if(GEOS_HOST STREQUAL "linux")
  geos_test_program(test_parallel EMBED stream parallel
    INCLUDES ${PROJECT_SOURCE_DIR}/CInclude/Internal)
  geos_add_test(driver.parallel test_parallel)
endif()
