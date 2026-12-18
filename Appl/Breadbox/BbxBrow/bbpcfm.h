/*
 * bbpcfm.h -- the calls into the drivers' entry points of WebMagick.
 * The 16-bit build calls them through ProcCallFixedOrMovable_pascal (the
 * entry may be in a movable resource, the arguments are followed by the
 * address); Port32 has C functions for the entries and calls them
 * directly.  BB_PCFM_<entry> are used where the cast of
 * ProcCallFixedOrMovable_pascal to pcfm_<entry> was.  Include it after
 * htmlview.goh.
 */
#ifndef _BBPCFM_H_
#define _BBPCFM_H_

#ifdef GEOS_PORT32

static inline word
BBPcfmURLDrvMain(_URLMainParams_, void *pf)
{
    return ((entry_URLDrvMain *) pf)(request, postData);
}

static inline VMBlockHandle
BBPcfmMimeDrvGraphic(_MimeGraphicParams_, void *pf)
{
    return ((entry_MimeDrvGraphic *) pf)(mimeType, file, vmf, iad,
					 resolution, watcher, usedMem,
					 mimeStatus IMPORT_PROGRESS_DATAP_ARG);
}

static inline dword
BBPcfmMimeDrvText(_MimeTextParams_, void *pf)
{
    return ((entry_MimeDrvText *) pf)(url, mimeType, file, vmf, tad, watcher,
				      usedMem);
}

static inline char *
BBPcfmMimeDrvInfo(_MimeInfoParams_, void *pf)
{
    return ((entry_MimeDrvInfo *) pf)(buf);
}

static inline char *
BBPcfmURLDrvInfo(_URLInfoParams_, void *pf)
{
    return (char *) ((entry_URLDrvInfo *) pf)(buf);
}

static inline void
BBPcfmURLDrvAbort(_URLAbortParams_, void *pf)
{
    ((entry_URLDrvAbort *) pf)(token, state);
}

static inline void
BBPcfmURLDrvFlush(void *pf)
{
    ((void (*)(void)) pf)();
}

#define BB_PCFM_URLDRVMAIN	BBPcfmURLDrvMain
#define BB_PCFM_MIMEDRVGRAPHIC	BBPcfmMimeDrvGraphic
#define BB_PCFM_MIMEDRVTEXT	BBPcfmMimeDrvText
#define BB_PCFM_MIMEDRVINFO	BBPcfmMimeDrvInfo
#define BB_PCFM_URLDRVINFO	BBPcfmURLDrvInfo
#define BB_PCFM_URLDRVABORT	BBPcfmURLDrvAbort
#define BB_PCFM_URLDRVFLUSH	BBPcfmURLDrvFlush

#else

#define BB_PCFM_URLDRVMAIN	((pcfm_URLDrvMain *) ProcCallFixedOrMovable_pascal)
#define BB_PCFM_MIMEDRVGRAPHIC	((pcfm_MimeDrvGraphic *) ProcCallFixedOrMovable_pascal)
#define BB_PCFM_MIMEDRVTEXT	((pcfm_MimeDrvText *) ProcCallFixedOrMovable_pascal)
#define BB_PCFM_MIMEDRVINFO	((pcfm_MimeDrvInfo *) ProcCallFixedOrMovable_pascal)
#define BB_PCFM_URLDRVINFO	((pcfm_URLDrvInfo *) ProcCallFixedOrMovable_pascal)
#define BB_PCFM_URLDRVABORT	((pcfm_URLDrvAbort *) ProcCallFixedOrMovable_pascal)
#define BB_PCFM_URLDRVFLUSH	((pcfm_URLDrvFlush *) ProcCallFixedOrMovable_pascal)

#endif

#endif
