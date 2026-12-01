/*
 * gapi_dict.h -- what the dictionaries of gapi_spell, gapi_hyphen and
 * gapi_thes share (Gapi/Common): their search path, language names and the
 * dictionaries' 8-bit encodings.  Internal to GAPI.
 */
#ifndef GAPI_DICT_H
#define GAPI_DICT_H

#include <stddef.h>

#ifdef __DJGPP__
#define GAPI_DICT_PATH_SEP ';'
#else
#define GAPI_DICT_PATH_SEP ':'
#endif

typedef enum {
    GAPI_ENC_UTF8, GAPI_ENC_LATIN1, GAPI_ENC_LATIN9, GAPI_ENC_UNKNOWN
} gapi_dict_enc;

/* the next directory of a path into dir; NULL at the end */
const char   *gapi_dict_next_dir(const char *p, char *dir, size_t size);
int           gapi_dict_file_exists(const char *path);
/* whether a file name without its extension can be a file of the
 * directory: on DOS without long file names (DJGPP's _use_lfn) at most
 * eight characters, as DOS would cut longer ones short and so mix up
 * names alike at the start ("hyph_de_DE" and "hyph_de_AT") */
int           gapi_dict_name_fits(const char *dir, const char *base);
/* a language name as read from the directory: on DOS without long file
 * names, whose names have no case, the usual one ("de_DE" for
 * "de_de", the country in capitals) */
void          gapi_dict_name_case(const char *dir, char *lang);
/* a language name is letters, digits, '_' and '-' only */
int           gapi_dict_lang_ok(const char *lang);
/* names the same but for case and '-' against '_' */
int           gapi_dict_same_name(const char *a, const char *b);
/* the encoding a dictionary names (a UTF-8 byte order mark before it
 * is skipped) */
gapi_dict_enc gapi_dict_encoding(const char *name);
/* UTF-8 text in lower case (Latin-1, ISO8859-15 and Latin Extended-A
 * letters, as dictionaries have them); 0 if it does not fit */
int           gapi_dict_lower_utf8(const char *word, char *out, size_t size);
/* the next character of UTF-8 text; 0xfffd for a bad sequence */
unsigned      gapi_dict_decode_utf8(const unsigned char **sp);
/* UTF-8 to the dictionary's encoding; 0 if a character is not in it */
int           gapi_dict_to(gapi_dict_enc enc, const char *word, char *out,
                           size_t size);
/* the dictionary's encoding to UTF-8; 0 if it does not fit */
int           gapi_dict_from(gapi_dict_enc enc, const char *word, char *out,
                             size_t size);

#endif /* GAPI_DICT_H */
