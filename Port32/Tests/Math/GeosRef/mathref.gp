##############################################################################
#
# mathref.gp -- geode parameters of the math library reference app.
#
# The app runs the cases of mathref_cases.h through the 16-bit original of
# the math library (software floating point: geosrun.sh points [math]
# coprocessor to a library that does not exist), writes MATHREF.TXT in
# the GEOS top directory and shuts GEOS down.  See README.md.
#
##############################################################################
name     mathref.app
longname "Math Reference"
tokenchars "MREF"
tokenid    0
type	appl, process, single
class	MathRefProcessClass
appobj	MathRefApp
heapspace 2000
library	geos
library	ui
library ansic
library math
resource AppResource ui-object
