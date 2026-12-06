#include "net.h"
#include "../core/log.h"
#include "../trust_anchors.h"

#include <winsock2.h>
#include <windows.h>
#include <wincrypt.h>
#include <time.h>

#include "bearssl.h"

#define NET_IOBUF_SIZE 16384
#define NET_SELECT_MS 200

typedef struct {
    const br_x509_class *vtable;
    const br_x509_class **inner;
} x509_noanchor_context;

static void xwc_start_chain(const br_x509_class **ctx, const char *server_name)
{
    x509_noanchor_context *xwc = (x509_noanchor_context *)ctx;

    /* This wrapper is only installed when tls.verify=0.  Passing NULL makes
     * br_x509_minimal skip the certificate-name match, which is what made
     * "--insecure against an IP address" fail before: get_pkey() returns NULL
     * for BR_ERR_X509_BAD_SERVER_NAME, so the handshake aborted even though
     * end_chain() had been forced to succeed.  SNI is sent from the engine's
     * own copy of the name (br_ssl_client_reset), so it is unaffected.
     * An expired certificate still fails: br_x509_minimal reports
     * BR_ERR_X509_EXPIRED and there is no key to continue with. */
    A98_UNUSED(server_name);
    (*xwc->inner)->start_chain(xwc->inner, NULL);
}

static void xwc_start_cert(const br_x509_class **ctx, uint32_t length)
{
    x509_noanchor_context *xwc = (x509_noanchor_context *)ctx;
    (*xwc->inner)->start_cert(xwc->inner, length);
}

static void xwc_append(const br_x509_class **ctx, const unsigned char *buf, size_t len)
{
    x509_noanchor_context *xwc = (x509_noanchor_context *)ctx;
    (*xwc->inner)->append(xwc->inner, buf, len);
}

static void xwc_end_cert(const br_x509_class **ctx)
{
    x509_noanchor_context *xwc = (x509_noanchor_context *)ctx;
    (*xwc->inner)->end_cert(xwc->inner);
}

static unsigned xwc_end_chain(const br_x509_class **ctx)
{
    x509_noanchor_context *xwc = (x509_noanchor_context *)ctx;
    (*xwc->inner)->end_chain(xwc->inner);
    /* In no-verify mode, ignore validation failures */
    return 0;
}

static const br_x509_pkey *xwc_get_pkey(const br_x509_class *const *ctx, unsigned *usages)
{
    x509_noanchor_context *xwc = (x509_noanchor_context *)ctx;
    return (*xwc->inner)->get_pkey(xwc->inner, usages);
}

static const br_x509_class x509_noanchor_vtable = {
    sizeof(x509_noanchor_context),
    xwc_start_chain,
    xwc_start_cert,
    xwc_append,
    xwc_end_cert,
    xwc_end_chain,
    xwc_get_pkey
};

struct NetConn {
    SOCKET sock;
    int tls;
    int closed;
    int handshake_done;
    int verify;
    volatile int *cancel;
    int has_deadline;
    unsigned long deadline; /* GetTickCount deadline when has_deadline != 0 */
    char err[320];
    char peer[64];
    char version[16];
    char cipher[32];

    br_ssl_client_context cc;
    br_x509_minimal_context xc;
    x509_noanchor_context xwc;
    br_sslio_context ioc;
    unsigned char *iobuf;
};

static int g_wsa_started = 0;

int net_init(void)
{
    WSADATA wsa;
    int rc;

    if (g_wsa_started) {
        return 0;
    }
    rc = WSAStartup(MAKEWORD(2, 0), &wsa);
    if (rc != 0) {
        rc = WSAStartup(MAKEWORD(1, 1), &wsa);
        if (rc != 0) {
            return -1;
        }
    }
    g_wsa_started = 1;
    return 0;
}

void net_cleanup(void)
{
    if (g_wsa_started) {
        WSACleanup();
        g_wsa_started = 0;
    }
}

static void set_err(NetConn *c, const char *fmt, ...)
{
    va_list ap;

    if (c == NULL) {
        return;
    }
    va_start(ap, fmt);
    vsnprintf(c->err, sizeof(c->err), fmt, ap);
    va_end(ap);
}

static int deadline_expired(NetConn *c)
{
    if (!c->has_deadline) {
        return 0;
    }
    return (long)(GetTickCount() - c->deadline) >= 0;
}

/* Wait for readability/writability with cancellation checks. */
static int sock_wait(NetConn *c, int for_write)
{
    fd_set set;
    struct timeval tv;
    int rc;

    for (;;) {
        if (c->cancel != NULL && *c->cancel) {
            set_err(c, "cancelled by user");
            return -1;
        }
        if (deadline_expired(c)) {
            set_err(c, "network timeout");
            return -1;
        }
        FD_ZERO(&set);
        FD_SET(c->sock, &set);
        tv.tv_sec = 0;
        tv.tv_usec = NET_SELECT_MS * 1000;
        if (for_write) {
            rc = select((int)c->sock + 1, NULL, &set, NULL, &tv);
        } else {
            rc = select((int)c->sock + 1, &set, NULL, NULL, &tv);
        }
        if (rc > 0) {
            return 0;
        }
        if (rc == 0) {
            continue;
        }
        if (WSAGetLastError() == WSAEINTR) {
            continue;
        }
        set_err(c, "select failed (Winsock error %d)", WSAGetLastError());
        return -1;
    }
}

static int sock_read_cb(void *ctx, unsigned char *buf, size_t len)
{
    NetConn *c = (NetConn *)ctx;
    int n;

    for (;;) {
        if (sock_wait(c, 0) != 0) {
            return -1;
        }
        n = recv(c->sock, (char *)buf, (int)len, 0);
        if (n > 0) {
            return n;
        }
        if (n == 0) {
            return 0;
        }
        if (WSAGetLastError() == WSAEWOULDBLOCK) {
            continue;
        }
        if (WSAGetLastError() == WSAEINTR) {
            continue;
        }
        set_err(c, "recv failed (Winsock error %d)", WSAGetLastError());
        return -1;
    }
}

static int sock_write_cb(void *ctx, const unsigned char *buf, size_t len)
{
    NetConn *c = (NetConn *)ctx;
    int n;

    for (;;) {
        if (sock_wait(c, 1) != 0) {
            return -1;
        }
        n = send(c->sock, (const char *)buf, (int)len, 0);
        if (n >= 0) {
            return n;
        }
        if (WSAGetLastError() == WSAEWOULDBLOCK) {
            continue;
        }
        if (WSAGetLastError() == WSAEINTR) {
            continue;
        }
        set_err(c, "send failed (Winsock error %d)", WSAGetLastError());
        return -1;
    }
}

static const char *tls_error_name(int err)
{
    switch (err) {
    case 0:
        return "no error";
    case BR_ERR_BAD_PARAM:
        return "bad parameter";
    case BR_ERR_BAD_STATE:
        return "bad state";
    case BR_ERR_UNSUPPORTED_VERSION:
        return "unsupported protocol version (server may require TLS 1.3 only)";
    case BR_ERR_BAD_VERSION:
        return "bad protocol version";
    case BR_ERR_BAD_LENGTH:
        return "bad record length";
    case BR_ERR_TOO_LARGE:
        return "record too large";
    case BR_ERR_BAD_MAC:
        return "bad MAC";
    case BR_ERR_NO_RANDOM:
        return "no entropy available";
    case BR_ERR_UNEXPECTED:
        return "unexpected message";
    case BR_ERR_X509_INVALID_VALUE:
        return "bad certificate";
    case BR_ERR_IO:
        return "I/O error";
    case BR_ERR_X509_NOT_TRUSTED:
        return "certificate is not trusted (check the system clock and CA bundle)";
    case BR_ERR_X509_EXPIRED:
        return "certificate expired (Win9x clock may be wrong)";
    case BR_ERR_X509_BAD_TIME:
        return "certificate time is invalid (Win9x clock may be wrong)";
    case BR_ERR_X509_BAD_SERVER_NAME:
        return "certificate does not match the server name";
    case BR_ERR_X509_TIME_UNKNOWN:
        return "certificate time cannot be validated";
    case BR_ERR_X509_BAD_SIGNATURE:
        return "certificate signature is invalid";
    case BR_ERR_X509_UNSUPPORTED:
        return "unsupported certificate feature";
    case BR_ERR_X509_WEAK_PUBLIC_KEY:
        return "certificate public key is too weak";
    case BR_ERR_X509_NOT_CA:
        return "issuer is not a CA";
    case BR_ERR_X509_CRITICAL_EXTENSION:
        return "unsupported critical certificate extension";
    default:
        return "TLS error";
    }
}

/*
 * Entropy for the TLS client random and session keys.  Prefer the CryptoAPI
 * CSPRNG (CryptGenRandom, available since Win95 OSR2/Win98).  CRYPT_VERIFYCONTEXT
 * avoids needing a user key container, which is important on Win9x.  If the
 * CSPRNG is unavailable we fall back to the legacy mixing scheme below.
 *
 * The legacy fallback hashes time, cursor position, QPC, PID/TID and a stack
 * address.  It is a deliberate trade-off for the project's threat model
 * ("a dial-up 9x box talking to an HTTPS API"): no attacker without local code
 * execution can realistically predict it, but it is far from a modern CSPRNG
 * seed.  Known and accepted; see the README.
 */
static int entropy_crypt_seed(unsigned char *seed, DWORD len)
{
    HCRYPTPROV prov = 0;
    int ok = 0;

    if (!CryptAcquireContextA(&prov, NULL, NULL, PROV_RSA_FULL,
                              CRYPT_VERIFYCONTEXT)) {
        return 0;
    }
    if (CryptGenRandom(prov, len, (BYTE *)seed)) {
        ok = 1;
    }
    CryptReleaseContext(prov, 0);
    return ok;
}

static void entropy_mix_seed(unsigned char *seed, size_t len)
{
    br_sha256_context sha;
    SYSTEMTIME st;
    LARGE_INTEGER qpc;
    POINT pt;
    DWORD tick;
    DWORD pid;
    DWORD tid;
    int i;
    unsigned int mix;
    unsigned char digest[32];
    size_t off = 0;

    memset(seed, 0, len);
    mix = 0x9E3779B9UL;

    GetSystemTime(&st);
    GetCursorPos(&pt);
    tick = GetTickCount();
    pid = GetCurrentProcessId();
    tid = GetCurrentThreadId();
    qpc.QuadPart = 0;
    QueryPerformanceCounter(&qpc);

    br_sha256_init(&sha);
    br_sha256_update(&sha, &st, sizeof(st));
    br_sha256_update(&sha, &pt, sizeof(pt));
    br_sha256_update(&sha, &tick, sizeof(tick));
    br_sha256_update(&sha, &pid, sizeof(pid));
    br_sha256_update(&sha, &tid, sizeof(tid));
    br_sha256_update(&sha, &qpc, sizeof(qpc));
    {
        void *stack = &st;
        br_sha256_update(&sha, &stack, sizeof(stack));
    }
    br_sha256_out(&sha, digest);

    /* Mix a few clock-derived words so repeated calls differ. */
    for (i = 0; i < 64; i++) {
        mix ^= (unsigned int)(tick + (unsigned int)i * 2654435761UL);
        mix = (mix << 13) | (mix >> 19);
        mix *= 0x5bd1e995UL;
        mix ^= (unsigned int)qpc.LowPart;
    }
    br_sha256_init(&sha);
    br_sha256_update(&sha, digest, sizeof(digest));
    br_sha256_update(&sha, &mix, sizeof(mix));
    br_sha256_out(&sha, digest);

    while (off < len) {
        size_t n = len - off;
        if (n > sizeof(digest)) {
            n = sizeof(digest);
        }
        memcpy(seed + off, digest, n);
        off += n;
        br_sha256_init(&sha);
        br_sha256_update(&sha, digest, sizeof(digest));
        br_sha256_out(&sha, digest);
    }
    memset(digest, 0, sizeof(digest));
}

/* Prefer the CSPRNG; warn once (not per connection) before falling back. */
static void entropy_seed(unsigned char *seed, size_t len)
{
    static int warned_weak_entropy = 0;

    memset(seed, 0, len);
    if (entropy_crypt_seed(seed, (DWORD)len)) {
        return;
    }
    if (!warned_weak_entropy) {
        warned_weak_entropy = 1;
        log_warn("CryptoAPI CryptGenRandom unavailable; using weak time/stack "
                 "entropy for TLS seeds (test/dial-up use only)");
    }
    entropy_mix_seed(seed, len);
}

static NetConn *conn_new(void)
{
    NetConn *c = (NetConn *)a98_alloc(sizeof(NetConn));
    if (c == NULL) {
        return NULL;
    }
    memset(c, 0, sizeof(*c));
    c->sock = INVALID_SOCKET;
    return c;
}

static void conn_free(NetConn *c)
{
    if (c == NULL) {
        return;
    }
    a98_free(c->iobuf);
    a98_free(c);
}

static const char *version_name(unsigned v, char *buf, size_t cap)
{
    if (buf == NULL || cap == 0) {
        /* Defend against a zero-sized caller buffer: never index buf[-1]. */
        return "";
    }
    switch (v) {
    case 0x0301:
        strncpy(buf, "TLS 1.0", cap - 1);
        break;
    case 0x0302:
        strncpy(buf, "TLS 1.1", cap - 1);
        break;
    case 0x0303:
        strncpy(buf, "TLS 1.2", cap - 1);
        break;
    case 0x0304:
        strncpy(buf, "TLS 1.3", cap - 1);
        break;
    default:
        snprintf(buf, cap, "0x%04X", v);
        break;
    }
    buf[cap - 1] = '\0';
    return buf;
}

static const char *cipher_name(unsigned suite)
{
    switch (suite) {
    case 0xC02B: return "ECDHE-ECDSA-AES128-GCM-SHA256";
    case 0xC02C: return "ECDHE-ECDSA-AES256-GCM-SHA384";
    case 0xC02F: return "ECDHE-RSA-AES128-GCM-SHA256";
    case 0xC030: return "ECDHE-RSA-AES256-GCM-SHA384";
    case 0xCCA8: return "ECDHE-RSA-CHACHA20-POLY1305";
    case 0xCCA9: return "ECDHE-ECDSA-CHACHA20-POLY1305";
    case 0xC013: return "ECDHE-RSA-AES128-SHA";
    case 0xC014: return "ECDHE-RSA-AES256-SHA";
    case 0xC027: return "ECDHE-RSA-AES128-SHA256";
    case 0xC028: return "ECDHE-RSA-AES256-SHA384";
    case 0xC009: return "ECDHE-ECDSA-AES128-SHA";
    case 0xC00A: return "ECDHE-ECDSA-AES256-SHA";
    case 0xC023: return "ECDHE-ECDSA-AES128-SHA256";
    case 0xC024: return "ECDHE-ECDSA-AES256-SHA384";
    case 0x009C: return "AES128-GCM-SHA256";
    case 0x009D: return "AES256-GCM-SHA384";
    case 0x002F: return "AES128-SHA";
    case 0x0035: return "AES256-SHA";
    case 0x003C: return "AES128-SHA256";
    case 0x003D: return "AES256-SHA256";
    case 0x000A: return "DES-CBC3-SHA";
    default: return NULL;
    }
}

static void update_session_info(NetConn *c)
{
    unsigned v = br_ssl_engine_get_version(&c->cc.eng);
    unsigned suite = (unsigned)c->cc.eng.session.cipher_suite;
    const char *name = cipher_name(suite);

    version_name(v, c->version, sizeof(c->version));
    if (name != NULL) {
        snprintf(c->cipher, sizeof(c->cipher), "%s", name);
    } else {
        snprintf(c->cipher, sizeof(c->cipher), "0x%04X", suite);
    }
    c->handshake_done = 1;
}

/* Days from 1970-01-01 to a proleptic Gregorian date (Howard Hinnant's
 * algorithm).  No time_t involved, so there is no 2038 overflow. */
static long days_from_civil(int y, unsigned m, unsigned d)
{
    int era;
    unsigned yoe;
    unsigned mp;
    unsigned doy;
    unsigned doe;

    y -= (m <= 2);
    era = y / 400;                 /* y >= 0 for every year we accept below */
    yoe = (unsigned)(y - era * 400);
    mp = (m > 2) ? (m - 3) : (m + 9);
    doy = (153 * mp + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (long)era * 146097L + (long)doe - 719468L;
}

/* BearSSL wants days since 0000-01-01 plus seconds since midnight (UTC).
 * Use GetSystemTime rather than time(): a 32-bit time_t overflow after 2038
 * (or a failing time()) would otherwise leave validation time unset and make
 * every certificate look invalid (fail-closed). */
static void set_validation_time(NetConn *c)
{
    SYSTEMTIME st;
    time_t now;

    GetSystemTime(&st);
    if (st.wYear >= 1970 && st.wYear <= 9999 &&
        st.wMonth >= 1 && st.wMonth <= 12 &&
        st.wDay >= 1 && st.wDay <= 31 &&
        st.wHour <= 23 && st.wMinute <= 59 && st.wSecond <= 59) {
        unsigned long days = 719528UL +
            (unsigned long)days_from_civil((int)st.wYear, st.wMonth, st.wDay);
        unsigned long secs = (unsigned long)st.wHour * 3600UL +
                             (unsigned long)st.wMinute * 60UL +
                             (unsigned long)st.wSecond;
        br_x509_minimal_set_time(&c->xc, days, secs);
        return;
    }
    /* Last resort only, for a nonsensical system clock. */
    now = time(NULL);
    if (now > 0) {
        br_x509_minimal_set_time(&c->xc,
            719528UL + (unsigned long)(now / 86400L),
            (unsigned long)(now % 86400L));
    }
}

static int tls_start(NetConn *c, const Url *url, int verify)
{
    unsigned char seed[48];

    c->tls = 1;
    c->verify = verify;
    c->iobuf = (unsigned char *)a98_alloc(NET_IOBUF_SIZE);
    if (c->iobuf == NULL) {
        set_err(c, "out of memory");
        return -1;
    }

    br_ssl_client_init_full(&c->cc, &c->xc, TAs, TAs_NUM);
    br_ssl_engine_set_buffer(&c->cc.eng, c->iobuf, NET_IOBUF_SIZE, 1);

    set_validation_time(c);
    if (!verify) {
        static int warned_insecure = 0;

        if (!warned_insecure) {
            warned_insecure = 1;
            log_warn("SECURITY: TLS certificate chain AND host name verification "
                     "are DISABLED (tls.verify=0). The connection is open to "
                     "man-in-the-middle attacks; use ONLY for local testing or "
                     "self-signed servers.");
        }
        c->xwc.vtable = &x509_noanchor_vtable;
        c->xwc.inner = (const br_x509_class **)&c->xc.vtable;
        br_ssl_engine_set_x509(&c->cc.eng, (const br_x509_class **)&c->xwc);
    }

    entropy_seed(seed, sizeof(seed));
    br_ssl_engine_inject_entropy(&c->cc.eng, seed, sizeof(seed));
    memset(seed, 0, sizeof(seed));

    if (!br_ssl_client_reset(&c->cc, url->host, 0)) {
        set_err(c, "TLS initialisation failed: %s",
                tls_error_name(br_ssl_engine_last_error(&c->cc.eng)));
        return -1;
    }
    br_sslio_init(&c->ioc, &c->cc.eng, sock_read_cb, c, sock_write_cb, c);
    log_debug("TLS context ready for %s (verify=%d)", url->host, verify);
    return 0;
}

static int tcp_connect(NetConn *c, const Url *url, int timeout_sec,
                       NetHostCheckFn check, void *check_ctx,
                       char *err, size_t errcap)
{
    struct hostent *he;
    struct sockaddr_in sa;
    unsigned long addr;
    u_long nonblock = 1;
    fd_set wset;
    struct timeval tv;
    int rc;
    int so_error = 0;
    int slen = sizeof(so_error);
    const char *canon = url->host;
    char *const *aliases = NULL;

    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((unsigned short)url->port);

    addr = inet_addr(url->host);
    if (addr != INADDR_NONE) {
        sa.sin_addr.s_addr = addr;
    } else {
        he = gethostbyname(url->host);
        if (he == NULL || he->h_addrtype != AF_INET ||
            he->h_addr_list == NULL || he->h_addr_list[0] == NULL ||
            he->h_length != (int)sizeof(sa.sin_addr)) {
            snprintf(err, errcap, "DNS lookup failed for %s (Winsock error %d)",
                     url->host, WSAGetLastError());
            return -1;
        }
        canon = he->h_name != NULL ? he->h_name : url->host;
        aliases = he->h_aliases;
        memcpy(&sa.sin_addr, he->h_addr_list[0], sizeof(sa.sin_addr));
    }

    if (check != NULL &&
        check(check_ctx, canon, aliases, (unsigned long)sa.sin_addr.s_addr,
              err, errcap) != 0) {
        return -1;
    }

    c->sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (c->sock == INVALID_SOCKET) {
        snprintf(err, errcap, "socket() failed (Winsock error %d)", WSAGetLastError());
        return -1;
    }
    if (ioctlsocket(c->sock, FIONBIO, &nonblock) != 0) {
        snprintf(err, errcap, "ioctlsocket(FIONBIO) failed (Winsock error %d)",
                 WSAGetLastError());
        return -1;
    }

    rc = connect(c->sock, (struct sockaddr *)&sa, sizeof(sa));
    if (rc != 0) {
        int werr = WSAGetLastError();
        unsigned long start;
        unsigned long limit_ms;
        if (werr != WSAEWOULDBLOCK && werr != WSAEINPROGRESS) {
            snprintf(err, errcap, "connect to %s:%d failed (Winsock error %d)",
                     url->host, url->port, werr);
            return -1;
        }
        start = GetTickCount();
        limit_ms = (unsigned long)(timeout_sec > 0 ? timeout_sec : 30) * 1000UL;
        for (;;) {
            if (c->cancel != NULL && *c->cancel) {
                snprintf(err, errcap, "cancelled by user");
                return -1;
            }
            if ((unsigned long)(GetTickCount() - start) >= limit_ms) {
                snprintf(err, errcap, "connect to %s:%d timed out",
                         url->host, url->port);
                return -1;
            }
            FD_ZERO(&wset);
            FD_SET(c->sock, &wset);
            tv.tv_sec = 0;
            tv.tv_usec = NET_SELECT_MS * 1000;
            rc = select((int)c->sock + 1, NULL, &wset, NULL, &tv);
            if (rc > 0) {
                break;
            }
            if (rc < 0) {
                if (WSAGetLastError() == WSAEINTR) {
                    continue;
                }
                snprintf(err, errcap, "connect to %s:%d failed (Winsock error %d)",
                         url->host, url->port, WSAGetLastError());
                return -1;
            }
        }
        if (getsockopt(c->sock, SOL_SOCKET, SO_ERROR, (char *)&so_error, &slen) != 0 ||
            so_error != 0) {
            snprintf(err, errcap, "connect to %s:%d failed (error %d)",
                     url->host, url->port, so_error);
            return -1;
        }
    }
    {
        int one = 1;
        if (setsockopt(c->sock, IPPROTO_TCP, TCP_NODELAY,
                       (const char *)&one, sizeof(one)) != 0) {
            /* TCP_NODELAY is an optimization, not a correctness requirement. */
            log_warn("setsockopt(TCP_NODELAY) failed (Winsock error %d)",
                     WSAGetLastError());
        }
    }
    {
        struct sockaddr_in peer;
        int plen = sizeof(peer);
        if (getpeername(c->sock, (struct sockaddr *)&peer, &plen) == 0) {
            strncpy(c->peer, inet_ntoa(peer.sin_addr), sizeof(c->peer) - 1);
            c->peer[sizeof(c->peer) - 1] = '\0';
        }
    }
    return 0;
}

NetConn *net_open_ex(const Url *url, int verify, int connect_timeout_sec,
                     int request_timeout_sec, volatile int *cancel,
                     NetHostCheckFn check, void *check_ctx,
                     char *err, size_t errcap)
{
    NetConn *c;

    if (url == NULL) {
        return NULL;
    }
    if (net_init() != 0) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "Winsock initialisation failed");
        }
        return NULL;
    }
    c = conn_new();
    if (c == NULL) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "out of memory");
        }
        return NULL;
    }
    c->cancel = cancel;
    if (tcp_connect(c, url, connect_timeout_sec, check, check_ctx,
                    err, errcap) != 0) {
        if (c->sock != INVALID_SOCKET) {
            closesocket(c->sock);
        }
        conn_free(c);
        return NULL;
    }
    if (url->tls) {
        if (tls_start(c, url, verify) != 0) {
            if (err != NULL && errcap > 0) {
                snprintf(err, errcap, "%s", c->err);
            }
            closesocket(c->sock);
            conn_free(c);
            return NULL;
        }
    }
    if (request_timeout_sec > 0) {
        c->has_deadline = 1;
        c->deadline = GetTickCount() + (unsigned long)request_timeout_sec * 1000UL;
    }
    log_debug("connected to %s:%d%s%s%s", url->host, url->port,
              url->tls ? " via TLS" : "", c->peer[0] ? " peer " : "", c->peer);
    return c;
}

NetConn *net_open(const Url *url, int verify, int connect_timeout_sec,
                  int request_timeout_sec, char *err, size_t errcap)
{
    return net_open_ex(url, verify, connect_timeout_sec, request_timeout_sec,
                       NULL, NULL, NULL, err, errcap);
}

void net_set_cancel(NetConn *conn, volatile int *flag)
{
    if (conn != NULL) {
        conn->cancel = flag;
    }
}

void net_set_deadline(NetConn *conn, unsigned long timeout_sec)
{
    if (conn != NULL) {
        conn->has_deadline = (timeout_sec != 0);
        conn->deadline = timeout_sec ? GetTickCount() + timeout_sec * 1000UL : 0;
    }
}

int net_write_all(NetConn *conn, const void *data, size_t len)
{
    const char *p = (const char *)data;

    if (conn == NULL || conn->closed) {
        return -1;
    }
    if (conn->tls) {
        if (br_sslio_write_all(&conn->ioc, data, len) < 0) {
            set_err(conn, "TLS write failed: %s",
                    tls_error_name(br_ssl_engine_last_error(&conn->cc.eng)));
            return -1;
        }
        if (br_sslio_flush(&conn->ioc) < 0) {
            set_err(conn, "TLS flush/handshake failed: %s",
                    tls_error_name(br_ssl_engine_last_error(&conn->cc.eng)));
            return -1;
        }
        if (!conn->handshake_done) {
            update_session_info(conn);
            log_info("TLS %s, cipher %s, peer %s",
                     conn->version, conn->cipher, conn->peer);
        }
        return 0;
    }
    while (len > 0) {
        int n;
        if (sock_wait(conn, 1) != 0) {
            return -1;
        }
        n = send(conn->sock, p, (int)len, 0);
        if (n > 0) {
            p += n;
            len -= (size_t)n;
            continue;
        }
        if (n < 0 && (WSAGetLastError() == WSAEWOULDBLOCK ||
                      WSAGetLastError() == WSAEINTR)) {
            continue;
        }
        set_err(conn, "send failed (Winsock error %d)", WSAGetLastError());
        return -1;
    }
    return 0;
}

int net_read(NetConn *conn, void *buf, size_t len)
{
    if (conn == NULL || conn->closed || len == 0) {
        return -1;
    }
    if (conn->tls) {
        int n = br_sslio_read(&conn->ioc, buf, len);
        if (n < 0) {
            int err = br_ssl_engine_last_error(&conn->cc.eng);
            if (err != 0) {
                set_err(conn, "TLS read failed: %s", tls_error_name(err));
            } else if (conn->cancel != NULL && *conn->cancel) {
                set_err(conn, "cancelled by user");
            } else if (deadline_expired(conn)) {
                set_err(conn, "network timeout");
            } else {
                set_err(conn, "TLS read failed");
            }
            return -1;
        }
        return n;
    } else {
        int n;
        for (;;) {
            if (sock_wait(conn, 0) != 0) {
                return -1;
            }
            n = recv(conn->sock, (char *)buf, (int)len, 0);
            if (n >= 0) {
                return n;
            }
            if (WSAGetLastError() == WSAEWOULDBLOCK ||
                WSAGetLastError() == WSAEINTR) {
                continue;
            }
            set_err(conn, "recv failed (Winsock error %d)", WSAGetLastError());
            return -1;
        }
    }
}

void net_close(NetConn *conn)
{
    if (conn == NULL) {
        return;
    }
    if (!conn->closed) {
        conn->closed = 1;
        if (conn->sock != INVALID_SOCKET) {
            /* Do not linger on close_notify: a broken link would stall. */
            closesocket(conn->sock);
            conn->sock = INVALID_SOCKET;
        }
    }
    conn_free(conn);
}

int net_is_tls(const NetConn *conn)
{
    return conn != NULL && conn->tls;
}

const char *net_tls_version(const NetConn *conn)
{
    if (conn == NULL || !conn->tls) {
        return "";
    }
    return conn->version[0] ? conn->version : "TLS (handshake pending)";
}

const char *net_tls_cipher(const NetConn *conn)
{
    if (conn == NULL || !conn->tls) {
        return "";
    }
    return conn->cipher;
}

const char *net_error(const NetConn *conn)
{
    if (conn == NULL) {
        return "no connection";
    }
    return conn->err;
}

int net_peer_addr(const NetConn *conn, char *out, size_t cap)
{
    if (conn == NULL || out == NULL || cap == 0) {
        return -1;
    }
    strncpy(out, conn->peer, cap - 1);
    out[cap - 1] = '\0';
    return 0;
}
