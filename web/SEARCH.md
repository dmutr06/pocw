# Search

`SearchPanel` (`src/components/search/`) composes `SearchForm`, `PipelineLog`
and `ResultList`. It needs no
shell props or status changes. `useSearch` owns request lifetimes;
`api/search.ts` validates response bodies and WebSocket messages.

- Expanded search is the default. Each submission opens a same-origin
  `/ws/search` connection (`wss` on HTTPS) and sends one trimmed query on open.
- Both modes accept up to 512 Unicode code points after trimming, not 512
  UTF-16 code units. The input deliberately has no native `maxLength` attribute,
  which would incorrectly restrict supplementary characters.
- Events must arrive as `query_expansion`, `keyword_search`, then `done`.
  Duplicate, missing, unknown, malformed, or out-of-order stages fail the search.
  The expansion's original query must match the submitted query. A server
  `error` event terminates any pending stage and displays its code and message.
- The pipeline is a short log of three fixed rows with a label column: the
  submitted query (`›`), expansion (`added …`, `fallback` with the warning, or
  `mode keyword search, no expansion`), and the search (`results 20  486 ms
  search`). The stage in progress shows the braille spinner (`Expanding
  query…`, `Searching…`); a failure shows `error` with the message in that row.
  Words, not tick symbols. Every row keeps its height (the expansion row
  reserves two lines on phones), so nothing below moves between states. The
  spinner is decorative (`aria-hidden`) and holds still under
  `prefers-reduced-motion`.
- Added terms, warnings, document IDs, scores, snippets, and query text are
  rendered as plain text. A fallback is shown with its warning, never as a
  completed model expansion.
- Results are published only after `done`, so interrupted searches cannot look
  successful. The summary line shows the result count and server search time
  ("search" after the time marks that expansion is excluded). Scores show two
  decimals. An empty result set (`results none`) is a completed search,
  distinct from a failure.
- Keyword mode posts `{query, mode: "keyword"}` to `/api/search`, with no model
  connection; the expansion row says so.
- Both modes have a 20-second overall deadline, including connection setup and
  body parsing. Timeout, network error, invalid response, or connection closure
  before `done` (even code 1000) ends loading and allows another submission.
- A new submission cancels the previous request, clears results and stages, and
  ignores all late events/responses. Unmount closes sockets and aborts fetches.
- The labeled native input, radio group, and submit button work with standard
  keyboard controls; Enter submits. `id="search"` remains the shell skip target.
  Pipeline updates use a live status region and failures use an alert.

Run `pnpm test`, `pnpm typecheck`, `pnpm build`, and `pnpm lint` from `web/`.
Tests use fake sockets, fetches, and timers; no backend or model is required.
