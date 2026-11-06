# Parallel Search

A containerized search engine over English text: a custom C++ thread pool builds a sharded inverted index in parallel, and Ollama expands queries over WebSocket.

## Stack

- **Server and CLI:** C++20, Crow (single header) on standalone Asio, cpp-httplib, built with Make.
- **Frontend:** React, TypeScript, Vite, Tailwind, pnpm.
- **LLM:** Ollama, `gemma3:1b`, CPU only.
- **Run:** Docker Compose (Linux ARM64) with `backend` and `ollama` services.
- **Tests:** doctest, Vitest, Playwright, ThreadSanitizer.

## Layout

- `server/`: C++ search server.
- `cli/`: C++ command-line client.
- `web/`: React app.
- `vendor/`: third-party sources.

## Run

```text
docker compose up
```

Open `http://localhost:8080`. Build the index from the UI or with `POST /api/index`; searches return 503 until it is ready.

## How it works

- Documents are `.txt` files; a document ID is its path relative to the dataset root, such as `1001.txt`.
- Tokens are lowercase ASCII alphanumerics. Ranking is TF-IDF with OR matching; the top 20 results are returned.
- Keyword search never needs Ollama. WebSocket search first asks Ollama for extra terms, and falls back to the original query with a warning if that fails.

## API

All bodies are JSON, times are milliseconds. Body limit 1 MiB, query limit 512 characters.

| Endpoint | Request | Response |
| --- | --- | --- |
| `GET /api/health` | none | `{"status":"ok","ollama":true}` |
| `POST /api/index` | `{"threads":4}` | `{"status":"ok","documents_indexed":2808,"time_ms":1234}` |
| `POST /api/search` | `{"query":"parallel computing","mode":"keyword"}` | `{"results":[{"doc_id":"1001.txt","score":2.41,"snippet":"..."}],"time_ms":12}` |
| `GET /api/stats` | none | `{"documents":2808,"index_build_time_ms":1234,"threads_used":4,"index_state":"ready"}` |

- `POST /api/index` blocks until the build ends. It returns 400 for a bad `threads` value and 409 if a build is running. Searches return 503 during a build or after a failed one.
- `index_state` is `empty`, `building`, `ready`, or `failed`. The numbers in `/api/stats` describe the last completed build.
- Errors: `{"error":{"code":"invalid_request","message":"..."}}` with 400 (validation), 409 (build conflict), 503 (index unavailable), or 500.

### WebSocket `/ws/search`

Send `{"query":"parallel computing"}` once per connection. The server sends these messages in order, then closes:

```json
{"stage":"query_expansion","data":{"original":"parallel computing","expanded_terms":["concurrency"]}}
{"stage":"keyword_search","data":{"results":[{"doc_id":"1001.txt","score":2.41,"snippet":"..."}],"time_ms":12}}
{"stage":"done"}
```

- On expansion failure, `query_expansion` has `"expanded_terms":[]`, `"fallback":true`, and a `warning`; the search continues with the original query.
- Invalid input or an unavailable index sends `{"stage":"error","data":{"code":"index_unavailable","message":"..."}}` and closes without `done`.

### CLI

```text
./search "parallel computing"
./search --server http://localhost:8080 "parallel computing"
```

Prints ranked results and timing to stdout, errors to stderr, and exits nonzero on request failure.

## Status

Under development.
