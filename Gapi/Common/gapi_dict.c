/*
 * gapi_dict.c -- what the dictionaries of gapi_spell and gapi_hyphen
 * share (gapi_dict.h): the directories of a search path, language
 * names, and the conversion of GAPI's UTF-8 words to the encoding of a
 * dictionary (UTF-8, ISO8859-1, ISO8859-15) and back.
 */
#include "gapi_dict.h"

#include <stdio.h>
#include <string.h>
#ifdef __DJGPP__
#include <fcntl.h>
#endif

/* the next directory of the path into dir; NULL at the end */
const char *gapi_dict_next_dir(const char *p, char *dir, size_t size)
{
    size_t n;
    const char *e;

    while (*p == GAPI_DICT_PATH_SEP)
        p++;
    if (!*p)
        return NULL;
    e = strchr(p, GAPI_DICT_PATH_SEP);
    n = e ? (size_t) (e - p) : strlen(p);
    if (n >= size)
        n = size - 1;
    memcpy(dir, p, n);
    dir[n] = 0;
    return p + n;
}

int gapi_dict_file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (!f)
        return 0;
    fclose(f);
    return 1;
}

int gapi_dict_name_fits(const char *dir, const char *base)
{
#ifdef __DJGPP__
    if (!_use_lfn(dir))
        return strlen(base) <= 8;
#else
    (void) dir;
    (void) base;
#endif
    return 1;
}

void gapi_dict_name_case(const char *dir, char *lang)
{
#ifdef __DJGPP__
    char *c;

    if (_use_lfn(dir))
        return;
    for (c = lang; *c && *c != '_' && *c != '-'; c++)
        if (*c >= 'A' && *c <= 'Z')
            *c += 'a' - 'A';
    if (*c)
        for (c++; *c && *c != '_' && *c != '-'; c++)
            if (*c >= 'a' && *c <= 'z')
                *c -= 'a' - 'A';
#else
    (void) dir;
    (void) lang;
#endif
}

/* a language name is letters, digits, '_' and '-' only */
int gapi_dict_lang_ok(const char *lang)
{
    const char *c;

    if (!lang || !*lang || strlen(lang) > 64)
        return 0;
    for (c = lang; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
              (*c >= '0' && *c <= '9') || *c == '_' || *c == '-'))
            return 0;
    return 1;
}

/* ISO8859-15's eight characters that differ from ISO8859-1 */
static const struct { unsigned char c; unsigned u; } latin9[] = {
    { 0xa4, 0x20ac }, { 0xa6, 0x0160 }, { 0xa8, 0x0161 },
    { 0xb4, 0x017d }, { 0xb8, 0x017e }, { 0xbc, 0x0152 },
    { 0xbd, 0x0153 }, { 0xbe, 0x0178 }
};

/* the next character of UTF-8 text; 0xfffd for a bad sequence */
unsigned gapi_dict_decode_utf8(const unsigned char **sp)
{
    const unsigned char *s = *sp;
    unsigned u, n, i;

    if (s[0] < 0x80) {
        *sp = s + 1;
        return s[0];
    }
    if ((s[0] & 0xe0) == 0xc0) {
        u = s[0] & 0x1f;
        n = 1;
    } else if ((s[0] & 0xf0) == 0xe0) {
        u = s[0] & 0x0f;
        n = 2;
    } else if ((s[0] & 0xf8) == 0xf0) {
        u = s[0] & 0x07;
        n = 3;
    } else {
        *sp = s + 1;
        return 0xfffd;
    }
    for (i = 1; i <= n; i++) {
        if ((s[i] & 0xc0) != 0x80) {
            *sp = s + i;
            return 0xfffd;
        }
        u = (u << 6) | (s[i] & 0x3f);
    }
    *sp = s + n + 1;
    return u;
}

/* UTF-8 to the dictionary's encoding; 0 if a character is not in it */
int gapi_dict_to(gapi_dict_enc enc, const char *word, char *out, size_t size)
{
    const unsigned char *s = (const unsigned char *) word;
    size_t n = 0;

    if (enc == GAPI_ENC_UTF8) {
        if (strlen(word) >= size)
            return 0;
        strcpy(out, word);
        return 1;
    }
    while (*s) {
        unsigned u = gapi_dict_decode_utf8(&s), i;
        int c = -1;

        if (enc == GAPI_ENC_LATIN9) {
            for (i = 0; i < sizeof(latin9) / sizeof(latin9[0]); i++) {
                if (latin9[i].u == u)
                    c = latin9[i].c;
                if (latin9[i].c == u)
                    u = 0x110000;	/* not in ISO8859-15 */
            }
        }
        if (c < 0 && u < 0x100)
            c = (int) u;
        if (c < 0 || n + 1 >= size)
            return 0;
        out[n++] = (char) c;
    }
    out[n] = 0;
    return 1;
}

/* the dictionary's encoding to UTF-8; 0 if it does not fit */
int gapi_dict_from(gapi_dict_enc enc, const char *word, char *out, size_t size)
{
    const unsigned char *s = (const unsigned char *) word;
    size_t n = 0;

    if (enc == GAPI_ENC_UTF8) {
        if (strlen(word) >= size)
            return 0;
        strcpy(out, word);
        return 1;
    }
    for (; *s; s++) {
        unsigned u = *s, i;

        if (enc == GAPI_ENC_LATIN9)
            for (i = 0; i < sizeof(latin9) / sizeof(latin9[0]); i++)
                if (latin9[i].c == *s)
                    u = latin9[i].u;
        if (u < 0x80) {
            if (n + 1 >= size)
                return 0;
            out[n++] = (char) u;
        } else if (u < 0x800) {
            if (n + 2 >= size)
                return 0;
            out[n++] = (char) (0xc0 | (u >> 6));
            out[n++] = (char) (0x80 | (u & 0x3f));
        } else {
            if (n + 3 >= size)
                return 0;
            out[n++] = (char) (0xe0 | (u >> 12));
            out[n++] = (char) (0x80 | ((u >> 6) & 0x3f));
            out[n++] = (char) (0x80 | (u & 0x3f));
        }
    }
    out[n] = 0;
    return 1;
}

int gapi_dict_same_name(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;

        if (x >= 'a' && x <= 'z')
            x = (char) (x - 'a' + 'A');
        if (y >= 'a' && y <= 'z')
            y = (char) (y - 'a' + 'A');
        if (x != y && !((x == '-' || x == '_') && (y == '-' || y == '_')))
            return 0;
    }
    return *a == *b;
}

gapi_dict_enc gapi_dict_encoding(const char *name)
{
    if (!name)
        return GAPI_ENC_UTF8;
    if ((unsigned char) name[0] == 0xef && (unsigned char) name[1] == 0xbb &&
        (unsigned char) name[2] == 0xbf)
        name += 3;
    if (!*name || gapi_dict_same_name(name, "UTF-8"))
        return GAPI_ENC_UTF8;
    if (gapi_dict_same_name(name, "ISO8859-1") ||
        gapi_dict_same_name(name, "ISO-8859-1"))
        return GAPI_ENC_LATIN1;
    if (gapi_dict_same_name(name, "ISO8859-15") ||
        gapi_dict_same_name(name, "ISO-8859-15"))
        return GAPI_ENC_LATIN9;
    return GAPI_ENC_UNKNOWN;
}

/* the lower case of a character (Latin-1, the letters of ISO8859-15
 * and Latin Extended-A, as the patterns have them) */
static unsigned Lower(unsigned u)
{
    if ((u >= 'A' && u <= 'Z') ||
        (u >= 0xc0 && u <= 0xde && u != 0xd7))
        return u + 0x20;
    if (u >= 0x100 && u <= 0x137 && !(u & 1))
        return u + 1;
    if (u >= 0x139 && u <= 0x148 && (u & 1))
        return u + 1;
    if (u >= 0x14a && u <= 0x177 && !(u & 1))
        return u + 1;
    if (u == 0x178)
        return 0xff;
    if (u == 0x179 || u == 0x17b || u == 0x17d)
        return u + 1;
    return u;
}

int gapi_dict_lower_utf8(const char *word, char *out, size_t size)
{
    const unsigned char *s = (const unsigned char *) word;
    size_t n = 0;

    while (*s) {
        unsigned u = Lower(gapi_dict_decode_utf8(&s));

        if (u < 0x80) {
            if (n + 1 >= size)
                return 0;
            out[n++] = (char) u;
        } else if (u < 0x800) {
            if (n + 2 >= size)
                return 0;
            out[n++] = (char) (0xc0 | (u >> 6));
            out[n++] = (char) (0x80 | (u & 0x3f));
        } else if (u < 0x10000) {
            if (n + 3 >= size)
                return 0;
            out[n++] = (char) (0xe0 | (u >> 12));
            out[n++] = (char) (0x80 | ((u >> 6) & 0x3f));
            out[n++] = (char) (0x80 | (u & 0x3f));
        } else {
            if (n + 4 >= size)
                return 0;
            out[n++] = (char) (0xf0 | (u >> 18));
            out[n++] = (char) (0x80 | ((u >> 12) & 0x3f));
            out[n++] = (char) (0x80 | ((u >> 6) & 0x3f));
            out[n++] = (char) (0x80 | (u & 0x3f));
        }
    }
    out[n] = 0;
    return 1;
}
