##############################################################################
#
# picalbum32.gp -- the parameters of picalbum.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of picalbum.gp.  The 16-bit build keeps picalbum.gp.
#
##############################################################################
name picalbum.app

longname "Photo Album"

type appl, process, single

tokenchars "PicA"
tokenid 0

appobj PAApp

class PAProcessClass

stack 8000


library	geos
library ui
library spool
library ansic
library extgraph
library photopc
exempt extgraph
exempt photopc

resource AppResource	            ui-object
resource Interface	                ui-object
resource AlbumScreenResource        ui-object
resource ViewScreenResource         ui-object
resource DialogResource				ui-object
resource PrintSizeOptionsResource	ui-object
resource CameraProgressResource		ui-object
resource AlbumViewResource			object
resource GetPicturesViewResource	object
resource CopyProgressResource           ui-object

export	PAThumbnailListClass
export	PASlideShowDialogClass
export	PAVerticalDynListClass
export	PAPathPopupClass
export	PADrivePopupClass
export	PACameraProgressClass
