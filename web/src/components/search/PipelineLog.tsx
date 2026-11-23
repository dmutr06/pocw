import type { Expansion } from "../../api/search";
import { formatCount, formatMs } from "../../format";
import type { SearchState } from "../../hooks/useSearch";
import { LogRow, Spinner } from "../ui";

const FALLBACK_WARNING = "Expansion unavailable; searching original keywords";

function ExpansionRow({ expansion }: { expansion: Expansion }) {
  // A fallback is never shown as a successful expansion.
  if (expansion.fallback || expansion.expanded_terms.length === 0) {
    return (
      <LogRow label="fallback" labelTone="warn">
        {expansion.fallback
          ? expansion.warning || FALLBACK_WARNING
          : "No terms added; searching original keywords"}
      </LogRow>
    );
  }
  return <LogRow label="added">{expansion.expanded_terms.join(", ")}</LogRow>;
}

export function PipelineLog({ state }: { state: SearchState }) {
  const started = state.status !== "idle";
  const loading = state.status === "loading";
  const failed = state.status === "error";
  const pending =
    state.mode === "expanded" && !state.expansion ? "expansion" : "search";

  const errorRow = () => (
    <LogRow label="error" labelTone="warn" alert>
      {state.error}
    </LogRow>
  );
  const spinnerRow = (text: string) => (
    <LogRow label={<Spinner />}>
      <span className="text-muted">{text}</span>
    </LogRow>
  );

  const queryRow = started ? (
    <LogRow label={<span className="text-accent">›</span>}>
      {state.query}
    </LogRow>
  ) : (
    <LogRow>
      <span className="text-muted">Enter a query to search documents.</span>
    </LogRow>
  );

  const expansionRow = () => {
    if (!started) return <LogRow />;
    if (state.mode === "keyword")
      return (
        <LogRow label="mode">
          <span className="text-muted">keyword search, no expansion</span>
        </LogRow>
      );
    if (state.expansion) return <ExpansionRow expansion={state.expansion} />;
    if (loading) return spinnerRow("Expanding query…");
    if (failed) return errorRow();
    return <LogRow />;
  };

  const searchRow = () => {
    if (!started || pending === "expansion") return <LogRow />;
    if (loading) return spinnerRow("Searching…");
    if (failed) return errorRow();
    if (!state.results) return <LogRow />;
    const count = state.results.results.length;
    return (
      <LogRow label="results">
        {count === 0 ? "none" : formatCount(count)}
        <span className="ml-3 text-muted">
          {formatMs(state.results.time_ms)}
          {state.mode === "expanded" ? " search" : ""}
        </span>
      </LogRow>
    );
  };

  return (
    <ul
      aria-label="Search pipeline"
      aria-live="polite"
      className="pipeline-log my-3 border-b border-line pb-3"
    >
      {queryRow}
      {expansionRow()}
      {searchRow()}
    </ul>
  );
}
