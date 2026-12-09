# The parse library (parse.geo, "Parse Library") in C, beside the asm:
# one C file per asm file.  The scanner and parser turn formula text into
# tokens, the evaluator computes them on an argument stack (DOS16 byte
# layout) and the float stack of the math library, the dependency code
# keeps the dependency lists of the cells (DB items of the spreadsheet's
# file, DOS16 data; Port32/ABI.md 13bj).  parse32.gp has the parameters;
# the 16-bit build keeps parse.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(parse TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/parseMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseVariables.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseScanner.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseParse.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseWrite.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseFormat.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseEval.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseStack.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseOperators.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseDepend.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseFunctionUtils.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseFunctSingleArgs.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseFunctListArgs.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseFunctFixedArgs.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseFunctStrBoolArgs.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseDateTime.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseError.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseC.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parseEC.c
           GP parse32.gp REV parse.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
