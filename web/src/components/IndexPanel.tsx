import { useEffect, useState } from "react";
import type { Stats } from "../api/status";
import { formatCount, formatDuration } from "../format";
import { useIndexBuild } from "../hooks/useIndexBuild";
import type { Resource } from "../hooks/useSystemStatus";
import { Spinner } from "./Spinner";

export interface IndexPanelProps {
  stats: Resource<Stats>;
  onRefresh: () => void;
  onBuildingChange?: (building: boolean) => void;
}

export function IndexPanel({
  stats,
  onRefresh,
  onBuildingChange,
}: IndexPanelProps) {
  const [workers, setWorkers] = useState("4");
  const [validation, setValidation] = useState<string | null>(null);
  const build = useIndexBuild(onRefresh);
  const busy = build.pending || stats.data?.index_state === "building";
  useEffect(() => {
    onBuildingChange?.(build.pending);
  }, [build.pending, onBuildingChange]);
  const metrics = stats.data;
  const value = (render: (data: Stats) => string) =>
    metrics ? render(metrics) : "—";
  const message = validation ?? build.error;
  return (
    <aside
      aria-labelledby="index-title"
      className="panel border-t border-line md:border-t-0 md:border-l"
    >
      <h2 id="index-title">Index</h2>
      <dl className="mt-3 grid grid-cols-[1fr_auto] gap-x-4 tabular-nums">
        <dt className="text-muted">Documents</dt>
        <dd>{value((data) => formatCount(data.documents))}</dd>
        <dt className="text-muted">Workers</dt>
        <dd>{value((data) => String(data.threads_used))}</dd>
        <dt className="text-muted">Build time</dt>
        <dd>{value((data) => formatDuration(data.index_build_time_ms))}</dd>
      </dl>
      <form
        aria-label="Index build"
        className="mt-5"
        noValidate
        onSubmit={(event) => {
          event.preventDefault();
          if (busy) return;
          const threads = Number(workers);
          if (
            !workers.trim() ||
            !Number.isSafeInteger(threads) ||
            threads < 1
          ) {
            setValidation("Worker count must be a positive whole number.");
            return;
          }
          setValidation(null);
          build.start(threads);
        }}
      >
        <label htmlFor="index-workers" className="block text-muted">
          Worker count
        </label>
        <div className="mt-1 flex gap-2">
          <input
            id="index-workers"
            type="number"
            min="1"
            step="1"
            required
            value={workers}
            disabled={busy}
            aria-invalid={validation ? true : undefined}
            aria-describedby="index-build-status"
            className="w-20 min-w-0 flex-1 border border-line bg-canvas px-2 py-1 tabular-nums disabled:opacity-60"
            onChange={(event) => {
              setWorkers(event.target.value);
              setValidation(null);
            }}
          />
          <button
            type="submit"
            disabled={busy}
            className="disabled:cursor-not-allowed disabled:opacity-60"
          >
            Build index
          </button>
        </div>
      </form>
      <div id="index-build-status" className="mt-2 min-h-[1.6em]">
        {busy ? (
          <p role="status" className="flex gap-2 text-muted">
            <Spinner />
            Building index…
          </p>
        ) : message ? (
          <p role="alert" className="text-warn">
            {message}
          </p>
        ) : (
          <p role="status" className="text-muted">
            {build.result
              ? `Built ${formatCount(build.result.documents_indexed)} documents in ${formatDuration(build.result.time_ms)} with ${build.result.threads} workers.`
              : ""}
          </p>
        )}
      </div>
    </aside>
  );
}
