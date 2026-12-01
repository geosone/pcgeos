/*
 * gapi_mythes.cpp -- MyThes behind C calls (gapi_mythes.h), for
 * gapi_thes.c.  MyThes' struct mentry and gapi_mythes_entry are the
 * same.
 */
#include <cstdio>
#include <cstring>
#include <new>
#include <mythes.hxx>

#include "gapi_mythes.h"

static_assert(sizeof(gapi_mythes_entry) == sizeof(mentry),
              "gapi_mythes_entry is MyThes' mentry");

extern "C" {

void *gapi_mythes_open(const char *idx, const char *dat)
{
    return new (std::nothrow) MyThes(idx, dat);
}

void gapi_mythes_close(void *t)
{
    delete static_cast<MyThes *>(t);
}

const char *gapi_mythes_encoding(void *t)
{
    return static_cast<MyThes *>(t)->get_th_encoding();
}

int gapi_mythes_lookup(void *t, const char *word, gapi_mythes_entry **m)
{
    mentry *me = NULL;
    int n;

    n = static_cast<MyThes *>(t)->Lookup(word, (int) std::strlen(word), &me);
    if (n < 0)
        n = 0;
    *m = reinterpret_cast<gapi_mythes_entry *>(me);
    return n;
}

void gapi_mythes_free(void *t, gapi_mythes_entry **m, int n)
{
    mentry *me = reinterpret_cast<mentry *>(*m);

    if (me)
        static_cast<MyThes *>(t)->CleanUpAfterLookup(&me, n);
    *m = NULL;
}

}
