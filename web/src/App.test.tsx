import {
  act,
  cleanup,
  fireEvent,
  render,
  renderHook,
  screen,
} from "@testing-library/react";
import { afterEach, beforeEach, expect, test, vi } from "vitest";
import App from "./App";
import { useSystemStatus } from "./hooks/useSystemStatus";

const stats = {
  documents: 2808,
  threads_used: 4,
  index_build_time_ms: 1234,
  index_state: "ready",
};
const response = (data: unknown) =>
  ({ ok: true, json: async () => data }) as Response;
const flush = async () => {
  await act(async () => {});
};

beforeEach(() => {
  localStorage.clear();
  vi.stubGlobal(
    "fetch",
    vi.fn(async (url: string) =>
      response(url === "/api/health" ? { status: "ok", ollama: true } : stats),
    ),
  );
});
afterEach(() => {
  cleanup();
  vi.restoreAllMocks();
  vi.unstubAllGlobals();
  vi.useRealTimers();
});

test("renders accessible shell, independent panel slots and status", async () => {
  render(<App />);
  await flush();
  for (const name of ["parallel-search", "Search", "Results", "Index"]) {
    expect(screen.getByRole("heading", { name })).toBeDefined();
  }
  expect(screen.getByText("backend: online")).toBeDefined();
  expect(screen.getByText("ollama: ready")).toBeDefined();
  expect(screen.getByText("index: ready")).toBeDefined();
  expect(screen.getByText("2,808")).toBeDefined();
  expect(
    screen.getByRole("link", { name: "Skip to search" }).getAttribute("href"),
  ).toBe("#search");
});

test("restores and persists theme preference", async () => {
  localStorage.setItem("parallel-search.theme", "light");
  render(<App />);
  expect(document.documentElement.dataset.theme).toBe("light");
  fireEvent.click(screen.getByRole("button", { name: "Switch to dark theme" }));
  expect(document.documentElement.dataset.theme).toBe("dark");
  expect(localStorage.getItem("parallel-search.theme")).toBe("dark");
  await flush();
});

test("uses system theme for an invalid stored value", async () => {
  localStorage.setItem("parallel-search.theme", "invalid");
  vi.stubGlobal(
    "matchMedia",
    vi.fn(() => ({ matches: true })),
  );
  render(<App />);
  expect(document.documentElement.dataset.theme).toBe("dark");
  await flush();
});

test("remains usable when local storage is blocked", async () => {
  vi.spyOn(Storage.prototype, "getItem").mockImplementation(() => {
    throw new Error("blocked");
  });
  vi.spyOn(Storage.prototype, "setItem").mockImplementation(() => {
    throw new Error("blocked");
  });
  render(<App />);
  fireEvent.click(screen.getByRole("button", { name: /Switch to .* theme/ }));
  await flush();
});

test("shows checking state before either endpoint responds", () => {
  vi.stubGlobal(
    "fetch",
    vi.fn(() => new Promise(() => {})),
  );
  render(<App />);
  expect(screen.getByText("backend: checking")).toBeDefined();
  expect(screen.getByText("ollama: checking")).toBeDefined();
  expect(screen.getByText("index: checking")).toBeDefined();
});

test("health failure does not hide statistics and recovers on the next poll", async () => {
  vi.useFakeTimers();
  vi.mocked(fetch).mockImplementation(async (url) => {
    if (url === "/api/health") throw new Error("offline");
    return response(stats);
  });
  render(<App />);
  await flush();
  expect(screen.getByText("backend: unavailable")).toBeDefined();
  expect(screen.getByText("ollama: unknown")).toBeDefined();
  expect(screen.getByText("index: ready")).toBeDefined();
  vi.mocked(fetch).mockImplementation(async (url) =>
    response(url === "/api/health" ? { status: "ok", ollama: false } : stats),
  );
  await act(async () => {
    vi.advanceTimersByTime(10_000);
  });
  expect(screen.getByText("backend: online")).toBeDefined();
  expect(screen.getByText("ollama: unavailable")).toBeDefined();
});

test.each(["http", "invalid", "network"])(
  "displays stats %s failure independently",
  async (failure) => {
    vi.mocked(fetch).mockImplementation(async (url) => {
      if (url === "/api/health")
        return response({ status: "ok", ollama: true });
      if (failure === "http") return { ok: false, status: 503 } as Response;
      if (failure === "invalid")
        return response({ ...stats, index_state: "unknown" });
      throw new Error("offline");
    });
    render(<App />);
    await flush();
    expect(screen.getByText("backend: online")).toBeDefined();
    expect(screen.getByText("index: unavailable")).toBeDefined();
    expect(
      screen.getByText("Statistics unavailable. Retrying automatically."),
    ).toBeDefined();
  },
);

test("expires hung requests and ignores a late response after a newer poll", async () => {
  vi.useFakeTimers();
  let resolveOld: (value: Response) => void = () => {};
  vi.mocked(fetch).mockImplementationOnce(
    () =>
      new Promise((resolve) => {
        resolveOld = resolve;
      }),
  );
  render(<App />);
  await flush();
  await act(async () => {
    vi.advanceTimersByTime(8_000);
  });
  expect(screen.getByText("backend: unavailable")).toBeDefined();
  await act(async () => {
    vi.advanceTimersByTime(2_000);
  });
  expect(screen.getByText("ollama: ready")).toBeDefined();
  await act(async () => {
    resolveOld(response({ status: "ok", ollama: false }));
  });
  expect(screen.getByText("ollama: ready")).toBeDefined();
});

test("aborts requests and stops polling on unmount", async () => {
  vi.useFakeTimers();
  vi.stubGlobal(
    "fetch",
    vi.fn(() => new Promise(() => {})),
  );
  const view = render(<App />);
  const signals = vi.mocked(fetch).mock.calls.map((call) => call[1]?.signal);
  view.unmount();
  expect(signals.every((signal) => signal?.aborted)).toBe(true);
  await act(async () => {
    vi.advanceTimersByTime(30_000);
  });
  expect(fetch).toHaveBeenCalledTimes(2);
});

test.each(["empty", "building", "failed"])(
  "reports the %s index state without presenting metrics as a partial build",
  async (state) => {
    vi.mocked(fetch).mockImplementation(async (url) =>
      response(
        url === "/api/health"
          ? { status: "ok", ollama: true }
          : { ...stats, index_state: state },
      ),
    );
    render(<App />);
    await flush();
    expect(screen.getByText(`index: ${state}`)).toBeDefined();
    expect(screen.getByText("Last completed build")).toBeDefined();
  },
);

test("does not display old statistics as current after a poll fails", async () => {
  vi.useFakeTimers();
  render(<App />);
  await flush();
  expect(screen.getByText("2,808")).toBeDefined();
  vi.mocked(fetch).mockRejectedValue(new Error("offline"));
  await act(async () => {
    vi.advanceTimersByTime(10_000);
  });
  expect(screen.queryByText("2,808")).toBeNull();
  expect(screen.getByText("index: unavailable")).toBeDefined();
});

test("rejects malformed health responses", async () => {
  vi.mocked(fetch).mockImplementation(async (url) =>
    response(url === "/api/health" ? { status: "ok", ollama: "true" } : stats),
  );
  render(<App />);
  await flush();
  expect(screen.getByText("backend: unavailable")).toBeDefined();
  expect(screen.getByText("ollama: unknown")).toBeDefined();
});

test("explicit refresh supersedes pending requests and ignores their late responses", async () => {
  let resolveOld: (value: Response) => void = () => {};
  vi.mocked(fetch).mockImplementationOnce(
    () =>
      new Promise((resolve) => {
        resolveOld = resolve;
      }),
  );
  const { result } = renderHook(useSystemStatus);
  await flush();
  const oldSignal = vi.mocked(fetch).mock.calls[0][1]?.signal;
  await act(async () => {
    result.current.refresh();
  });
  expect(oldSignal?.aborted).toBe(true);
  expect(fetch).toHaveBeenCalledTimes(4);
  expect(result.current.health.data?.ollama).toBe(true);
  await act(async () => {
    resolveOld(response({ status: "ok", ollama: false }));
  });
  expect(result.current.health.data?.ollama).toBe(true);
});

test("ignores responses that settle after unmount", async () => {
  let resolveOld: (value: Response) => void = () => {};
  vi.mocked(fetch).mockImplementationOnce(
    () =>
      new Promise((resolve) => {
        resolveOld = resolve;
      }),
  );
  const { result, unmount } = renderHook(useSystemStatus);
  await flush();
  unmount();
  await act(async () => {
    resolveOld(response({ status: "ok", ollama: true }));
  });
  expect(result.current.health.data).toBeNull();
});
