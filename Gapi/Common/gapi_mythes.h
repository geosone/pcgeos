/*
 * gapi_mythes.h -- MyThes (C++) for gapi_thes.c (C): its thesaurus
 * object and lookups behind C calls (gapi_mythes.cpp).  Internal to
 * GAPI; only with GAPI_HAVE_MYTHES.
 */
#ifndef GAPI_MYTHES_H
#define GAPI_MYTHES_H

#ifdef __cplusplus
extern "C" {
#endif

/* a meaning as MyThes gives it (its struct mentry): the line's first
 * item ("(adj) blessed"), the synonyms */
typedef struct {
    char  *defn;
    int    count;
    char **psyns;
} gapi_mythes_entry;

/* the thesaurus of an index and a data file; NULL if it can not be
 * made */
void       *gapi_mythes_open(const char *idx, const char *dat);
void        gapi_mythes_close(void *t);
/* the encoding the data file names */
const char *gapi_mythes_encoding(void *t);
/* the meanings of a word in the thesaurus' encoding; how many */
int         gapi_mythes_lookup(void *t, const char *word,
                               gapi_mythes_entry **m);
void        gapi_mythes_free(void *t, gapi_mythes_entry **m, int n);

#ifdef __cplusplus
}
#endif

#endif /* GAPI_MYTHES_H */
