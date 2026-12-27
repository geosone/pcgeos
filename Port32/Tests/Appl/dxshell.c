/*
 * dxshell.c -- the command interpreter of the launcher test (app.launcher,
 * Port32/ABI.md 13hk): $SHELL for ghal_exec, which the default DOS
 * launcher runs through DosExec.  It writes "dxshell ran" and its
 * arguments into the file the test names by DXSHELL_MARK.
 */
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *mark = getenv("DXSHELL_MARK");
    FILE *f;
    int i;

    if (!mark || !(f = fopen(mark, "w")))
	return 3;
    fprintf(f, "dxshell ran\n");
    for (i = 1; i < argc; i++)
	fprintf(f, "arg %s\n", argv[i]);
    return fclose(f) ? 4 : 0;
}
