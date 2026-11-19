import { expect, test } from "vitest";
import { parseSearchEvent, parseSearchResults } from "./search";

const results = {
  results: [{ doc_id: "1001.txt", score: 2.41, snippet: "<b>parallel</b>" }],
  time_ms: 12,
};

test("validates every result field, including empty results and timing", () => {
  expect(parseSearchResults(results)).toEqual(results);
  expect(parseSearchResults({ results: [], time_ms: 0 }).results).toEqual([]);
});

test.each([
  null,
  { results: [], time_ms: -1 },
  { results: [], time_ms: Number.POSITIVE_INFINITY },
  { results: {}, time_ms: 1 },
  { results: [null], time_ms: 1 },
  ...["doc_id", "score", "snippet"].map((key) => ({
    ...results,
    results: [{ ...results.results[0], [key]: null }],
  })),
  { ...results, results: [{ ...results.results[0], score: Number.NaN }] },
])("rejects invalid search results: %j", (value) => {
  expect(() => parseSearchResults(value)).toThrow();
});

test("validates all websocket event variants", () => {
  for (const event of [
    {
      stage: "query_expansion",
      data: { original: "parallel", expanded_terms: ["concurrent"] },
    },
    {
      stage: "query_expansion",
      data: {
        original: "parallel",
        expanded_terms: [],
        fallback: true,
        warning: "offline",
      },
    },
    { stage: "keyword_search", data: results },
    { stage: "done" },
    { stage: "error", data: { code: "server_busy", message: "Retry" } },
  ])
    expect(parseSearchEvent(event)).toEqual(event);
});

test.each([
  null,
  [],
  { stage: "other" },
  { stage: "done", data: {} },
  { stage: "query_expansion", data: { original: 1, expanded_terms: [] } },
  { stage: "query_expansion", data: { original: "q", expanded_terms: [1] } },
  {
    stage: "query_expansion",
    data: { original: "q", expanded_terms: [], fallback: "true" },
  },
  {
    stage: "query_expansion",
    data: { original: "q", expanded_terms: [], warning: 1 },
  },
  {
    stage: "query_expansion",
    data: { original: "q", expanded_terms: ["added"], fallback: true },
  },
  { stage: "keyword_search", data: {} },
  { stage: "error", data: { code: 1, message: "bad" } },
  { stage: "error", data: { code: "bad" } },
])("rejects malformed event: %j", (value) => {
  expect(() => parseSearchEvent(value)).toThrow();
});
