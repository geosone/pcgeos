/*
 * geosdriver.h -- the strategy routine of a driver in Port32 (the C form
 * of Include/driver.def; Port32/ABI.md section 7.2).
 *
 * A DOS16 driver had a strategy routine called with the function number
 * in di and its arguments in registers, as the .def file of its driver
 * type describes them; the carry flag returned an error.  In Port32 the
 * strategy routine is a C function that takes the function number and
 * the registers in a structure.  Each register is a dword: handles are
 * 32 bits wide (ABI.md section 2), and a "segment:offset" pair is a
 * pointer.  The return value is the carry flag.
 *
 * The file system drivers have their own table of C functions instead
 * (Internal/fsDriver.h).
 *
 * A driver geode defines its DriverInfoStruct as the variable
 * "DriverTable", as glue required; gpgeode puts its address into
 * __geos_module (GM_driverTable).
 *
 *	static Boolean MyStrategy(word function, DriverRegs *r);
 *	DriverInfoStruct DriverTable = {
 *	    DRIVER_STRATEGY(MyStrategy), DA_CHARACTER, DRIVER_TYPE_STREAM
 *	};
 */
#ifndef GEOSDRIVER_H
#define GEOSDRIVER_H

#include <geos.h>
#include <driver.h>

typedef struct {
    dword	DR_ax, DR_bx, DR_cx, DR_dx, DR_si, DR_bp;
    void	*DR_dsSi;	/* ds:si as a pointer */
    void	*DR_esDi;	/* es:di as a pointer */
    dword	DR_di;		/* di as a value (DR_KBD_XLATE_SCAN) */
    void	*DR_esSi;	/* es:si as a pointer */
    void	*DR_bpPtr;	/* bp with its segment as a pointer: ss:bp
			 * (a structure on the stack), ds:bp */
    void	*DR_farPtr;	/* a far pointer in two other registers
			 * (bx:dx, bx:si, dx:cx), as the function
			 * says */
} DriverRegs;

/* TRUE: the carry flag, an error */
typedef Boolean DriverStrategy(word function, DriverRegs *regs);

/* DIS_strategy is declared "void (*)()" in driver.h */
#define DRIVER_STRATEGY(f)	((void (*)()) (void *) (f))
#define DriverStrategyOf(dis)	((DriverStrategy *) (void *) (dis)->DIS_strategy)

/* call the strategy routine of a DriverInfoStruct */
#define DriverCall(dis, function, regs) \
    (DriverStrategyOf(dis)((word) (function), (regs)))

/*
 * The device names of an extended driver (DA_HAS_EXTENDED_INFO).  The asm
 * put them into a resource (a DriverExtendedInfoTable, "xxxStringTab.asm")
 * whose handle glue's relocation stored in DEIS_resource.  A Port32 driver
 * defines the exported variable "DriverDevices" instead, with
 * DEIS_resource 0 in its (writable) DriverTable:
 *
 *	static const char *const names[] = { "Device A", "Device B" };
 *	const DriverDeviceTable DriverDevices = { 2, names, NULL };
 *
 * The names are in the order of the driver's device enum; DDT_info, if
 * not NULL, holds the info word of each device (the asm's
 * DEIT_infoTable).  DDT_stride is the distance of two name pointers,
 * for names in an array of structures (0: an array of pointers):
 *
 *	const DriverDeviceTable DriverDevices = {
 *	    N, &devices[0].name, NULL, sizeof(devices[0])
 *	};
 *
 * When it loads the driver, the kernel makes the DOS16 resource of it
 * (an LMem block with a DriverExtendedInfoTable header, the name table
 * chunk and the info words), owned by the driver, and puts its handle
 * into DEIS_resource before DR_INIT.  Port32/ABI.md 7.2.
 */
typedef struct {
    word		DDT_numDevices;
    const char *const	*DDT_names;
    const word		*DDT_info;	/* NULL: DEIT_infoTable 0 */
    word		DDT_stride;	/* 0: sizeof(char *) */
} DriverDeviceTable;

/*
 * The DriverExtendedInfoTable block of the driver file fh (open, at any
 * position; not loaded: its module is only inspected), with the driver's
 * DriverType in *driverType; 0 if it is no extended driver or has no
 * device table.  For the TOC (the asm read the resource with
 * GeodeSnatchResource).  The caller frees the block.
 */
extern MemHandle DriverFileDeviceTable(FileHandle fh, word *driverType);

#endif /* GEOSDRIVER_H */
