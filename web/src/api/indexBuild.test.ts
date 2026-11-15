import { expect, test } from "vitest";
import { parseBuildResult } from "./indexBuild";

test.each([
  null,
  [],
  {},
  { status: 1, documents_indexed: 1, time_ms: 1 },
  { status: "ok", documents_indexed: "1", time_ms: 1 },
  { status: "ok", documents_indexed: -1, time_ms: 1 },
  { status: "ok", documents_indexed: 1.5, time_ms: 1 },
  { status: "ok", documents_indexed: Infinity, time_ms: 1 },
  { status: "ok", documents_indexed: 1, time_ms: "1" },
  { status: "ok", documents_indexed: 1, time_ms: -1 },
  { status: "ok", documents_indexed: 1, time_ms: NaN },
  { status: "ok", documents_indexed: 1, time_ms: Infinity },
])("rejects malformed build success %j", (value) => {
  expect(() => parseBuildResult(value)).toThrow("Invalid build response");
});

test("accepts zero documents and fractional nonnegative elapsed time", () => {
  expect(
    parseBuildResult({ status: "ok", documents_indexed: 0, time_ms: 0.5 }),
  ).toEqual({ documents_indexed: 0, time_ms: 0.5 });
});
