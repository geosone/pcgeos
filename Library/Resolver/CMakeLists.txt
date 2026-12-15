# The resolver library (resolver.geo) in C, beside the asm: one C file for
# each asm file (resolver, resolverActions, resolverCache, resolverComm,
# resolverEvents, resolverUtils, resolverCApi, resolverManager);
# resolverInt.goh has what they share (resolverInt.def).  resolver32.gp has
# the parameters; the 16-bit build keeps resolver.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(rs ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(resolver TREE SYSTEM GP resolver32.gp REV resolver.rev
           GOC ${rs}/resolver.goc ${rs}/resolverActions.goc
               ${rs}/resolverCache.goc ${rs}/resolverComm.goc
               ${rs}/resolverEvents.goc ${rs}/resolverUtils.goc
               ${rs}/resolverCApi.goc ${rs}/resolverManager.goc
           GOC_DEPENDS ${rs}/resolverInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/socket.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/accpnt.goh
           INCLUDES ${rs} ${PROJECT_SOURCE_DIR}/Library/NetUtils)
