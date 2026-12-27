/*
 * ghal_exec_dos.c -- ghal_exec on dos32 (ghal.h): the program run by
 * DOS itself, INT 21h function 4Bh (EXEC, load and execute) in real
 * mode, as the DOS16 loader ran it; the exit status is function 4Dh.
 * The program name, the command tail and the parameter block sit in a
 * block of conventional memory (ghal_dos_mem).  A .BAT file runs through
 * the command interpreter ($COMSPEC), as the asm DosExec did.
 *
 * Port32/ABI.md 13hk: written against the primitives of ghal_dos and
 * checked by compiling only; no DOS run yet.  Not done: the video mode
 * of an interactive console program (GHAL_EXEC_INTERACTIVE gets the
 * program the screen as it is: the video driver would have to leave and
 * enter graphics mode around it).
 */
#include "ghal.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifdef __WATCOMC__
#include <direct.h>
#else
#include <unistd.h>
#endif

#define TAIL_MAX 126            /* a command tail: 127 with the CR */

static int Exists(const char *path)
{
    ghal_fs_info info;

    return ghal_fs_stat(path, &info) == GHAL_OK &&
           !(info.attrs & GHAL_FS_ATTR_DIR);
}

static int HasExt(const char *name)
{
    return strrchr(name, '.') != NULL;
}

ghal_status ghal_exec_search(const char *name, char *out, size_t size)
{
    static const char *const exts[] = { ".COM", ".EXE", ".BAT" };
    const char *path = getenv("PATH");
    size_t nlen = strlen(name);

    if (!name[0] || strpbrk(name, "\\/:"))
        return GHAL_ERR_INVAL;
    while (path && *path) {
        const char *end = strchr(path, ';');
        size_t dlen = end ? (size_t)(end - path) : strlen(path);
        char cand[256];
        unsigned i;

        if (dlen && dlen + 1 + nlen + 5 <= sizeof(cand)) {
            memcpy(cand, path, dlen);
            if (cand[dlen - 1] != '\\' && cand[dlen - 1] != ':')
                cand[dlen++] = '\\';
            memcpy(cand + dlen, name, nlen + 1);
            if (HasExt(name)) {
                if (Exists(cand) && strlen(cand) < size) {
                    strcpy(out, cand);
                    return GHAL_OK;
                }
            } else {
                for (i = 0; i < 3; i++) {
                    strcpy(cand + dlen + nlen, exts[i]);
                    if (Exists(cand) && strlen(cand) < size) {
                        strcpy(out, cand);
                        return GHAL_OK;
                    }
                }
            }
        }
        if (!end)
            break;
        path = end + 1;
    }
    return GHAL_ERR_NOTFOUND;
}

static int IsBatch(const char *path)
{
    size_t n = strlen(path);

    return n > 4 && path[n - 4] == '.' && toupper((unsigned char) path[n - 3]) == 'B'
           && toupper((unsigned char) path[n - 2]) == 'A'
           && toupper((unsigned char) path[n - 1]) == 'T';
}

/* the current drive and directory of DOS: the drive by INT 21h function
 * 0Eh (chdir changes the directory of that drive only) */
static int SetDirectory(const char *dir)
{
    ghal_dos_regs r;

    if (dir[0] && dir[1] == ':') {
        memset(&r, 0, sizeof(r));
        r.eax = 0x0e00;
        r.edx = (uint32_t)(toupper((unsigned char) dir[0]) - 'A');
        if (ghal_dos_int(0x21, &r) != GHAL_OK)
            return 0;
    }
    return chdir(dir) == 0;
}

ghal_status ghal_exec(const char *program, const char *args, const char *cwd,
                      unsigned flags, int *status)
{
    char prog[260], tail[TAIL_MAX + 1], olddir[260];
    const char *spawn = program;
    ghal_dos_mem m;
    ghal_dos_regs r;
    uint8_t *p;
    uint16_t seg, off;
    int changed = 0, ok;
    ghal_status s;
    size_t n;

    if (status)
        *status = 0;
    if (!args)
        args = "";
    tail[0] = 0;
    if (flags & GHAL_EXEC_COMMAND) {
        const char *cs = getenv("COMSPEC");

        spawn = cs && cs[0] ? cs : "C:\\COMMAND.COM";
        if (strlen(args) + 4 > TAIL_MAX)
            return GHAL_ERR_INVAL;
        strcpy(tail, args[0] ? " /C " : "");
        strcat(tail, args);
    } else {
        if (!program || !program[0])
            return GHAL_ERR_INVAL;
        if (IsBatch(program)) {
            const char *cs = getenv("COMSPEC");

            spawn = cs && cs[0] ? cs : "C:\\COMMAND.COM";
            if (strlen(program) + strlen(args) + 6 > TAIL_MAX)
                return GHAL_ERR_INVAL;
            strcpy(tail, " /C ");
            strcat(tail, program);
            if (args[0]) {
                strcat(tail, " ");
                strcat(tail, args);
            }
        } else {
            if (strlen(args) + 1 > TAIL_MAX)
                return GHAL_ERR_INVAL;
            if (args[0]) {
                tail[0] = ' ';
                strcpy(tail + 1, args);
            }
        }
    }
    n = strlen(spawn);
    if (n >= sizeof(prog))
        return GHAL_ERR_INVAL;
    strcpy(prog, spawn);

    /* conventional memory: name 128, parameter block 14, tail 130,
     * two blank FCBs of 20 */
    s = ghal_dos_mem_alloc(512, 0, &m);
    if (s != GHAL_OK)
        return s;
    p = m.ptr;
    memset(p, 0, 512);
    if (strlen(prog) >= 128) {
        ghal_dos_mem_free(&m);
        return GHAL_ERR_INVAL;
    }
    strcpy((char *) p, prog);
    {
        uint8_t *tl = p + 160;          /* length, text, CR */
        uint8_t *blk = p + 128;         /* the parameter block */
        uint8_t *fcb = p + 300;
        uint16_t tailOff = 160, fcbOff = 300;

        tl[0] = (uint8_t) strlen(tail);
        memcpy(tl + 1, tail, tl[0]);
        tl[1 + tl[0]] = 0x0d;
        memset(fcb, ' ', 11);
        memset(fcb + 20, ' ', 11);
        /* environment 0: a copy of ours; tail, FCB1, FCB2 far pointers */
        blk[2] = (uint8_t) tailOff;  blk[3] = (uint8_t)(tailOff >> 8);
        blk[4] = (uint8_t) m.segment; blk[5] = (uint8_t)(m.segment >> 8);
        blk[6] = (uint8_t) fcbOff;   blk[7] = (uint8_t)(fcbOff >> 8);
        blk[8] = (uint8_t) m.segment; blk[9] = (uint8_t)(m.segment >> 8);
        blk[10] = (uint8_t)(fcbOff + 20);
        blk[11] = (uint8_t)((fcbOff + 20) >> 8);
        blk[12] = (uint8_t) m.segment; blk[13] = (uint8_t)(m.segment >> 8);
    }
    seg = m.segment;
    off = 128;

    olddir[0] = 0;
    if (cwd && cwd[0]) {
        /* the current drive and directory, restored afterwards */
        if (!getcwd(olddir, sizeof(olddir)))
            olddir[0] = 0;
        changed = SetDirectory(cwd);
    }

    memset(&r, 0, sizeof(r));
    r.eax = 0x4b00;
    r.ds = seg;
    r.edx = 0;                  /* the name at seg:0 */
    r.es = seg;
    r.ebx = off;
    s = ghal_dos_int(0x21, &r);
    ok = s == GHAL_OK && !(r.flags & 1);
    if (ok) {
        memset(&r, 0, sizeof(r));
        r.eax = 0x4d00;
        if (ghal_dos_int(0x21, &r) == GHAL_OK && status)
            *status = (int)(r.eax & 0xff);
    }
    if (changed && olddir[0])
        (void) SetDirectory(olddir);
    ghal_dos_mem_free(&m);
    if (s != GHAL_OK)
        return s;
    return ok ? GHAL_OK : GHAL_ERR_NOTFOUND;
}
