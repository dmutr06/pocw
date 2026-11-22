import type { Health, Stats } from "../api/status";
import type { Resource } from "../hooks/useSystemStatus";
import { Spinner } from "./Spinner";

interface StatusBarProps {
  health: Resource<Health>;
  stats: Resource<Stats>;
  building: boolean;
}

export function StatusBar({ health, stats, building }: StatusBarProps) {
  const notices: string[] = [];
  const unreachable = health.error || stats.error;
  const state = stats.data?.index_state;
  if (unreachable) notices.push("Server unreachable.");
  if (!building && state === "empty")
    notices.push("Index not built. Build it to start searching.");
  if (!building && state === "failed")
    notices.push("Last build failed. Rebuild the index to search.");
  if (!unreachable && health.data?.ollama === false)
    notices.push(
      "Ollama unavailable. Expanded search uses your original keywords.",
    );
  const loaded = health.data !== null || stats.data !== null || unreachable;
  return (
    <footer
      role="status"
      aria-label="System status"
      className="flex min-h-11 flex-wrap items-center gap-x-6 gap-y-1 border-t border-line px-4 py-2 text-xs"
    >
      {building || state === "building" ? (
        <span className="flex gap-2">
          <Spinner />
          Building index. Searches wait until it finishes.
        </span>
      ) : null}
      {notices.map((notice) => (
        <span key={notice} className="text-warn">
          {notice}
        </span>
      ))}
      {loaded && !building && state !== "building" && notices.length === 0 && (
        <span className="text-muted">ready</span>
      )}
    </footer>
  );
}
