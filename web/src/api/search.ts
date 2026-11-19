export interface SearchResults {
  results: { doc_id: string; score: number; snippet: string }[];
  time_ms: number;
}

export interface Expansion {
  original: string;
  expanded_terms: string[];
  fallback?: boolean;
  warning?: string;
}

export type SearchEvent =
  | { stage: "query_expansion"; data: Expansion }
  | { stage: "keyword_search"; data: SearchResults }
  | { stage: "done" }
  | { stage: "error"; data: { code: string; message: string } };

function record(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

export function parseSearchResults(value: unknown): SearchResults {
  if (
    !record(value) ||
    typeof value.time_ms !== "number" ||
    !Number.isFinite(value.time_ms) ||
    value.time_ms < 0 ||
    !Array.isArray(value.results)
  )
    throw new Error("Invalid search results");
  const results = value.results.map((result: unknown) => {
    if (
      !record(result) ||
      typeof result.doc_id !== "string" ||
      typeof result.score !== "number" ||
      !Number.isFinite(result.score) ||
      typeof result.snippet !== "string"
    )
      throw new Error("Invalid search result");
    return {
      doc_id: result.doc_id,
      score: result.score,
      snippet: result.snippet,
    };
  });
  return { results, time_ms: value.time_ms };
}

export function parseSearchEvent(value: unknown): SearchEvent {
  if (!record(value)) throw new Error("Invalid search event");
  const data = value.data;
  if (value.stage === "done" && !("data" in value)) return { stage: "done" };
  if (value.stage === "keyword_search") {
    return { stage: "keyword_search", data: parseSearchResults(data) };
  }
  if (
    value.stage === "error" &&
    record(data) &&
    typeof data.code === "string" &&
    typeof data.message === "string"
  )
    return { stage: "error", data: { code: data.code, message: data.message } };
  if (
    value.stage === "query_expansion" &&
    record(data) &&
    typeof data.original === "string" &&
    Array.isArray(data.expanded_terms) &&
    data.expanded_terms.every((term: unknown) => typeof term === "string") &&
    (data.fallback === undefined || typeof data.fallback === "boolean") &&
    (data.warning === undefined || typeof data.warning === "string") &&
    !(data.fallback === true && data.expanded_terms.length !== 0)
  ) {
    return {
      stage: "query_expansion",
      data: {
        original: data.original,
        expanded_terms: data.expanded_terms,
        ...(data.fallback === undefined ? {} : { fallback: data.fallback }),
        ...(data.warning === undefined ? {} : { warning: data.warning }),
      },
    };
  }
  throw new Error("Invalid search event");
}

export function searchHttpError(value: unknown, status: number): string {
  if (
    record(value) &&
    record(value.error) &&
    typeof value.error.code === "string" &&
    typeof value.error.message === "string"
  ) {
    return `${value.error.code}: ${value.error.message}`;
  }
  return `Search request failed (HTTP ${status}).`;
}
