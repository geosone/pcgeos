/*
 * initfileHigh.c -- the init file API (after initfileHigh.asm, the C
 * stubs of initfileC.asm (what only it has is in initfileC.c) and, for finding the files, Loader/ini.asm).
 *
 * The init files are read on first use: geos.ini in the top directory,
 * then the files that "[paths] ini" of an init file names, up to
 * MAX_INI_FILES (the loader's chain).  Reads search them in that order
 * (IFRF_FIRST_ONLY: the first only, IFRF_READ_ALL: all of them, the
 * values joined by line ends); writes and deletions change the first.
 * The files are layered: a value "@deleted" hides the key in the files
 * after it, and lists marked with key.list merge the lower files'
 * entries with the first file's (see "Layered init files" below).
 * The text lives in memory until InitFileCommit writes the first file
 * back; InitFileSave and InitFileRevert copy it to and from ini.bak in
 * PRIVDATA.  Port32/ABI.md section 13h.
 *
 * Differences from the asm kernel:
 *  - the files of "[paths] ini" are GEOS paths (with a drive name, or
 *    relative to the top directory), not paths of the host;
 *  - without a geos.ini the first file starts empty; InitFileCommit
 *    creates it;
 *  - the init file is not kept open between commits;
 *  - InitFileGrab copies the passed block: what is written while grabbed
 *    goes back into it at InitFileRelease;
 *  - IFRF_READ_ALL also reads into a buffer; a section must fit in the
 *    buffer with its null.
 *
 * Not yet: the /P switch of the loader, geosec.ini, the hash table,
 * InitFileBackupLanguage, InitFilePush/PopPrimaryFile.
 */
#include "initfileInt.h"
#include "initfileConstant.h"
#include "ghal.h"

#include <string.h>

IniText iniFiles[MAX_INI_FILES];
static word iniCount;
static Boolean iniLoaded;
static char iniName[16];		/* of the first, in SP_TOP */

static IniText grabSaved;
static MemHandle grabMem;
static FileHandle grabFile;
static Boolean grabbed;

/* exclusive access, nesting for the thread that has it (callbacks may
 * call the init file routines) */
ThreadHandle iniOwner;
word iniNesting;

static void Load(void);

void PInitFile(void)
{
    ThreadHandle me = KernelThisThread();

    if (iniNesting && iniOwner == me) {
	iniNesting++;
	return;
    }
    KSemP(&initFileSem, KSEM_FOREVER);
    iniOwner = me;
    iniNesting = 1;
    if (!iniLoaded)
	Load();
}

/* ---------------------------------------------------------------------
 * Texts
 */

/* `len' bytes at `data' (up to a C_CTRL_Z) as the text of it */
static Boolean SetText(IniText *it, const char *data, dword len)
{
    const char *eof = memchr(data, INI_EOF, len);
    char *t;

    if (eof)
	len = (dword) (eof - data);
    if (len > INI_MAX_SIZE)
	return FALSE;
    t = ghal_mem_alloc(len + 1, 0);
    if (!t)
	return FALSE;
    memcpy(t, data, len);
    t[len] = INI_EOF;
    it->IT_text = t;
    it->IT_len = (word) len;
    return TRUE;
}

static void FreeText(IniText *it)
{
    if (it->IT_text)
	ghal_mem_free(it->IT_text);
    it->IT_text = NULL;
    it->IT_len = 0;
}

/* replace `del' bytes at `at' by `n' bytes of `ins' */
static Boolean Splice(IniText *it, word at, word del, const char *ins,
		      word n)
{
    dword len = (dword) it->IT_len - del + n;
    char *t = it->IT_text;

    if (len > INI_MAX_SIZE)
	return FALSE;
    if (n > del) {
	t = ghal_mem_resize(t, len + 1);
	if (!t)
	    return FALSE;
	it->IT_text = t;
    }
    memmove(t + at + n, t + at + del, (size_t) (it->IT_len - at - del + 1));
    memcpy(t + at, ins, n);
    it->IT_len = (word) len;
    return TRUE;
}

/* ---------------------------------------------------------------------
 * Loading (OpenIniFiles, SearchForIniPath of Loader/ini.asm)
 */

/* read the file `name' (current directory) into `it' */
static Boolean ReadIniFile(const char *name, FileAccessFlags access,
			   IniText *it)
{
    FileHandle fh = FileOpen(name, access);
    dword size;
    char *data;
    Boolean ok = FALSE;

    if (!fh)
	return FALSE;
    size = FileSize(fh);
    if (size <= INI_MAX_SIZE) {
	data = ghal_mem_alloc(size + 1, 0);
	if (data) {
	    if (FileRead(fh, data, (word) size, FALSE) == size)
		ok = SetText(it, data, size);
	    ghal_mem_free(data);
	}
    }
    FileClose(fh, FALSE);
    return ok;
}

/* the key of [paths] that names the further files: "ini", or
 * "ini<suffix>" after the switch /p<suffix> (GetIniKey) */
static void ChainKey(char *key, word size)
{
    strcpy(key, "ini");
    if (!SysFindArgPrefix("p", 0, key + 3, (word) (size - 3)))
	key[3] = 0;
}

/* the value of [paths] ini of file i: the further files */
static void Chain(word i)
{
    const char *t = iniFiles[i].IT_text;
    word pos, ks, n, start = 0, end;
    char *value, key[40];

    ChainKey(key, sizeof(key));
    if (!IniFindCategory(t, "paths", &pos) ||
	!IniFindKey(t, &pos, key, &ks))
	return;
    n = IniValueSize(t, pos);
    value = ghal_mem_alloc((dword) n + 1, 0);
    if (!value)
	return;
    n = ReconstructString(t, pos, value, (word) (n + 1), IFCC_INTACT);
    while (start < n && iniCount < MAX_INI_FILES) {
	for (end = start; end < n && value[end] != ' '; end++)
	    ;
	value[end] = 0;
	if (end > start &&
	    ReadIniFile(value + start, FILE_ACCESS_R | FILE_DENY_W,
			&iniFiles[iniCount]))
	    Chain(iniCount++);
	start = (word) (end + 1);
    }
    ghal_mem_free(value);
}

static void Load(void)
{
    static const char *const names[] = { "geos.ini", "GEOS.INI" };
    word i;

    iniLoaded = TRUE;
    iniCount = 1;
    FilePushDir();
    FileSetStandardPath(SP_TOP);
    strcpy(iniName, names[0]);
    for (i = 0; i < 2; i++) {
	if (ReadIniFile(names[i], FILE_ACCESS_R | FILE_DENY_W, &iniFiles[0])) {
	    strcpy(iniName, names[i]);
	    break;
	}
    }
    if (!iniFiles[0].IT_text && !SetText(&iniFiles[0], "", 0))
	KernelFatal(INIT_FILE_ERROR);
    Chain(0);
    FilePopDir();
    KernelSetError(0);
}

void InitFileReset(void)
{
    word i;

    KSemP(&initFileSem, KSEM_FOREVER);
    for (i = 0; i < MAX_INI_FILES; i++)
	FreeText(&iniFiles[i]);
    iniCount = 0;
    iniLoaded = FALSE;
    KSemV(&initFileSem);
}

/* ---------------------------------------------------------------------
 * Finding a key
 */

/* cat/key in file f: the position of the value (and of the key) */
static Boolean FindIn(word f, const char *cat, const char *key, word *body,
		      word *ks)
{
    word pos;

    if (f >= iniCount || !iniFiles[f].IT_text ||
	!IniFindCategory(iniFiles[f].IT_text, cat, &pos) ||
	!IniFindKey(iniFiles[f].IT_text, &pos, key, ks))
	return FALSE;
    *body = pos;
    return TRUE;
}

/*
 * EnterInitfileAndFindKey: the first file from *file on (only the first
 * with IFRF_FIRST_ONLY) with cat and key: *file and the position of the
 * value.  A deletion marker ends the search: the key is missing there
 * and in the files after it.
 */
Boolean InitFileLocate(const char *cat, const char *key,
		      InitFileReadFlags flags, word *file, word *body)
{
    word last = (flags & IFRF_FIRST_ONLY) ? 1 : iniCount, f, ks;

    for (f = *file; f < last; f++) {
	if (FindIn(f, cat, key, body, &ks)) {
	    if (IniIsDeleted(iniFiles[f].IT_text, *body))
		return FALSE;
	    *file = f;
	    return TRUE;
	}
    }
    return FALSE;
}

/*
 * InitFileRead/InitFileReadAll: the string of cat/key as a null
 * terminated ghal_mem block, *len its length; NULL if there is none.
 * From file `first' on (InitFileReadLowerString: 1).
 */
static char *ReadFrom(const char *cat, const char *key,
		      InitFileReadFlags flags, word first, word *len)
{
    byte conv = (byte) ((flags & IFRF_CHAR_CONVERT) >>
			IFRF_CHAR_CONVERT_OFFSET);
    word f = first, body, n = 0, size;
    char *s = NULL, *ns;

    if (flags & IFRF_READ_ALL)
	flags &= ~IFRF_FIRST_ONLY;
    PInitFile();
    while (InitFileLocate(cat, key, flags, &f, &body)) {
	const char *t = iniFiles[f].IT_text;
	size = IniValueSize(t, body);
	ns = s ? ghal_mem_resize(s, (dword) n + 2 + size + 1)
	       : ghal_mem_alloc((dword) size + 1, 0);
	if (!ns)
	    break;
	s = ns;
	if (n) {
	    s[n++] = '\r';
	    s[n++] = '\n';
	}
	n = (word) (n + ReconstructString(t, body, s + n, (word) (size + 1), conv));
	if (!(flags & IFRF_READ_ALL))
	    break;
	f++;
    }
    VInitFile();
    *len = n;
    return s;
}

char *InitFileReadStringLow(const char *cat, const char *key,
			    InitFileReadFlags flags, word *len)
{
    return ReadFrom(cat, key, flags, 0, len);
}

/* ---------------------------------------------------------------------
 * Layered init files: deletion markers and lists
 *
 * The first file is the primary one; the files after it are lower
 * (factory) files.  A key whose value is "@deleted" is missing, and so
 * are the values of that key in the files after it.  A list key with
 * "key.list = merged" or "local-first" (read as any scalar) is merged:
 * the factory entries of the lower files, minus those in the primary
 * "key.disabled", plus the local entries of the primary file.
 * TechDocs/Markdown/Tools/tini.md, section 9.1.
 */

/* InitFileHaveLowerIniFile */
static Boolean HaveLower(void)
{
    return iniCount > 1;
}

/* InitFileBuildDisabledKey/InitFileBuildListKey: key and suffix in buf
 * (MAX_INITFILE_CATEGORY_LENGTH); FALSE if the names are too long */
static Boolean SuffixKey(const char *cat, const char *key,
			 const char *suffix, char *buf)
{
    size_t k = strlen(key);

    if (strlen(cat) >= MAX_INITFILE_CATEGORY_LENGTH ||
	k >= MAX_INITFILE_CATEGORY_LENGTH - INITFILE_DISABLED_SUFFIX_LENGTH - 1)
	return FALSE;
    memcpy(buf, key, k);
    strcpy(buf + k, suffix);
    return TRUE;
}

/* the ASCII lower case text s equal to lower (without case)? */
static Boolean EqualNoCase(const char *s, const char *lower)
{
    byte c;

    for (;; s++, lower++) {
	c = (byte) *s;
	if (c >= 'A' && c <= 'Z')
	    c = (byte) (c - 'A' + 'a');
	if (c != (byte) *lower)
	    return FALSE;
	if (!c)
	    return TRUE;
    }
}

enum { LIST_UNMARKED, LIST_MERGED, LIST_LOCAL_FIRST };

/* InitFileKeyListClass: the value of key.list, as a scalar */
static int ListClass(const char *cat, const char *key)
{
    char lkey[MAX_INITFILE_CATEGORY_LENGTH];
    word n;
    char *v;
    int class = LIST_UNMARKED;

    if (!SuffixKey(cat, key, initfileListSuffix, lkey))
	return LIST_UNMARKED;
    v = ReadFrom(cat, lkey, 0, 0, &n);
    if (v) {
	if (EqualNoCase(v, initfileListMerged))
	    class = LIST_MERGED;
	else if (EqualNoCase(v, initfileListLocalFirst))
	    class = LIST_LOCAL_FIRST;
	ghal_mem_free(v);
    }
    return class;
}

/* InitFileIsMergedList: marked, and there is a lower file */
static Boolean IsMergedList(const char *cat, const char *key)
{
    return HaveLower() && ListClass(cat, key) != LIST_UNMARKED;
}

/* InitFilePrimaryIsDeleted */
static Boolean PrimaryIsDeleted(const char *cat, const char *key)
{
    word body, ks;

    return FindIn(0, cat, key, &body, &ks) &&
	   IniIsDeleted(iniFiles[0].IT_text, body);
}

/* InitFileFindLowerKey: does a lower file give a value (an empty one,
 * zero and false count; a marker before it hides it)? */
static Boolean LowerHasValue(const char *cat, const char *key)
{
    word f, body, ks;

    for (f = 1; f < iniCount; f++)
	if (FindIn(f, cat, key, &body, &ks))
	    return !IniIsDeleted(iniFiles[f].IT_text, body);
    return FALSE;
}

/*
 * InitFileLexCompareStringSectionEntries: list entries compare as token
 * streams.  Outside quotes, spaces and tabs count only between two word
 * characters (letters, digits and . * ? \ / : _ - +), and there each of
 * them counts; at the start, the end and next to other characters they
 * do not.
 */
static Boolean LexIsSpace(int c)
{
    return c == ' ' || c == '\t';
}

/* InitFileLexIsDelimiterChar */
static Boolean LexIsDelimiter(int c)
{
    if (c == '"' || c <= ' ' || (c >= '0' && c <= '9') ||
	(c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
	return FALSE;
    switch (c) {
    case '.': case '*': case '?': case '\\': case '/': case ':':
    case '_': case '-': case '+':
	return FALSE;
    }
    return TRUE;
}

/* InitFileLexGetChar: the next character that counts, 0 at the end */
static int LexGetChar(const char **s, word *n, Boolean prevDelimiter,
		      Boolean quoted)
{
    const char *d;
    word m;
    int c;

    for (;;) {
	if (!*n)
	    return 0;
	c = (byte) **s;
	if (quoted || !LexIsSpace(c)) {
	    (*s)++;
	    (*n)--;
	    return c;
	}
	if (!prevDelimiter) {
	    for (d = *s, m = *n; m && LexIsSpace((byte) *d); d++, m--)
		;
	    if (m && !LexIsDelimiter((byte) *d)) {
		(*s)++;
		(*n)--;
		return c;
	    }
	}
	while (*n && LexIsSpace((byte) **s)) {
	    (*s)++;
	    (*n)--;
	}
    }
}

static Boolean LexEqual(const char *a, word an, const char *b, word bn)
{
    Boolean prev = TRUE, quoted = FALSE;
    int ca, cb;

    for (;;) {
	ca = LexGetChar(&a, &an, prev, quoted);
	cb = LexGetChar(&b, &bn, prev, quoted);
	if (ca != cb)
	    return FALSE;
	if (!ca)
	    return TRUE;
	if (ca == '"') {
	    quoted = !quoted;
	    prev = FALSE;
	} else
	    prev = !quoted && LexIsDelimiter(ca);
    }
}

/* has the list s (len characters, may be NULL) an entry equal to e? */
static Boolean ListHas(const char *s, word len, const char *e, word en)
{
    word i, start, slen;

    for (i = 0; s && IniSection(s, len, i, &start, &slen); i++)
	if (LexEqual(s + start, slen, e, en))
	    return TRUE;
    return FALSE;
}

/* a list being built: entries separated by CR/LF, null terminated */
typedef struct {
    char	*L_text;
    word	L_len;
    word	L_count;
    Boolean	L_ok;
} List;

static void ListInit(List *l)
{
    l->L_text = ghal_mem_alloc(1, 0);
    l->L_len = 0;
    l->L_count = 0;
    l->L_ok = l->L_text != NULL;
    if (l->L_ok)
	l->L_text[0] = 0;
}

/* the entry, if no equal one is there yet */
static void ListAdd(List *l, const char *e, word en)
{
    dword need;
    char *t;

    if (!l->L_ok || ListHas(l->L_text, l->L_len, e, en))
	return;
    need = (dword) l->L_len + (l->L_count ? 2 : 0) + en + 1;
    t = need <= INI_MAX_SIZE ? ghal_mem_resize(l->L_text, need) : NULL;
    if (!t) {
	l->L_ok = FALSE;
	return;
    }
    l->L_text = t;
    if (l->L_count) {
	t[l->L_len++] = '\r';
	t[l->L_len++] = '\n';
    }
    memcpy(t + l->L_len, e, en);
    l->L_len = (word) (l->L_len + en);
    t[l->L_len] = 0;
    l->L_count++;
}

/* the entries of s (len characters, may be NULL) that are (keep) or are
 * not (!keep) in the list `in' */
static void ListAddFiltered(List *l, const char *s, word len,
			    const char *in, word inLen, Boolean keep)
{
    word i, start, slen;

    for (i = 0; s && IniSection(s, len, i, &start, &slen); i++)
	if (ListHas(in, inLen, s + start, slen) == keep)
	    ListAdd(l, s + start, slen);
}

static void ListFree(List *l)
{
    if (l->L_text)
	ghal_mem_free(l->L_text);
    l->L_text = NULL;
}

static void FreeStr(char *s)
{
    if (s)
	ghal_mem_free(s);
}

/*
 * InitFileReadMergedStringSection: the list of cat/key as InitFileRead
 * gives it, and for a merged list the visible list: the factory entries
 * (InitFileReadLowerString: the lower files up to a marker) without
 * those in the primary key.disabled, then the local entries (local-first
 * and local entries: the other way round), each equal entry once.  An
 * explicitly empty list gives "", a primary marker NULL.
 */
char *InitFileReadListLow(const char *cat, const char *key,
			  InitFileReadFlags flags, word *len)
{
    char dkey[MAX_INITFILE_CATEGORY_LENGTH];
    char *factory, *local, *disabled;
    word fn, ln, dn, i, s0, s1;
    byte conv = (byte) ((flags & IFRF_CHAR_CONVERT) >>
			IFRF_CHAR_CONVERT_OFFSET);
    int class;
    List l;

    if (flags & IFRF_FIRST_ONLY)
	return InitFileReadStringLow(cat, key, flags, len);
    PInitFile();
    class = HaveLower() ? ListClass(cat, key) : LIST_UNMARKED;
    if (class == LIST_UNMARKED || PrimaryIsDeleted(cat, key) ||
	!SuffixKey(cat, key, initfileDisabledSuffix, dkey) ||
	(factory = ReadFrom(cat, key, IFRF_READ_ALL, 1, &fn)) == NULL) {
	VInitFile();
	return InitFileReadStringLow(cat, key, flags, len);
    }
    local = ReadFrom(cat, key, IFRF_FIRST_ONLY, 0, &ln);
    disabled = ReadFrom(cat, dkey, IFRF_FIRST_ONLY, 0, &dn);
    ListInit(&l);
    if (class == LIST_LOCAL_FIRST && local && IniSection(local, ln, 0, &s0, &s1))
	ListAddFiltered(&l, local, ln, NULL, 0, FALSE);
    ListAddFiltered(&l, factory, fn, disabled, dn, FALSE);
    ListAddFiltered(&l, local, ln, NULL, 0, FALSE);
    FreeStr(factory);
    FreeStr(local);
    FreeStr(disabled);
    VInitFile();
    if (!l.L_ok) {
	ListFree(&l);
	return NULL;
    }
    for (i = 0; i < l.L_len; i++) {
	byte c = (byte) l.L_text[i];
	if (conv == IFCC_UPCASE && c >= 'a' && c <= 'z')
	    l.L_text[i] = (char) (c - 'a' + 'A');
	else if (conv == IFCC_DOWNCASE && c >= 'A' && c <= 'Z')
	    l.L_text[i] = (char) (c - 'A' + 'a');
    }
    *len = l.L_len;
    return l.L_text;
}

/* ---------------------------------------------------------------------
 * Reading
 */

/* TRUE only if the callback stopped the enumeration */
Boolean InitFileEnumStringSection(const char *category, const char *key,
				  InitFileReadFlags flags,
				  PCB(Boolean, callback,
				      (const char *stringSection,
				       word sectionNum, void *enumData)),
				  void *enumData)
{
    word n, start, len, i;
    char *s = InitFileReadListLow(category, key, flags & ~IFRF_SIZE, &n);
    Boolean stop = FALSE;

    if (!s)
	return FALSE;
    for (i = 0; !stop && IniSection(s, n, i, &start, &len); i++) {
	char save = s[start + len];
	s[start + len] = 0;
	stop = callback(s + start, i, enumData) != FALSE;
	s[start + len] = save;
    }
    ghal_mem_free(s);
    return stop;
}

Boolean InitFileReadInteger(const char *category, const char *key, word *i)
{
    word f = 0, body;
    Boolean ok;

    PInitFile();
    ok = InitFileLocate(category, key, 0, &f, &body) &&
	 IniGetDecimal(iniFiles[f].IT_text, body, i);
    VInitFile();
    return !ok;
}

/* the callback for the value of cat/key in each init file that has it;
 * TRUE if there is none or the callback stopped */
Boolean InitFileReadAllInteger(const char *category, const char *key,
			       PCB(Boolean, callback,
				   (word integerValue, void *enumData)),
			       void *enumData)
{
    word f = 0, body, v;
    Boolean any = FALSE, stop = FALSE;

    PInitFile();
    while (!stop && InitFileLocate(category, key, 0, &f, &body)) {
	any = TRUE;
	if (IniGetDecimal(iniFiles[f].IT_text, body, &v))
	    stop = callback(v, enumData) != FALSE;
	f++;
    }
    VInitFile();
    return stop || !any;
}

Boolean InitFileReadBoolean(const char *category, const char *key,
			    Boolean *bool)
{
    word f = 0, body;
    Boolean ok;

    PInitFile();
    ok = InitFileLocate(category, key, 0, &f, &body) &&
	 IniGetBoolean(iniFiles[f].IT_text, body, bool);
    VInitFile();
    return !ok;
}

/* ---------------------------------------------------------------------
 * Writing: always into the first file
 */

/* InitFileWrite: the entry for key (from IniBuild*) into cat */
static void Write(const char *cat, const char *key, char *entry, word size)
{
    IniText *it = &iniFiles[0];
    word pos, ks;
    Boolean ok;

    if (!entry)
	return;
    PInitFile();
    if (!IniFindCategory(it->IT_text, cat, &pos)) {
	/* a new category at the end */
	dword clen = strlen(cat);
	char *c = ghal_mem_alloc(clen + 6, 0);
	word n = 0;
	ok = FALSE;
	if (c && clen < INI_MAX_SIZE) {
	    if (it->IT_len && it->IT_text[it->IT_len - 1] != '\n') {
		c[n++] = '\r';
		c[n++] = '\n';
	    }
	    c[n++] = '[';
	    memcpy(c + n, cat, clen);
	    n = (word) (n + clen);
	    c[n++] = ']';
	    c[n++] = '\r';
	    c[n++] = '\n';
	    pos = it->IT_len;
	    ok = Splice(it, pos, 0, c, n);
	    pos = (word) (pos + n);
	}
	if (c)
	    ghal_mem_free(c);
	if (ok)
	    ok = Splice(it, pos, 0, entry, size);
    } else if (IniFindKey(it->IT_text, &pos, key, &ks)) {
	/* replace the entry */
	ok = Splice(it, ks, (word) (IniEntryEnd(it->IT_text, pos) - ks),
		    entry, size);
    } else {
	/* a new key: before the next category or at the end */
	ok = TRUE;
	if (pos == it->IT_len && pos && it->IT_text[pos - 1] != '\n') {
	    ok = Splice(it, pos, 0, "\r\n", 2);
	    pos = (word) (pos + 2);
	}
	if (ok)
	    ok = Splice(it, pos, 0, entry, size);
    }
    if (ok)
	initfileLastModified = TimerGetCount();
    VInitFile();
    ghal_mem_free(entry);
}

/* InitFileWriteStringNoCheck: no list handling */
static void WriteRaw(const char *cat, const char *key, const char *str)
{
    word size = 0;
    char *entry = IniBuildString(key, str, &size);

    Write(cat, key, entry, size);
}

/* IFOT_DELETED: the bare marker, as no string write gives it */
static void WriteMarker(const char *cat, const char *key)
{
    size_t k = strlen(key), m = strlen(initfileDeletedValue);
    char *entry = k + m + 6 <= INI_MAX_SIZE ? ghal_mem_alloc(k + m + 6, 0)
					      : NULL;

    if (!entry)
	return;
    memcpy(entry, key, k);
    memcpy(entry + k, " = ", 3);
    memcpy(entry + k + 3, initfileDeletedValue, m);
    memcpy(entry + k + 3 + m, "\r\n", 2);
    Write(cat, key, entry, (word) (k + m + 5));
}

/* InitFileDeleteEntryRaw: the primary entry, physically */
static void DeleteRaw(const char *cat, const char *key)
{
    IniText *it;
    word body, ks;

    PInitFile();
    it = &iniFiles[0];
    if (FindIn(0, cat, key, &body, &ks)) {
	(void) Splice(it, ks, (word) (IniEntryEnd(it->IT_text, body) - ks),
		      "", 0);
	initfileLastModified = TimerGetCount();
    }
    VInitFile();
}

/* a list, or its removal if it has no entry */
static void WriteListOrDelete(const char *cat, const char *key, List *l)
{
    if (!l->L_ok)
	return;
    if (l->L_count)
	WriteRaw(cat, key, l->L_text);
    else
	DeleteRaw(cat, key);
}

/*
 * InitFileReplaceStringSectionList: the visible list of a merged list
 * becomes the entries of str.  Factory entries in it stay factory
 * entries, the other factory entries go into key.disabled, the rest is
 * stored locally.  Without entries the list is explicitly empty: all
 * factory entries disabled, or "{}" if there are none.
 */
static void ReplaceList(const char *cat, const char *key, const char *str)
{
    char dkey[MAX_INITFILE_CATEGORY_LENGTH];
    word fn = 0, n = (word) strlen(str), s0, s1;
    char *factory;
    List dis, loc;

    if (!SuffixKey(cat, key, initfileDisabledSuffix, dkey)) {
	WriteRaw(cat, key, str);
	return;
    }
    factory = ReadFrom(cat, key, IFRF_READ_ALL, 1, &fn);
    ListInit(&dis);
    ListInit(&loc);
    if (!IniSection(str, n, 0, &s0, &s1)) {
	if (factory && IniSection(factory, fn, 0, &s0, &s1)) {
	    ListAddFiltered(&dis, factory, fn, NULL, 0, FALSE);
	    WriteListOrDelete(cat, dkey, &dis);
	    DeleteRaw(cat, key);
	} else {
	    WriteRaw(cat, key, "");
	    DeleteRaw(cat, dkey);
	}
    } else {
	ListAddFiltered(&dis, factory, fn, str, n, FALSE);
	ListAddFiltered(&loc, str, n, factory, fn, FALSE);
	WriteListOrDelete(cat, key, &loc);
	WriteListOrDelete(cat, dkey, &dis);
    }
    ListFree(&dis);
    ListFree(&loc);
    FreeStr(factory);
}

/* for a merged list: the string is the new list (ReplaceList) */
void InitFileWriteString(const char *category, const char *key,
			 const char *str)
{
    PInitFile();
    if (IsMergedList(category, key))
	ReplaceList(category, key, str);
    else
	WriteRaw(category, key, str);
    VInitFile();
}

void InitFileWriteData(const char *category, const char *key,
		       const void *buffer, word bufSize)
{
    word size = 0;
    char *entry = IniBuildData(key, buffer, bufSize, &size);

    Write(category, key, entry, size);
}

/* Hex16ToAscii: decimal */
void InitFileWriteInteger(const char *category, const char *key, word value)
{
    char digits[6], *p = digits + 5;

    *p = 0;
    do {
	*--p = (char) ('0' + value % 10);
	value /= 10;
    } while (value);
    WriteRaw(category, key, p);
}

void InitFileWriteBoolean(const char *category, const char *key,
			  Boolean bool)
{
    WriteRaw(category, key, bool ? "true" : "false");
}

/* InitFileWriteStringSectionRaw: a section after the string of the
 * first file (CR/LF between) */
static void AppendRaw(const char *category, const char *key,
		      const char *string)
{
    word len;
    dword slen = strlen(string);
    char *s, *ns;

    s = InitFileReadStringLow(category, key, IFRF_FIRST_ONLY, &len);
    if (s && len) {
	ns = ghal_mem_resize(s, (dword) len + 2 + slen + 1);
	if (ns) {
	    s = ns;
	    s[len] = '\r';
	    s[len + 1] = '\n';
	    memcpy(s + len + 2, string, slen + 1);
	    WriteRaw(category, key, s);
	}
    } else
	WriteRaw(category, key, string);
    FreeStr(s);
}

/*
 * A merged list: a disabled factory entry is enabled again, any other
 * entry is appended locally (InitFilePrepareStringSectionWrite).  An
 * unmarked list: if only a lower file has it, it is first copied into
 * the first file, so the new entry does not hide it
 * (InitFileCopyListOnWrite).
 */
void InitFileWriteStringSection(const char *category, const char *key,
				const char *string)
{
    char dkey[MAX_INITFILE_CATEGORY_LENGTH];
    word len, n = (word) strlen(string);
    char *s;
    List l;

    PInitFile();
    if (IsMergedList(category, key)) {
	if (PrimaryIsDeleted(category, key))
	    DeleteRaw(category, key);
	if (SuffixKey(category, key, initfileDisabledSuffix, dkey) &&
	    (s = ReadFrom(category, dkey, IFRF_FIRST_ONLY, 0, &len)) != NULL) {
	    if (ListHas(s, len, string, n)) {
		ListInit(&l);
		ListAddFiltered(&l, s, len, string, n, FALSE);
		WriteListOrDelete(category, dkey, &l);
		ListFree(&l);
		ghal_mem_free(s);
		VInitFile();
		return;
	    }
	    ghal_mem_free(s);
	}
    } else if ((s = ReadFrom(category, key, IFRF_FIRST_ONLY, 0, &len)) != NULL)
	ghal_mem_free(s);
    else if ((s = ReadFrom(category, key, 0, 0, &len)) != NULL) {
	WriteRaw(category, key, s);
	ghal_mem_free(s);
    }
    AppendRaw(category, key, string);
    VInitFile();
}

/*
 * InitFileDeleteEntry.  A merged list returns to its factory list
 * (InitFileResetStringSection: the local list and key.disabled go).
 * Else a value a lower file gives is hidden by a deletion marker; an
 * existing marker stays; without a lower value the entry goes.
 */
void InitFileDeleteEntry(const char *category, const char *key)
{
    char dkey[MAX_INITFILE_CATEGORY_LENGTH];

    PInitFile();
    if (IsMergedList(category, key)) {
	DeleteRaw(category, key);
	if (SuffixKey(category, key, initfileDisabledSuffix, dkey))
	    DeleteRaw(category, dkey);
    } else if (!PrimaryIsDeleted(category, key)) {
	if (LowerHasValue(category, key))
	    WriteMarker(category, key);
	else
	    DeleteRaw(category, key);
    }
    VInitFile();
}

/*
 * InitFileDeleteStringSectionByValue: the entries equal to e go from a
 * merged list: a factory entry into key.disabled, local copies out.
 */
static void DeleteListValue(const char *cat, const char *key, const char *e,
			    word en)
{
    char dkey[MAX_INITFILE_CATEGORY_LENGTH];
    word fn = 0, dn = 0, ln = 0;
    char *factory, *disabled, *local;
    List l;

    if (!SuffixKey(cat, key, initfileDisabledSuffix, dkey))
	return;
    factory = ReadFrom(cat, key, IFRF_READ_ALL, 1, &fn);
    disabled = ReadFrom(cat, dkey, IFRF_FIRST_ONLY, 0, &dn);
    local = ReadFrom(cat, key, IFRF_FIRST_ONLY, 0, &ln);
    if (ListHas(factory, fn, e, en) && !ListHas(disabled, dn, e, en)) {
	ListInit(&l);
	ListAddFiltered(&l, disabled, dn, NULL, 0, FALSE);
	ListAdd(&l, e, en);
	WriteListOrDelete(cat, dkey, &l);
	ListFree(&l);
    }
    if (ListHas(local, ln, e, en)) {
	ListInit(&l);
	ListAddFiltered(&l, local, ln, e, en, FALSE);
	WriteListOrDelete(cat, key, &l);
	ListFree(&l);
    }
    FreeStr(factory);
    FreeStr(disabled);
    FreeStr(local);
}

/*
 * The section of the list as it is read (merged lists: of the visible
 * list, InitFileDeleteListEntry).  Unmarked: the section and the line
 * ends after it (at the end: before it) go; the entry if nothing is
 * left.
 */
void InitFileDeleteStringSection(const char *category, const char *key,
				 word stringNum)
{
    word len, start, slen, end, dummy;
    char *s;

    PInitFile();
    if (IsMergedList(category, key)) {
	s = InitFileReadListLow(category, key, 0, &len);
	if (s && IniSection(s, len, stringNum, &start, &slen))
	    DeleteListValue(category, key, s + start, slen);
	FreeStr(s);
	VInitFile();
	return;
    }
    s = InitFileReadStringLow(category, key, 0, &len);
    if (s && IniSection(s, len, stringNum, &start, &slen)) {
	end = (word) (start + slen);
	while (end < len && (byte) s[end] < ' ')
	    end++;
	if (end == len)
	    while (start > 0 && (byte) s[start - 1] < ' ')
		start--;
	memmove(s + start, s + end, (size_t) (len - end + 1));
	len = (word) (len - (end - start));
	if (IniSection(s, len, 0, &dummy, &slen))
	    WriteRaw(category, key, s);
	else
	    InitFileDeleteEntry(category, key);
    }
    FreeStr(s);
    VInitFile();
}

/* from its "[" to the "[" of the next category or the end */
void InitFileDeleteCategory(const char *category)
{
    IniText *it;
    word pos, start, end;
    Boolean blob = FALSE;

    PInitFile();
    it = &iniFiles[0];
    if (IniFindCategory(it->IT_text, category, &pos)) {
	end = pos;
	if (IniFindChar(it->IT_text, &end, '[', &blob))
	    end--;
	for (start = pos; start > 0 && it->IT_text[start - 1] != '['; start--)
	    ;
	if (start)
	    start--;
	Splice(it, start, (word) (end - start), "", 0);
    }
    VInitFile();
}

dword InitFileGetTimeLastModified(void)
{
    return initfileLastModified;
}

/* ---------------------------------------------------------------------
 * The files
 */

static Boolean WriteAll(FileHandle fh, const IniText *it)
{
    return FileWrite(fh, it->IT_text, it->IT_len, FALSE) == it->IT_len &&
	   FileTruncate(fh, it->IT_len, FALSE) == 0 &&
	   FileCommit(fh, FALSE) == 0;
}

/* INITFILECOMMIT: the first file back to its file (one that cannot be
 * written is left alone, as a read-only geos.ini) */
void InitFileCommit(void)
{
    FileHandle fh;

    PInitFile();
    if (grabbed && grabFile) {
	FilePos(grabFile, 0, FILE_POS_START);
	WriteAll(grabFile, &iniFiles[0]);
    } else {
	FilePushDir();
	FileSetStandardPath(SP_TOP);
	fh = FileOpen(iniName, FILE_ACCESS_RW | FILE_DENY_W);
	if (!fh && ThreadGetError() == ERROR_FILE_NOT_FOUND)
	    fh = FileCreate(iniName, FCF_NATIVE | FILE_CREATE_NO_TRUNCATE |
				     FILE_ACCESS_RW | FILE_DENY_W,
			    FILE_ATTR_NORMAL);
	if (fh) {
	    WriteAll(fh, &iniFiles[0]);
	    FileClose(fh, FALSE);
	}
	FilePopDir();
    }
    KernelSetError(0);
    VInitFile();
}

Boolean InitFileSave(void)
{
    FileHandle fh;
    Boolean ok = FALSE;

    PInitFile();
    FilePushDir();
    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileCreate(initfileBackupName, FCF_NATIVE | FILE_CREATE_TRUNCATE |
				FILE_ACCESS_RW | FILE_DENY_RW,
		    FILE_ATTR_NORMAL);
    if (fh) {
	ok = FileWrite(fh, iniFiles[0].IT_text, iniFiles[0].IT_len, FALSE) ==
	     iniFiles[0].IT_len;
	FileClose(fh, FALSE);
    }
    FilePopDir();
    VInitFile();
    return !ok;
}

Boolean InitFileRevert(void)
{
    IniText it;
    Boolean ok;

    PInitFile();
    FilePushDir();
    FileSetStandardPath(SP_PRIVATE_DATA);
    ok = ReadIniFile(initfileBackupName, FILE_ACCESS_R | FILE_DENY_RW, &it);
    if (ok) {
	FreeText(&iniFiles[0]);
	iniFiles[0] = it;
    }
    FilePopDir();
    VInitFile();
    return !ok;
}

/*
 * InitFileGrab: the init file routines to this thread alone, on the
 * init file of `size' bytes in `mem' (and the file fh for
 * InitFileCommit), until InitFileRelease.  Non-zero if it is no init
 * file (control characters other than tab and line ends).
 */
word InitFileGrab(MemHandle mem, FileHandle fh, word size)
{
    const byte *p;
    IniText it;
    word i;
    Boolean ok = TRUE;

    PInitFile();
    p = MemLock(mem);
    for (i = 0; i < size && p[i] != INI_EOF; i++)
	if (p[i] < ' ' && p[i] != '\t' && p[i] != '\r' && p[i] != '\n')
	    ok = FALSE;
    ok = ok && !grabbed && SetText(&it, (const char *) p, size);
    MemUnlock(mem);
    if (!ok) {
	VInitFile();
	return 1;
    }
    grabSaved = iniFiles[0];
    iniFiles[0] = it;
    grabMem = mem;
    grabFile = fh;
    grabbed = TRUE;
    return 0;		/* the lock stays with this thread */
}

/* the text back into the grabbed block (with a C_CTRL_Z), the init file
 * as before */
void InitFileRelease(void)
{
    char *p;

    if (!grabbed || iniOwner != KernelThisThread())
	return;
    if (MemReAlloc(grabMem, (word) (iniFiles[0].IT_len + 1), HAF_STANDARD)) {
	p = MemLock(grabMem);
	memcpy(p, iniFiles[0].IT_text, (size_t) iniFiles[0].IT_len + 1);
	MemUnlock(grabMem);
    }
    FreeText(&iniFiles[0]);
    iniFiles[0] = grabSaved;
    grabbed = FALSE;
    grabMem = 0;
    grabFile = 0;
    VInitFile();
}

/*
 * InitFileMakeCanonicKeyCategory: src as a category or key name: what
 * could be read as syntax (control characters, ";<=>", "[\]", "{" and
 * up) as two hex digits.
 */
void InitFileMakeCanonicKeyCategory(char *keyCat, const TCHAR *src)
{
    static const char nibbles[] = "0123456789ABCDEF";
    byte c;

    while ((c = (byte) *src++) != 0) {
	if (c < ' ' || (c >= ';' && c <= '>') || (c >= '[' && c <= ']') ||
	    c >= '{') {
	    *keyCat++ = nibbles[c >> 4];
	    *keyCat++ = nibbles[c & 15];
	} else
	    *keyCat++ = (char) c;
    }
    *keyCat = 0;
}

#define AT(t, p)	((byte) (t)[p])

/* InitFileReadBoolean: "true" or "false" (case and spaces do not count),
 * ended by a blank, the line end, a comment or the end of the file */
Boolean IniGetBoolean(const char *t, word body, Boolean *value)
{
    word p = body;
    byte c;

    if (IniCmpString(t, &p, "false"))
	*value = FALSE;
    else if (IniCmpString(t, &p, "true"))
	*value = TRUE;
    else
	return FALSE;
    c = AT(t, p);
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
	   c == INI_COMMENT || c == INI_EOF;
}
