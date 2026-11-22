import { useCallback, useEffect, useState } from "react";
import { parseHealth, parseStats } from "../api/status";

export interface Resource<T> {
  data: T | null;
  error: boolean;
}

const REQUEST_TIMEOUT_MS = 8_000;

// Loads once, then again on refresh() (after a build) and when the tab comes
// back into view. No polling. A failed request keeps the last known data, so
// the view does not jump; the error flag drives a warning instead.
function useResource<T>(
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
    function load() {
      cancelRequest();
      const controller = new AbortController();
      let current = true;
      const fail = () =>
        setResource((previous) => ({ data: previous.data, error: true }));
      const timeout = window.setTimeout(() => {
        current = false;
        controller.abort();
        if (active) fail();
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
          if (active && current) fail();
        } finally {
          window.clearTimeout(timeout);
        }
      })();
    }
    const onVisible = () => {
      if (document.visibilityState === "visible") load();
    };
    // Revision reloads both resources after an explicit refresh.
    void revision;
    load();
    document.addEventListener("visibilitychange", onVisible);
    return () => {
      active = false;
      cancelRequest();
      document.removeEventListener("visibilitychange", onVisible);
    };
  }, [url, parse, revision]);
  return resource;
}

export function useSystemStatus() {
  const [revision, setRevision] = useState(0);
  const refresh = useCallback(() => setRevision((value) => value + 1), []);
  const health = useResource("/api/health", parseHealth, revision);
  const stats = useResource("/api/stats", parseStats, revision);
  return { health, stats, refresh };
}
