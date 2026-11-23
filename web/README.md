# Web dashboard

Terminal-style React dashboard with light/dark themes and live system status.
Includes expanded and keyword search, staged results, and index build controls.
See [search behavior](SEARCH.md) and [index controls](INDEX.md) for details.

## Local development

Use Node 24 or newer and pnpm 12.15.0 (pinned in `package.json`).
All direct dependencies are pinned; install using the committed lockfile.

```sh
cd web
pnpm install --frozen-lockfile
pnpm dev
```

Vite prints the local URL. Run the backend separately on port 8080.
The dev server proxies `/api` and `/ws` to `http://localhost:8080`, including
WebSocket upgrades. Build the index from the sidebar before searching.
Production requests use the same origin; `pnpm build` produces `dist/`.
Serving these assets in production is not wired into the backend yet.

```sh
pnpm test
pnpm typecheck
pnpm build
pnpm lint
pnpm format
```

## Component boundaries

- `src/App.tsx` composes the header, `SearchPanel`, `IndexPanel`, and `StatusBar`.
- `src/components/ui/` holds the shared building blocks: `Panel` (titled
  region), `Button`, `TextInput`, `LogRow` (label column + value, fixed height),
  `Notice` (one line of status or warning, optionally with the spinner) and
  `Spinner`. Change a style here, not in each panel.
- `src/components/search/` splits search into `SearchForm` (query and mode),
  `PipelineLog` (the three-row stage log), `ResultList`, and `SearchPanel`,
  which wires them to `useSearch`.
  It uses `src/hooks/useSearch.ts` for REST and WebSocket requests and retains
  `id="search"` as the keyboard skip-link target.
- `src/components/IndexPanel.tsx` owns the sidebar. Its `stats` prop is the
  independently loaded statistics resource; `onRefresh()` requests fresh health
  and statistics after a build. `src/hooks/useIndexBuild.ts` manages build requests.
  Current metrics explicitly describe the last completed build.
- `src/hooks/useSystemStatus.ts` loads both endpoints once, after each build
  (`refresh()`), and when the tab becomes visible again; it does not poll. Each
  request times out after 8s. Refresh/unmount aborts requests, and superseded
  responses cannot overwrite current state. A failure keeps the last values in
  place (no layout jump) and raises a "Server unreachable" warning instead.
- `src/components/StatusBar.tsx` is one quiet line that only lists what needs
  attention: server unreachable, index not built or failed, index building
  (with the spinner), or Ollama unavailable. Otherwise it says `ready`.
- `src/api/status.ts` defines and validates the health/statistics response types.
- `src/hooks/useTheme.ts` restores an explicit local preference, or initially
  uses the system theme. Storage restrictions do not prevent theme changes.
- `src/index.css` defines shared semantic color tokens and base focus styles.
  Tailwind utilities use these tokens. The index panel stacks below results on
  narrow screens; the status line wraps instead of requiring horizontal scrolling.
  Rows that fill in later reserve their height so content never jumps.
  On desktop (`md` and up) the card fills the viewport minus the page padding:
  the results list and the index panel scroll inside it with a thin, square
  `.scroll-area` scrollbar. On phones the page scrolls as usual.

Tests use mocked fetch and fake timers, with no live backend or model required.
