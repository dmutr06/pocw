import type { SearchResults } from "../../api/search";

export function ResultList({ results }: { results: SearchResults["results"] }) {
  if (results.length === 0) return null;
  return (
    // On desktop the list fills the rest of the panel and scrolls on its own;
    // on phones it flows with the page. Focusable so keyboards can scroll it.
    <ol
      aria-label="Search results"
      // biome-ignore lint/a11y/noNoninteractiveTabindex: a scrollable region must be reachable by keyboard
      tabIndex={0}
      className="scroll-area space-y-3 md:min-h-0 md:flex-1 md:overflow-y-auto md:pr-3"
    >
      {results.map((result, index) => (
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
  );
}
