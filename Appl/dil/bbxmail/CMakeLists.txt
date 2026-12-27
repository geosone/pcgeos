# The Breadbox email program (bbxmail.app: mail folders, composer, reader,
# POP3 and SMTP through bbxmlib, parentc, spell, spool): the goc sources as
# they are, with the fixes in #ifdef GEOS_PORT32.  The asm of the 16-bit
# build (asmcode/: the HTML and rich text styles, the style stack, the time
# zone parser) is the .goc files of asmcode/ of the same names
# (Port32/ABI.md 13hi).  The warnings about integers and pointers are on
# (the sources run on 64 bits; the pointer type warnings are off: the
# address of an array for a pointer to its elements, const); the others of
# BreadboxApps.cmake are off.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

file(GLOB_RECURSE _goh ${CMAKE_CURRENT_SOURCE_DIR}/*.goh ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
geos_geode(bbxmail FILE bbxmail TREE "WORLD" GP bbxmail.gp
  OPTIONS ${GEOS_OLD_GOC_OPTIONS}
          -Wno-unknown-pragmas -Wno-parentheses -Wno-switch
          -Wno-unused-parameter -Wno-missing-braces -Wno-unused-value
          -Wno-implicit-fallthrough -Wno-missing-field-initializers
          -Wno-unused-but-set-variable -Wno-unterminated-string-initialization
          -Wno-unused-but-set-parameter -Wno-dangling-pointer
          -Wno-unused-variable -Wno-comment -Wno-incompatible-pointer-types
  GOC asmcode/parseTimezone.goc asmcode/stylesStack.goc asmcode/stylesStyles.goc
      folder/folderAccount.goc folder/folderList.goc folder/folderMessage.goc
      folder/folderMove.goc folder/folderRenameClass.goc
      mail/mailAtt.goc mail/mailComp.goc mail/mailFile.goc mail/mailList.goc
      mail/mailPrint.goc mail/mailRead.goc mail/mailSearch.goc
      mail/mailSendReceive.goc mail/mailUIDL.goc mail/styles.goc
      main/mainAddr.goc main/mainApp.goc main/mainMisc.goc main/mainPrimary.goc
      main/mainProcess.goc main/mainUtils.goc
      ui/uiIcons.goc ui/uiMain.goc ui/uiStrings.goc
  FOLLOW_IFDEF
  GOC_DEPENDS ${_goh}
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/asmcode
           ${CMAKE_CURRENT_SOURCE_DIR}/Art)
