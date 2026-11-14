import { useCallback, useEffect, useState } from "react";
import { parseHealth, parseStats } from "../api/status";

export interface Resource<T> {
  data: T | null;
  error: boolean;
}

export const POLL_INTERVAL_MS = 10_000;
const REQUEST_TIMEOUT_MS = 8_000;

function usePollingResource<T>(
  url: string,
  parse: (value: unknown) => T,
  revision: number,
): Resource<T> {
  const [resource, setResource] = useState<Resource<T>>({
    data: null,
    error: false,
  });
  useEffect(() => {
    let active = true;
    let cancelRequest = () => {};
    function poll() {
      cancelRequest();
      const controller = new AbortController();
      let current = true;
      const timeout = window.setTimeout(() => {
        current = false;
        controller.abort();
        if (active) setResource({ data: null, error: true });
      }, REQUEST_TIMEOUT_MS);
      cancelRequest = () => {
        current = false;
        controller.abort();
        window.clearTimeout(timeout);
      };
      void (async () => {
        try {
          const response = await fetch(url, {
            signal: controller.signal,
            cache: "no-store",
          });
          if (!response.ok) throw new Error("Request failed");
          const data = parse(await response.json());
          if (active && current) setResource({ data, error: false });
        } catch {
          if (active && current) setResource({ data: null, error: true });
        } finally {
          window.clearTimeout(timeout);
        }
      })();
    }
    void revision;
    poll();
    const interval = window.setInterval(poll, POLL_INTERVAL_MS);
    return () => {
      active = false;
      cancelRequest();
      window.clearInterval(interval);
    };
  }, [url, parse, revision]);
  return resource;
}

export function useSystemStatus() {
  const [revision, setRevision] = useState(0);
  const refresh = useCallback(() => setRevision((value) => value + 1), []);
  const health = usePollingResource("/api/health", parseHealth, revision);
  const stats = usePollingResource("/api/stats", parseStats, revision);
  return { health, stats, refresh };
}
