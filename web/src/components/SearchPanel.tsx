import { useState } from "react";
import type { Expansion } from "../api/search";
import { type SearchMode, useSearch } from "../hooks/useSearch";
import { Spinner } from "./Spinner";

const FALLBACK_WARNING = "Expansion unavailable; searching original keywords";

export function formatMs(ms: number) {
  return `${ms < 10 ? ms.toFixed(1) : Math.round(ms)} ms`;
}

function resultCount(count: number) {
  if (count === 0) return "No documents matched";
  return count === 1 ? "1 result" : `${count} results`;
}

function ExpansionLine({ expansion }: { expansion: Expansion }) {
  // A fallback is never shown as a successful expansion.
  if (expansion.fallback || expansion.expanded_terms.length === 0) {
    return (
      <li className="pipeline-line">
        <span aria-hidden="true">!</span>
        <span>
          {expansion.fallback
            ? expansion.warning || FALLBACK_WARNING
            : "No terms added; searching original keywords"}
        </span>
      </li>
    );
  }
  return (
    <li className="pipeline-line">
      <span aria-hidden="true" className="text-accent">
        ✓
      </span>
      <span className="text-muted">added</span>
      <span>{expansion.expanded_terms.join(", ")}</span>
    </li>
  );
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
            Enter to search. Up to 512 characters. A new search replaces the
            active request.
          </p>
        </form>
      </section>
      <section aria-labelledby="results-title" className="panel min-h-64">
        <h2 id="results-title">Results</h2>
        {!started && (
          <p className="mt-3 text-muted">Enter a query to search documents.</p>
        )}
        {started && (
          <>
            <ul
              aria-label="Search pipeline"
              aria-live="polite"
              className="my-3 space-y-1 border-b border-line pb-3"
            >
              <li className="pipeline-line">
                <span aria-hidden="true" className="text-accent">
                  ›
                </span>
                <span>{state.query}</span>
              </li>
              {state.mode === "expanded" && state.expansion && (
                <ExpansionLine expansion={state.expansion} />
              )}
              {loading && (
                <li className="pipeline-line text-muted">
                  <Spinner />
                  <span>
                    {pending === "expansion"
                      ? "Expanding query…"
                      : "Searching…"}
                  </span>
                </li>
              )}
              {failed && state.error && (
                <li role="alert" className="pipeline-line">
                  <span aria-hidden="true">✗</span>
                  <span>{state.error}</span>
                </li>
              )}
              {state.status === "completed" && state.results && (
                <li className="pipeline-line">
                  <span aria-hidden="true" className="text-accent">
                    ✓
                  </span>
                  <span>{resultCount(state.results.results.length)}</span>
                  <span className="text-muted">
                    {formatMs(state.results.time_ms)}
                    {state.mode === "expanded" ? " search" : ""}
                  </span>
                </li>
              )}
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
          </>
        )}
      </section>
    </div>
  );
}
