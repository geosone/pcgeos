/*
 * test_ssl.c -- the SSL library (Library/SSL, ssl.lib: SSLeay 0.9.0b) on
 * the port: known answer tests of its crypto code (MD5, SHA-1, RC4, RSA
 * with the throw-away key of Data/Ssl/ssltest_key.h, the parser of an
 * X.509 certificate) called through the library's entry numbers
 * (Library/SSL/ssl32.gp).  The word size of the big numbers is that of the
 * host (bn.h: 64 bit words on LP64 hosts, 32 bit otherwise): the RSA
 * answers are those of openssl.  Port32/ABI.md 13el.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <driver.h>
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../Data/Ssl/ssltest_key.h"

extern const unsigned char ssl_geode[], socket_geode[], netutils_geode[],
			   math_geode[], ui_geode[], config_geode[], color_geode[],
			   ansic_geode[];
extern const unsigned long ssl_geode_size, socket_geode_size,
			   math_geode_size, ui_geode_size, config_geode_size,
			   color_geode_size,
			   netutils_geode_size, ansic_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static GeodeHandle ssl;

#define E(n)	ProcGetLibraryEntry(ssl, (n))
/* the entry numbers of ssl32.gp */
enum { E_ADD_ALGS, E_V2, E_V3, E_V23, E_CTX_NEW, E_CTX_FREE, E_NEW, E_FREE,
       E_SET_FD, E_CONNECT, E_SHUTDOWN, E_READ, E_WRITE, E_SET_METHOD,
       E_GET_METHOD, E_SET_HOST,
       E_MD5, E_MD5_INIT, E_MD5_UPDATE, E_MD5_FINAL,
       E_SHA1_INIT, E_SHA1_UPDATE, E_SHA1_FINAL,
       E_RC4_SET_KEY, E_RC4, E_D2I_RSAPRIVATEKEY, E_RSA_PRIVATE_ENCRYPT,
       E_RSA_PUBLIC_DECRYPT, E_RSA_PRIVATE_DECRYPT, E_RSA_PUBLIC_ENCRYPT,
       E_RSA_FREE, E_D2I_X509, E_X509_FREE, E_ERR_LINE };

typedef unsigned char *(*DigestFn)(unsigned char *, unsigned long,
				   unsigned char *);
typedef void (*InitFn)(void *);
typedef void (*UpdateFn)(void *, unsigned char *, unsigned long);
typedef void (*FinalFn)(unsigned char *, void *);
typedef struct { unsigned int x, y, data[256]; } RC4Key;

static unsigned char *Sha1(unsigned char *d, unsigned long n, unsigned char *md)
{
    unsigned long ctx[64];
    ((InitFn) E(E_SHA1_INIT))(ctx);
    ((UpdateFn) E(E_SHA1_UPDATE))(ctx, d, n);
    ((FinalFn) E(E_SHA1_FINAL))(md, ctx);
    return md;
}
typedef void (*Rc4SetKeyFn)(RC4Key *, int, unsigned char *);
typedef void (*Rc4Fn)(RC4Key *, unsigned long, unsigned char *,
		      unsigned char *);
typedef void *(*D2iFn)(void **, unsigned char **, long);
typedef int (*RsaFn)(int, unsigned char *, unsigned char *, void *, int);
typedef void (*FreeFn)(void *);

static char hexbuf[8][100];
static const char *Hex(int slot, const unsigned char *p, int n)
{
    int i;
    for (i = 0; i < n; i++)
	sprintf(hexbuf[slot] + 2 * i, "%02x", p[i]);
    hexbuf[slot][2 * n] = 0;
    return hexbuf[slot];
}

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

int main(int argc, char **argv)
{
    static const char ini[] = "[system]\r\nvmdirtylimit = 0\r\n";
    GeodeLoadError e;
    char *slash;
    unsigned char md[64], buf[256], buf2[256], *p;
    RC4Key key;
    void *rsa = NULL, *x509 = NULL;
    int n;
    static const unsigned char digestInfoAbc[] = {
	0x30, 0x21, 0x30, 0x09, 0x06, 0x05, 0x2b, 0x0e, 0x03, 0x02, 0x1a,
	0x05, 0x00, 0x04, 0x14, 0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81,
	0x6a, 0xba, 0x3e, 0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0,
	0xd8, 0x9d };

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "SSLTOP");
    } else
	strcpy(top, "SSLTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
#define REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size)
    REG(ansic); REG(math); REG(color); REG(ui); REG(config); REG(netutils);
    REG(socket); REG(ssl);
    ssl = GeodeUseLibrary("ssl", 0, 0, &e);
    CHECK(ssl != 0);
    if (!ssl) {
	printf("ssl: GeodeLoadError %d\n", (int) e);
	return 1;
    }

    /* MD5 (RFC 1321) */
    ((DigestFn) E(E_MD5))((unsigned char *) "abc", 3, md);
    printf("md5(abc)  %s\n", Hex(0, md, 16));
    CHECK(!strcmp(Hex(0, md, 16), "900150983cd24fb0d6963f7d28e17f72"));
    ((DigestFn) E(E_MD5))((unsigned char *) "", 0, md);
    CHECK(!strcmp(Hex(0, md, 16), "d41d8cd98f00b204e9800998ecf8427e"));
    ((DigestFn) E(E_MD5))((unsigned char *)
	"12345678901234567890123456789012345678901234567890123456789012345678901234567890",
	80, md);
    CHECK(!strcmp(Hex(0, md, 16), "57edf4a22be3c955ac49da2e2107b67a"));

    /* SHA-1 (FIPS 180-1) */
    Sha1((unsigned char *) "abc", 3, md);
    printf("sha1(abc) %s\n", Hex(0, md, 20));
    CHECK(!strcmp(Hex(0, md, 20), "a9993e364706816aba3e25717850c26c9cd0d89d"));
    Sha1((unsigned char *)
	"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, md);
    CHECK(!strcmp(Hex(0, md, 20), "84983e441c3bd26ebaae4aa1f95129e5e54670f1"));

    /* RC4: key "Key", "Plaintext" (the test vector of the RC4 article) */
    ((Rc4SetKeyFn) E(E_RC4_SET_KEY))(&key, 3, (unsigned char *) "Key");
    ((Rc4Fn) E(E_RC4))(&key, 9, (unsigned char *) "Plaintext", buf);
    CHECK(!strcmp(Hex(0, buf, 9), "bbf316e8d940af0ad3"));

    /* RSA: the key and the signature of openssl; the PKCS#1 signature
     * (block type 1) is deterministic */
    p = (unsigned char *) sslTestKey;
    rsa = ((D2iFn) E(E_D2I_RSAPRIVATEKEY))(NULL, &p, sizeof(sslTestKey));
    CHECK(rsa != NULL);
    if (rsa) {
	n = ((RsaFn) E(E_RSA_PRIVATE_ENCRYPT))(sizeof(digestInfoAbc),
					       (unsigned char *) digestInfoAbc,
					       buf, rsa, 1);
	printf("rsa sign: %d bytes\n", n);
	CHECK(n == (int) sizeof(sslTestSig));
	CHECK(n == (int) sizeof(sslTestSig) &&
	      !memcmp(buf, sslTestSig, n));
	n = ((RsaFn) E(E_RSA_PUBLIC_DECRYPT))(sizeof(sslTestSig),
					      (unsigned char *) sslTestSig,
					      buf2, rsa, 1);
	CHECK(n == (int) sizeof(digestInfoAbc) &&
	      !memcmp(buf2, digestInfoAbc, sizeof(digestInfoAbc)));
	/* encrypt with the public part, decrypt with the private part */
	n = ((RsaFn) E(E_RSA_PUBLIC_ENCRYPT))(11, (unsigned char *)
					      "hello world", buf, rsa, 2);
	CHECK(n == 128);
	n = ((RsaFn) E(E_RSA_PRIVATE_DECRYPT))(128, buf, buf2, rsa, 2);
	CHECK(n == 11 && !memcmp(buf2, "hello world", 11));
	((FreeFn) E(E_RSA_FREE))(rsa);
    }

    /* the certificate: parsed and freed */
    p = (unsigned char *) sslTestCert;
    x509 = ((D2iFn) E(E_D2I_X509))(NULL, &p, sizeof(sslTestCert));
    CHECK(x509 != NULL);
    CHECK(p == sslTestCert + sizeof(sslTestCert));
    for (;;) { char *ef; int el; unsigned long ec = ((unsigned long (*)(char **, int *)) E(E_ERR_LINE))(&ef, &el); if (!ec) break; printf("err %08lx %s:%d\n", ec, ef ? ef : "?", el); }
    if (x509)
	((FreeFn) E(E_X509_FREE))(x509);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
