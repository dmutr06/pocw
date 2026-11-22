# Keyword search CLI

From the repository root:

```sh
make build cli
make test cli
./cli/search "parallel computing"
./cli/search --server http://localhost:8080 "parallel computing"
```

Or run `./search` from `cli/`. The build creates this ignored symlink to
`build/search`; `make clean cli` removes both. The server must already be running with a
completed index. This client does not build the index or invoke query expansion.
It posts JSON to `/api/search` using cpp-httplib and Crow JSON, independently of
the server implementation.

The default server is `http://localhost:8080`. `--server` accepts an HTTP origin
(including an optional port and trailing slash), not a path, credentials, query,
or fragment. HTTPS is not supported by this build. Quote the query as a single
argument. Leading and trailing ASCII whitespace is removed; the remaining query
must contain 1–512 characters. Unknown options and repeated `--server` are errors.
Use `--` to end option parsing when a query begins with a hyphen:

```sh
./cli/search --server http://localhost:8080 -- "-parallel computing"
```

After `--`, every argument is positional, including `--help` and `--server`;
exactly one query is required. `--help` (or `-h`) before `--` prints usage to stdout
and exits successfully without contacting the server.

Results retain the server's ranking order and include every result field:

```text
1. 1001.txt (score: 2.41)
   ...parallel computing uses...
1 result in 12 ms
```

Scores show two decimals; times show one decimal below 10 ms and whole
milliseconds above. No matches prints `No documents matched in … ms`. Results and server-reported search
timing go to stdout; errors go only to stderr. Exit codes are **0** for success
(including no matches), **1** for request or response failure, and **2** for invalid
arguments. HTTP errors include the status and, when valid, the server error code
and message. Arbitrary error bodies are not printed.

Connections and name resolution have a 2-second timeout. Reads and writes have
5-second timeouts, with cpp-httplib's 5-second request deadline also enabled so a
slow stream cannot extend a request indefinitely. These are library phase limits,
not a guaranteed 5-second wall-clock limit across DNS and every connection attempt.
Redirects are not followed. Responses are limited to 1 MiB, 64 JSON nesting levels,
and 20 results. Required fields, types, and finite numbers are checked before any
results are printed. Terminal control bytes in server strings are escaped.

Executable smoke tests require Python 3 (standard library only) and run as part
of `make test cli`, checking `./search` from `cli/`, help, and hyphen-prefixed queries.
Tests use ephemeral loopback HTTP servers, without a real backend, dataset, or
model. They cover argument validation, JSON requests, ranked and empty output,
HTTP and connection failures, malformed/oversized responses, stalled responses,
slow streams, and terminal control escaping.
