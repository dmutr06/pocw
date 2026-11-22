# Index controls

`IndexPanel` owns the build form without changing the shell or search panel.
The form sends `POST /api/index` with a positive, safely representable integer
`threads`. The server enforces its configured worker limit; no client maximum is
invented. Validation errors are associated with the input, and request errors
are announced as alerts, including server explanations for HTTP 400 and 409.

`useIndexBuild` allows one local request at a time. Builds have a separate
30-minute deadline, independent of the shell's short status-request timeout. Completion,
failure, and timeout call `onRefresh()` to refresh health and statistics. Unmount
aborts and clears timers. Late responses cannot update state or trigger refresh.
Aborting a client request does not guarantee cancellation on the server; network
and timeout messages explain that the build may still be running.

Both a pending local request and `building` statistics disable the form and
show the search spinner with "Building index…" in a reserved status line, so
nothing moves. The same line later shows an error, or the last build from this
view ("Built 42 documents in 1.2 s with 4 workers."); that line stays
historical when an external build ends. The metrics above (documents, workers,
build time) follow the statistics, which describe the last completed build and
never partial work. Before statistics arrive they show `—` placeholders.

Tests mock fetch and use controlled promises/fake timers. Run `pnpm test`,
`pnpm typecheck`, `pnpm build`, and `pnpm lint` from `web/`.
