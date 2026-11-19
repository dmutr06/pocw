import { useCallback, useEffect, useRef, useState } from "react";
import {
  type Expansion,
  parseSearchEvent,
  parseSearchResults,
  type SearchResults,
  searchHttpError,
} from "../api/search";

export const SEARCH_TIMEOUT_MS = 20_000;
export type SearchMode = "expanded" | "keyword";
type Stage = "expansion" | "keyword" | "done";
export interface SearchState {
  status: "idle" | "loading" | "completed" | "error";
  query: string;
  mode: SearchMode;
  stage: Stage;
  expansion: Expansion | null;
  results: SearchResults | null;
  error: string | null;
}
const initial: SearchState = {
  status: "idle",
  query: "",
  mode: "expanded",
  stage: "expansion",
  expansion: null,
  results: null,
  error: null,
};

export function useSearch() {
  const [state, setState] = useState<SearchState>(initial);
  const cancel = useRef(() => {});
  useEffect(() => () => cancel.current(), []);

  const search = useCallback((input: string, mode: SearchMode) => {
    cancel.current();
    const query = input.trim();
    let current: SearchState = {
      ...initial,
      query,
      mode,
      status: "loading",
      stage: mode === "expanded" ? "expansion" : "keyword",
    };
    const publish = (update: Partial<SearchState>) => {
      current = { ...current, ...update };
      setState(current);
    };
    if (!query || Array.from(query).length > 512) {
      publish({
        status: "error",
        error: !query
          ? "Enter a query."
          : "Query must be at most 512 characters.",
      });
      return;
    }
    setState(current);
    let active = true;
    let socket: WebSocket | undefined;
    const controller = new AbortController();
    const stop = () => {
      if (!active) return;
      active = false;
      window.clearTimeout(timeout);
      controller.abort();
      // Closing a connecting socket may throw in some browser implementations.
      try {
        socket?.close();
      } catch {
        /* Already disconnected. */
      }
    };
    const fail = (error: string) => {
      if (!active) return;
      publish({ status: "error", error, results: null });
      stop();
    };
    const complete = () => {
      publish({ status: "completed", stage: "done" });
      stop();
    };
    const timeout = window.setTimeout(
      () => fail("Search timed out. Please retry."),
      SEARCH_TIMEOUT_MS,
    );
    cancel.current = stop;

    if (mode === "keyword") {
      void (async () => {
        try {
          const response = await fetch("/api/search", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ query, mode: "keyword" }),
            signal: controller.signal,
          });
          const body: unknown = await response.json().catch(() => null);
          if (!active) return;
          if (!response.ok)
            throw new Error(searchHttpError(body, response.status));
          const results = parseSearchResults(body);
          publish({ results });
          complete();
        } catch (error) {
          fail(
            error instanceof Error
              ? error.message
              : "Search request failed. Please retry.",
          );
        }
      })();
      return;
    }

    try {
      const url = new URL("/ws/search", window.location.href);
      url.protocol = url.protocol === "https:" ? "wss:" : "ws:";
      socket = new WebSocket(url.href);
      const connection = socket;
      let sent = false;
      connection.onopen = () => {
        if (!active || sent) return;
        sent = true;
        try {
          connection.send(JSON.stringify({ query }));
        } catch {
          fail("Search connection failed. Please retry.");
        }
      };
      connection.onmessage = (message) => {
        if (!active) return;
        try {
          const event = parseSearchEvent(JSON.parse(message.data));
          if (event.stage === "error") {
            fail(`${event.data.code}: ${event.data.message}`);
          } else if (
            event.stage === "query_expansion" &&
            current.stage === "expansion"
          ) {
            if (event.data.original !== query)
              throw new Error("Unexpected original query");
            publish({ expansion: event.data, stage: "keyword" });
          } else if (
            event.stage === "keyword_search" &&
            current.stage === "keyword"
          ) {
            publish({ results: event.data, stage: "done" });
          } else if (event.stage === "done" && current.stage === "done") {
            complete();
          } else {
            throw new Error("Unexpected search stage order");
          }
        } catch (error) {
          fail(
            error instanceof SyntaxError
              ? "Invalid search event JSON"
              : error instanceof Error
                ? error.message
                : "Invalid search event",
          );
        }
      };
      connection.onerror = () =>
        fail("Search connection failed. Please retry.");
      connection.onclose = () =>
        fail("Search connection closed before done. Please retry.");
    } catch {
      fail("Search connection failed. Please retry.");
    }
  }, []);

  return { state, search };
}
