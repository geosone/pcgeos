/*
 * test_bbxmlib.c -- the Breadbox mail library (Library/dil/bbxmail, bbxmlib)
 * against the same POP3 and SMTP servers as the library test of
 * Library/Mail (test_mailnet.c): bbxmlib has the hub, POP3 and SMTP in one
 * geode, with the same calls.  The process geode is Tests/Geode/mailtest.goc
 * built against bbxmlib (bbxtest).
 */
#define BBXMLIB 1
#include "test_mailnet.c"
