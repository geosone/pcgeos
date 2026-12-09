# The math library (Library/Math): the float stack and its routines
# (Float/), the library's entry (Main/), the float format controller
# (UI/) and the older format array routines (Format/).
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

# The objects and strings of the float format controller (uiMain.ui,
# uic -g), its GPC_ONLY variant as the 16-bit build (local.mk).
geos_uic(mathUI ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiMain.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/UI/mathUIClasses.goh
         RESOURCES FloatFormatUI ControlStrings
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS GPC GPC_ONLY)

geos_geode(math TREE SYSTEM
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
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatFormat.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatC.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Float/floatEC.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Format/formatMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/Format/formatUtils.c
           GP math32.gp REV math.rev
           GOC Main/mainMain.goc Float/floatVariable.goc
               UI/uiFormatGlobal.goc UI/uiFormatMethods.goc
               UI/uiFormatInternal.goc UI/uiFormatInternalLow.goc
               UI/uiFormatUtils.goc ${mathUI_UI_GOC}
           GOC_DEPENDS ${mathUI_UI_GOH} ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiFormatInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Float
                    ${CMAKE_CURRENT_SOURCE_DIR}/UI ${mathUI_UI_DIR}
           OPTIONS -fno-builtin)
