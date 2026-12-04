/*
 * compressManager.c -- after compressManager.asm, the include list of
 * the compression library: in the C build the files are compiled one
 * by one (Library/Compress/CMakeLists.txt):
 *
 *   compressConstant.h	the constants (compressConstant.def)
 *   compressVariable.h	the state of a call (compressVariable.def)
 *   compressIO.c	ReadData, WriteData (compressIO.asm)
 *   compressMain.c	CompressDecompress (compressMain.asm)
 *   memory.c		the C library's memory routines (memory.asm)
 *   implode.c, explode.c	the PKWARE Data Compression Library
 *
 * This file has no code.
 */
#include "compressConstant.h"
