/*
 * ghal_exec_posix.c -- ghal_exec on POSIX hosts: a program of the host
 * run by fork and exec, waited for (see ghal.h).
 *
 * The child reports a failed exec through a pipe that closes on exec, so
 * "the program could not be started" is told from "the program ended
 * with status 127".  While it runs, SIGINT and SIGQUIT are ignored in
 * GEOS (the program gets them: a console program of the user), as
 * system(3) does.  Under qemu-user (the cross test hosts) a program of
 * the target's format runs, one of the host's does not: that is a
 * program that cannot be started.
 */
#define _GNU_SOURCE 1

#include "ghal.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define EXEC_MAX_ARGS 66        /* DOS tail of 127 characters: 64 words */

static int IsExecutable(const char *path)
{
    struct stat st;

    return stat(path, &st) == 0 && S_ISREG(st.st_mode) &&
           access(path, X_OK) == 0;
}

ghal_status ghal_exec_search(const char *name, char *out, size_t size)
{
    const char *path = getenv("PATH");
    size_t nlen = strlen(name);

    if (!name[0] || strchr(name, '/'))
        return GHAL_ERR_INVAL;
    if (!path || !path[0])
        path = "/usr/bin:/bin";
    while (*path) {
        const char *end = strchr(path, ':');
        size_t dlen = end ? (size_t)(end - path) : strlen(path);
        char cand[4096];

        if (dlen + 1 + nlen + 1 <= sizeof(cand)) {
            memcpy(cand, dlen ? path : ".", dlen ? dlen : 1);
            if (!dlen)
                dlen = 1;
            cand[dlen] = '/';
            memcpy(cand + dlen + 1, name, nlen + 1);
            if (IsExecutable(cand)) {
                if (strlen(cand) >= size)
                    return GHAL_ERR_INVAL;
                strcpy(out, cand);
                return GHAL_OK;
            }
        }
        if (!end)
            break;
        path = end + 1;
    }
    return GHAL_ERR_NOTFOUND;
}

/* the words of a DOS command tail into argv[1...] (argv[0] is set by the
 * caller); the words are copied into `buf'.  The number of arguments
 * including argv[0], or 0 if there are too many. */
static int SplitArgs(const char *args, char *buf, char **argv)
{
    int argc = 1;
    char *d = buf;

    while (args && *args) {
        while (*args == ' ' || *args == '\t')
            args++;
        if (!*args)
            break;
        if (argc >= EXEC_MAX_ARGS)
            return 0;
        argv[argc++] = d;
        while (*args && *args != ' ' && *args != '\t') {
            if (*args == '"') {
                args++;
                while (*args && *args != '"')
                    *d++ = *args++;
                if (*args)
                    args++;
            } else {
                *d++ = *args++;
            }
        }
        *d++ = 0;
    }
    argv[argc] = NULL;
    return argc;
}

ghal_status ghal_exec(const char *program, const char *args, const char *cwd,
                      unsigned flags, int *status)
{
    char buf[1024];
    char *argv[EXEC_MAX_ARGS + 1];
    const char *prog = program;
    int errpipe[2], st = 0, e = 0;
    struct sigaction ign, oint, oquit;
    pid_t pid, w;
    ssize_t n;

    if (status)
        *status = 0;
    if (flags & GHAL_EXEC_COMMAND) {
        const char *sh = getenv("SHELL");

        prog = (sh && sh[0] == '/' && IsExecutable(sh)) ? sh : "/bin/sh";
        argv[0] = (char *) "sh";
        if (args && args[0]) {
            argv[1] = (char *) "-c";
            argv[2] = (char *) args;
            argv[3] = NULL;
        } else {
            argv[1] = NULL;
        }
    } else {
        if (!prog || !prog[0])
            return GHAL_ERR_INVAL;
        if (strlen(args ? args : "") >= sizeof(buf))
            return GHAL_ERR_INVAL;
        argv[0] = (char *) prog;
        if (!SplitArgs(args, buf, argv))
            return GHAL_ERR_INVAL;
    }
    if (pipe2(errpipe, O_CLOEXEC) != 0)
        return GHAL_ERR_HOST;

    memset(&ign, 0, sizeof(ign));
    ign.sa_handler = SIG_IGN;
    sigemptyset(&ign.sa_mask);
    sigaction(SIGINT, &ign, &oint);
    sigaction(SIGQUIT, &ign, &oquit);

    pid = fork();
    if (pid == 0) {
        /* only async-signal-safe calls from here to the exec */
        struct sigaction dfl;

        memset(&dfl, 0, sizeof(dfl));
        dfl.sa_handler = SIG_DFL;
        sigemptyset(&dfl.sa_mask);
        sigaction(SIGINT, &dfl, NULL);
        sigaction(SIGQUIT, &dfl, NULL);
        if (cwd && chdir(cwd) != 0)
            goto fail;
        if (!(flags & GHAL_EXEC_INTERACTIVE)) {
            int nul = open("/dev/null", O_RDWR);

            if (nul >= 0) {
                dup2(nul, 0);
                dup2(nul, 1);
                dup2(nul, 2);
                if (nul > 2)
                    close(nul);
            }
        }
        execv(prog, argv);
fail:
        e = errno;
        (void) !write(errpipe[1], &e, sizeof(e));
        _exit(127);
    }
    close(errpipe[1]);
    if (pid < 0) {
        close(errpipe[0]);
        sigaction(SIGINT, &oint, NULL);
        sigaction(SIGQUIT, &oquit, NULL);
        return GHAL_ERR_HOST;
    }
    do {
        n = read(errpipe[0], &e, sizeof(e));
    } while (n < 0 && errno == EINTR);
    close(errpipe[0]);
    do {
        w = waitpid(pid, &st, 0);
    } while (w < 0 && errno == EINTR);
    sigaction(SIGINT, &oint, NULL);
    sigaction(SIGQUIT, &oquit, NULL);
    if (n == (ssize_t) sizeof(e))
        return e == ENOMEM ? GHAL_ERR_NOMEM : GHAL_ERR_NOTFOUND;
    if (w < 0)
        return GHAL_ERR_HOST;
    if (status)
        *status = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
    return GHAL_OK;
}
