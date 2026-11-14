export interface Health {
  status: string;
  ollama: boolean;
}

export interface Stats {
  documents: number;
  threads_used: number;
  index_build_time_ms: number;
  index_state: "empty" | "building" | "ready" | "failed";
}

function record(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null;
}

export function parseHealth(value: unknown): Health {
  if (
    !record(value) ||
    typeof value.status !== "string" ||
    typeof value.ollama !== "boolean"
  ) {
    throw new Error("Invalid health response");
  }
  return { status: value.status, ollama: value.ollama };
}

export function parseStats(value: unknown): Stats {
  if (
    !record(value) ||
    typeof value.documents !== "number" ||
    !Number.isInteger(value.documents) ||
    value.documents < 0 ||
    typeof value.threads_used !== "number" ||
    !Number.isInteger(value.threads_used) ||
    value.threads_used < 0 ||
    typeof value.index_build_time_ms !== "number" ||
    !Number.isFinite(value.index_build_time_ms) ||
    value.index_build_time_ms < 0 ||
    (value.index_state !== "empty" &&
      value.index_state !== "building" &&
      value.index_state !== "ready" &&
      value.index_state !== "failed")
  ) {
    throw new Error("Invalid statistics response");
  }
  return {
    documents: value.documents,
    threads_used: value.threads_used,
    index_build_time_ms: value.index_build_time_ms,
    index_state: value.index_state,
  };
}
