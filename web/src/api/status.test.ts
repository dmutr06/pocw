import { expect, test } from "vitest";
import { parseHealth, parseStats } from "./status";

const stats = {
  documents: 10,
  threads_used: 2,
  index_build_time_ms: 1.5,
  index_state: "ready",
};

test.each([
  null,
  {},
  { status: "ok" },
  { status: 200, ollama: true },
  { status: "ok", ollama: "false" },
])("rejects invalid health payload %j", (payload) => {
  expect(() => parseHealth(payload)).toThrow();
});

test.each([
  null,
  {},
  { ...stats, documents: -1 },
  { ...stats, documents: "10" },
  { ...stats, threads_used: 1.5 },
  { ...stats, index_build_time_ms: -1 },
  { ...stats, index_build_time_ms: Number.POSITIVE_INFINITY },
  { ...stats, index_state: ["ready"] },
  { ...stats, index_state: "unknown" },
])("rejects invalid statistics payload %j", (payload) => {
  expect(() => parseStats(payload)).toThrow();
});

test("accepts initial statistics and fractional build duration", () => {
  expect(
    parseStats({
      ...stats,
      documents: 0,
      threads_used: 0,
      index_state: "empty",
    }).index_state,
  ).toBe("empty");
  expect(parseStats(stats).index_build_time_ms).toBe(1.5);
});
