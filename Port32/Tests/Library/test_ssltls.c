/*
 * test_ssltls.c -- the TLS client of the SSL library (Library/SSL, ssl.lib,
 * SSLeay 0.9.0b) against a TLS 1.0 server of this test, over the loopback
 * domain of the socket library.  The server is written here after RFC 2246
 * (its own record layer, PRF, key block and Finished messages, with only the
 * digests, RC4 and the RSA private key operation of the library: the known
 * answer tests of test_ssl.c cover those), it takes the SSL 2 compatible
 * hello of SSLv23_client_method, answers with the cipher RC4_128_MD5, the
 * certificate of Data/Ssl/ssltest_key.h, reads the client's key exchange and
 * Finished message, sends its own and then answers an HTTP request over the
 * encrypted connection.  Port32/ABI.md 13el.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <driver.h>
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <thread.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../Data/Ssl/ssltest_key.h"

extern const unsigned char ssl_geode[], socket_geode[], netutils_geode[],
			   loopback_geode[], ansic_geode[], math_geode[],
			   ui_geode[], config_geode[], color_geode[];
extern const unsigned long ssl_geode_size, socket_geode_size,
			   netutils_geode_size, loopback_geode_size,
			   ansic_geode_size, math_geode_size, ui_geode_size,
			   config_geode_size, color_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

typedef unsigned char u8;
typedef unsigned short word;
static char top[260], sep = '/';

/* ---- the library ---- */
static GeodeHandle ssl, sock;
#define SE(n)	ProcGetLibraryEntry(ssl, (n))
enum { E_ADD_ALGS, E_V2, E_V3, E_V23, E_CTX_NEW, E_CTX_FREE, E_NEW, E_FREE,
       E_SET_FD, E_CONNECT, E_SHUTDOWN, E_READ, E_WRITE, E_SET_METHOD,
       E_GET_METHOD, E_SET_HOST,
       E_MD5, E_MD5_INIT, E_MD5_UPDATE, E_MD5_FINAL,
       E_SHA1_INIT, E_SHA1_UPDATE, E_SHA1_FINAL,
       E_RC4_SET_KEY, E_RC4, E_D2I_RSAPRIVATEKEY, E_RSA_PRIVATE_ENCRYPT,
       E_RSA_PUBLIC_DECRYPT, E_RSA_PRIVATE_DECRYPT, E_RSA_PUBLIC_ENCRYPT,
       E_RSA_FREE, E_D2I_X509, E_X509_FREE, E_ERR_LINE };

typedef void (*InitFn)(void *);
typedef void (*UpdateFn)(void *, const u8 *, unsigned long);
typedef void (*FinalFn)(u8 *, void *);
typedef struct { unsigned int x, y, data[256]; } RC4Key;
typedef void (*Rc4SetKeyFn)(RC4Key *, int, const u8 *);
typedef void (*Rc4Fn)(RC4Key *, unsigned long, const u8 *, u8 *);
typedef void *(*D2iFn)(void **, u8 **, long);
typedef int (*RsaFn)(int, u8 *, u8 *, void *, int);
typedef void *(*MethodFn)(void);
typedef void *(*CtxNewFn)(void *);
typedef void *(*NewFn)(void *);
typedef void (*FreeFn)(void *);
typedef int (*SetFdFn)(void *, int);
typedef int (*ConnectFn)(void *);
typedef int (*ReadFn)(void *, void *, int);
typedef int (*WriteFn)(void *, const void *, int);
typedef void (*AlgsFn)(void);

/* ---- the digests, HMAC, the TLS 1.0 PRF ---- */
typedef struct {
    InitFn init;
    UpdateFn update;
    FinalFn final;
    int len;
} Hash;
static Hash md5h, sha1h;

static void HashInit(void)
{
    md5h.init = (InitFn) SE(E_MD5_INIT);
    md5h.update = (UpdateFn) SE(E_MD5_UPDATE);
    md5h.final = (FinalFn) SE(E_MD5_FINAL);
    md5h.len = 16;
    sha1h.init = (InitFn) SE(E_SHA1_INIT);
    sha1h.update = (UpdateFn) SE(E_SHA1_UPDATE);
    sha1h.final = (FinalFn) SE(E_SHA1_FINAL);
    sha1h.len = 20;
}

static void Digest(const Hash *h, const u8 *d, size_t n, u8 *out)
{
    unsigned int ctx[64];
    h->init(ctx);
    h->update(ctx, d, n);
    h->final(out, ctx);
}

/* HMAC (RFC 2104) of up to three fragments */
static void Hmac(const Hash *h, const u8 *key, int klen, const u8 *p1, int n1,
		 const u8 *p2, int n2, const u8 *p3, int n3, u8 *out)
{
    u8 k[64], pad[64], inner[20];
    unsigned int ctx[64];
    int i;

    memset(k, 0, sizeof(k));
    if (klen > 64)
	Digest(h, key, klen, k);
    else
	memcpy(k, key, klen);
    for (i = 0; i < 64; i++)
	pad[i] = k[i] ^ 0x36;
    h->init(ctx);
    h->update(ctx, pad, 64);
    if (n1) h->update(ctx, p1, n1);
    if (n2) h->update(ctx, p2, n2);
    if (n3) h->update(ctx, p3, n3);
    h->final(inner, ctx);
    for (i = 0; i < 64; i++)
	pad[i] = k[i] ^ 0x5c;
    h->init(ctx);
    h->update(ctx, pad, 64);
    h->update(ctx, inner, h->len);
    h->final(out, ctx);
}

/* P_hash (RFC 2246 5) */
static void PHash(const Hash *h, const u8 *secret, int slen, const u8 *seed,
		  int seedLen, u8 *out, int outLen)
{
    u8 a[20], t[20];
    int done = 0, n;

    Hmac(h, secret, slen, seed, seedLen, NULL, 0, NULL, 0, a);
    while (done < outLen) {
	Hmac(h, secret, slen, a, h->len, seed, seedLen, NULL, 0, t);
	n = outLen - done < h->len ? outLen - done : h->len;
	memcpy(out + done, t, n);
	done += n;
	Hmac(h, secret, slen, a, h->len, NULL, 0, NULL, 0, a);
    }
}

/* PRF(secret, label, seed) = P_MD5(S1, label+seed) xor P_SHA1(S2, ...) */
static void Prf(const u8 *secret, int slen, const char *label, const u8 *seed,
		int seedLen, u8 *out, int outLen)
{
    u8 ls[200], m[160], s[160];
    int half = (slen + 1) / 2, ll = strlen(label), i;

    memcpy(ls, label, ll);
    memcpy(ls + ll, seed, seedLen);
    PHash(&md5h, secret, half, ls, ll + seedLen, m, outLen);
    PHash(&sha1h, secret + slen - half, half, ls, ll + seedLen, s, outLen);
    for (i = 0; i < outLen; i++)
	out[i] = m[i] ^ s[i];
}

/* ---- the sockets (the entries of the socket library, test_socket.c) ---- */
typedef struct {
    word	port, manuf;
    word	domainSize;
    char	*domain;
    word	addressSize;
} SAddr;
typedef struct { word port, manuf; } SPort;
enum { E_SREGISTER = 0, E_SCREATE, E_SBIND, E_SBINDDOM, E_SCONNECT = 6,
       E_SLISTEN, E_SCHECKLISTEN, E_SACCEPT, E_SPEER, E_SNAME, E_SSEND,
       E_SRECV, E_SCLOSESEND, E_SCLOSE };
#define SDT_STREAM	2
#define PORT		6443
#define MANUF		12		/* MANUFACTURER_ID_SOCKET_16BIT_PORT */
static void *fn[16];
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int ListenFn(word, int);
typedef unsigned short AcceptFn(word, int);
typedef int ConnectSFn(word, SAddr *, int);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
#define F(type, n)	((type *) fn[n])

static int SockRecv(word s, u8 *p, int n)
{
    int got = 0, r;

    while (got < n) {
	r = F(RecvFn, E_SRECV)(s, p + got, n - got, 600, 0, NULL);
	if (r <= 0)
	    return -1;
	got += r;
    }
    return got;
}

static int SockSend(word s, const u8 *p, int n)
{
    return F(SendFn, E_SSEND)(s, p, n, 0, NULL) == 0 ? n : -1;
}

/* ---- the server ---- */
static struct {
    volatile int done;
    int seenHello, cipherOk, preMasterOk, clientFinishedOk, appOk;
    int error;				/* a number of the step that failed */
    u8 request[100];
    int requestLen;
} srv;

typedef struct {
    u8 macKey[20];
    RC4Key rc4;
    unsigned long long seq;
    int on;
} Dir;

static Dir rd, wr;			/* the keys of the client / server write */
static const Hash *macHash;			/* the MAC of the cipher */
static int macLen;

static int SendRecord(word s, int type, const u8 *d, int n)
{
    u8 rec[2048], mac[20], hdr[13];
    int m = n;

    rec[0] = (u8) type;
    rec[1] = 3;
    rec[2] = 1;
    if (!wr.on) {
	rec[3] = (u8) (n >> 8);
	rec[4] = (u8) n;
	memcpy(rec + 5, d, n);
	return SockSend(s, rec, 5 + n) < 0 ? -1 : 0;
    }
    memset(hdr, 0, 8);
    {
	int i;
	for (i = 0; i < 8; i++)
	    hdr[i] = (u8) (wr.seq >> (56 - 8 * i));
    }
    hdr[8] = (u8) type;
    hdr[9] = 3;
    hdr[10] = 1;
    hdr[11] = (u8) (n >> 8);
    hdr[12] = (u8) n;
    Hmac(macHash, wr.macKey, macLen, hdr, 13, d, n, NULL, 0, mac);
    wr.seq++;
    memcpy(rec + 5, d, n);
    memcpy(rec + 5 + n, mac, macLen);
    m = n + macLen;
    ((Rc4Fn) SE(E_RC4))(&wr.rc4, m, rec + 5, rec + 5);
    rec[3] = (u8) (m >> 8);
    rec[4] = (u8) m;
    return SockSend(s, rec, 5 + m) < 0 ? -1 : 0;
}

/* a record: type and the (decrypted, MAC checked) fragment */
static int ReadRecord(word s, int *type, u8 *d, int max)
{
    u8 h[5], mac[20], hdr[13];
    int n, i;

    if (SockRecv(s, h, 5) < 0)
	return -1;
    n = (h[3] << 8) | h[4];
    if (n > max)
	return -1;
    if (SockRecv(s, d, n) < 0)
	return -1;
    *type = h[0];
    if (!rd.on)
	return n;
    ((Rc4Fn) SE(E_RC4))(&rd.rc4, n, d, d);
    n -= macLen;
    if (n < 0)
	return -1;
    for (i = 0; i < 8; i++)
	hdr[i] = (u8) (rd.seq >> (56 - 8 * i));
    hdr[8] = h[0];
    hdr[9] = 3;
    hdr[10] = 1;
    hdr[11] = (u8) (n >> 8);
    hdr[12] = (u8) n;
    Hmac(macHash, rd.macKey, macLen, hdr, 13, d, n, NULL, 0, mac);
    rd.seq++;
    if (memcmp(mac, d + n, macLen))
	return -2;
    return n;
}

/* handshake_messages so far */
static u8 hs[4000];
static int hsLen;
static void HsAdd(const u8 *d, int n)
{
    memcpy(hs + hsLen, d, n);
    hsLen += n;
}

static void Fail(int step)
{
    if (!srv.error)
	srv.error = step;
}

static word ServerThread(word arg)
{
    word l, a;
    u8 rec[1024], hello[100], cert[900], done[4], crandom[32], srandom[32];
    u8 pre[256], master[48], seed[64], block[104], verify[12], fin[16];
    u8 hash[36];
    int type, n, i, cipherLen, sidLen, chLen;
    void *rsa = NULL;
    u8 *kp = (u8 *) sslTestKey, *p;

    (void) arg;
    HashInit();
    l = F(CreateFn, E_SCREATE)(SDT_STREAM);
    {
	SPort sp = { PORT, MANUF };
	if (F(BindFn, E_SBIND)(l, sp, 0) != 0 ||
	    F(ListenFn, E_SLISTEN)(l, 2) != 0) {
	    Fail(1);
	    srv.done = 1;
	    return 0;
	}
    }
    srv.done = -1;			/* listening */
    a = F(AcceptFn, E_SACCEPT)(l, 1200);
    if (!a) {
	Fail(2);
	srv.done = 1;
	return 0;
    }
    rsa = ((D2iFn) SE(E_D2I_RSAPRIVATEKEY))(NULL, &kp, sizeof(sslTestKey));

    /* the SSL 2 compatible hello: 2 bytes length (high bit set), then the
     * message (type 1, version, three lengths, ciphers, session id,
     * challenge) */
    if (SockRecv(a, rec, 2) < 0 || !(rec[0] & 0x80)) { Fail(3); goto out; }
    n = ((rec[0] & 0x7f) << 8) | rec[1];
    if (n > 512 || SockRecv(a, rec, n) < 0 || rec[0] != 1) { Fail(4); goto out; }
    HsAdd(rec, n);
    srv.seenHello = 1;
    cipherLen = (rec[3] << 8) | rec[4];
    sidLen = (rec[5] << 8) | rec[6];
    chLen = (rec[7] << 8) | rec[8];
    for (i = 0; i + 3 <= cipherLen; i += 3)
	if (rec[9 + i] == 0 && rec[10 + i] == 0 && rec[11 + i] == 4)
	    srv.cipherOk = 1;
    if (getenv("SSL_DEBUG")) {
	printf("hello: version %02x%02x, %d cipher bytes, session %d, challenge %d:", rec[1], rec[2], cipherLen, sidLen, chLen);
	for (i = 0; i + 3 <= cipherLen; i += 3)
	    printf(" %02x%02x%02x", rec[9 + i], rec[10 + i], rec[11 + i]);
	printf("\n");
    }
    if (chLen > 32 || !srv.cipherOk) { Fail(5); goto out; }
    memset(crandom, 0, 32);
    memcpy(crandom + 32 - chLen, rec + 9 + cipherLen + sidLen, chLen);

    /* ServerHello, Certificate, ServerHelloDone */
    for (i = 0; i < 32; i++)
	srandom[i] = (u8) (i * 7 + 3);
    hello[0] = 2;
    hello[1] = 0; hello[2] = 0; hello[3] = 38;
    hello[4] = 3; hello[5] = 1;
    memcpy(hello + 6, srandom, 32);
    hello[38] = 0;			/* no session id */
    hello[39] = 0; hello[40] = 4;	/* RC4_128_MD5 */
    hello[41] = 0;			/* no compression */
    hello[3] = 38;
    HsAdd(hello, 42);
    if (SendRecord(a, 22, hello, 42)) { Fail(6); goto out; }
    n = sizeof(sslTestCert);
    cert[0] = 11;
    cert[1] = 0; cert[2] = (u8) ((n + 6) >> 8); cert[3] = (u8) (n + 6);
    cert[4] = 0; cert[5] = (u8) ((n + 3) >> 8); cert[6] = (u8) (n + 3);
    cert[7] = 0; cert[8] = (u8) (n >> 8); cert[9] = (u8) n;
    memcpy(cert + 10, sslTestCert, n);
    HsAdd(cert, 10 + n);
    if (SendRecord(a, 22, cert, 10 + n)) { Fail(7); goto out; }
    done[0] = 14; done[1] = done[2] = done[3] = 0;
    HsAdd(done, 4);
    if (SendRecord(a, 22, done, 4)) { Fail(8); goto out; }

    /* ClientKeyExchange: the pre master secret under the RSA key */
    n = ReadRecord(a, &type, rec, sizeof(rec));
    if (n < 4 || type != 22 || rec[0] != 16) { Fail(9); goto out; }
    HsAdd(rec, n);
    p = rec + 4;
    n = (rec[2] << 8) | rec[3];
    if (n == 130)			/* TLS 1.0: a length before it */
	p += 2, n -= 2;
    n = ((RsaFn) SE(E_RSA_PRIVATE_DECRYPT))(n, p, pre, rsa, 1);
    srv.preMasterOk = n == 48 && pre[0] == 3 && pre[1] == 1;
    if (!srv.preMasterOk) { Fail(10); goto out; }

    /* master secret and the key block (RFC 2246 6.3) */
    memcpy(seed, crandom, 32);
    memcpy(seed + 32, srandom, 32);
    Prf(pre, 48, "master secret", seed, 64, master, 48);
    memcpy(seed, srandom, 32);
    memcpy(seed + 32, crandom, 32);
    macHash = &md5h;
    macLen = 16;
    Prf(master, 48, "key expansion", seed, 64, block, 2 * macLen + 32);
    memcpy(rd.macKey, block, macLen);		/* client write MAC secret */
    memcpy(wr.macKey, block + macLen, macLen);	/* server write MAC secret */
    ((Rc4SetKeyFn) SE(E_RC4_SET_KEY))(&rd.rc4, 16, block + 2 * macLen);
    ((Rc4SetKeyFn) SE(E_RC4_SET_KEY))(&wr.rc4, 16, block + 2 * macLen + 16);

    /* ChangeCipherSpec, then the client's Finished (encrypted) */
    n = ReadRecord(a, &type, rec, sizeof(rec));
    if (n != 1 || type != 20 || rec[0] != 1) { Fail(11); goto out; }
    rd.on = 1;
    n = ReadRecord(a, &type, rec, sizeof(rec));
    if (n != 16 || type != 22 || rec[0] != 20) { Fail(12); goto out; }
    Digest(&md5h, hs, hsLen, hash);
    Digest(&sha1h, hs, hsLen, hash + 16);
    Prf(master, 48, "client finished", hash, 36, verify, 12);
    srv.clientFinishedOk = !memcmp(rec + 4, verify, 12);
    if (!srv.clientFinishedOk) { Fail(13); goto out; }
    HsAdd(rec, 16);

    /* the server's ChangeCipherSpec and Finished */
    rec[0] = 1;
    if (SendRecord(a, 20, rec, 1)) { Fail(14); goto out; }
    wr.on = 1;
    Digest(&md5h, hs, hsLen, hash);
    Digest(&sha1h, hs, hsLen, hash + 16);
    Prf(master, 48, "server finished", hash, 36, verify, 12);
    fin[0] = 20; fin[1] = fin[2] = 0; fin[3] = 12;
    memcpy(fin + 4, verify, 12);
    if (SendRecord(a, 22, fin, 16)) { Fail(15); goto out; }

    /* the application data: a request, the answer */
    n = ReadRecord(a, &type, rec, sizeof(rec));
    if (n <= 0 || type != 23) { Fail(16); goto out; }
    srv.requestLen = n < (int) sizeof(srv.request) - 1 ? n : (int) sizeof(srv.request) - 1;
    memcpy(srv.request, rec, srv.requestLen);
    srv.request[srv.requestLen] = 0;
    srv.appOk = 1;
    {
	static const char ans[] =
	    "HTTP/1.0 200 OK\r\nContent-Length: 11\r\n\r\nhello world";
	if (SendRecord(a, 23, (const u8 *) ans, sizeof(ans) - 1)) {
	    Fail(17);
	    goto out;
	}
    }
    /* the client closes with close_notify (alert 1, 0), we read it */
    ReadRecord(a, &type, rec, sizeof(rec));
out:
    if (rsa)
	((FreeFn) SE(E_RSA_FREE))(rsa);
    F(CloseFn, E_SCLOSE)(a);
    F(CloseFn, E_SCLOSE)(l);
    srv.done = 1;
    return 0;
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
    GeodeLoadError e;
    GeodeHandle ansic, cf;
    char *slash;
    int i, n;
    word c;
    SAddr addr;
    void *ctx, *conn;
    char reply[200];
    static const char req[] = "GET /secure HTTP/1.0\r\n\r\n";

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "SSLTLS");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/loopback.geo", loopback_geode, loopback_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/color.geo", color_geode, color_geode_size);
    Put("SYSTEM/ssl.geo", ssl_geode, ssl_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    InitFileWriteStringSection("socket", "domains", "loopback");
    InitFileWriteInteger("socket", "driverCloseDelay", 1);
    InitFileWriteString("loopback", "driver", "loopback.geo");
    InitFileWriteInteger("loopback", "driverType", 0);
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    cf = GeodeUseLibrary("config.geo", 0, 0, &e);
    CHECK(cf != 0);
    sock = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(sock != 0);
    ssl = GeodeUseLibrary("ssl.geo", 0, 0, &e);
    CHECK(ssl != 0);
    if (!sock || !ssl) {
	printf("GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_SCLOSE; i++)
	fn[i] = ProcGetLibraryEntry(sock, i);
    FileSetStandardPath(SP_TOP);

    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ServerThread, 16384,
		       GeodeGetProcessHandle()) != 0);
    for (i = 0; i < 400 && srv.done == 0; i++)
	TimerSleep(3);
    CHECK(srv.done == -1);

    /* the client: the library over a connected socket */
    ((AlgsFn) SE(E_ADD_ALGS))();
    ctx = ((CtxNewFn) SE(E_CTX_NEW))(((MethodFn) SE(E_V23))());
    CHECK(ctx != NULL);
    c = F(CreateFn, E_SCREATE)(SDT_STREAM);
    memset(&addr, 0, sizeof(addr));
    addr.port = PORT;
    addr.manuf = MANUF;
    addr.domain = (char *) "loopback";
    addr.domainSize = 9;
    CHECK(F(ConnectSFn, E_SCONNECT)(c, &addr, 600) == 0);
    conn = ((NewFn) SE(E_NEW))(ctx);
    CHECK(conn != NULL);
    CHECK(((SetFdFn) SE(E_SET_FD))(conn, c) == 1);
    n = ((ConnectFn) SE(E_CONNECT))(conn);
    printf("SSL_connect: %d\n", n);
    CHECK(n == 1);
    if (n == 1) {
	CHECK(((WriteFn) SE(E_WRITE))(conn, req, sizeof(req) - 1) ==
	      (int) sizeof(req) - 1);
	memset(reply, 0, sizeof(reply));
	n = ((ReadFn) SE(E_READ))(conn, reply, sizeof(reply) - 1);
	printf("read %d bytes: %.40s\n", n, reply);
	CHECK(n == 50 && !strncmp(reply, "HTTP/1.0 200 OK", 15) &&
	      !strcmp(reply + n - 11, "hello world"));
	((ConnectFn) SE(E_SHUTDOWN))(conn);
    }
    for (i = 0; i < 400 && srv.done != 1; i++)
	TimerSleep(3);
    printf("server: hello %d, cipher %d, pre master %d, client finished %d, "
	   "app %d, error step %d, request \"%.24s\"\n", srv.seenHello,
	   srv.cipherOk, srv.preMasterOk, srv.clientFinishedOk, srv.appOk,
	   srv.error, srv.request);
    CHECK(srv.done == 1 && !srv.error);
    CHECK(srv.seenHello && srv.cipherOk && srv.preMasterOk &&
	  srv.clientFinishedOk && srv.appOk);
    CHECK(!strncmp((char *) srv.request, "GET /secure HTTP/1.0", 20));
    ((FreeFn) SE(E_FREE))(conn);
    F(CloseFn, E_SCLOSE)(c);
    ((FreeFn) SE(E_CTX_FREE))(ctx);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
