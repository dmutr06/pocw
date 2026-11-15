export interface BuildResult {
  documents_indexed: number;
  time_ms: number;
}

function record(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null;
}

export function parseBuildResult(value: unknown): BuildResult {
  if (
    !record(value) ||
    typeof value.status !== "string" ||
    typeof value.documents_indexed !== "number" ||
    !Number.isSafeInteger(value.documents_indexed) ||
    value.documents_indexed < 0 ||
    typeof value.time_ms !== "number" ||
    !Number.isFinite(value.time_ms) ||
    value.time_ms < 0
  )
    throw new Error("Invalid build response.");
  return { documents_indexed: value.documents_indexed, time_ms: value.time_ms };
}

export async function buildIndex(
  threads: number,
  signal: AbortSignal,
): Promise<BuildResult> {
  let response: Response;
  try {
    response = await fetch("/api/index", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ threads }),
      signal,
    });
  } catch {
    throw new Error(
      "Could not reach the server. The build may still be running; check index status before retrying.",
    );
  }
  let value: unknown;
  try {
    value = await response.json();
  } catch {
    throw new Error(`Invalid build response (HTTP ${response.status}).`);
  }
  if (response.ok) return parseBuildResult(value);
  if (
    !record(value) ||
    !record(value.error) ||
    typeof value.error.code !== "string" ||
    typeof value.error.message !== "string"
  ) {
    throw new Error(`Invalid build error response (HTTP ${response.status}).`);
  }
  const reason =
    response.status === 409
      ? "Build conflict"
      : response.status === 400
        ? "Build rejected"
        : "Build failed";
  throw new Error(
    `${reason} (HTTP ${response.status}): ${value.error.message}`,
  );
}
