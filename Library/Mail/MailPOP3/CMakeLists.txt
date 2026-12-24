# The POP3 mail client library (mailpop3.lib), the C of the 16-bit build
# (goc, library name mailpop3 as local.mk gives it); mailpop332.gp has the
# exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(mailpop3 TREE SYSTEM GP mailpop332.gp REV MailPOP3.rev
           GOC buffer.goc mailpop3.goc mime.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           DEFINITIONS PRODUCT_NDO2000
           GOC_DEFINES PRODUCT_NDO2000
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode_depends(mailpop3 geode_mailhub)
