##############################################################################
#
# cookies32.gp -- the Port32 form of cookies.gp: the C names of the
# exports (a Port32 geode exports its C functions by name).
#
##############################################################################
name            cookies.lib
longname        "Cookies"
tokenchars      "Cook"
tokenid         16431
type            library, single, c-api
entry           COOKIES_ENTRY
library         geos
library         ansic
library         netutils
export          CookieFind
export          CookieParse
export          CookieSet
export          CookiesWrite
export          CookieParseTime
