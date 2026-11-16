# Index controls

`IndexPanel` owns the build form without changing the shell or search panel.
The form sends `POST /api/index` with a positive, safely representable integer
`threads`. The server enforces its configured worker limit; no client maximum is
invented. Validation errors are associated with the input, and request errors
are announced as alerts, including server explanations for HTTP 400 and 409.

`useIndexBuild` allows one local request at a time. Builds have a separate
30-minute deadline, independent of the shell's short polling timeout. Completion,
failure, and timeout call `onRefresh()` to refresh health and statistics. Unmount
aborts and clears timers. Late responses cannot update state or trigger refresh.
Aborting a client request does not guarantee cancellation on the server; network
and timeout messages explain that the build may still be running.

Both a pending local request and polled `building` statistics disable the form
and show indeterminate progress. Search unavailability is explained before
submission. The completion announcement reports that request's indexed document
count, server-measured elapsed milliseconds, and submitted worker count. The
announcement is explicitly labeled as the last successful build from this view,
not the current index status or the outcome of a later external build. It remains
historical when a polled external build ends, including when that build fails. The
separate last-completed-build metrics continue following polled statistics,
including builds started by another client; they never represent partial work.

Tests mock fetch and use controlled promises/fake timers. Run `pnpm test`,
`pnpm typecheck`, `pnpm build`, and `pnpm lint` from `web/`.
