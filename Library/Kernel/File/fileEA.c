/*
 * fileEA.c -- Port32: what the extended attribute routines of fileFile.c
 * and fileIO.c share, over
 * FSHOF_GET/SET_EXT_ATTRIBUTES and FSPOF_GET/SET_EXT_ATTRIBUTES of the
 * disk's driver: what they are and where they are kept is the driver's
 * (HostFS: the GeosFileHeader, Driver/IFS/HostFS/hostfsDriver.c).
 */
#include "kernelC.h"
#include "fileMacro.h"

#include <string.h>

word FileEADone(word e)
{
    KernelSetError(e);
    return e;
}

/* the attributes the kernel answers itself: FEA_DISK, and FEA_PATH_INFO
 * when info, the DirPathInfo of where the file was found, is known (a
 * path operation; the handle operations leave it to the driver) */
static Boolean KernelsAttr(FileExtendedAttribute attr, DirPathInfo info)
{
    return attr == FEA_DISK || (attr == FEA_PATH_INFO && info);
}

/* an attribute of the kernel's stored, or its size wrong */
static void KernelsValue(FSDDisk *d, DirPathInfo info,
			 FileExtendedAttribute attr, void *value, word size,
			 word *e)
{
    if (attr == FEA_DISK) {
	if (size < sizeof(DiskHandle))
	    *e = ERROR_ATTR_SIZE_MISMATCH;
	else
	    *(DiskHandle *) value = d->FDK_handle;
    } else if (size < sizeof(DirPathInfo))
	*e = ERROR_ATTR_SIZE_MISMATCH;
    else
	*(DirPathInfo *) value = info;
}

/* TRUE if all of attr was the kernel's (*e its error); else the rest
 * for the driver in *bufferP and *sizeP (in rest or a block *mhP) */
Boolean FileDiskAttr(FSDDisk *d, DirPathInfo info, FileExtendedAttribute attr,
		     void **bufferP, word *sizeP, FileExtAttrDesc *rest,
		     MemHandle *mhP, word *e)
{
    FileExtAttrDesc *a = *bufferP, *r = rest;
    word i, n = 0, kernels = 0;

    *mhP = 0;
    *e = 0;
    if (KernelsAttr(attr, info)) {
	KernelsValue(d, info, attr, *bufferP, *sizeP, e);
	return TRUE;
    }
    if (attr != FEA_MULTIPLE)
	return FALSE;
    for (i = 0; i < *sizeP; i++)
	kernels += KernelsAttr(a[i].FEAD_attr, info);
    if (!kernels)
	return FALSE;
    if (*sizeP - kernels > EA_REST) {
	*mhP = MemAlloc((*sizeP - kernels) * sizeof(FileExtAttrDesc),
			HF_SWAPABLE, HAF_LOCK);
	if (!*mhP) {
	    *e = ERROR_INSUFFICIENT_MEMORY;
	    return TRUE;
	}
	r = MemDeref(*mhP);
    }
    for (i = 0; i < *sizeP; i++) {
	if (!KernelsAttr(a[i].FEAD_attr, info))
	    r[n++] = a[i];
	else
	    KernelsValue(d, info, a[i].FEAD_attr, a[i].FEAD_value,
			 a[i].FEAD_size, e);
    }
    if (*e || !n) {
	if (*mhP)
	    MemFree(*mhP);
	*mhP = 0;
	return TRUE;
    }
    *bufferP = r;
    *sizeP = n;
    return FALSE;
}

/* ---------------------------------------------------------------------
 * All the attributes that can be set (FSHOF/FSPOF_GET_ALL_EXT_ATTRIBUTES,
 * as the DOS driver's dosvceaAllAttrs): a locked block of
 * FileExtAttrDesc with the values after them; a file that is no GEOS
 * file has only its modification time and FileAttrs.
 * ------------------------------------------------------------------- */

