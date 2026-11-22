import { type ReactNode, useState } from "react";
import type { Expansion } from "../api/search";
import { formatCount, formatMs } from "../format";
import { type SearchMode, useSearch } from "../hooks/useSearch";
import { Spinner } from "./Spinner";

const FALLBACK_WARNING = "Expansion unavailable; searching original keywords";

function Row({
  label,
  children,
  alert = false,
}: {
  label?: ReactNode;
  children?: ReactNode;
  alert?: boolean;
}) {
  return (
    <li
      role={alert ? "alert" : undefined}
      className="pipeline-line min-h-[1.6em]"
    >
      {label !== undefined && (
        <span className="w-[8ch] shrink-0 text-muted">{label}</span>
      )}
      <span className="min-w-0 flex-1">{children}</span>
    </li>
  );
}

function ExpansionRow({ expansion }: { expansion: Expansion }) {
  // A fallback is never shown as a successful expansion.
  if (expansion.fallback || expansion.expanded_terms.length === 0) {
    return (
      <Row label={<span className="text-warn">fallback</span>}>
        {expansion.fallback
          ? expansion.warning || FALLBACK_WARNING
          : "No terms added; searching original keywords"}
      </Row>
    );
  }
  return <Row label="added">{expansion.expanded_terms.join(", ")}</Row>;
}

export function SearchPanel() {
  const [query, setQuery] = useState("");
  const [mode, setMode] = useState<SearchMode>("expanded");
  const { state, search } = useSearch();
  const started = state.status !== "idle";
  const loading = state.status === "loading";
  const failed = state.status === "error";
  const pending =
    state.mode === "expanded" && !state.expansion ? "expansion" : "search";
  const errorRow = () => (
    <Row label={<span className="text-warn">error</span>} alert>
      {state.error}
    </Row>
  );
  const spinnerRow = (text: string) => (
    <Row label={<Spinner />}>
      <span className="text-muted">{text}</span>
    </Row>
  );
  const expansionRow = () => {
    if (!started) return <Row />;
    if (state.mode === "keyword")
      return (
        <Row label="mode">
          <span className="text-muted">keyword search, no expansion</span>
        </Row>
      );
    if (state.expansion) return <ExpansionRow expansion={state.expansion} />;
    if (loading) return spinnerRow("Expanding query…");
    if (failed) return errorRow();
    return <Row />;
  };
  const searchRow = () => {
    if (!started || pending === "expansion") return <Row />;
    if (loading) return spinnerRow("Searching…");
    if (failed) return errorRow();
    if (!state.results) return <Row />;
    const count = state.results.results.length;
    return (
      <Row label="results">
        {count === 0 ? "none" : formatCount(count)}
        <span className="ml-3 text-muted">
          {formatMs(state.results.time_ms)}
          {state.mode === "expanded" ? " search" : ""}
        </span>
      </Row>
    );
  };
  return (
    <div className="min-w-0">
      <section
        id="search"
        tabIndex={-1}
        aria-labelledby="search-title"
        className="panel border-b border-line"
      >
        <h2 id="search-title">Search</h2>
        <form
          aria-label="Search documents"
          className="mt-3 space-y-3"
          onSubmit={(event) => {
            event.preventDefault();
            search(query, mode);
          }}
        >
          <label htmlFor="search-query" className="block">
            Query
          </label>
          <div className="flex flex-wrap gap-2">
            <input
              id="search-query"
              type="text"
              value={query}
              onChange={(event) => setQuery(event.target.value)}
              className="min-w-0 flex-1 border border-line bg-canvas px-2 py-1 text-ink"
              aria-describedby="search-help"
            />
            <button type="submit">Search</button>
          </div>
          <fieldset className="flex flex-wrap gap-x-4 gap-y-1">
            <legend className="sr-only">Search mode</legend>
            <label className="flex items-center gap-2">
              <input
                type="radio"
                name="search-mode"
                checked={mode === "expanded"}
                onChange={() => setMode("expanded")}
              />
              Expanded search
            </label>
            <label className="flex items-center gap-2">
              <input
                type="radio"
                name="search-mode"
                checked={mode === "keyword"}
                onChange={() => setMode("keyword")}
              />
              Keyword search
            </label>
          </fieldset>
          <p id="search-help" className="text-muted">
            Press Enter to search.
          </p>
        </form>
      </section>
      <section aria-labelledby="results-title" className="panel min-h-64">
        <h2 id="results-title">Results</h2>
        <ul
          aria-label="Search pipeline"
          aria-live="polite"
          className="pipeline-log my-3 border-b border-line pb-3"
        >
          <Row
            label={started ? <span className="text-accent">›</span> : undefined}
          >
            {started ? (
              state.query
            ) : (
              <span className="text-muted">
                Enter a query to search documents.
              </span>
            )}
          </Row>
          {expansionRow()}
          {searchRow()}
        </ul>
        {state.status === "completed" &&
          state.results &&
          state.results.results.length > 0 && (
            <ol className="space-y-3">
              {state.results.results.map((result, index) => (
                <li key={result.doc_id} className="pipeline-line-in">
                  <div className="flex flex-wrap justify-between gap-x-4">
                    <span>
                      <span className="text-muted">
                        {String(index + 1).padStart(2, "0")}
                      </span>{" "}
                      <span>{result.doc_id}</span>
                    </span>
                    <span title="score" className="tabular-nums">
                      {result.score.toFixed(2)}
                    </span>
                  </div>
                  <p className="mt-1 whitespace-pre-wrap text-muted">
                    {result.snippet}
                  </p>
                </li>
              ))}
            </ol>
          )}
      </section>
    </div>
  );
}
