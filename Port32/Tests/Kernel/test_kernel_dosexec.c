/*
 * test_kernel_dosexec.c -- DosExec (Library/Kernel/Dosappl, Port32/ABI.md
 * section 13hk): a program of the host run by ghal_exec.
 *
 * The test is its own program: with the argument --child it writes its
 * arguments, one per line, into the file named by the first of them and
 * ends (before any GEOS code runs).  The parent runs it
 *  - by its name (the PATH of the test names the directory of the
 *    program: the host's PATH search) with a quoted argument, in a
 *    working directory given as a path on the top disk: the file is
 *    made there, with the arguments split as DOS does (a quoted word
 *    stays one);
 *  - as a copy in that directory by a path on a disk, and by its bare
 *    name as a last resort from the working directory;
 *  - and checks the errors: no such program, a command tail of more
 *    than 126 characters, a directory instead of a program.
 * The command interpreter (the empty program name, `sh -c' on Linux) runs
 * where the host can run its own programs (not under qemu-user).
 */
#include "kernelC.h"
#include "ghal.h"
#include "hostfs.h"
#include <system.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef GEOS_HOST_DOS32
#include <sys/stat.h>
#endif

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[512], self[512];

static void RemoveTree(const char *path)
{
    ghal_dir *d;
    ghal_fs_info info;
    char name[260], sub[800];

    if (ghal_fs_opendir(path, &d) == GHAL_OK) {
	while (ghal_fs_readdir(d, name, sizeof(name), &info) == GHAL_OK) {
	    sprintf(sub, "%s%c%s", path, HostFSSep(), name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(sub);
	    else {
		ghal_fs_set_attrs(sub, 0);
		ghal_fs_delete(sub);
	    }
	}
	ghal_fs_closedir(d);
    }
    ghal_fs_rmdir(path);
}

/* the contents of a host file ("" if there is none) */
static const char *Contents(const char *rel)
{
    static char buf[512];
    char path[800];
    ghal_file *f;
    size_t n = 0;

    sprintf(path, "%s%c%s", top, HostFSSep(), rel);
    buf[0] = 0;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) == GHAL_OK) {
	ghal_fs_read(f, buf, sizeof(buf) - 1, &n);
	ghal_fs_close(f);
    }
    buf[n] = 0;
    return buf;
}

static void Forget(const char *rel)
{
    char path[800];

    sprintf(path, "%s%c%s", top, HostFSSep(), rel);
    ghal_fs_delete(path);
}

/* --child <file> <args...>: the file in the directory we are run in */
static int Child(int argc, char **argv)
{
    FILE *f;
    int i;

    if (argc < 3 || !(f = fopen(argv[2], "w")))
	return 3;
    for (i = 3; i < argc; i++)
	fprintf(f, "%s\n", argv[i]);
    fprintf(f, "end\n");
    return fclose(f) ? 4 : 0;
}

int main(int argc, char **argv)
{
    char *slash, base[80], args[300];
    DiskHandle topDisk;
    word e;

    if (argc > 1 && !strcmp(argv[1], "--child"))
	return Child(argc, argv);
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = 0x2340;
    strncpy(top, argv[0], sizeof(top) - 8);
    strcpy(self, argv[0]);
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    strcpy(base, slash ? slash + 1 : top);
    if (slash)
	strcpy(slash + 1, "DXTOP");
    else
	strcpy(top, "DXTOP");
    RemoveTree(top);
    CHECK(ghal_fs_mkdir(top) == GHAL_OK);
    FileSetTopHostPath(top);
    KernelThreadInit(PRIORITY_STANDARD);
    topDisk = FileTopDisk();

    CHECK(FileCreateDir("work") == 0);

    /* a program on the PATH, in the working directory work, quoted
     * words kept together; the program's own name is not an argument */
    sprintf(args, "--child ran.txt one \"two  words\" three");
    e = DosExec(base, 0, args, "work", topDisk, 0);
    CHECK(e == 0 && ThreadGetError() == 0);
    CHECK(!strcmp(Contents("work/ran.txt"),
		  "one\ntwo  words\nthree\nend\n"));
    Forget("work/ran.txt");

    /* the same with no working directory given: GEOS's own (the
     * directory the test runs in) */
    e = DosExec(base, 0, "--child dxcwd.txt x", NULL, 0, 0);
    CHECK(e == 0);
    {
	ghal_fs_info info;

	CHECK(ghal_fs_stat("dxcwd.txt", &info) == GHAL_OK);
	ghal_fs_delete("dxcwd.txt");
    }

    /* the program as a copy in work, by a path on the top disk, and by
     * its bare name from the working directory */
#ifndef GEOS_HOST_DOS32
    {
	ghal_file *in, *out;
	char dst[800], buf[4096];
	size_t n;

	sprintf(dst, "%s/work/child", top);
	CHECK(ghal_fs_open(self, GHAL_FS_READ, &in) == GHAL_OK &&
	      ghal_fs_open(dst, GHAL_FS_WRITE | GHAL_FS_CREATE, &out) ==
								GHAL_OK);
	while (ghal_fs_read(in, buf, sizeof(buf), &n) == GHAL_OK && n)
	    ghal_fs_write(out, buf, n, &n);
	ghal_fs_close(in);
	ghal_fs_close(out);
	CHECK(chmod(dst, 0755) == 0);
    }
    e = DosExec("work\\child", topDisk, "--child viapath.txt a", "work",
		topDisk, 0);
    CHECK(e == 0);
    CHECK(!strcmp(Contents("work/viapath.txt"), "a\nend\n"));
    e = DosExec("child", 0, "--child bare.txt b", "work", topDisk, 0);
    CHECK(e == 0);
    CHECK(!strcmp(Contents("work/bare.txt"), "b\nend\n"));
    /* a name that is not there, a directory, a path that is not there */
    CHECK(DosExec("child", 0, "", NULL, 0, 0) == ERROR_FILE_NOT_FOUND);
    CHECK(ThreadGetError() == ERROR_FILE_NOT_FOUND);
    CHECK(DosExec("work", topDisk, "", NULL, 0, 0) == ERROR_FILE_NOT_FOUND);
    CHECK(DosExec("nodir\\child", topDisk, "", NULL, 0, 0) ==
	  ERROR_FILE_NOT_FOUND);
    /* a file that is no program: it cannot be started */
    CHECK(DosExec("work\\viapath.txt", topDisk, "", NULL, 0, 0) ==
	  ERROR_FILE_NOT_FOUND);
#endif
    CHECK(DosExec("no-such-program-xyz", 0, "", NULL, 0, 0) ==
	  ERROR_FILE_NOT_FOUND);
    /* a working directory that is not there */
    CHECK(DosExec(base, 0, "--child x.txt", "nodir", topDisk, 0) ==
	  ERROR_PATH_NOT_FOUND);

    /* the command tail: 126 characters are the most */
    memset(args, 'a', 127);
    args[127] = 0;
    CHECK(DosExec(base, 0, args, NULL, 0, 0) == ERROR_ARGS_TOO_LONG);
    CHECK(ThreadGetError() == ERROR_ARGS_TOO_LONG);
    memcpy(args, "--child tail.txt ", 17);
    args[126] = 0;
    CHECK(DosExec(base, 0, args, "work", topDisk, 0) == 0);
    CHECK(!strncmp(Contents("work/tail.txt"), "aaaa", 4));

    /* the command interpreter: where the host can run its programs */
    if (argc > 1 && !strcmp(argv[1], "shell")) {
	CHECK(DosExec("", 0, "echo shell > shell.txt", "work", topDisk, 0)
	      == 0);
	CHECK(!strcmp(Contents("work/shell.txt"), "shell\n"));
    }

    RemoveTree(top);
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
