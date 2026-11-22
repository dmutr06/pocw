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
const status = () =>
  screen.getByRole("status", { name: "System status" }).textContent ?? "";
const showTab = async () => {
  Object.defineProperty(document, "visibilityState", {
    configurable: true,
    get: () => "visible",
  });
  await act(async () => {
    document.dispatchEvent(new Event("visibilitychange"));
  });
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

test("renders accessible shell, panels, and a quiet ready status", async () => {
  render(<App />);
  await flush();
  for (const name of ["parallel-search", "Search", "Results", "Index"]) {
    expect(screen.getByRole("heading", { name })).toBeDefined();
  }
  expect(status()).toBe("ready");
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

test("says nothing and shows placeholders before either endpoint responds", () => {
  vi.stubGlobal(
    "fetch",
    vi.fn(() => new Promise(() => {})),
  );
  render(<App />);
  expect(status()).toBe("");
  expect(screen.getAllByText("—")).toHaveLength(3);
});

test("warns when the server is unreachable and recovers when the tab is shown again", async () => {
  vi.mocked(fetch).mockImplementation(async (url) => {
    if (url === "/api/health") throw new Error("offline");
    return response(stats);
  });
  render(<App />);
  await flush();
  expect(status()).toBe("Server unreachable.");
  expect(screen.getByText("2,808")).toBeDefined();
  vi.mocked(fetch).mockImplementation(async (url) =>
    response(url === "/api/health" ? { status: "ok", ollama: false } : stats),
  );
  await showTab();
  expect(status()).toBe(
    "Ollama unavailable. Expanded search uses your original keywords.",
  );
});

test.each(["http", "invalid", "network"])(
  "warns on a stats %s failure",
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
    expect(status()).toBe("Server unreachable.");
    expect(screen.getAllByText("—")).toHaveLength(3);
  },
);

test("does not poll: requests are made once until something asks again", async () => {
  vi.useFakeTimers();
  render(<App />);
  await flush();
  expect(fetch).toHaveBeenCalledTimes(2);
  await act(async () => {
    vi.advanceTimersByTime(120_000);
  });
  expect(fetch).toHaveBeenCalledTimes(2);
  await showTab();
  expect(fetch).toHaveBeenCalledTimes(4);
});

test("expires hung requests and ignores a late response after a newer one", async () => {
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
  expect(status()).toBe("Server unreachable.");
  await showTab();
  expect(status()).toBe("ready");
  await act(async () => {
    resolveOld(response({ status: "ok", ollama: false }));
  });
  expect(status()).toBe("ready");
});

test("aborts requests on unmount", () => {
  vi.stubGlobal(
    "fetch",
    vi.fn(() => new Promise(() => {})),
  );
  const view = render(<App />);
  const signals = vi.mocked(fetch).mock.calls.map((call) => call[1]?.signal);
  view.unmount();
  expect(signals.every((signal) => signal?.aborted)).toBe(true);
});

test.each([
  ["empty", "Index not built. Build it to start searching."],
  ["failed", "Last build failed. Rebuild the index to search."],
  ["building", "Building index. Searches wait until it finishes."],
])(
  "warns about the %s index while keeping the last completed metrics",
  async (state, warning) => {
    vi.mocked(fetch).mockImplementation(async (url) =>
      response(
        url === "/api/health"
          ? { status: "ok", ollama: true }
          : { ...stats, index_state: state },
      ),
    );
    render(<App />);
    await flush();
    expect(status()).toContain(warning);
    expect(screen.getByText("2,808")).toBeDefined();
  },
);

test("keeps the last statistics in place when a later request fails", async () => {
  render(<App />);
  await flush();
  vi.mocked(fetch).mockRejectedValue(new Error("offline"));
  await showTab();
  expect(screen.getByText("2,808")).toBeDefined();
  expect(status()).toBe("Server unreachable.");
});

test("rejects malformed health responses", async () => {
  vi.mocked(fetch).mockImplementation(async (url) =>
    response(url === "/api/health" ? { status: "ok", ollama: "true" } : stats),
  );
  render(<App />);
  await flush();
  expect(status()).toBe("Server unreachable.");
});

test("a local build replaces the not-built warning with the building notice", async () => {
  vi.mocked(fetch).mockImplementation(async (url) => {
    if (url === "/api/health") return response({ status: "ok", ollama: true });
    if (url === "/api/stats")
      return response({ ...stats, index_state: "empty" });
    return new Promise(() => {});
  });
  render(<App />);
  await flush();
  expect(status()).toBe("Index not built. Build it to start searching.");
  fireEvent.submit(screen.getByRole("form", { name: "Index build" }));
  await flush();
  expect(status()).toContain(
    "Building index. Searches wait until it finishes.",
  );
  expect(status()).not.toContain("Index not built");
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
