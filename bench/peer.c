// Drives the server's own read, parse, dispatch and reply path without a socket. server.c is
// compiled in unchanged; its event loop is replaced by the benchmark.
#define main server_main
#define aeMain bench_loop
#include "server.c"
#undef main
#undef aeMain
#include <stdio.h>

extern ConnectionType *connectionTypeTcp(void);

static const char *in;  // the piece being sent
static size_t in_left;
static char *sink;      // where replies land, as a kernel's socket buffer would take them
static size_t sink_len, sink_cap;

static size_t take(const void *p, size_t n) {
    if (sink_len + n > sink_cap) {
        sink_cap = (sink_len + n) * 2;
        sink = zrealloc(sink, sink_cap);
    }
    memcpy(sink + sink_len, p, n);
    sink_len += n;
    return n;
}

static int mem_read(connection *conn, void *buf, size_t n) {
    UNUSED(conn);
    if (n > in_left) n = in_left;
    memcpy(buf, in, n);
    in += n;
    in_left -= n;
    return n;
}
static int mem_write(connection *conn, const void *p, size_t n) {
    UNUSED(conn);
    return take(p, n);
}
static int mem_writev(connection *conn, const struct iovec *iov, int k) {
    UNUSED(conn);
    size_t n = 0;
    for (int i = 0; i < k; i++) n += take(iov[i].iov_base, iov[i].iov_len);
    return n;
}

static int mem_on_read(connection *conn, ConnectionCallbackFunc f) {
    UNUSED(conn);
    UNUSED(f);
    return C_OK;
}
static int mem_on_write(connection *conn, ConnectionCallbackFunc f, int barrier) {
    UNUSED(barrier);
    return mem_on_read(conn, f);
}

static char *load(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END);
    *len = ftell(f);
    rewind(f);
    char *p = zmalloc(*len + 1);
    if (fread(p, 1, *len, f) != *len) exit(2);
    fclose(f);
    return p;
}

static uint32_t word(const char *p) { uint32_t v; memcpy(&v, p, 4); return v; }

static void feed(connection *conn, const char *p, size_t n) {
    client *c = connGetPrivateData(conn);
    in = p;
    in_left = n;
    while (in_left) {
        readQueryFromClient(conn);
        while (listLength(server.clients_pending_write)) handleClientsWithPendingWrites();
        // A reply too long for one write event is finished by the write handler.
        while (clientHasPendingReplies(c)) writeToClient(c);
    }
}

// A run file is a list of blocks: u32 length, then that many bytes of whole commands.
static void blocks(connection *conn, const char *p, size_t len, FILE *replies) {
    for (size_t at = 0; at < len;) {
        uint32_t n = word(p + at);
        sink_len = 0;
        feed(conn, p + at + 4, n);
        if (replies) fwrite(sink, 1, sink_len, replies);
        at += 4 + n;
    }
}

static void counters(const char *say) {
    char ack[8];
    if (!getenv("BENCH_PERF")) return;
    if (write(1, say, strlen(say)) < 0 || read(0, ack, 5) < 0) exit(3);
}

// BENCH_SETUP and BENCH_LOAD name run files, BENCH_PASSES how often to run the load, BENCH_RESET
// whether to rebuild the data before each pass, BENCH_REPLIES a file for the first pass's replies.
void bench_loop(aeEventLoop *el) {
    UNUSED(el);
    size_t setup_len, load_len;
    char *setup = load(getenv("BENCH_SETUP"), &setup_len);
    char *run = load(getenv("BENCH_LOAD"), &load_len);
    int passes = atoi(getenv("BENCH_PASSES")), reset = atoi(getenv("BENCH_RESET"));
    static ConnectionType mem;
    mem = *connectionTypeTcp();
    mem.read = mem_read;
    mem.write = mem_write;
    mem.writev = mem_writev;
    mem.set_read_handler = mem_on_read;
    mem.set_write_handler = mem_on_write;
    connection *conn = connCreate(connectionTypeTcp());
    conn->type = &mem;
    conn->state = CONN_STATE_CONNECTED;
    client *c = createClient(conn);
    linkClient(c);
    blocks(conn, setup, setup_len, NULL);
    const char *out = getenv("BENCH_REPLIES");
    if (out) {
        FILE *f = fopen(out, "wb");
        blocks(conn, run, load_len, f);
        fclose(f);
        exit(0);
    }
    blocks(conn, run, load_len, NULL);
    monotime spent = 0;
    if (!reset) counters("enable\n");
    for (int i = 0; i < passes; i++) {
        if (reset) {
            blocks(conn, setup, setup_len, NULL);
            counters("enable\n");
        }
        monotime t = getMonotonicUs();
        blocks(conn, run, load_len, NULL);
        spent += getMonotonicUs() - t;
        if (reset) counters("disable\n");
    }
    if (!reset) counters("disable\n");
    fprintf(stderr, "ns %llu\n", (unsigned long long)spent * 1000);
    _exit(0);
}

int main(int argc, char **argv) { return server_main(argc, argv); }
