# The math library (Library/Math): the float stack and its routines
# (Float/), the library's entry (Main/).
#
# Float/ builds two things from the same sources:
#  - math.geo, the geode, as on 16-bit GEOS (math32.gp; the 16-bit build
#    keeps math.gp);
#  - geos_math_float, a static library without the kernel
#    (FP_STANDALONE), for test_ffa: the Open Watcom dos32 build builds no
#    geodes and runs it too.  No geode or application links it.
add_subdirectory(Float)

if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(math
           ${CMAKE_CURRENT_SOURCE_DIR}/Main/mainMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatVariable.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatStack.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatLow.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatComp.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatConstants.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatHigh.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatFixed.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatTrans.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatConvert.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatFloatToAscii.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatGlobal.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatDateTime.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatC.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatEC.c
           GP math32.gp REV math.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Float
           OPTIONS -fno-builtin)
