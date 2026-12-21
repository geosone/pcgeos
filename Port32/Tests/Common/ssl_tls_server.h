/*
 * ssl_tls_server.h -- a TLS 1.0 server for the tests of the SSL library
 * (Library/SSL, SSLeay 0.9.0b), written after RFC 2246 and independent of
 * the library's client code: its own record layer, PRF, key block and
 * Finished messages, with only the digests, RC4 and the RSA private key
 * operation of the library (known answer tested in test_ssl.c).  It takes the
 * SSL 2 compatible hello of SSLv23_client_method, answers with the cipher
 * RC4_128_MD5 and the certificate of Data/Ssl/ssltest_key.h.
 *
 * The including test provides, before the include:
 *   typedef unsigned char u8; typedef unsigned short word;
 *   static void *TlsEntry(int n)      the entry n of ssl.lib (ssl32.gp)
 *   static int TlsRecv(word sock, u8 *p, int n)   all n bytes, or -1
 *   static int TlsSend(word sock, const u8 *p, int n)   n or -1
 * and includes "../Data/Ssl/ssltest_key.h" first.  Port32/ABI.md 13el.
 */
#ifndef SSL_TLS_SERVER_H
#define SSL_TLS_SERVER_H

/* the entry numbers of ssl32.gp */
enum { TE_ADD_ALGS, TE_V2, TE_V3, TE_V23, TE_CTX_NEW, TE_CTX_FREE, TE_NEW,
       TE_FREE, TE_SET_FD, TE_CONNECT, TE_SHUTDOWN, TE_READ, TE_WRITE,
       TE_SET_METHOD, TE_GET_METHOD, TE_SET_HOST,
       TE_MD5, TE_MD5_INIT, TE_MD5_UPDATE, TE_MD5_FINAL,
       TE_SHA1_INIT, TE_SHA1_UPDATE, TE_SHA1_FINAL,
       TE_RC4_SET_KEY, TE_RC4, TE_D2I_RSAPRIVATEKEY, TE_RSA_PRIVATE_ENCRYPT,
       TE_RSA_PUBLIC_DECRYPT, TE_RSA_PRIVATE_DECRYPT, TE_RSA_PUBLIC_ENCRYPT,
       TE_RSA_FREE, TE_D2I_X509, TE_X509_FREE, TE_ERR_LINE };

typedef void (*TlsInitFn)(void *);
typedef void (*TlsUpdateFn)(void *, const u8 *, unsigned long);
typedef void (*TlsFinalFn)(u8 *, void *);
typedef struct { unsigned int x, y, data[256]; } TlsRC4Key;
typedef void (*TlsRc4SetKeyFn)(TlsRC4Key *, int, const u8 *);
typedef void (*TlsRc4Fn)(TlsRC4Key *, unsigned long, const u8 *, u8 *);
typedef void *(*TlsD2iFn)(void **, u8 **, long);
typedef int (*TlsRsaFn)(int, u8 *, u8 *, void *, int);
typedef void (*TlsFreeFn)(void *);

typedef struct {
    TlsInitFn init;
    TlsUpdateFn update;
    TlsFinalFn final;
    int len;
} TlsHash;
static TlsHash tlsMd5, tlsSha1;

static void TlsHashInit(void)
{
    tlsMd5.init = (TlsInitFn) TlsEntry(TE_MD5_INIT);
    tlsMd5.update = (TlsUpdateFn) TlsEntry(TE_MD5_UPDATE);
    tlsMd5.final = (TlsFinalFn) TlsEntry(TE_MD5_FINAL);
    tlsMd5.len = 16;
    tlsSha1.init = (TlsInitFn) TlsEntry(TE_SHA1_INIT);
    tlsSha1.update = (TlsUpdateFn) TlsEntry(TE_SHA1_UPDATE);
    tlsSha1.final = (TlsFinalFn) TlsEntry(TE_SHA1_FINAL);
    tlsSha1.len = 20;
}

static void TlsDigest(const TlsHash *h, const u8 *d, size_t n, u8 *out)
{
    unsigned int ctx[64];
    h->init(ctx);
    h->update(ctx, d, n);
    h->final(out, ctx);
}

/* HMAC (RFC 2104) of up to three fragments */
static void TlsHmac(const TlsHash *h, const u8 *key, int klen, const u8 *p1,
		    int n1, const u8 *p2, int n2, const u8 *p3, int n3, u8 *out)
{
    u8 k[64], pad[64], inner[20];
    unsigned int ctx[64];
    int i;

    memset(k, 0, sizeof(k));
    if (klen > 64)
	TlsDigest(h, key, klen, k);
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
static void TlsPHash(const TlsHash *h, const u8 *secret, int slen,
		     const u8 *seed, int seedLen, u8 *out, int outLen)
{
    u8 a[20], t[20];
    int done = 0, n;

    TlsHmac(h, secret, slen, seed, seedLen, NULL, 0, NULL, 0, a);
    while (done < outLen) {
	TlsHmac(h, secret, slen, a, h->len, seed, seedLen, NULL, 0, t);
	n = outLen - done < h->len ? outLen - done : h->len;
	memcpy(out + done, t, n);
	done += n;
	TlsHmac(h, secret, slen, a, h->len, NULL, 0, NULL, 0, a);
    }
}

/* PRF(secret, label, seed) = P_MD5(S1, label+seed) xor P_SHA1(S2, ...) */
static void TlsPrf(const u8 *secret, int slen, const char *label,
		   const u8 *seed, int seedLen, u8 *out, int outLen)
{
    u8 ls[200], m[160], s[160];
    int half = (slen + 1) / 2, ll = strlen(label), i;

    memcpy(ls, label, ll);
    memcpy(ls + ll, seed, seedLen);
    TlsPHash(&tlsMd5, secret, half, ls, ll + seedLen, m, outLen);
    TlsPHash(&tlsSha1, secret + slen - half, half, ls, ll + seedLen, s,
	     outLen);
    for (i = 0; i < outLen; i++)
	out[i] = m[i] ^ s[i];
}

/* one connection: the keys of both directions and the handshake messages */
typedef struct {
    u8			macKey[20];
    TlsRC4Key		rc4;
    unsigned long long	seq;
    int			on;
} TlsDir;

typedef struct {
    TlsDir	rd, wr;			/* client write / server write */
    u8		hs[4000];		/* handshake_messages so far */
    int		hsLen;
    int		seenHello, cipherOk, preMasterOk, clientFinishedOk;
    int		error;			/* the step that failed, 0: none */
} TlsConn;

#define TLS_MAC_LEN	16		/* RC4_128_MD5 */

static int TlsSendRecord(TlsConn *t, word s, int type, const u8 *d, int n)
{
    u8 rec[2400], mac[20], hdr[13];
    int m = n, i;

    rec[0] = (u8) type;
    rec[1] = 3;
    rec[2] = 1;
    if (!t->wr.on) {
	rec[3] = (u8) (n >> 8);
	rec[4] = (u8) n;
	memcpy(rec + 5, d, n);
	return TlsSend(s, rec, 5 + n) < 0 ? -1 : 0;
    }
    for (i = 0; i < 8; i++)
	hdr[i] = (u8) (t->wr.seq >> (56 - 8 * i));
    hdr[8] = (u8) type;
    hdr[9] = 3;
    hdr[10] = 1;
    hdr[11] = (u8) (n >> 8);
    hdr[12] = (u8) n;
    TlsHmac(&tlsMd5, t->wr.macKey, TLS_MAC_LEN, hdr, 13, d, n, NULL, 0, mac);
    t->wr.seq++;
    memcpy(rec + 5, d, n);
    memcpy(rec + 5 + n, mac, TLS_MAC_LEN);
    m = n + TLS_MAC_LEN;
    ((TlsRc4Fn) TlsEntry(TE_RC4))(&t->wr.rc4, m, rec + 5, rec + 5);
    rec[3] = (u8) (m >> 8);
    rec[4] = (u8) m;
    return TlsSend(s, rec, 5 + m) < 0 ? -1 : 0;
}

/* a record: its type and the (decrypted, MAC checked) fragment; -1 closed,
 * -2 bad MAC */
static int TlsReadRecord(TlsConn *t, word s, int *type, u8 *d, int max)
{
    u8 h[5], mac[20], hdr[13];
    int n, i;

    if (TlsRecv(s, h, 5) < 0)
	return -1;
    n = (h[3] << 8) | h[4];
    if (n > max || TlsRecv(s, d, n) < 0)
	return -1;
    *type = h[0];
    if (!t->rd.on)
	return n;
    ((TlsRc4Fn) TlsEntry(TE_RC4))(&t->rd.rc4, n, d, d);
    n -= TLS_MAC_LEN;
    if (n < 0)
	return -1;
    for (i = 0; i < 8; i++)
	hdr[i] = (u8) (t->rd.seq >> (56 - 8 * i));
    hdr[8] = h[0];
    hdr[9] = 3;
    hdr[10] = 1;
    hdr[11] = (u8) (n >> 8);
    hdr[12] = (u8) n;
    TlsHmac(&tlsMd5, t->rd.macKey, TLS_MAC_LEN, hdr, 13, d, n, NULL, 0, mac);
    t->rd.seq++;
    if (memcmp(mac, d + n, TLS_MAC_LEN))
	return -2;
    return n;
}

static void TlsHsAdd(TlsConn *t, const u8 *d, int n)
{
    memcpy(t->hs + t->hsLen, d, n);
    t->hsLen += n;
}

#define TLS_FAIL(step)	do { t->error = (step); return -(step); } while (0)

/* the handshake on the accepted socket s (the key is sslTestKey, rsa its
 * parsed form); 0 when the connection is up, else minus the failed step */
static int TlsServerHandshake(TlsConn *t, word s, void *rsa)
{
    u8 rec[1024], hello[100], cert[900], done[4], crandom[32], srandom[32];
    u8 pre[256], master[48], seed[64], block[64], verify[12], fin[16];
    u8 hash[36];
    int type, n, i, cipherLen, sidLen, chLen;
    u8 *p;

    /* the SSL 2 compatible hello: 2 bytes length (high bit set), then the
     * message (type 1, version, three lengths, ciphers, session id,
     * challenge) */
    if (TlsRecv(s, rec, 2) < 0 || !(rec[0] & 0x80))
	TLS_FAIL(3);
    n = ((rec[0] & 0x7f) << 8) | rec[1];
    if (n > 512 || TlsRecv(s, rec, n) < 0 || rec[0] != 1)
	TLS_FAIL(4);
    TlsHsAdd(t, rec, n);
    t->seenHello = 1;
    cipherLen = (rec[3] << 8) | rec[4];
    sidLen = (rec[5] << 8) | rec[6];
    chLen = (rec[7] << 8) | rec[8];
    for (i = 0; i + 3 <= cipherLen; i += 3)
	if (rec[9 + i] == 0 && rec[10 + i] == 0 && rec[11 + i] == 4)
	    t->cipherOk = 1;
    if (chLen > 32 || !t->cipherOk)
	TLS_FAIL(5);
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
    TlsHsAdd(t, hello, 42);
    if (TlsSendRecord(t, s, 22, hello, 42)) TLS_FAIL(6);
    n = sizeof(sslTestCert);
    cert[0] = 11;
    cert[1] = 0; cert[2] = (u8) ((n + 6) >> 8); cert[3] = (u8) (n + 6);
    cert[4] = 0; cert[5] = (u8) ((n + 3) >> 8); cert[6] = (u8) (n + 3);
    cert[7] = 0; cert[8] = (u8) (n >> 8); cert[9] = (u8) n;
    memcpy(cert + 10, sslTestCert, n);
    TlsHsAdd(t, cert, 10 + n);
    if (TlsSendRecord(t, s, 22, cert, 10 + n)) TLS_FAIL(7);
    done[0] = 14; done[1] = done[2] = done[3] = 0;
    TlsHsAdd(t, done, 4);
    if (TlsSendRecord(t, s, 22, done, 4)) TLS_FAIL(8);

    /* ClientKeyExchange: the pre master secret under the RSA key */
    n = TlsReadRecord(t, s, &type, rec, sizeof(rec));
    if (n < 4 || type != 22 || rec[0] != 16)
	TLS_FAIL(9);
    TlsHsAdd(t, rec, n);
    p = rec + 4;
    n = (rec[2] << 8) | rec[3];
    if (n == 130)			/* TLS 1.0: a length before it */
	p += 2, n -= 2;
    n = ((TlsRsaFn) TlsEntry(TE_RSA_PRIVATE_DECRYPT))(n, p, pre, rsa, 1);
    t->preMasterOk = n == 48 && pre[0] == 3 && pre[1] == 1;
    if (!t->preMasterOk)
	TLS_FAIL(10);

    /* master secret and the key block (RFC 2246 6.3) */
    memcpy(seed, crandom, 32);
    memcpy(seed + 32, srandom, 32);
    TlsPrf(pre, 48, "master secret", seed, 64, master, 48);
    memcpy(seed, srandom, 32);
    memcpy(seed + 32, crandom, 32);
    TlsPrf(master, 48, "key expansion", seed, 64, block,
	   2 * TLS_MAC_LEN + 32);
    memcpy(t->rd.macKey, block, TLS_MAC_LEN);
    memcpy(t->wr.macKey, block + TLS_MAC_LEN, TLS_MAC_LEN);
    ((TlsRc4SetKeyFn) TlsEntry(TE_RC4_SET_KEY))(&t->rd.rc4, 16,
						block + 2 * TLS_MAC_LEN);
    ((TlsRc4SetKeyFn) TlsEntry(TE_RC4_SET_KEY))(&t->wr.rc4, 16,
						block + 2 * TLS_MAC_LEN + 16);

    /* ChangeCipherSpec, then the client's Finished (encrypted) */
    n = TlsReadRecord(t, s, &type, rec, sizeof(rec));
    if (n != 1 || type != 20 || rec[0] != 1)
	TLS_FAIL(11);
    t->rd.on = 1;
    n = TlsReadRecord(t, s, &type, rec, sizeof(rec));
    if (n != 16 || type != 22 || rec[0] != 20)
	TLS_FAIL(12);
    TlsDigest(&tlsMd5, t->hs, t->hsLen, hash);
    TlsDigest(&tlsSha1, t->hs, t->hsLen, hash + 16);
    TlsPrf(master, 48, "client finished", hash, 36, verify, 12);
    t->clientFinishedOk = !memcmp(rec + 4, verify, 12);
    if (!t->clientFinishedOk)
	TLS_FAIL(13);
    TlsHsAdd(t, rec, 16);

    /* the server's ChangeCipherSpec and Finished */
    rec[0] = 1;
    if (TlsSendRecord(t, s, 20, rec, 1)) TLS_FAIL(14);
    t->wr.on = 1;
    TlsDigest(&tlsMd5, t->hs, t->hsLen, hash);
    TlsDigest(&tlsSha1, t->hs, t->hsLen, hash + 16);
    TlsPrf(master, 48, "server finished", hash, 36, verify, 12);
    fin[0] = 20; fin[1] = fin[2] = 0; fin[3] = 12;
    memcpy(fin + 4, verify, 12);
    if (TlsSendRecord(t, s, 22, fin, 16)) TLS_FAIL(15);
    return 0;
}

#endif
