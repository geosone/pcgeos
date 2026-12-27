# The Global Email program of GlobalPC (email.app, the product without
# PRODUCT_NDO2000: with the fax and import support, parentc and impex): the
# goc sources with the fixes in #ifdef GEOS_PORT32.  The asm of the 16-bit
# build (Styles/: the HTML and rich text styles, the style stack, the time
# zone parser; ASMTOOLS/: the fast file move) is the .goc files of the same
# names (Port32/ABI.md 13hj).  The warnings about integers and pointers are
# on (the sources run on 64 bits); the pointer type ones and the others of
# BreadboxApps.cmake are off.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()


# The sources were written for DOS (case does not matter): the includes of
# "Art/mkrComposeSendLater.goh" name the file mkrcomposeSendLater.goh, and
# <objects/clipbrd.goh> the directory Objects.  A link with the name of the
# include goes to <build>/lc, which is on the include path.
set(_lc ${CMAKE_CURRENT_BINARY_DIR}/lc)
file(MAKE_DIRECTORY ${_lc})
file(CREATE_LINK ${PROJECT_SOURCE_DIR}/CInclude/Objects ${_lc}/objects SYMBOLIC)
file(GLOB_RECURSE _files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
     ${CMAKE_CURRENT_SOURCE_DIR}/*.goh ${CMAKE_CURRENT_SOURCE_DIR}/*.goc
     ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
set(_lower)
foreach(f ${_files})
  string(TOLOWER ${f} _l)
  list(APPEND _lower ${_l})
  set(_real_${_l} ${f})
endforeach()
foreach(f ${_files})
  file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/${f} _incs
       REGEX "^[@#]include[ \t]+\"[^\"]+\"")
  foreach(i ${_incs})
    string(REGEX REPLACE "^[@#]include[ \t]+\"([^\"]+)\".*$" "\\1" _p "${i}")
    string(TOLOWER ${_p} _pl)
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_p} AND DEFINED _real_${_pl})
      get_filename_component(_d ${_p} DIRECTORY)
      file(MAKE_DIRECTORY ${_lc}/${_d})
      file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/${_real_${_pl}} ${_lc}/${_p}
           SYMBOLIC)
    endif()
  endforeach()
endforeach()
file(GLOB_RECURSE _goh ${CMAKE_CURRENT_SOURCE_DIR}/*.goh ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
geos_geode(email FILE email TREE "WORLD" GP email.gp
  OPTIONS ${GEOS_OLD_GOC_OPTIONS}
          -Wno-unknown-pragmas -Wno-parentheses -Wno-switch
          -Wno-unused-parameter -Wno-missing-braces -Wno-unused-value
          -Wno-implicit-fallthrough -Wno-missing-field-initializers
          -Wno-unused-but-set-variable -Wno-unterminated-string-initialization
          -Wno-unused-but-set-parameter -Wno-dangling-pointer
          -Wno-unused-variable -Wno-comment -Wno-incompatible-pointer-types
  GOC ASMTOOLS/asmtoolsManager.goc
      Styles/parseTimezone.goc Styles/stylesStack.goc Styles/stylesStyles.goc
      Folder/folderAccount.goc Folder/folderList.goc Folder/folderMessage.goc
      Folder/folderMove.goc Folder/folderRenameClass.goc
      Mail/mailAdvertisement.goc Mail/mailAttach.goc Mail/mailComposer.goc
      Mail/mailFile.goc Mail/mailImport.goc Mail/mailList.goc
      Mail/mailPrint.goc Mail/mailRead.goc Mail/mailSearch.goc
      Mail/mailSendReceive.goc Mail/mailStyles.goc Mail/mailUIDL.goc
      Main/mainAddress.goc Main/mainApp.goc Main/mainPrimary.goc
      Main/mainProcess.goc Main/mainShowTool.goc Main/mainUtils.goc
      UI/uiIcons.goc UI/uiMain.goc UI/uiStrings.goc
  FOLLOW_IFDEF
  DEFINITIONS EFAX_SUPPORT
  GOC_DEFINES EFAX_SUPPORT
  GOC_DEPENDS ${_goh}
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${_lc} ${CMAKE_CURRENT_SOURCE_DIR}/Styles
           ${CMAKE_CURRENT_SOURCE_DIR}/Art)
