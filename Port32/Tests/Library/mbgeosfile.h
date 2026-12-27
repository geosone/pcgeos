/*
 * mbgeosfile.h -- files of the library tests, seen by GEOS.
 *
 * The files the Mailbox library and the test drivers make ("Mbox Admin
 * File", "Messages 0", "dmtrans.log") have GEOS names; a host may map them
 * (on DOS "MBOX_ADM.000"), so a test looks at them through the GEOS file
 * API in the private data directory and never through the host path.
 * `rel' is "PRIVDATA/<path>" (the other directories are not used).
 */
#ifndef MBGEOSFILE_H
#define MBGEOSFILE_H

#include <file.h>
#include <string.h>

static FileHandle MBGOpen(const char *rel, FileAccessFlags flags)
{
    char name[200], *p;
    FileHandle fh;

    if (strncmp(rel, "PRIVDATA/", 9))
	return 0;
    strncpy(name, rel + 9, sizeof(name) - 1);
    name[sizeof(name) - 1] = 0;
    for (p = name; *p; p++)
	if (*p == '/')
	    *p = '\\';
    FilePushDir();
    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen(name, flags | FILE_DENY_NONE);
    FilePopDir();
    return fh;
}

static int MBGExists(const char *rel)
{
    FileHandle fh = MBGOpen(rel, FILE_ACCESS_R);

    if (fh)
	FileClose(fh, FALSE);
    return fh != 0;
}

/* the first bytes of the file (0-terminated), the length; -1 if not there */
static long MBGRead(const char *rel, char *buf, unsigned size)
{
    FileHandle fh = MBGOpen(rel, FILE_ACCESS_R);
    long got;

    if (!fh)
	return -1;
    got = FileRead(fh, buf, size - 1, FALSE);
    if (got < 0)
	got = 0;
    buf[got] = 0;
    FileClose(fh, FALSE);
    return got;
}

/* a plain GEOS file with these bytes (an existing one is emptied) */
static int MBGWrite(const char *rel, const char *data, unsigned size)
{
    char name[200], *p;
    FileHandle fh;

    if (strncmp(rel, "PRIVDATA/", 9))
	return 0;
    strncpy(name, rel + 9, sizeof(name) - 1);
    name[sizeof(name) - 1] = 0;
    for (p = name; *p; p++)
	if (*p == '/')
	    *p = '\\';
    FilePushDir();
    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
			  FILE_DENY_NONE, 0);
    FilePopDir();
    if (!fh)
	return 0;
    FileWrite(fh, data, size, FALSE);
    FileClose(fh, FALSE);
    return 1;
}

/* the file is deleted (not there: nothing) */
static void MBGDelete(const char *rel)
{
    char name[200], *p;

    if (strncmp(rel, "PRIVDATA/", 9))
	return;
    strncpy(name, rel + 9, sizeof(name) - 1);
    name[sizeof(name) - 1] = 0;
    for (p = name; *p; p++)
	if (*p == '/')
	    *p = '\\';
    FilePushDir();
    FileSetStandardPath(SP_PRIVATE_DATA);
    FileDelete(name);
    FilePopDir();
}

#endif
