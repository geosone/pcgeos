##############################################################################
#
# irlapactest.gp -- the application of app.irlapact: the address controller
# of the IRLAP driver (Driver/Socket/IRLAP/irlapAddrCtrl.goc)
#
##############################################################################
name     irlapact.app
longname "IrLAP Address Test"
tokenchars "IRAT"
tokenid    0
type   appl, process, single
class  IRATProcessClass
appobj IraApp
library geos
library ui
library ansic
library socket
library netutils
resource AppResource object
resource Interface object
