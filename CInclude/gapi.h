/*
 * gapi.h -- GEOS Host API, C interface (draft, API 1).
 *
 * Where ghal.h gives GEOS what it needs to run on a host (clocks to read,
 * memory, contexts, display, input, files), GAPI is the system
 * management GEOS offers its user as an operating system of its own:
 * setting the clock, printers, power, network, locale, drives.  Under DOS
 * GEOS does these itself (DOS, BIOS, its drivers); on a hosted system
 * they belong to the host, and GAPI hands them to the host's own
 * services.  Design: Port32/GAPI-Concept.md.
 *
 * Conventions (as ghal.h, whose ghal_status and ghal_datetime it uses):
 *   - GHAL_ERR_UNSUPPORTED: this host has no such function;
 *     GHAL_ERR_ACCESS: the host refuses it (no privilege).  The caller
 *     then falls back to GEOS's own way or reports "managed by the host".
 *   - Only the kernel and system libraries call GAPI, never applications.
 */
#ifndef GAPI_H
#define GAPI_H

#include "ghal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GAPI_API_VERSION 1

/* ---------------------------------------------------------------------
 * gapi_session -- how GEOS stands to the host
 * ------------------------------------------------------------------- */

/* May the host ask the user (for a password: polkit on linux) when a
 * change needs more rights?  Off by default; on when GEOS is the user's
 * session ([system] hostRole = session).  A call that asks blocks until
 * the user answered. */
void gapi_set_interactive(int allow);

/* Send ghal_log to the host's system log (linux: the journal, with
 * SYSLOG_IDENTIFIER=geos).  GHAL_ERR_UNSUPPORTED where there is none
 * (dos32); the log then stays where it was. */
ghal_status gapi_log_to_system(void);

/* Is GEOS the system on this host (dos32: yes, there is nothing else),
 * or one program of it (linux)?  The default of [system] hostRole. */
int gapi_host_is_geos(void);

/* What the host said about the last refused or failed call (a D-Bus
 * error name and message, ...), for the log; "" if nothing. */
const char *gapi_last_error(void);

/* ---------------------------------------------------------------------
 * gapi_time -- the host's clock
 * ------------------------------------------------------------------- */

/* Set the host's wall clock to a local date and time (the weekday is
 * ignored).  dos32: DOS's date and time (int 21h/2Bh, 2Dh, as the asm
 * kernel's RestoreMSDOSTime).  linux: systemd-timedated's SetTime over
 * D-Bus (polkit decides, and asks when interactive); without timedated,
 * clock_settime (CAP_SYS_TIME).  GHAL_ERR_ACCESS also when the host
 * synchronizes its clock itself (NTP on). */
ghal_status gapi_time_set_local(const ghal_datetime *dt);

/* ---------------------------------------------------------------------
 * gapi_power -- switching the machine off, rebooting, suspending
 * ------------------------------------------------------------------- */

typedef enum gapi_power_action {
    GAPI_POWER_OFF,
    GAPI_POWER_REBOOT,
    GAPI_POWER_SUSPEND,
    GAPI_POWER_HIBERNATE
} gapi_power_action;

/* Could the action be done now?  GHAL_OK: yes (when interactive, the
 * host may still ask for a password); GHAL_ERR_ACCESS: not without
 * rights; GHAL_ERR_UNSUPPORTED: the machine cannot.  Changes nothing. */
ghal_status gapi_power_can(gapi_power_action a);

/* Do it.  dos32: reboot through the keyboard controller (as EndGeos of
 * bootBoot.asm), off through APM; neither returns when it works.  linux:
 * org.freedesktop.login1 (PowerOff, Reboot, Suspend, Hibernate), which
 * returns: the host then ends the session and GEOS with it. */
ghal_status gapi_power_do(gapi_power_action a);

/* The machine's power: on the mains or a battery, how much is left.
 * -1: the host does not know. */
typedef struct gapi_power_info {
    int ac;             /* 1 on the mains, 0 on the battery */
    int battery;        /* 1 the machine has a battery (0: none known) */
    int charging;       /* 1 the battery charges, 0 it does not */
    int permille;       /* charge left, 0 (none) to 1000 (full) */
    int minutes;        /* time left at this use */
    int low;            /* 1 the battery is low (the host says so) */
} gapi_power_info;

/* Read it.  dos32: APM (int 15h/530Ah); GHAL_ERR_UNSUPPORTED without
 * APM.  linux: /sys/class/power_supply (the batteries of the machine,
 * not those of devices such as a mouse; $GAPI_POWER_SUPPLY names another
 * directory, for tests). */
ghal_status gapi_power_status(gapi_power_info *s);

/* ---------------------------------------------------------------------
 * gapi_print -- the host's printers
 *
 * GEOS renders a job itself (PostScript, later PDF) and hands it to a
 * queue of the host, which does the rest (Port32/GAPI-Concept.md §5).
 * linux: CUPS over IPP on its socket ($CUPS_SERVER if it is a path,
 * else /run/cups/cups.sock).  dos32: none (GEOS's printer drivers write
 * to LPT, COM or a file themselves).
 * ------------------------------------------------------------------- */

#define GAPI_PRINT_NAME_SIZE 128

typedef struct gapi_printer {
    char name[GAPI_PRINT_NAME_SIZE];        /* the host's queue */
    char info[GAPI_PRINT_NAME_SIZE];        /* the name the user sees */
    char location[GAPI_PRINT_NAME_SIZE];
    char makeModel[GAPI_PRINT_NAME_SIZE];
    int  isDefault;
    int  accepting;         /* takes jobs */
    int  state;             /* 3 idle, 4 printing, 5 stopped */
    int  color;
    int  duplex;            /* can print on both sides */
    int  mediaWidth;        /* the default paper (media-default), in */
    int  mediaHeight;       /* points, portrait; 0 if not known */
} gapi_printer;

/* The host's printers, at most max of them; *count is how many there
 * are (may be more than max). */
ghal_status gapi_print_list(gapi_printer *list, int max, int *count);
/* The name of the default printer (LPDEST/PRINTER, else the host's);
 * GHAL_ERR_NOTFOUND if there is none. */
ghal_status gapi_print_default(char *name, size_t size);

typedef enum gapi_doc_format {
    GAPI_DOC_POSTSCRIPT,    /* application/postscript */
    GAPI_DOC_PDF            /* application/pdf */
} gapi_doc_format;

typedef struct gapi_print_job gapi_print_job;

/* A job to a printer: open it, write the document as it is made, close
 * it to print (with the host's job id), or cancel it. */
ghal_status gapi_print_job_open(const char *printer, const char *title,
                                gapi_doc_format format, int copies,
                                int duplex, gapi_print_job **job);
ghal_status gapi_print_job_write(gapi_print_job *job, const void *data,
                                 size_t size);
ghal_status gapi_print_job_close(gapi_print_job *job, uint32_t *jobId);
void        gapi_print_job_cancel(gapi_print_job *job);

/* ---------------------------------------------------------------------
 * gapi_spell -- the host's spelling dictionaries
 *
 * The spell library's engine: Hunspell with the host's dictionaries (a
 * <lang>.aff and <lang>.dic pair, as LibreOffice and Firefox use them).
 * Words and lists are UTF-8; the spell library converts from the GEOS
 * character set.  Dictionaries in UTF-8, ISO8859-1 and ISO8859-15 are
 * taken.  GHAL_ERR_UNSUPPORTED without Hunspell in the build.
 * ------------------------------------------------------------------- */

/* Where the dictionaries are: directories separated by ':' (';' on
 * dos32), NULL for the host's default (linux: $DICPATH, then
 * /usr/share/hunspell and /usr/share/myspell(/dicts)). */
ghal_status gapi_spell_set_path(const char *dirs);

/* The languages there are dictionaries for ("de_DE", "en_US", ...),
 * each ended by a NUL, the list by another; *count how many there are
 * (may be more than fit).  GHAL_ERR_NOSPACE if they did not all fit. */
ghal_status gapi_spell_list(char *langs, size_t size, int *count);

typedef struct gapi_speller gapi_speller;

/* The dictionary of a language: GHAL_ERR_NOTFOUND if there is none,
 * GHAL_ERR_FORMAT if its encoding is not taken. */
ghal_status gapi_spell_open(const char *lang, gapi_speller **sp);
void        gapi_spell_close(gapi_speller *sp);

/* *correct: the word is spelled right. */
ghal_status gapi_spell_check(gapi_speller *sp, const char *word,
                             int *correct);
/* The suggestions for a word, best first, each ended by a NUL, the list
 * by another; *count how many fit. */
ghal_status gapi_spell_suggest(gapi_speller *sp, const char *word,
                               char *list, size_t size, int *count);
/* A word taken as right, or no longer, until the speller is closed
 * (GEOS keeps the user's dictionary itself and adds its words after
 * opening). */
ghal_status gapi_spell_add(gapi_speller *sp, const char *word);
ghal_status gapi_spell_remove(gapi_speller *sp, const char *word);

/* ---------------------------------------------------------------------
 * gapi_hyphen -- the host's hyphenation patterns
 *
 * The spell library's hyphenator: libhyphen with the host's patterns
 * (hyph_<lang>.dic, as LibreOffice uses them).  Words are UTF-8, as
 * gapi_spell's.  GHAL_ERR_UNSUPPORTED without libhyphen in the build.
 * ------------------------------------------------------------------- */

/* Where the patterns are: directories separated by ':' (';' on dos32),
 * NULL for the host's default (linux: $DICPATH, then /usr/share/hyphen
 * and /usr/share/myspell(/dicts)). */
ghal_status gapi_hyphen_set_path(const char *dirs);

typedef struct gapi_hyphenator gapi_hyphenator;

/* The patterns of a language ("de_DE"; hyph_de_DE.dic, else those of
 * the language alone, hyph_de.dic): GHAL_ERR_NOTFOUND if there are
 * none, GHAL_ERR_FORMAT if their encoding is not taken. */
ghal_status gapi_hyphen_open(const char *lang, gapi_hyphenator **hp);
void        gapi_hyphen_close(gapi_hyphenator *hp);

/* Where a word may be broken: the number of characters before each
 * place, ascending; *count how many fit.  Case does not matter. */
ghal_status gapi_hyphen_points(gapi_hyphenator *hp, const char *word,
                               uint16_t *points, size_t size, int *count);

/* ---------------------------------------------------------------------
 * gapi_thes -- the host's thesaurus
 *
 * The spell library's thesaurus: MyThes with the host's thesauri
 * (th_<lang>_v2.idx/.dat, as LibreOffice uses them).  A word has
 * meanings, each with a part of speech and its synonyms.  Words are
 * UTF-8, as gapi_spell's.  GHAL_ERR_UNSUPPORTED without MyThes in the
 * build.
 * ------------------------------------------------------------------- */

/* Where the thesauri are: directories separated by ':' (';' on dos32),
 * NULL for the host's default (linux: $DICPATH, then /usr/share/mythes
 * and /usr/share/myspell(/dicts)). */
ghal_status gapi_thes_set_path(const char *dirs);

typedef struct gapi_thesaurus gapi_thesaurus;

typedef enum {
    GAPI_THES_ADJECTIVE, GAPI_THES_NOUN, GAPI_THES_ADVERB, GAPI_THES_VERB,
    GAPI_THES_OTHER
} gapi_thes_pos;

/* The thesaurus of a language ("de_DE"; th_de_DE_v2, th_de_DE or
 * thes_de_DE, else that of the language alone): GHAL_ERR_NOTFOUND if
 * there is none, GHAL_ERR_FORMAT if its encoding is not taken. */
ghal_status gapi_thes_open(const char *lang, gapi_thesaurus **tp);
void        gapi_thes_close(gapi_thesaurus *tp);

/* Looks a word up (as it is, else in lower case): *meanings how many
 * meanings it has, 0 if it is not there.  The meanings and synonyms
 * below are those of the last word looked up. */
ghal_status gapi_thes_lookup(gapi_thesaurus *tp, const char *word,
                             int *meanings);

/* A meaning (from 0): its part of speech and how many synonyms. */
ghal_status gapi_thes_meaning(gapi_thesaurus *tp, int meaning,
                              gapi_thes_pos *pos, int *synonyms);

/* A synonym (from 0) of a meaning, without the thesaurus' notes in
 * parentheses after it ("blessed (similar term)" is "blessed");
 * GHAL_ERR_NOMEM if it does not fit. */
ghal_status gapi_thes_synonym(gapi_thesaurus *tp, int meaning, int synonym,
                              char *buf, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* GAPI_H */
