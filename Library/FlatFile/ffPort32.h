/*
 * ffPort32.h -- what the 16-bit and the Port32 builds do differently in
 * the flat file database library (macros for the call sites: the 16-bit
 * text of a site stays; Port32/ABI.md 13fi)
 */

/* the cell parameters for SpreadsheetCellAddRemoveDeps: Port32 takes the
 * pointer, the 16-bit one a far pointer as a dword */
#ifdef GEOS_PORT32
#define FF_CELLPARAMS(p)	((void *) (p))
#else
#define FF_CELLPARAMS(p)	((dword) (p))
#endif

#ifdef GEOS_PORT32
/* Port32: the messages to the grobjs of a body take their parameters as
 * the structure of the message (goc -cg), not as the words of cx, dx and
 * bp: FF_SEL*: to the selected grobjs, FF_ALL*: to all, in draw order;
 * the number is that of the parameters, T their types */
#define FF_SEL(body, msg) \
    GrObjBodyProcessSelectedGrObjsCommon(body, msg, NULL, 0, NULL, 0)
#define FF_SEL1(body, msg, T, v) \
    GrObjBodyProcessSelectedGrObjsCommon(body, msg, \
	&(struct { T p0; }){ v }, sizeof(struct { T p0; }), NULL, 0)
#define FF_ALL(body, msg) \
    GrObjBodyProcessAllGrObjsInDrawOrderCommon(body, \
	OCCT_SAVE_PARAMS_DONT_TEST_ABORT, msg, NULL, 0, NULL, 0)
#define FF_ALL2(body, msg, T1, v1, T2, v2) \
    GrObjBodyProcessAllGrObjsInDrawOrderCommon(body, \
	OCCT_SAVE_PARAMS_DONT_TEST_ABORT, msg, \
	&(struct { T1 p0; T2 p1; }){ v1, v2 }, \
	sizeof(struct { T1 p0; T2 p1; }), NULL, 0)
#define FF_ALL1(body, msg, T, v) \
    GrObjBodyProcessAllGrObjsInDrawOrderCommon(body, \
	OCCT_SAVE_PARAMS_DONT_TEST_ABORT, msg, \
	&(struct { T p0; }){ v }, sizeof(struct { T p0; }), NULL, 0)
#endif

/* the VM block of a transfer item's id (a grobj transfer: block in the
 * high word of the dword) and the block of the grobj of oself (the 16-bit
 * segment of the object) */
#ifdef GEOS_PORT32
#define FF_ID_BLOCK(id)		((VMBlockHandle) ((dword) (id) >> 16))
#define FF_OBJ_SEG(p)		(OptrToHandle(oself))
#else
#define FF_ID_BLOCK(id)		SegmentOf(id)
#define FF_OBJ_SEG(p)		SegmentOf(p)
#endif

/* the chunk of an object in a GenControl child or feature list (static
 * data: the optr there is unrelocated, the chunk handle is what the table
 * holds; GenControl resolves the optrs of the names) */
#ifdef GEOS_PORT32
#define FF_CHUNK(o)		OptrToChunk(o)
#else
#define FF_CHUNK(o)		(o)
#endif

/* an optr of a static table (unrelocated in Port32, section 6) where it
 * is used */
#ifdef GEOS_PORT32
#define FF_RESOLVE(o)		GOCR_RESOLVE(o)
#else
#define FF_RESOLVE(o)		(o)
#endif

/* an address passed in a dword (a FloatNum, the value of a field): on
 * Port32 a pointer, a dword holds none on a 64-bit host; and a pointer as
 * the source of a moniker (VMST_FPTR) */
#ifdef GEOS_PORT32
#define FF_ADDR			void *
#define FF_ADDR_OF(p)		((void *) (p))
#define FF_MONIKER_SRC(p)	((optr) (uintptr_t) (p))
#else
#define FF_ADDR			dword
#define FF_ADDR_OF(p)		((dword) (p))
#define FF_MONIKER_SRC(p)	((dword) (p))
#endif
