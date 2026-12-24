name ffile.lib
type library, single
library cell
library geos
library ui
library ssheet
library parse
library ansic
library math
library text
library grobj
library spool
library ssmeta
longname        "Flat File Database Library"
tokenchars      "FFDL"
tokenid         0
nosort
resource FFExpressionBuilderUI        shared, ui-object, read-only
resource FFEdgeControllerUI           object
resource FFFieldPropertiesUI          shared, ui-object, read-only
resource WarningStrings               lmem
resource FieldDisplayStrings          shared, lmem, read-only
resource PasteErrorStrings            lmem
resource ImpExErrorStrings            lmem
resource ParseErrorStrings            lmem
resource ErrorStrings                 shared, lmem, read-only
resource ControlStrings               shared, lmem, read-only
resource FFRecordControlToolboxUI     shared, ui-object, read-only
resource AppRCPIconMonikerResource    lmem read-only shared
resource FFRecordControlUI            shared, ui-object, read-only
resource FFTreasureChestUI            shared, ui-object 
resource AppIconMonikerResource               lmem read-only shared
entry FlatFileEntry
export  FlatFileDatabaseClass
export  FFTextFieldGuardianClass
export  FFLabelGuardianClass
export  FFTextClass
export  FFExpressionBuilderClass
export  FFFieldPropertiesClass
export  FFTreasureChestClass
export	FFRecordControlClass
export  FFPageLayoutRectClass
export  FFGrObjBodyClass
export  FFEdgeControllerClass
export  FFRCPValueClass
export  FFFPFieldTextClass
export FlatFileInitFile

