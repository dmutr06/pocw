export function formatMs(ms: number) {
  return `${ms < 10 ? ms.toFixed(1) : Math.round(ms)} ms`;
}

export function formatDuration(ms: number) {
  return ms < 1000 ? formatMs(ms) : `${(ms / 1000).toFixed(1)} s`;
}

export function formatCount(count: number) {
  return count.toLocaleString("en-US");
}
