# The SMTP mail client library (mailsmtp.lib), the C of the 16-bit build;
# mailsmtp32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(mailsmtp TREE SYSTEM GP mailsmtp32.gp REV MailSMTP.rev
           GOC mailmsg.goc mailsmtp.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           DEFINITIONS PRODUCT_NDO2000
           GOC_DEFINES PRODUCT_NDO2000
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode_depends(mailsmtp geode_mailhub)
