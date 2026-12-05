# The math library (Library/Math/Float).
geos_test_program(test_ffa LIBS geos_math_float)
geos_add_test(math.floatFloatToAscii test_ffa)

# The expected strings of test_ffa must be those of the original GEOS math
# library (reference output in GeosRef/ffaref.txt, see GeosRef/README.md).
# Runs on the build host, also when cross compiling.
if(Python3_Interpreter_FOUND)
  add_test(NAME math.floatFloatToAscii.geosref
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/GeosRef/check_ref.py
                   ${CMAKE_CURRENT_SOURCE_DIR}/ffa_cases.h
                   ${CMAKE_CURRENT_SOURCE_DIR}/test_ffa.c
                   ${CMAKE_CURRENT_SOURCE_DIR}/GeosRef/ffaref.txt)
endif()

# The whole library against the 16-bit original: the cases of
# mathref_cases.h, compared line by line with the output of the original
# (GeosRef/mathref.txt, built into the program; see GeosRef/README.md).
# Every host must give exactly these bits.
geos_test_embed(mathref ${CMAKE_CURRENT_SOURCE_DIR}/GeosRef/mathref.txt
                mathref_txt)
geos_test_program(test_mathref LIBS geos_math_float EMBED mathref)
geos_add_test(math.mathref test_mathref)

# math.geo in the C kernel, each routine by its entry number (math.gp's).
if(GEOS_BUILD_GEODES)
  geos_test_program(test_math EMBED math ui)
  geos_add_test(library.math test_math)
  # (GEOS's math.h declares its own cabs, which gcc knows as a builtin)
  set_source_files_properties(test_math.c PROPERTIES
                              COMPILE_OPTIONS -fno-builtin)
endif()
