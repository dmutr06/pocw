import type { Stats } from "../api/status";
import type { Resource } from "../hooks/useSystemStatus";

export interface IndexPanelProps {
  stats: Resource<Stats>;
  onRefresh: () => void;
}

export function IndexPanel({ stats }: IndexPanelProps) {
  return (
    <aside
      aria-labelledby="index-title"
      className="panel border-t border-line md:border-t-0 md:border-l"
    >
      <h2 id="index-title">Index</h2>
      {stats.data ? (
        <>
          <p className="mt-3 text-muted">Last completed build</p>
          <dl className="mt-3 grid grid-cols-[1fr_auto] gap-x-4 gap-y-2 tabular-nums">
            <dt>Documents</dt>
            <dd>{stats.data.documents.toLocaleString("en-US")}</dd>
            <dt>Workers</dt>
            <dd>{stats.data.threads_used}</dd>
            <dt>Build time</dt>
            <dd>{stats.data.index_build_time_ms.toLocaleString("en-US")} ms</dd>
          </dl>
        </>
      ) : (
        <p className="mt-3 text-muted">
          {stats.error
            ? "Statistics unavailable. Retrying automatically."
            : "Loading statistics…"}
        </p>
      )}
      <p className="mt-6 text-muted">Index controls will appear here.</p>
    </aside>
  );
}
