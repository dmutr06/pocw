# Parallel Search

A containerized search engine over English text: a custom C++ thread pool builds a sharded inverted index in parallel, and Ollama expands queries over WebSocket.

## Stack

- **Server and CLI:** C++20, Crow (single header) on standalone Asio, cpp-httplib, built with Make.
- **Frontend:** React, TypeScript, Vite, Tailwind, pnpm.
- **LLM:** Ollama, `gemma3:1b`, CPU only.
- **Run:** Docker Compose with backend (server, CLI and web app) and Ollama services.
- **Tests:** doctest, Vitest, Playwright, ThreadSanitizer.

## Layout

- `server/`: C++ search server.
- `cli/`: C++ command-line client.
- `web/`: React app.
- `docker/`: Ollama startup and dataset provisioning scripts, dataset manifest.
- `vendor/`: third-party sources.

## Run

Start both services from the repository root:

```sh
docker compose up
```

Open `http://localhost:8080`. Ollama automatically pulls `gemma3:1b` on first startup and keeps it in the `ollama_models` volume. The first download can take several minutes. The backend does not wait for the model; expanded search shows a fallback warning until the model can answer. Health checks confirm API availability, not model readiness.

On first startup, the `dataset` service downloads the coursework corpus into `./dataset` before the backend starts: 14,073 English books from [PG-19](https://github.com/google-deepmind/pg19), 2.15 GB in total. The download takes several minutes. It resumes after an interruption; rerun `docker compose up` to retry a failed download. The files are listed in `docker/dataset-manifest.tsv`.

To use your own `.txt` documents, put them in `./dataset` or select an existing directory. A directory that already contains `.txt` files is used as is, with no download:

```sh
DATASET_DIR=/absolute/path/to/dataset docker compose up
```

The dataset is mounted read-only. Build the index from the UI or the API after startup:

```sh
curl -H 'Content-Type: application/json' -d '{"threads":4}' http://localhost:8080/api/index
docker compose exec backend search "parallel computing"
```

The in-memory index must be rebuilt after restarting the backend. `PORT` changes the published web port; `OLLAMA_MODEL` changes the model for both services. Ollama is accessible only within the Compose network at `http://ollama:11434`.

```sh
docker compose ps
docker compose logs ollama
docker compose exec ollama ollama show gemma3:1b
docker compose restart ollama  # retry a failed model download
docker compose down           # stop services; keep downloaded model weights
```

`docker compose down -v` also deletes cached model weights.

### Standalone image

Build the application image:

```sh
docker build -t parallel-search .
```

Prepare a directory of English `.txt` documents, then mount it read-only:

```sh
docker run --rm --name parallel-search -p 8080:8080 \
  --mount type=bind,source="$(pwd)/dataset",target=/app/dataset,readonly \
  parallel-search
```

Open `http://localhost:8080`. Build the index from the UI or with `POST /api/index`; searches return 503 until it is ready.

The image serves the compiled frontend directly from the backend. It includes a health check for `/api/health` and runs as UID/GID 10001; mounted documents must be readable by this user. The dataset is not included in the image.

For query expansion, provide `-e OLLAMA_URL=http://<reachable-ollama-host>:11434` and optionally `-e OLLAMA_MODEL=gemma3:1b` to `docker run`. The model must already be pulled in that Ollama instance. Without Ollama, keyword search works and expanded search reports a fallback.

Run the packaged CLI after indexing:

```sh
docker exec parallel-search search "parallel computing"
```

### Native build

Requires a C++20 compiler, Make, Node 24+ and pnpm 12.15.0.

```sh
make build
DATASET_DIR=/absolute/path/to/dataset ./server/build/server
```

Run from the repository root so the default `WEB_DIR=web/dist` finds the built UI. Override `WEB_DIR` when launching elsewhere. `HOST` and `PORT` default to `0.0.0.0` and `8080`. For frontend hot reload, use the development setup in `web/README.md`.

## How it works

- Documents are `.txt` files; a document ID is its path relative to the dataset root, such as `1001.txt`.
- Tokens are lowercase ASCII alphanumerics. Ranking is BM25 (k1 = 1.2, b = 0.75) with OR matching; the top 20 results are returned.
- `POST /api/index` builds the inverted index on a custom thread pool with the requested number of workers. Workers read and tokenize documents and add their postings to a custom concurrent hash map: 16 shards, each an open-addressing hash table behind its own read/write lock, with one lock acquisition per shard per document. The finished index is immutable, so searches read it without locks.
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

`make build cli` produces `cli/build/search`; inside Compose, run `docker compose exec backend search "query"`.

Prints ranked results and timing to stdout, errors to stderr, and exits nonzero on request failure.

## Tests

```sh
make test               # server, CLI and web unit tests
make lint               # clang-format and Biome checks
sh docker/fetch-dataset-test.sh
```

Give Docker at least 6 GiB of memory: the in-memory index and the model do not fit in the 2 GiB default.

## Status

Under development.
