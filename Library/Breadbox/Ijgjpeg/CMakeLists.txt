# The IJG JPEG library (ijgjpeg.geo): the Independent JPEG Group's
# compressor and decompressor (release 6) in C, the files of the 16-bit
# build (Makefile: COMP, DECOMP, API, SUPPT).  The asm error jump
# (ASMTOOLS/asmtoolsManager.asm) is C in SUPPT/JERROR.c.  ijgjpeg32.gp
# has the parameters; the 16-bit build keeps ijgjpeg.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_ijg_src)
foreach(f COMP/JFDCTFLT COMP/JCSAMPLE COMP/JCCOLOR COMP/JCMARKER
          COMP/JFDCTINT COMP/JCPHUFF COMP/JDATADST COMP/JCMASTER
          COMP/JCDCTMGR COMP/JFDCTFST COMP/JCPREPCT COMP/JCINIT
          COMP/JCHUFF COMP/JCCOEFCT COMP/JCMAINCT
          DECOMP/JDSAMPLE DECOMP/JQUANT2 DECOMP/JDATASRC DECOMP/JDMARKER
          DECOMP/JIDCTFST DECOMP/JIDCTINT DECOMP/JDMASTER DECOMP/JDMAINCT
          DECOMP/JDCOLOR DECOMP/JQUANT1 DECOMP/JIDCTFLT DECOMP/JDDCTMGR
          DECOMP/JDCOEFCT DECOMP/JDMERGE DECOMP/JIDCTRED DECOMP/JDINPUT
          DECOMP/JDHUFF DECOMP/JDPOSTCT DECOMP/JDPHUFF
          API/JCAPISTD API/JDTRANS API/JCAPIMIN API/JCOMAPI API/JCTRANS
          API/JDAPIMIN API/JDAPISTD API/JCPARAM
          SUPPT/JERROR SUPPT/JMEMMGR SUPPT/JUTILS SUPPT/JMEMGEOS)
  list(APPEND _ijg_src ${CMAKE_CURRENT_SOURCE_DIR}/${f}.c)
endforeach()
geos_geode(ijgjpeg TREE SYSTEM ${_ijg_src}
           GP ijgjpeg32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/ijgjpeg.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           # the IJG code: method parameters it does not use, and
           # (-1) << n for its masks
           OPTIONS -Wno-unused-parameter -Wno-shift-negative-value)
