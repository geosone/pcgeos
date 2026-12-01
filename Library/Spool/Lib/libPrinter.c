/*
 * libPrinter.c -- the printers the user installed (the C port of
 * libPrinter.asm), in the ini file:
 *
 *   [printer]
 *   printers = {name...}	the printers, a string section each
 *   count = n			all printers
 *   numPrinters = n		per PrinterDriverType: numPrinters,
 *				numPlotters, numFacsimiles, numCameras,
 *				numOthers
 *   defaultPrinter = n		the default printer's number, for
 *				older Spool versions
 *   defaultPrinterName = name	the default printer's name, which counts
 *
 * and a category per printer, its name, with "type" (the
 * PrinterDriverType) and what the printer driver and port need.
 * The printers list may be a merged list of layered init files
 * ("printers.list = merged"): the factory printers of the lower files
 * and the local ones.  So the number of printers is counted in the list
 * as it is read, and the default printer is kept by its name.
 * A change is told to the installed printers list
 * (MSG_PRINTER_INSTALLED_REMOVED).  Port32: the mailbox's medium
 * notifications (SpoolPrinterNameToMedium) are not sent: there is no
 * mailbox library.
 */
#include "spoolLocal.h"

static const char printerCat[] = "printer";
static const char printersKey[] = "printers";
static const char countKey[] = "count";
static const char defaultKey[] = "defaultPrinter";
static const char defaultNameKey[] = "defaultPrinterName";
static const char typeKey[] = "type";
static const char *const typeKeys[] = {
    countKey, "numPrinters", "numPlotters", "numFacsimiles", "numCameras",
    "numOthers"
};

/* GetTypeKeyString: the count key of a type; PDT_ALL (0xff): all */
static const char *GetTypeKeyString(PrinterDriverType type)
{
    word i = (byte) (type + 1);

    return i < sizeof(typeKeys) / sizeof(typeKeys[0]) ? typeKeys[i]
						      : countKey;
}

/* the count of this ini file (the first one with the key) */
static word ReadLocalCount(const char *key)
{
    word v;

    return InitFileReadInteger(printerCat, key, &v) ? 0 : v;
}

static word AddCount(const char *key, sword by)
{
    word n = (word) (ReadLocalCount(key) + by);

    InitFileWriteInteger(printerCat, key, n);
    return n;
}

PrinterDriverType ReadPrinterDriverType(const char *printer)
{
    word v;

    return InitFileReadInteger(printer, typeKey, &v) ? PDT_PRINTER
						     : (PrinterDriverType) v;
}

typedef struct {
    PrinterDriverType	C_type;
    word		C_count;
} CountData;

static Boolean CountInstalledPrintersCB(const char *section, word num,
					void *data)
{
    CountData *c = data;

    (void) num;
    if ((byte) c->C_type == (byte) PDT_ALL ||
	(byte) ReadPrinterDriverType(section) == (byte) c->C_type)
	c->C_count++;
    return FALSE;
}

/* CountInstalledPrinters: the printers of a type (PDT_ALL: all) in the
 * list as the other readers see it: all init files chained for an
 * unmarked list, the merged list for a marked one */
static word CountInstalledPrinters(PrinterDriverType type)
{
    CountData c;

    c.C_type = type;
    c.C_count = 0;
    (void) InitFileEnumStringSection(printerCat, printersKey, IFRF_READ_ALL,
				     CountInstalledPrintersCB, &c);
    return c.C_count;
}

/* the counts of the ini files cannot be added over layered ini files
 * (equal entries merge, a disabled factory printer keeps its count):
 * the visible list is counted */
word SpoolGetNumPrinters(PrinterDriverType driverType, byte localOnlyFlag)
{
    return localOnlyFlag ? ReadLocalCount(GetTypeKeyString(driverType))
			 : CountInstalledPrinters(driverType);
}

/* SpoolGetPrinterString: TRUE (carry) if there is no such printer */
Boolean SpoolGetPrinterString(PrinterStringInfo *retInfo, word printerNum)
{
    word len;

    if (InitFileReadStringSectionBuffer(printerCat, printersKey, printerNum,
					retInfo->PSI_stringBuf,
					GEODE_MAX_DEVICE_NAME_LENGTH, &len))
	return TRUE;
    retInfo->PSI_stringLength = len;
    retInfo->PSI_driverType = ReadPrinterDriverType(retInfo->PSI_stringBuf);
    return FALSE;
}

void SpoolGetPrinterInfo(void)
{
}

static Boolean SameName(const char *a, const char *b)
{
    while (*a && *a == *b) {
	a++;
	b++;
    }
    return *a == *b;
}

static Boolean DuplicateCB(const char *section, word num, void *data)
{
    (void) num;
    return SameName(section, (const char *) data);
}

/* SpoolCreatePrinter: the number of the new printer; 0xffff (the asm's
 * carry) if one of that name exists */
word SpoolCreatePrinter(const char *printerName, PrinterDriverType driverType)
{
    word n;

    if (InitFileEnumStringSection(printerCat, printersKey, IFRF_READ_ALL,
				  DuplicateCB, (void *) printerName))
	return 0xffff;
    InitFileWriteStringSection(printerCat, printersKey, printerName);
    AddCount(GetTypeKeyString(driverType), 1);
    AddCount(countKey, 1);
    /* the last of the visible list, which has the factory printers too */
    n = (word) (CountInstalledPrinters(PDT_ALL) - 1);
    InitFileWriteInteger(printerName, typeKey, driverType);
    SpoolSendPrintersChanged();
    return n;
}

/* EnsureDefaultPrinterName: an older ini file has only the number of
 * the default printer; its name too, before the list changes */
static void EnsureDefaultPrinterName(void)
{
    PrinterStringInfo psi;
    char name[GEODE_MAX_DEVICE_NAME_SIZE];
    word n, v;

    if (!InitFileReadStringBuffer(printerCat, defaultNameKey, name,
				  sizeof(name), &n) ||
	InitFileReadInteger(printerCat, defaultKey, &v) ||
	SpoolGetPrinterString(&psi, v))
	return;
    InitFileWriteString(printerCat, defaultNameKey, psi.PSI_stringBuf);
}

/* the default printer stays the same printer by its name, whatever is
 * deleted before it; a deleted default printer gives printer 0 */
void SpoolDeletePrinter(word printerNum)
{
    PrinterStringInfo psi;

    EnsureDefaultPrinterName();
    if (SpoolGetPrinterString(&psi, printerNum))
	return;
    InitFileDeleteCategory(psi.PSI_stringBuf);
    InitFileDeleteStringSection(printerCat, printersKey, printerNum);
    AddCount(GetTypeKeyString(psi.PSI_driverType), -1);
    AddCount(countKey, -1);
    SpoolSetDefaultPrinter((word) SpoolGetDefaultPrinter());
    SpoolSendPrintersChanged();
}

/* FindPrinterByName: the number of the printer of that name; -1 if
 * there is none */
static int FindPrinterByName(const char *name)
{
    PrinterStringInfo psi;
    word n;

    for (n = 0; !SpoolGetPrinterString(&psi, n); n++)
	if (SameName(psi.PSI_stringBuf, name))
	    return (int) n;
    return -1;
}

/* by the name (defaultPrinterName) where there is one: printer 0 if no
 * printer has it any more; else by the number of older ini files */
int SpoolGetDefaultPrinter(void)
{
    char name[GEODE_MAX_DEVICE_NAME_SIZE];
    word v, n;
    int num;

    if (!InitFileReadStringBuffer(printerCat, defaultNameKey, name,
				  sizeof(name), &n) && n) {
	num = FindPrinterByName(name);
	return num < 0 ? 0 : num;
    }
    return InitFileReadInteger(printerCat, defaultKey, &v) ? 0 : (int) v;
}

/* the number for older Spool versions and the name */
void SpoolSetDefaultPrinter(word printerNum)
{
    PrinterStringInfo psi;

    InitFileWriteInteger(printerCat, defaultKey, printerNum);
    if (!SpoolGetPrinterString(&psi, printerNum))
	InitFileWriteString(printerCat, defaultNameKey, psi.PSI_stringBuf);
    SpoolSendPrintersChanged();
}
