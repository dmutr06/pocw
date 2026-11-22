import {
  act,
  cleanup,
  fireEvent,
  render,
  screen,
} from "@testing-library/react";
import { afterEach, beforeEach, expect, test, vi } from "vitest";
import App from "../App";
import type { Stats } from "../api/status";
import { IndexPanel } from "./IndexPanel";

const stats = {
  data: {
    documents: 20,
    threads_used: 2,
    index_build_time_ms: 10,
    index_state: "ready",
  } as Stats,
  error: false,
};
const response = (data: unknown, status = 200) =>
  ({ ok: status === 200, status, json: async () => data }) as Response;
const success = { status: "ok", documents_indexed: 42, time_ms: 1234 };
const flush = async () => {
  await act(async () => {});
};
const submit = () =>
  fireEvent.submit(screen.getByRole("form", { name: "Index build" }));
const workers = () => screen.getByRole("spinbutton", { name: "Worker count" });

beforeEach(() =>
  vi.stubGlobal(
    "fetch",
    vi.fn(async () => response(success)),
  ),
);
afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.useRealTimers();
});

test("posts workers and reports completed build metrics, then refreshes status", async () => {
  const refresh = vi.fn();
  render(<IndexPanel stats={stats} onRefresh={refresh} />);
  fireEvent.change(workers(), { target: { value: "7" } });
  submit();
  await flush();
  expect(fetch).toHaveBeenCalledWith(
    "/api/index",
    expect.objectContaining({
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: '{"threads":7}',
      signal: expect.any(AbortSignal),
    }),
  );
  expect(screen.getByRole("status").textContent).toBe(
    "Built 42 documents in 1.2 s with 7 workers.",
  );
  expect(refresh).toHaveBeenCalledTimes(1);
});

test.each(["", "0", "-1", "1.5", "9007199254740992"])(
  "rejects invalid worker count %s accessibly",
  async (value) => {
    render(<IndexPanel stats={stats} onRefresh={vi.fn()} />);
    fireEvent.change(workers(), { target: { value } });
    submit();
    await flush();
    expect(fetch).not.toHaveBeenCalled();
    expect(screen.getByRole("alert").textContent).toContain(
      "positive whole number",
    );
    expect(workers().getAttribute("aria-invalid")).toBe("true");
  },
);

test("prevents overlapping requests and shows the spinner while building", async () => {
  vi.useFakeTimers();
  vi.mocked(fetch).mockImplementation(() => new Promise(() => {}));
  render(<IndexPanel stats={stats} onRefresh={vi.fn()} />);
  submit();
  submit();
  await act(async () => {
    vi.advanceTimersByTime(10_000);
  });
  expect(fetch).toHaveBeenCalledTimes(1);
  expect((workers() as HTMLInputElement).disabled).toBe(true);
  expect(screen.getByTestId("spinner")).toBeDefined();
  expect(screen.getByRole("status").textContent).toContain("Building index…");
  expect(screen.getByRole("button", { name: "Build index" })).toBeDefined();
});

test("honors external builds without treating old metrics as progress", () => {
  const view = render(
    <IndexPanel
      stats={{ ...stats, data: { ...stats.data, index_state: "building" } }}
      onRefresh={vi.fn()}
    />,
  );
  submit();
  expect(fetch).not.toHaveBeenCalled();
  expect(screen.getByTestId("spinner")).toBeDefined();
  expect(screen.getByText("20")).toBeDefined();
  view.rerender(<IndexPanel stats={stats} onRefresh={vi.fn()} />);
  expect(
    (screen.getByRole("button", { name: "Build index" }) as HTMLButtonElement)
      .disabled,
  ).toBe(false);
});

test.each([400, 409, 500])(
  "shows server HTTP %s errors and refreshes after failure",
  async (status) => {
    vi.mocked(fetch).mockResolvedValue(
      response(
        { error: { code: "build_error", message: "Server explanation" } },
        status,
      ),
    );
    const refresh = vi.fn();
    render(<IndexPanel stats={stats} onRefresh={refresh} />);
    submit();
    await flush();
    expect(screen.getByRole("alert").textContent).toContain(
      "Server explanation",
    );
    if (status === 409)
      expect(screen.getByRole("alert").textContent).toContain("conflict");
    expect(refresh).toHaveBeenCalledTimes(1);
    expect(
      (screen.getByRole("button", { name: "Build index" }) as HTMLButtonElement)
        .disabled,
    ).toBe(false);
  },
);

test.each(["network", "json", "schema", "error-schema"])(
  "handles %s failure accessibly and allows retry",
  async (kind) => {
    if (kind === "network")
      vi.mocked(fetch).mockRejectedValue(new Error("offline"));
    if (kind === "json")
      vi.mocked(fetch).mockResolvedValue(new Response("{", { status: 200 }));
    if (kind === "schema")
      vi.mocked(fetch).mockResolvedValue(response({ ...success, time_ms: -1 }));
    if (kind === "error-schema")
      vi.mocked(fetch).mockResolvedValue(
        response({ error: { message: 7 } }, 409),
      );
    const refresh = vi.fn();
    render(<IndexPanel stats={stats} onRefresh={refresh} />);
    submit();
    await flush();
    expect(screen.getByRole("alert").textContent).not.toBe("");
    expect(refresh).toHaveBeenCalledTimes(1);
    vi.mocked(fetch).mockResolvedValue(response(success));
    submit();
    await flush();
    expect(screen.queryByRole("alert")).toBeNull();
    expect(screen.getByRole("status").textContent).toContain(
      "Built 42 documents",
    );
  },
);

test("times out long builds, aborts, refreshes, and ignores late results", async () => {
  vi.useFakeTimers();
  let resolve: (response: Response) => void = () => {};
  vi.mocked(fetch).mockImplementationOnce(
    () =>
      new Promise((done) => {
        resolve = done;
      }),
  );
  const refresh = vi.fn();
  render(<IndexPanel stats={stats} onRefresh={refresh} />);
  submit();
  const signal = vi.mocked(fetch).mock.calls[0][1]?.signal;
  await act(async () => {
    vi.advanceTimersByTime(30 * 60_000);
  });
  expect(signal?.aborted).toBe(true);
  expect(screen.getByRole("alert").textContent).toContain(
    "may still be running",
  );
  expect(refresh).toHaveBeenCalledTimes(1);
  submit();
  await flush();
  await act(async () => {
    resolve(response({ ...success, documents_indexed: 999 }));
  });
  expect(screen.queryByText("999")).toBeNull();
  expect(screen.getByRole("status").textContent).toContain("42 documents");
  expect(refresh).toHaveBeenCalledTimes(2);
});

test("keeps metrics current after a local build and later external builds", async () => {
  const view = render(<IndexPanel stats={stats} onRefresh={vi.fn()} />);
  submit();
  await flush();
  view.rerender(
    <IndexPanel
      stats={{ ...stats, data: { ...stats.data, documents: 100 } }}
      onRefresh={vi.fn()}
    />,
  );
  expect(screen.getByText("100")).toBeDefined();
  expect(screen.getByRole("status").textContent).toContain("42 documents");
});

test.each(["ready", "failed"] as const)(
  "identifies local success as historical after an external build becomes %s",
  async (index_state) => {
    const view = render(<IndexPanel stats={stats} onRefresh={vi.fn()} />);
    submit();
    await flush();
    expect(screen.getByRole("status").textContent).toContain("42 documents");
    view.rerender(
      <IndexPanel
        stats={{ ...stats, data: { ...stats.data, index_state: "building" } }}
        onRefresh={vi.fn()}
      />,
    );
    expect(screen.getByRole("status").textContent).toContain("Building index…");
    view.rerender(
      <IndexPanel
        stats={{ ...stats, data: { ...stats.data, index_state } }}
        onRefresh={vi.fn()}
      />,
    );
    expect(screen.queryByTestId("spinner")).toBeNull();
    expect(screen.getByRole("status").textContent).toBe(
      "Built 42 documents in 1.2 s with 4 workers.",
    );
  },
);

test("unmount aborts pending requests without stale refresh or timers", async () => {
  vi.useFakeTimers();
  let resolve: (response: Response) => void = () => {};
  vi.mocked(fetch).mockImplementation(
    () =>
      new Promise((done) => {
        resolve = done;
      }),
  );
  const refresh = vi.fn();
  const view = render(<IndexPanel stats={stats} onRefresh={refresh} />);
  submit();
  const signal = vi.mocked(fetch).mock.calls[0][1]?.signal;
  view.unmount();
  expect(signal?.aborted).toBe(true);
  await act(async () => {
    resolve(response(success));
    vi.advanceTimersByTime(30 * 60_000);
  });
  expect(refresh).not.toHaveBeenCalled();
  expect(vi.getTimerCount()).toBe(0);
});

test("does not invent a server worker limit or require a ready index", async () => {
  render(
    <IndexPanel stats={{ data: null, error: true }} onRefresh={vi.fn()} />,
  );
  expect(workers().hasAttribute("max")).toBe(false);
  fireEvent.change(workers(), { target: { value: "2048" } });
  submit();
  await flush();
  expect(JSON.parse(String(vi.mocked(fetch).mock.calls[0][1]?.body))).toEqual({
    threads: 2048,
  });
  expect(screen.getByRole("status").textContent).toContain("2048 workers");
});

test.each([200, 500])(
  "refreshes both shell resources after HTTP %s build completion",
  async (status) => {
    vi.mocked(fetch).mockImplementation(async (url) => {
      if (url === "/api/health")
        return response({ status: "ok", ollama: true });
      if (url === "/api/stats") return response(stats.data);
      return response(
        status === 200
          ? success
          : { error: { code: "build_failed", message: "Failed" } },
        status,
      );
    });
    render(<App />);
    await flush();
    submit();
    await flush();
    for (const url of ["/api/health", "/api/stats"]) {
      expect(
        vi.mocked(fetch).mock.calls.filter(([request]) => request === url),
      ).toHaveLength(2);
    }
  },
);

test("shows placeholders until statistics arrive, keeping rows in place", () => {
  render(
    <IndexPanel stats={{ data: null, error: false }} onRefresh={vi.fn()} />,
  );
  expect(screen.getAllByText("—")).toHaveLength(3);
});

test("formats build time compactly", () => {
  render(
    <IndexPanel
      stats={{
        ...stats,
        data: { ...stats.data, index_build_time_ms: 8309.24 },
      }}
      onRefresh={vi.fn()}
    />,
  );
  expect(screen.getByText("8.3 s")).toBeDefined();
});

test("reports when a local build starts and ends", async () => {
  const changes: boolean[] = [];
  render(
    <IndexPanel
      stats={stats}
      onRefresh={vi.fn()}
      onBuildingChange={(building) => changes.push(building)}
    />,
  );
  submit();
  await flush();
  expect(changes).toEqual([false, true, false]);
});
