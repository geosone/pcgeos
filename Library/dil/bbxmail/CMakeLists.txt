# The Breadbox mail library (bbxmlib.lib): the mail hub, POP3 and SMTP in one
# library (the C of the 16-bit build, goc); bbxmlib32.gp has the exports under
# their C names (the fast closes as aliases of the closes).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(bbxmlib TREE SYSTEM GP bbxmlib32.gp REV bbxmail.rev
           GOC buffer.goc mail64.goc mailacct.goc mailcomm.goc mailmsg.goc
               mailqp.goc mailStrings.goc mime.goc pop3.goc smtp.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
