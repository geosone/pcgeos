/*
 * The call of the entry of an import library (MIME_ENTRY_GRAPHIC_EX):
 * the 16-bit build calls the far routine through ProcCallFixedOrMovable,
 * with the routine as the last argument; Port32 has flat code, the entry
 * is a plain C function (htmldrv.h's parameter list, then extFlags).
 */
#ifndef PA_MIMECALL_H
#define PA_MIMECALL_H

#ifdef GEOS_PORT32
static VMBlockHandle PAMimeGraphicEx(_MimeGraphicParams_, dword extFlags,
				     void *pf)
{
    typedef VMBlockHandle (mimeGraphicEx_t)(_MimeGraphicParams_, dword);

    return ((mimeGraphicEx_t *) pf)(mimeType, file, vmf, iad, resolution,
				    watcher, usedMem, mimeStatus,
				    importProgressDataP, extFlags);
}
#define PA_MIME_GRAPHIC_EX	PAMimeGraphicEx
#else
#define PA_MIME_GRAPHIC_EX \
	((pcfm_MimeDrvGraphicEx *) ProcCallFixedOrMovable_pascal)
#endif

#endif
