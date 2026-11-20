import { useEffect, useRef, useState } from "react";
import { type BuildResult, buildIndex } from "../api/indexBuild";

const BUILD_TIMEOUT_MS = 30 * 60_000;
type CompletedBuild = BuildResult & { threads: number };

export function useIndexBuild(onRefresh: () => void) {
  const [pending, setPending] = useState(false);
  const [result, setResult] = useState<CompletedBuild | null>(null);
  const [error, setError] = useState<string | null>(null);
  const request = useRef<AbortController | null>(null);
  const cancel = useRef(() => {});
  const refresh = useRef(onRefresh);
  useEffect(() => {
    refresh.current = onRefresh;
  }, [onRefresh]);
  useEffect(() => () => cancel.current(), []);

  function start(threads: number) {
    if (request.current) return;
    const controller = new AbortController();
    request.current = controller;
    setPending(true);
    setError(null);
    setResult(null);
    const current = () => request.current === controller;
    const finish = () => {
      request.current = null;
      window.clearTimeout(timeout);
      setPending(false);
      refresh.current();
    };
    const timeout = window.setTimeout(() => {
      if (!current()) return;
      setError(
        "Build request timed out after 30 minutes. The server may still be running the build; check index status before retrying.",
      );
      finish();
      controller.abort();
    }, BUILD_TIMEOUT_MS);
    cancel.current = () => {
      if (current()) request.current = null;
      window.clearTimeout(timeout);
      controller.abort();
    };
    void (async () => {
      try {
        const completed = await buildIndex(threads, controller.signal);
        if (current()) setResult({ ...completed, threads });
      } catch (failure) {
        if (current())
          setError(
            failure instanceof Error ? failure.message : "Build failed.",
          );
      } finally {
        if (current()) finish();
      }
    })();
  }
  return { pending, result, error, start };
}
