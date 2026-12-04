/*
 * memory.c -- after memory.asm, which assembled the C library's memory
 * routines (Library/AnsiC/memory_asm.asm: memcpy, memmove, memset ...)
 * into the compression library, for implode.c and explode.c.  On Port32
 * the kernel exports memcpy, memmove, memset and memcmp to every geode
 * (Tools/kexports), so this file has no code.
 */
#include <string.h>
