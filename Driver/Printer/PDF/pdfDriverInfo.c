/*
 * pdfDriverInfo.c -- the driver and device info of the PDF printer (the
 * C port of pdfDriverInfo.asm): one device, "PDF (Native)", a 300 dpi
 * 24-bit PDL printer on a file.
 *
 * The PrinterInfo records are filled by position, as esp did (see
 * Tools/psdevinfo2c): <MF_NO_MANUAL, TF_NO_TRACTOR, ASF_TRAY1> puts the
 * tray number into PIO_TRACTOR.
 */
#include "pdfDrv.h"
#include <stddef.h>

typedef struct {
    PrinterInfo		pi;
    GraphicsProperties	hiRes;
} PdfDeviceInfo;

static const PdfDeviceInfo pdfDeviceInfo = {
    {
	0x03, 0x02, PS_PDL,	/* <PT_RASTER, BMF_24BIT>, FC_FILE, smarts */
	0, 0,			/* custom entry, exit */
	0, 0, offsetof(PdfDeviceInfo, hiRes), 0, 0,	/* the modes */
	0, 0,			/* fonts, symbol sets */
	{ 0, 0, 0, 0 },		/* tractor margins */
	{ 0, 0, 0, 0 },		/* ASF margins */
	0x01, 0x00, 32767,	/* paper in, out, width */
	0, 0, 0			/* no UI */
    },
    { 300, 300, 1, 1, 1, BMF_24BIT, 0 }
};

const PrintDeviceEntry printDevices[] = {
    { "PDF (Native)", &pdfDeviceInfo.pi }	/* PD_NATIVE_PDF */
};
const word printNumDevices = sizeof(printDevices) / sizeof(printDevices[0]);

/* the kernel's device table (Port32/ABI.md 7.2): a device's info word is
 * its PrinterConnections, as the generated drivers give it */
static const word printDeviceConnections[] = {
    0x02			/* FC_FILE */
};
const DriverDeviceTable DriverDevices = {
    1, &printDevices[0].PDE_name, printDeviceConnections,
    sizeof(printDevices[0])
};

/* PrintDriverInfo: no ISO or ASCII tables (0ffffh and ";;") */
const PrintDriverInfo printDriverInfo = {
    90,			/* timeout (sec) */
    PR_DONT_RESEND,
    0,			/* PDI_subISOTable */
    0,			/* PDI_asciiTransChars */
    PDT_PRINTER,
    FALSE		/* PDI_uiFeatures */
};

/* the driver table: an extended driver; DEIS_resource 0, the devices are
 * printDevices (Port32/ABI.md 7.6) */
DriverExtendedInfoStruct DriverTable = {
    { DRIVER_STRATEGY(PrintStrategy), DA_HAS_EXTENDED_INFO,
      DRIVER_TYPE_PRINTER },
    0
};
