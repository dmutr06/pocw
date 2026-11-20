import { useState } from "react";
import type { Stats } from "../api/status";
import { useIndexBuild } from "../hooks/useIndexBuild";
import type { Resource } from "../hooks/useSystemStatus";

export interface IndexPanelProps {
  stats: Resource<Stats>;
  onRefresh: () => void;
}

export function IndexPanel({ stats, onRefresh }: IndexPanelProps) {
  const [workers, setWorkers] = useState("4");
  const [validation, setValidation] = useState<string | null>(null);
  const build = useIndexBuild(onRefresh);
  const busy = build.pending || stats.data?.index_state === "building";
  const metrics = stats.data;
  return (
    <aside
      aria-labelledby="index-title"
      className="panel border-t border-line md:border-t-0 md:border-l"
    >
      <h2 id="index-title">Index</h2>
      {metrics ? (
        <>
          <p className="mt-3 text-muted">Last completed build</p>
          <dl className="mt-3 grid grid-cols-[1fr_auto] gap-x-4 gap-y-2 tabular-nums">
            <dt>Documents</dt>
            <dd>{metrics.documents.toLocaleString("en-US")}</dd>
            <dt>Workers</dt>
            <dd>{metrics.threads_used}</dd>
            <dt>Build time</dt>
            <dd>{metrics.index_build_time_ms.toLocaleString("en-US")} ms</dd>
          </dl>
        </>
      ) : (
        <p className="mt-3 text-muted">
          {stats.error
            ? "Statistics unavailable. Retrying automatically."
            : "Loading statistics…"}
        </p>
      )}
      <form
        aria-label="Index build"
        className="mt-6 space-y-3"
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
        <label htmlFor="index-workers" className="block">
          Worker count
        </label>
        <input
          id="index-workers"
          type="number"
          min="1"
          step="1"
          required
          value={workers}
          disabled={busy}
          aria-invalid={validation ? true : undefined}
          aria-describedby={
            validation
              ? "index-worker-error index-build-warning"
              : "index-build-warning"
          }
          className="w-full border border-line bg-canvas px-2 py-1 tabular-nums disabled:opacity-60"
          onChange={(event) => {
            setWorkers(event.target.value);
            setValidation(null);
          }}
        />
        {validation && (
          <p id="index-worker-error" role="alert">
            {validation}
          </p>
        )}
        <p id="index-build-warning" className="text-muted">
          Searching is unavailable during rebuilding. A failed build leaves the
          index unavailable.
        </p>
        <button
          type="submit"
          disabled={busy}
          className="disabled:cursor-not-allowed disabled:opacity-60"
        >
          {busy ? "Building…" : "Build index"}
        </button>
      </form>
      <p role="status" className="mt-3" aria-atomic="true">
        {busy
          ? "Building index…"
          : build.result
            ? `Last successful build from this view: ${build.result.documents_indexed.toLocaleString("en-US")} documents in ${build.result.time_ms.toLocaleString("en-US")} ms using ${build.result.threads} workers.`
            : ""}
      </p>
      {busy && (
        <progress
          aria-label="Index build in progress"
          className="mt-2 w-full accent-accent"
        />
      )}
      {build.error && (
        <p role="alert" className="mt-3">
          {build.error}
        </p>
      )}
    </aside>
  );
}
