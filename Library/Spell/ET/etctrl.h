/*
 * etctrl.h -- Port32: the thesaurus' control block in C, beside
 * etConstant.def (EtCtrl, Lookup, BaseForm), for ET/thes.goc and the
 * engine (Open/openht.inc, et_load, et, et_close).  The EtCtrl's field
 * names are the engine's; the asm's are in the comments.
 */
#ifndef _ETCTRL_H_
#define _ETCTRL_H_

/* (ET's own values: spell.goh has the controller's under these names) */
#undef MAX_DEFINITIONS
#undef MAX_DEFINITION_SIZE
#undef MAX_MEANINGS_ARRAY_SIZE
#undef MAX_SYNONYMS_ARRAY_SIZE
#define GRAMMAR_ARRAY_SIZE	52	/* 26 words */
#define MAX_DEFINITIONS		26
#define MAX_DEFINITION_SIZE	190
#define MAX_MEANINGS_ARRAY_SIZE	1600
#define MAX_SYNONYM_SIZE	26
#define MAX_SYNONYMS		80
#define MAX_SYNONYMS_ARRAY_SIZE	600
#define THES_1K_LOAD_SECTORS	20
#define WORDLEN			26
#define DEFMAX			24
#define SYNMAX			24

typedef struct {
    word	adjective, noun, adverb, verb, plural, posessive, prespart,
		thirdperson, pasttense, pastpart, doubling, infinitive;
} FlexFlags;

typedef struct {
    char	aword[WORDLEN];
    word	lngth;
    word	ordinal;
    word	grammar;
    word	capcode;
    FlexFlags	flgs;
    word	defcount;
} BaseForm;

typedef struct {
    char	wordin[WORDLEN];	/* the word passed in */
    word	lengthin;		/* its length */
    word	totaldefcount;		/* all definitions */
    word	defnum[DEFMAX];		/* their ordinals */
    word	syncount;		/* synonyms */
    word	synnum[SYNMAX];
    BaseForm	base1;
    BaseForm	base2;
} Lookup;

typedef struct {
    word	ramSectors;		/* ramsectors */
    char	*filenameP;		/* db_fname */
    word	unusedFileHandle;	/* db_fh */
    void	*lookupP;		/* thisLookup */
    MemHandle	contextH;		/* hramdict */
    MemHandle	unusedTableH;		/* hramtable */
    void	*unusedDictionaryP;	/* ramdict */
    void	*unusedTableP;		/* ramtable */
} EtCtrl;

#define ET_SUCCESS		1
#define ET_FAILURE		0
#define ET_NO_ERROR		0
#define ET_MEMALLOC_ERROR	(-1)
#define ET_FILE_OPEN_ERROR	(-2)
#define ET_DISK_READ_ERROR	(-3)
#define ET_DISK_SEEK_ERROR	(-4)
#define ET_FILE_CLOSE_ERROR	(-5)
#define THES_PSEM_ERROR		(-6)
#define THES_MEMALLOC_ERROR	(-7)

#endif
