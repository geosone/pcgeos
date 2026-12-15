# Port32: the exports of basicdb.gp under their C names (the 16-bit build keeps basicdb.gp).
############################################################################
#
#               Copyright (c) Breadbox Computer Company 1998
#                        -- All Rights Reserved --
#
# PROJECT:      Generic Database System
# MODULE:       Basic Database System
# FILE:         basicDB.gp
#
# AUTHOR:       Gerd Boerrigter
#
# $Header: /Home Bulletin Board/Library/BasicDB/BASICDB.GP 24    7/16/98 18:29 Gerdb $
#
# DESCRIPTION:
#   Geode definitions for the Multimedia Extension Library.
#
# REVISION HISTORY:
#   Date      Name      Description
#   --------  --------  -----------
#   98-03-09  GerdB     Initial version.
#
############################################################################

name basicdb.lib
longname "Basic Database Library"
tokenchars "BDbL"
tokenid 16431

#platform breadbox, geos20   jfh 7/12/99
platform geos201


type    library, single, c-api

#
# Define library entry point
#
# entry   MediaExtLibraryEntry

#
# Libraries: list which libraries are used by the geode.
#
library geos
library ansic

# library hwlib
# exempt hwlib
#
# Resources
#

#
# Exported classes and routines
#
export DataBaseClass

export BasicDBGrabExclusive
export BasicDBStringSearch
export BasicDBCreate
export BasicDBCreateRecord
export BasicDBDuplicateRecord
export BasicDBSaveRecord
export BasicDBDiscardRecord
export BasicDBGetRecord
export BasicDBGetRecordByElemNum
export BasicDBGetRecordByIndex
export BasicDBDeleteRecord
export BasicDBDeleteRecordByID
export BasicDBGetRecordID
export BasicDBGetElemNumFromID
export BasicDBAddField
export BasicDBDeleteField
export BasicDBSetFieldData
export BasicDBGetFieldData
export BasicDBGetPtrToFieldData
export BasicDBGetFieldDataSize
export BasicDBSetFieldName
export BasicDBGetFieldName
export BasicDBGetFieldID
export BasicDBGetFieldIDPtr
export BasicDBIndexCreate
export BasicDBIndexDestroy
export BasicDBIndexElementAdd
export BasicDBIndexElementDelete
export BasicDBIndexGetCount

# 1.1
incminor

export BasicDBGetRecordIDByIndex
export BasicDBReleaseExclusive
export BasicDBIndexElementFind
export BasicDBGetFieldCount

# 1.2
incminor

export BasicDBGetRecordUserID
export BasicDBSetRecordUserID


usernotes "Copyright 1998 Breadbox Computer Company"
