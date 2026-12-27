# Hirsel redis

`hirsel.ai/redis@0` is an in-memory key-value engine and a TCP server that speak
the Redis protocol, RESP2 and RESP3. It is written in Hirsel only. Standard
clients such as `redis-cli`, `valkey-cli` and `redis-benchmark` work against it.
Version 0.1.0 requires Hirsel 0.6.0 or later and toolchain `std@1`.

## Server

```sh
hirsel build . --release -o redis
./redis 127.0.0.1:6379
```

The argument is optional and defaults to that address. The program may only
listen on loopback, read the clock and random bytes, start tasks and write to
standard error. Nothing is written to disk: the data goes when the process does.

## Engine

The engine takes request bytes and appends reply bytes, so a program can use it
without a socket.

```hirsel
let mut e = redis.engine.new(seed)
let mut s = redis.engine.session(mut e, 0)
let mut out: Bytes = list.new()
let used = redis.engine.run(mut e, mut s, b"SET k v\r\nGET k\r\n", now_ms, mut out)
```

| Operation | Contract |
|---|---|
| `new(seed)` | An empty engine. `seed` keys the hash function; use a random one for untrusted keys. |
| `session(mut e, seat)` | The state of one connection: its half-read command, database and protocol version. `seat` is a number of your choice that no other open session has; keep them small. |
| `run(mut e, mut s, input, now, mut out)` | Runs every whole command in `input` and returns how many bytes it used. Give the rest again with more after it. Input may be cut at any byte. `now` is the Unix time in ms. |
| `letters(e)`, `addressee(e, i)`, `deliver(e, i, s, mut out)`, `clear_letters(mut e)` | What `run` published to other connections. After each `run`, append every letter `i` to the output of the session whose seat is `addressee(e, i)`, then clear them. |
| `subscribed(s)` | Whether the session has subscriptions, and so gets output it did not ask for. |
| `leave(mut e, take s)` | Ends a connection, so the engine forgets what it watched and subscribed to. |
| `closing(s)` | Whether the connection must be closed once its replies are sent. |
| `timed(e)` | Whether any key has a time at which it goes, so that `sweep` may have work. |
| `sweep(mut e, now, limit)` | Removes keys whose time has passed, looking at no more than `limit` per database. Returns whether more are likely. Expired keys are never visible, swept or not. |

## Commands

- Strings: `GET`, `SET` with all its options, `MGET`, `MSET`, `INCR`, `APPEND`
- Hashes: `HSET`, `HGET`, `HMGET`, `HGETALL`, `HDEL`
- Lists: `LPUSH`, `RPUSH`, `LPOP`, `RPOP`, `LRANGE`
- Sets: `SADD`, `SISMEMBER`, `SMEMBERS`, `SUNION`
- Sorted sets: `ZADD` with all its options, `ZSCORE`, `ZRANGE` with all its options, `ZRANGEBYSCORE`
- Keys: `DEL`, `EXISTS`, `EXPIRE`, `TTL`, `SCAN`, `DBSIZE`, `FLUSHDB`, `FLUSHALL`
- Transactions: `MULTI`, `EXEC` with its conditions, `DISCARD`, `WATCH`, `UNWATCH`
- Messages: `SUBSCRIBE`, `UNSUBSCRIBE`, `PSUBSCRIBE`, `PUNSUBSCRIBE`, `PUBLISH`, `PUBSUB CHANNELS`, `NUMSUB` and `NUMPAT`
- Connection: `PING`, `ECHO`, `HELLO`, `AUTH`, `SELECT`, `RESET`, `QUIT`, and the parts of `CLIENT`, `CONFIG`, `COMMAND` and `INFO` that clients send when they start

Scripting, persistence, replication and cluster mode are not here. The server closes a
subscriber that leaves more than 32 MiB of output unread.

## Parity

`parity/` compares replies with a live Valkey 9.2.2 server. It sends one stream of
commands to both and compares every reply byte for byte, in RESP2 and RESP3, with
the input cut at arbitrary bytes. Three clients of one server then take turns with
transactions, watches, messages and plain commands on the same few keys and channels. These replies have
no defined order and are compared otherwise:

| Reply | Compared as |
|---|---|
| `HGETALL` | field and value pairs, in any order |
| `SMEMBERS`, `SUNION` | sets |
| messages that several patterns match, `UNSUBSCRIBE` without names | sets of messages; the counts in order |
| `SCAN` | the keys a whole scan returns, as a set; its errors byte for byte. While other keys change, every key that stays must be returned. |

`parity/clock.c` gives Valkey its wall clock from a file, so the checks step through
expiry times without waiting:

```sh
hirsel build parity --release -o compare
cp parity/streams.txt work/ && cd work
printf '\0\0\0\0\0\0\0\0' > clock
cc -O2 -shared -fPIC -o clock.so ../parity/clock.c -ldl
CLOCK_FILE=clock LD_PRELOAD=$PWD/clock.so valkey-server --port 7000 \
    --save "" --appendonly no --enable-debug-command local &
valkey-cli -p 7000 debug set-active-expire 0
../compare 127.0.0.1:7000 SEED ROUNDS
```

A fourth argument is the address of a running Hirsel server to test over TCP in
place of the in-process engine. Start Valkey without the preload for that.

## License

MIT. Parts are ported from Valkey and fpconv; see [NOTICE](NOTICE).
