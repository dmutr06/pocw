export function SearchPanel() {
  return (
    <div className="min-w-0">
      <section
        id="search"
        tabIndex={-1}
        aria-labelledby="search-title"
        className="panel border-b border-line"
      >
        <h2 id="search-title">Search</h2>
        <p className="mt-3 text-muted">Search input will appear here.</p>
      </section>
      <section aria-labelledby="results-title" className="panel min-h-64">
        <h2 id="results-title">Results</h2>
        <p className="mt-3 text-muted">
          Search results and pipeline stages will appear here.
        </p>
      </section>
    </div>
  );
}
