import type { Health, Stats } from "../api/status";
import type { Resource } from "../hooks/useSystemStatus";

interface StatusBarProps {
  health: Resource<Health>;
  stats: Resource<Stats>;
}

export function StatusBar({ health, stats }: StatusBarProps) {
  const backend = health.error
    ? "unavailable"
    : health.data
      ? "online"
      : "checking";
  const ollama = health.error
    ? "unknown"
    : health.data
      ? health.data.ollama
        ? "ready"
        : "unavailable"
      : "checking";
  const index = stats.error
    ? "unavailable"
    : (stats.data?.index_state ?? "checking");
  return (
    <footer
      role="status"
      aria-label="System status"
      className="flex flex-wrap gap-x-6 gap-y-2 border-t border-line px-4 py-3 text-xs"
    >
      <span>backend: {backend}</span>
      <span>ollama: {ollama}</span>
      <span>index: {index}</span>
      <span className="text-muted md:ml-auto">polling every 10s</span>
    </footer>
  );
}
