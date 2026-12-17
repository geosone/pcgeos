/*
 * ppppeer.h -- the PPP peer of the PPP tests (test_ppp.c, test_pppsock.c):
 * the far end of a line, in software.  It unframes what the client sends
 * (async HDLC, escapes, FCS), answers LCP (Configure, Terminate, Echo),
 * authenticates the client with PAP or CHAP (its own MD5), assigns an
 * address (10.0.0.2) with IPCP and has 10.0.0.1 itself.  The owner feeds
 * it the client's bytes (PeerFeed) and takes the peer's frames from P.out;
 * an IP datagram of the client goes to peerIp when set.
 */
/* ---- MD5 (RFC 1321), the peer's own: the core has its md5.c ---- */

typedef struct { unsigned a, b, c, d; } Md5St;

static unsigned Rol(unsigned x, int n) { return (x << n) | (x >> (32 - n)); }

static void Md5Block(Md5St *s, const unsigned char *p)
{
    static const unsigned char r[64] = {
	7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
	5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
	4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
	6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21 };
    static const unsigned K[64] = {
	0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a,
	0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
	0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340,
	0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
	0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
	0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
	0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92,
	0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
	0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    unsigned w[16], a = s->a, b = s->b, c = s->c, d = s->d, f, t;
    int i, g;

    for (i = 0; i < 16; i++)
	w[i] = p[i * 4] | p[i * 4 + 1] << 8 | p[i * 4 + 2] << 16 |
	       (unsigned) p[i * 4 + 3] << 24;
    for (i = 0; i < 64; i++) {
	unsigned k = K[i];

	if (i < 16) { f = (b & c) | (~b & d); g = i; }
	else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
	else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
	else { f = c ^ (b | ~d); g = (7 * i) % 16; }
	t = d; d = c; c = b;
	b = b + Rol(a + f + k + w[g], r[i]);
	a = t;
    }
    s->a += a; s->b += b; s->c += c; s->d += d;
}

static void Md5(const unsigned char *m, size_t n, unsigned char out[16])
{
    Md5St s = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    unsigned char blk[128];
    size_t full = n / 64 * 64, rest = n - full, i;
    unsigned long long bits = (unsigned long long) n * 8;
    unsigned v[4];

    for (i = 0; i < full; i += 64)
	Md5Block(&s, m + i);
    memset(blk, 0, sizeof(blk));
    memcpy(blk, m + full, rest);
    blk[rest] = 0x80;
    i = rest < 56 ? 64 : 128;
    for (rest = 0; rest < 8; rest++)
	blk[i - 8 + rest] = (unsigned char) (bits >> (8 * rest));
    Md5Block(&s, blk);
    if (i == 128)
	Md5Block(&s, blk + 64);
    v[0] = s.a; v[1] = s.b; v[2] = s.c; v[3] = s.d;
    for (i = 0; i < 16; i++)
	out[i] = (unsigned char) (v[i / 4] >> (8 * (i % 4)));
}

/* ---- MS-CHAP (RFC 2433): the NT response, with the MD4 and DES of the
 * driver (a known answer test in test_ppp checks them) ---- */

#define GEOS_PORT32 1
#ifndef __STRING_H
#define __STRING_H		/* the host string.h is already in */
#endif
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-braces"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "../../../Driver/Socket/PPP/md4.c"
#include "../../../Driver/Socket/PPP/des.c"
#pragma GCC diagnostic pop

static void MsNtResponse(const char *secret, const unsigned char *chal,
			 unsigned char *out)
{
    unsigned char uni[64], hash[21], key[8];
    MD4_CTX ctx;
    int i, k, n = (int) strlen(secret);

    memset(uni, 0, sizeof(uni));
    for (i = 0; i < n; i++)
	uni[i * 2] = (unsigned char) secret[i];
    MD4Init(&ctx);
    MD4Update(&ctx, uni, n * 16);
    memset(hash, 0, sizeof(hash));
    MD4Final(hash, &ctx);
    for (k = 0; k < 3; k++) {
	const unsigned char *b = hash + k * 7;
	des_key_schedule ks;
	des_cblock in, o;

	key[0] = b[0];
	key[1] = (unsigned char) (b[0] << 7 | b[1] >> 1);
	key[2] = (unsigned char) (b[1] << 6 | b[2] >> 2);
	key[3] = (unsigned char) (b[2] << 5 | b[3] >> 3);
	key[4] = (unsigned char) (b[3] << 4 | b[4] >> 4);
	key[5] = (unsigned char) (b[4] << 3 | b[5] >> 5);
	key[6] = (unsigned char) (b[5] << 2 | b[6] >> 6);
	key[7] = (unsigned char) (b[6] << 1);
	des_set_odd_parity((des_cblock *) key);
	des_set_key((des_cblock *) key, ks);
	memcpy(in, chal, 8);
	des_ecb_encrypt(&in, &o, ks, DES_ENCRYPT);
	memcpy(out + k * 8, o, 8);
    }
}

/* ---- the frames ---- */

static unsigned short Fcs(const unsigned char *p, int n)
{
    unsigned short f = 0xffff;
    int i, b;

    for (i = 0; i < n; i++) {
	f ^= p[i];
	for (b = 0; b < 8; b++)
	    f = (f & 1) ? (f >> 1) ^ 0x8408 : f >> 1;
    }
    return f;
}

#define PROTO_LCP	0xc021
#define PROTO_PAP	0xc023
#define PROTO_CHAP	0xc223
#define PROTO_IPCP	0x8021
#define PROTO_IP	0x0021

static struct {
    /* the wire towards the client */
    unsigned char out[8192];
    int outLen;
    /* what the client sent, unframed */
    unsigned char fr[2300];
    int frLen, esc;
    /* the peer */
    int auth;			/* 0 none, PROTO_PAP, PROTO_CHAP */
    int lcpSentReq, lcpPeerAcked, lcpUp, authDone, ipcpSentReq, ipcpAcked;
    int ipcpOursAcked, id, dropFirst, lcpReqs, termReq, badFrames, echoes;
    int ipSeen;
    int ccp;			/* the peer does CCP (Predictor 1) */
    int ccpSentReq, ccpAcked, ccpAckedId, ccpOursAcked, ccpResets;
    int compIn, compOut;
    unsigned char txTbl[65536], rxTbl[65536];
    unsigned txHash, rxHash;
    unsigned char ip[200];
    int ipLen;
    unsigned char chal[16], chalId;
    int msChap;			/* CHAP with the Microsoft algorithm (0x80) */
    int dialIn;			/* the peer is a client of the other side: it takes
				 * any address and the one it is nak'd to */
    unsigned char myAddr[4];	/* its own address (0: 10.0.0.1) */
    const char *user, *secret;
} P;

static void (*peerIp)(const unsigned char *d, int n);
static void SendFrame(unsigned proto, const unsigned char *d, int n)
{
    unsigned char raw[2200], *o = P.out + P.outLen;
    int len = 0, i;
    unsigned short f;

    raw[len++] = 0xff;
    raw[len++] = 0x03;
    raw[len++] = (unsigned char) (proto >> 8);
    raw[len++] = (unsigned char) proto;
    memcpy(raw + len, d, n);
    len += n;
    f = (unsigned short) ~Fcs(raw, len);
    raw[len++] = (unsigned char) f;
    raw[len++] = (unsigned char) (f >> 8);
    *o++ = 0x7e;
    for (i = 0; i < len; i++) {
	if (raw[i] < 0x20 || raw[i] == 0x7e || raw[i] == 0x7d) {
	    *o++ = 0x7d;
	    *o++ = raw[i] ^ 0x20;
	} else
	    *o++ = raw[i];
    }
    *o++ = 0x7e;
    P.outLen = (int) (o - P.out);
}

/* a control protocol packet: code, id, data */
static void SendCp(unsigned proto, int code, int id, const unsigned char *d,
		   int n)
{
    unsigned char b[600];

    b[0] = (unsigned char) code;
    b[1] = (unsigned char) id;
    b[2] = (unsigned char) ((n + 4) >> 8);
    b[3] = (unsigned char) (n + 4);
    memcpy(b + 4, d, n);
    SendFrame(proto, b, n + 4);
}

static void SendLcpReq(void)
{
    unsigned char o[40];
    int n = 0;

    o[n++] = 1; o[n++] = 4; o[n++] = 0x05; o[n++] = 0xdc;	/* MRU */
    if (P.auth == PROTO_PAP) {
	o[n++] = 3; o[n++] = 4; o[n++] = 0xc0; o[n++] = 0x23;
    } else if (P.auth == PROTO_CHAP) {
	o[n++] = 3; o[n++] = 5; o[n++] = 0xc2; o[n++] = 0x23;
	o[n++] = P.msChap ? 0x80 : 5;
    }
    o[n++] = 5; o[n++] = 6; o[n++] = 0x12; o[n++] = 0x34; o[n++] = 0x56;
    o[n++] = 0x78;
    SendCp(PROTO_LCP, 1, ++P.id, o, n);
    P.lcpSentReq = 1;
}

static void SendIpcpReq(void)
{
    unsigned char o[6] = { 3, 6, 10, 0, 0, 1 };

    if (P.myAddr[0])
	memcpy(o + 2, P.myAddr, 4);
    SendCp(PROTO_IPCP, 1, ++P.id, o, sizeof(o));
    P.ipcpSentReq = 1;
}

static void StartAuth(void)
{
    int i;

    P.lcpUp = 1;
    if (P.auth == PROTO_CHAP) {
	unsigned char b[40];
	static const char name[] = "peer";

	for (i = 0; i < 16; i++)
	    P.chal[i] = (unsigned char) (0x31 * i + 7);
	P.chalId = (unsigned char) ++P.id;
	b[0] = P.msChap ? 8 : 16;
	memcpy(b + 1, P.chal, b[0]);
	memcpy(b + 1 + b[0], name, 4);
	SendCp(PROTO_CHAP, 1, P.chalId, b, 5 + b[0]);
    } else if (!P.auth) {
	P.authDone = 1;
	SendIpcpReq();
    }
}

static void AuthDone(int ok, int code, int id, int ackCode, int nakCode)
{
    static const unsigned char none[] = { 0 };

    if (ok) {
	P.authDone = 1;
	SendCp(P.auth, ackCode, id, none, P.auth == PROTO_PAP ? 1 : 0);
	SendIpcpReq();
    } else
	SendCp(P.auth, nakCode, id, none, P.auth == PROTO_PAP ? 1 : 0);
    (void) code;
}

static void HandleLcp(const unsigned char *d, int n)
{
    int code = d[0], id = d[1], len = (d[2] << 8) | d[3], i, nrej = 0;
    unsigned char rej[100];

    if (len > n)
	len = n;
    switch (code) {
    case 1:
	P.lcpReqs++;
	if (P.dropFirst && P.lcpReqs == 1)
	    return;
	for (i = 4; i + 1 < len; i += d[i + 1]) {
	    if (!d[i + 1])
		break;
	    if (d[i] != 1 && d[i] != 2 && d[i] != 5) {
		memcpy(rej + nrej, d + i, d[i + 1]);
		nrej += d[i + 1];
	    }
	}
	if (nrej)
	    SendCp(PROTO_LCP, 4, id, rej, nrej);
	else
	    SendCp(PROTO_LCP, 2, id, d + 4, len - 4);
	if (!P.lcpSentReq)
	    SendLcpReq();
	break;
    case 2:
	P.lcpPeerAcked = 1;
	break;
    case 5:
	P.termReq++;
	SendCp(PROTO_LCP, 6, id, d + 4, len - 4);
	break;
    case 9: {
	unsigned char b[8];

	P.echoes++;
	memcpy(b, "\x12\x34\x56\x78", 4);
	SendCp(PROTO_LCP, 10, id, b, 4);
	break;
    }
    }
    if (P.lcpSentReq && P.lcpPeerAcked && !P.lcpUp && code != 5)
	StartAuth();
}

static void HandleIpcp(const unsigned char *d, int n)
{
    int code = d[0], id = d[1], len = (d[2] << 8) | d[3], i, nrej = 0, nak = 0;
    unsigned char rej[100], nk[100];
    static const unsigned char assigned[4] = { 10, 0, 0, 2 };

    if (len > n)
	len = n;
    if (code == 2) {
	P.ipcpAcked = 1;
	return;
    }
    if (code == 3 && P.dialIn) {
	/* nak'd to an address: take it */
	for (i = 4; i + 5 < len; i += d[i + 1] ? d[i + 1] : len)
	    if (d[i] == 3 && d[i + 1] == 6)
		memcpy(P.myAddr, d + i + 2, 4);
	SendIpcpReq();
	return;
    }
    if (code != 1)
	return;
    for (i = 4; i + 1 < len && d[i + 1]; i += d[i + 1]) {
	if (d[i] != 3) {
	    memcpy(rej + nrej, d + i, d[i + 1]);
	    nrej += d[i + 1];
	} else if (!P.dialIn && memcmp(d + i + 2, assigned, 4)) {
	    nk[nak++] = 3; nk[nak++] = 6;
	    memcpy(nk + nak, assigned, 4);
	    nak += 4;
	}
    }
    if (nrej)
	SendCp(PROTO_IPCP, 4, id, rej, nrej);
    else if (nak)
	SendCp(PROTO_IPCP, 3, id, nk, nak);
    else {
	SendCp(PROTO_IPCP, 2, id, d + 4, len - 4);
	P.ipcpOursAcked = 1;
    }
}

/* ---- CCP with Predictor 1 (RFC 1978), independent of c_predictor.c ---- */

#define PROTO_CCP	0x80fd
#define PROTO_COMP	0x00fd

static void HandleProto(unsigned proto, const unsigned char *d, int n);

static void PredReset(unsigned char *tbl, unsigned *hash)
{
    memset(tbl, 0, 65536);
    *hash = 0;
}

/* data (the protocol field and the datagram) to the payload of a
 * compressed datagram: the length, the flag bytes and the bytes that were
 * not guessed, the FCS; returns its size */
static int PredCompress(const unsigned char *d, int n, unsigned char *out)
{
    unsigned char t[2300];
    int i = 0, o = 2, fp, b, compressed;
    unsigned short fcs;

    while (i < n) {
	unsigned char flags = 0;

	fp = o++;
	for (b = 0; b < 8 && i < n; b++, i++) {
	    unsigned char c = d[i];

	    if (P.txTbl[P.txHash] == c)
		flags |= (unsigned char) (1 << b);
	    else {
		P.txTbl[P.txHash] = c;
		out[o++] = c;
	    }
	    P.txHash = ((P.txHash << 4) ^ c) & 0xffff;
	}
	out[fp] = flags;
    }
    compressed = o - 2 < n;
    t[0] = (unsigned char) (n >> 8);
    t[1] = (unsigned char) n;
    memcpy(t + 2, d, n);
    fcs = (unsigned short) ~Fcs(t, n + 2);
    if (!compressed) {
	/* sent as it was (the tables are in step as the receiver syncs
	 * them over these bytes) */
	out[0] = (unsigned char) (n >> 8);
	out[1] = (unsigned char) n;
	memcpy(out + 2, d, n);
	o = n + 2;
    } else {
	out[0] = (unsigned char) ((n >> 8) | 0x80);
	out[1] = (unsigned char) n;
    }
    out[o++] = (unsigned char) fcs;
    out[o++] = (unsigned char) (fcs >> 8);
    return o;
}

/* a compressed datagram of the client: decompressed, the protocol and
 * the data handed on; 0 if the FCS was wrong */
static int PredDecompress(const unsigned char *p, int m)
{
    unsigned char t[2300], *out = t + 2;
    int len = ((p[0] << 8) | p[1]) & 0x7fff, comp = p[0] & 0x80, i = 2, o = 0;
    unsigned short fcs;
    unsigned proto;
    const unsigned char *d;

    if (len > 2200)
	return 0;
    if (comp) {
	while (o < len) {
	    unsigned char flags = p[i++];
	    int b;

	    for (b = 0; b < 8 && o < len; b++) {
		unsigned char c;

		if (flags & (1 << b))
		    c = P.rxTbl[P.rxHash];
		else {
		    c = p[i++];
		    P.rxTbl[P.rxHash] = c;
		}
		out[o++] = c;
		P.rxHash = ((P.rxHash << 4) ^ c) & 0xffff;
	    }
	}
    } else {
	for (o = 0; o < len; o++) {
	    out[o] = p[i++];
	    P.rxTbl[P.rxHash] = out[o];
	    P.rxHash = ((P.rxHash << 4) ^ out[o]) & 0xffff;
	}
    }
    if (i + 2 > m)
	return 0;
    t[0] = (unsigned char) (len >> 8);
    t[1] = (unsigned char) len;
    fcs = (unsigned short) ~Fcs(t, len + 2);
    if (p[i] != (unsigned char) fcs || p[i + 1] != (unsigned char) (fcs >> 8))
	return 0;
    if (out[0] & 1) {
	proto = out[0];
	d = out + 1;
	len -= 1;
    } else {
	proto = (out[0] << 8) | out[1];
	d = out + 2;
	len -= 2;
    }
    P.compIn++;
    HandleProto(proto, d, len);
    return 1;
}

/* the datagram to the client: compressed when the client acked our
 * configure request */
static void __attribute__((unused)) SendIpOut(const unsigned char *d, int n)
{
    unsigned char in[2300], out[2400];

    if (P.ccp && P.ccpAcked) {
	int m;

	in[0] = 0x00;
	in[1] = 0x21;
	memcpy(in + 2, d, n);
	m = PredCompress(in, n + 2, out);
	SendFrame(PROTO_COMP, out, m);
	P.compOut++;
    } else
	SendFrame(PROTO_IP, d, n);
}

static void HandleCcp(const unsigned char *d, int n)
{
    int code = d[0], id = d[1], len = (d[2] << 8) | d[3];
    static const unsigned char pred[2] = { 1, 2 };

    if (len > n)
	len = n;
    if (!P.ccp) {
	/* no compression here: Protocol-Reject */
	unsigned char b[80];

	b[0] = 0x80;
	b[1] = 0xfd;
	memcpy(b + 2, d, len < 70 ? len : 70);
	SendCp(PROTO_LCP, 8, ++P.id, b, 2 + (len < 70 ? len : 70));
	return;
    }
    switch (code) {
    case 1:
	if (len == 6 && d[4] == 1 && d[5] == 2) {
	    SendCp(PROTO_CCP, 2, id, d + 4, len - 4);
	    P.ccpOursAcked = 1;
	} else
	    SendCp(PROTO_CCP, 4, id, d + 4, len - 4);
	if (!P.ccpSentReq) {
	    SendCp(PROTO_CCP, 1, ++P.id, pred, 2);
	    P.ccpSentReq = 1;
	}
	break;
    case 2:
	P.ccpAcked = 1;
	P.ccpAckedId = id;
	PredReset(P.txTbl, &P.txHash);
	break;
    case 14:				/* Reset-Request */
	PredReset(P.txTbl, &P.txHash);
	SendCp(PROTO_CCP, 15, id, d + 4, len - 4);
	P.ccpResets++;
	break;
    case 15:				/* Reset-Ack */
	PredReset(P.rxTbl, &P.rxHash);
	break;
    }
}

static void HandleFrame(const unsigned char *f, int n)
{
    unsigned proto;
    const unsigned char *d;

    if (n < 4 + 2 || Fcs(f, n) != 0xf0b8) {
	P.badFrames++;
	return;
    }
    n -= 2;
    if (f[0] == 0xff && f[1] == 0x03) {
	f += 2;
	n -= 2;
    }
    if (f[0] & 1) {
	proto = f[0];
	d = f + 1;
	n -= 1;
    } else {
	proto = (f[0] << 8) | f[1];
	d = f + 2;
	n -= 2;
    }
    if (trace) {
	int i;

	printf("  client -> peer: proto %04x:", proto);
	for (i = 0; i < n && i < 24; i++)
	    printf(" %02x", d[i]);
	printf("\n");
    }
    HandleProto(proto, d, n);
}

static void HandleProto(unsigned proto, const unsigned char *d, int n)
{
    switch (proto) {
    case PROTO_CCP:
	HandleCcp(d, n);
	break;
    case PROTO_COMP:
	if (!PredDecompress(d, n))
	    P.badFrames++;
	break;
    case PROTO_LCP:
	HandleLcp(d, n);
	break;
    case PROTO_IPCP:
	HandleIpcp(d, n);
	break;
    case PROTO_PAP:
	if (d[0] == 1 && P.auth == PROTO_PAP) {
	    int ul = d[4], pl = d[5 + ul];

	    AuthDone(ul == (int) strlen(P.user) && !memcmp(d + 5, P.user, ul) &&
		     pl == (int) strlen(P.secret) &&
		     !memcmp(d + 6 + ul, P.secret, pl), 0, d[1], 2, 3);
	}
	break;
    case PROTO_CHAP:
	if (d[0] == 2 && P.auth == PROTO_CHAP && P.msChap && d[4] == 49) {
	    unsigned char nt[24];

	    MsNtResponse(P.secret, P.chal, nt);
	    AuthDone(!memcmp(nt, d + 5 + 24, 24) && d[5 + 48] == 1, 0, d[1], 3,
		     4);
	} else if (d[0] == 2 && P.auth == PROTO_CHAP && !P.msChap &&
		   d[4] == 16) {
	    unsigned char m[64], h[16];
	    int l = 0;

	    m[l++] = P.chalId;
	    memcpy(m + l, P.secret, strlen(P.secret));
	    l += (int) strlen(P.secret);
	    memcpy(m + l, P.chal, 16);
	    l += 16;
	    Md5(m, l, h);
	    AuthDone(!memcmp(h, d + 5, 16), 0, d[1], 3, 4);
	}
	break;
    case PROTO_IP:
	if (peerIp) {
	    peerIp(d, n);
	    break;
	}
	P.ipSeen++;
	P.ipLen = n;
	memcpy(P.ip, d, n < (int) sizeof(P.ip) ? n : (int) sizeof(P.ip));
	break;
    }
}

/* the bytes of the client */
static void PeerFeed(const unsigned char *data, int len)
{
    int i;

    for (i = 0; i < len; i++) {
	unsigned char c = data[i];

	if (c == 0x7e) {
	    if (P.frLen)
		HandleFrame(P.fr, P.frLen);
	    P.frLen = 0;
	    P.esc = 0;
	} else if (c == 0x7d)
	    P.esc = 1;
	else {
	    if (P.esc) {
		c ^= 0x20;
		P.esc = 0;
	    }
	    if (P.frLen < (int) sizeof(P.fr))
		P.fr[P.frLen++] = c;
	}
    }
}
