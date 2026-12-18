# The mail hub library (mailhub.lib): the mail socket connection, the
# quoted-printable, Base64 and UU coding, the message header parsing and the
# mail accounts, the C of the 16-bit build; mailhub32.gp has the exports under their C names
# local.mk has PRODUCT_NDO2000 and GPC_PORTAL_SUPPORT.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(mailhub TREE SYSTEM GP mailhub32.gp REV MailHub.rev
           GOC mail64.goc mailacct.goc mailhub.goc mailqp.goc mailStrings.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           DEFINITIONS PRODUCT_NDO2000 GPC_PORTAL_SUPPORT
           GOC_DEFINES PRODUCT_NDO2000 GPC_PORTAL_SUPPORT
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
