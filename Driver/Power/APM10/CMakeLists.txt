# The APM 1.0 power management driver (apmpwr.geo): apmpwrManager.asm
# of APM10/ (APM_MINOR_VERSION 0) with ../APMCommon, one C file per asm
# file, on ../Common.  dos32 only: the APM BIOS (int 15h, 53xxh, in real
# mode).  Port32/ABI.md 7.7.
set(apm ../APMCommon)
geos_geode(apm10 TREE SYSTEM/POWER FILE apmpwr
           ../Common/powerCode.c ../Common/powerBattery.c
           ${apm}/apmStrategy.c ${apm}/apmOnOff.c ${apm}/apmUtil.c
           ${apm}/apmRegister.c ${apm}/apmPoll.c ${apm}/apmEsc.c
           ${apm}/apmCustom.c apm10Poll.c
           GOC ../Common/powerUtils.goc ${apm}/apmIdle.goc
               ${apm}/apmPassword.goc ${apm}/apmVerify.goc
               ${apm}/apmStrings.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../Common/powerCommon.h
                       ${CMAKE_CURRENT_SOURCE_DIR}/../APMCommon/apm.h
           GP apmpwr32.gp PROTOCOL 3.0
           DEFINITIONS APM_MINOR_VERSION=0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/../Common
                    ${CMAKE_CURRENT_SOURCE_DIR}/../APMCommon)
