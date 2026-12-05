# C port of the float library (Library/Math/Float/*.asm), one C file per
# asm file.  This builds the standalone static library (FP_STANDALONE, no
# kernel, see fpstack.h) for test_ffa and test_mathref; math.geo is built
# from the same sources in ../CMakeLists.txt.  No host math library.
# The asm build (pmake) lists its sources explicitly (mkmf.lst).
add_library(geos_math_float STATIC
  floatFloatToAscii.c
  floatStack.c
  floatTrans.c
  floatLow.c
  floatHigh.c
  floatFixed.c
  floatConstants.c
  floatComp.c
  floatConvert.c
  floatGlobal.c)
target_include_directories(geos_math_float PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(geos_math_float PUBLIC FP_STANDALONE)
