/*
 * libManager.c -- after libManager.asm, which only includes the files of
 * the Lib module: libPaper.c, libPrinter.c, libMisc.c, libDriver.c,
 * libInit.c, libC.c beside their asm files, the page sizes of
 * libTables.asm and the symbol set tables of lib*Tab.asm, which
 * Tools/papergen and Tools/symtabgen make from the asm at build time
 * (../CMakeLists.txt), and libStrings.ui.  Port32: libHost.c (the
 * host's printers) has no asm.
 */
#include "spoolLocal.h"
