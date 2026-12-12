#
# lwpref32.gp -- the parameters of lwpref.geo in C (lwpref.goc); the
# 16-bit build keeps lwpref.gp
#
name lwpref.app
longname "Last Words Options"
tokenchars "PREF"
tokenid 0
type    library, single, c-api
library geos
library ui
library config
library saver
library text
library color
library ansic
resource LWPrefUIResource           object
export LWPrefGetPrefUITree
export LWPrefInteractionClass
