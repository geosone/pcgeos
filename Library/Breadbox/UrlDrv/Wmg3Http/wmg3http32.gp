##############################################################################
#
# wmg3http32.gp -- the Port32 form of wmg3http.gp: the C names of the
# exports.  Without SSL_ENABLE (the ssl library is not ported): no
# "library ssl", and an https URL is refused (SSL_ENABLE: the ssl library,
# Library/SSL).  With COOKIE_ENABLE:
# netutils and cookies.
#
##############################################################################
name            wmg3http.lib
longname        "HTTP URL Driver"
tokenchars      "URLD"
tokenid         16431
type            library, single, c-api
entry           WMG3HTTPEntry
library         geos
library         ansic
library         socket
library         ui
library         netutils
library         cookies
ifdef SSL_ENABLE
library         ssl
endif
export          URLDrvMain
export          URLDrvAbort
export          URLDrvInfo
export          URLDrvFlush
resource HTMLResource shared lmem data
resource StatusResource shared lmem data
