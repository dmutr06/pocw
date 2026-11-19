import { useState } from "react";
import { type SearchMode, useSearch } from "../hooks/useSearch";

export function SearchPanel() {
  const [query, setQuery] = useState("");
  const [mode, setMode] = useState<SearchMode>("expanded");
  const { state, search } = useSearch();
  const started = state.status !== "idle";
  const stageStatus = (stage: "expansion" | "keyword" | "done") => {
    if (stage === "expansion") {
      if (state.mode === "keyword") return "not requested";
      if (state.expansion)
        return state.expansion.fallback ? "fallback" : "completed";
    }
    if (stage === "keyword" && state.stage === "done") return "completed";
    if (stage === "done" && state.status === "completed") return "completed";
    if (state.status === "error" && state.stage === stage) return "error";
    return "waiting";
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
            <p className="mt-3">Submitted query: {state.query}</p>
            <div
              role="status"
              aria-label="Search pipeline"
              className="my-3 border-y border-line py-2"
            >
              <ul className="flex flex-wrap gap-x-4">
                <li>Expansion: {stageStatus("expansion")}</li>
                <li>Keyword search: {stageStatus("keyword")}</li>
                <li>Done: {stageStatus("done")}</li>
              </ul>
              {state.status === "loading" && (
                <p className="text-muted">Searching…</p>
              )}
            </div>
            {state.expansion && (
              <div className="mb-3 space-y-1">
                <p>Original terms: {state.expansion.original}</p>
                <p>
                  Added terms:{" "}
                  {state.expansion.expanded_terms.length === 0 ? (
                    "none"
                  ) : (
                    <span>{state.expansion.expanded_terms.join(", ")}</span>
                  )}
                </p>
                {state.expansion.fallback && (
                  <p>Expansion fallback: original keywords only.</p>
                )}
                {(state.expansion.warning || state.expansion.fallback) && (
                  <p>
                    {state.expansion.warning ||
                      "Expansion unavailable; searching original keywords"}
                  </p>
                )}
              </div>
            )}
            {state.error && <p role="alert">{state.error}</p>}
            {state.status === "completed" && state.results && (
              <>
                <p className="mb-3 text-muted">
                  Search time: {state.results.time_ms} ms
                  {state.mode === "expanded" ? " (excludes expansion)" : ""}
                </p>
                {state.results.results.length === 0 ? (
                  <p>No documents matched.</p>
                ) : (
                  <ol className="space-y-3">
                    {state.results.results.map((result, index) => (
                      <li
                        key={result.doc_id}
                        className="border-t border-line pt-2"
                      >
                        <div className="flex flex-wrap justify-between gap-x-4">
                          <span>
                            {String(index + 1).padStart(2, "0")}{" "}
                            <span>{result.doc_id}</span>
                          </span>
                          <span>Score: {result.score}</span>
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
          </>
        )}
      </section>
    </div>
  );
}
