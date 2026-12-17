# The dial-up application (idialup.app): the dialer of the PPP driver and
# the access points it uses, goc of the 16-bit build; IDialppp.asm is
# IDialppp.goc.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(idialup TREE WORLD GP idialup.gp
           GOC IDialup.goc IDialapp.goc IDialUI.goc IDInfo.goc IDialppp.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_idialup geode_socket geode_accpnt)
