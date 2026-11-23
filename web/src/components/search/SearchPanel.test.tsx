import {
  act,
  cleanup,
  fireEvent,
  render,
  screen,
} from "@testing-library/react";
import { afterEach, beforeEach, expect, test, vi } from "vitest";
import { formatDuration, formatMs } from "../../format";
import { SEARCH_TIMEOUT_MS } from "../../hooks/useSearch";
import { SPINNER_FRAMES, SPINNER_INTERVAL_MS } from "../ui/Spinner";
import { SearchPanel } from "./SearchPanel";

class Socket {
  static instances: Socket[] = [];
  onopen: (() => void) | null = null;
  onmessage: ((event: { data: string }) => void) | null = null;
  onerror: (() => void) | null = null;
  onclose: ((event: { code: number }) => void) | null = null;
  send = vi.fn();
  close = vi.fn();
  constructor(public url: string) {
    Socket.instances.push(this);
  }
  event(value: unknown) {
    act(() => this.onmessage?.({ data: JSON.stringify(value) }));
  }
}
const response = (data: unknown, ok = true) =>
  ({ ok, status: 503, json: async () => data }) as Response;
const resultData = {
  results: [
    {
      doc_id: "1001.txt",
      score: 2.41,
      snippet: "<img src=x onerror=alert(1)>",
    },
  ],
  time_ms: 12,
};
const expansion = {
  stage: "query_expansion",
  data: {
    original: "parallel computing",
    expanded_terms: ["<b>concurrency</b>"],
  },
};
const flush = async () => {
  await act(async () => {});
};
function submit(query = "parallel computing") {
  fireEvent.change(screen.getByRole("textbox", { name: "Query" }), {
    target: { value: query },
  });
  fireEvent.submit(screen.getByRole("form", { name: "Search documents" }));
  return Socket.instances.at(-1) as Socket;
}
function row(label: string) {
  return screen.getByText(label).closest("li")?.textContent ?? "";
}
function keyword() {
  fireEvent.click(screen.getByRole("radio", { name: "Keyword search" }));
}

beforeEach(() => {
  Socket.instances = [];
  vi.stubGlobal("WebSocket", Socket);
  vi.stubGlobal(
    "fetch",
    vi.fn(async () => response(resultData)),
  );
});
afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
  vi.restoreAllMocks();
  vi.useRealTimers();
});

test("defaults to expanded search, preserves skip target and sends exactly one trimmed query on open", () => {
  render(<SearchPanel />);
  expect(
    (screen.getByRole("radio", { name: "Expanded search" }) as HTMLInputElement)
      .checked,
  ).toBe(true);
  expect(document.getElementById("search")?.tabIndex).toBe(-1);
  const socket = submit("  parallel computing  ");
  expect(socket.url).toBe(
    `${location.protocol === "https:" ? "wss:" : "ws:"}//${location.host}/ws/search`,
  );
  expect(socket.send).not.toHaveBeenCalled();
  act(() => {
    socket.onopen?.();
    socket.onopen?.();
  });
  expect(socket.send).toHaveBeenCalledExactlyOnceWith(
    JSON.stringify({ query: "parallel computing" }),
  );
  expect(screen.getByText("parallel computing")).toBeDefined();
  expect(screen.getByText("Expanding query…")).toBeDefined();
  expect(screen.getByTestId("spinner")).toBeDefined();
});

test("renders ordered pipeline, submitted query, added terms, every result field and timing as text", () => {
  const view = render(<SearchPanel />);
  const socket = submit();
  socket.event(expansion);
  expect(screen.getByText("added")).toBeDefined();
  expect(screen.getByText("<b>concurrency</b>")).toBeDefined();
  expect(screen.getByText("Searching…")).toBeDefined();
  socket.event({ stage: "keyword_search", data: resultData });
  expect(screen.getByText("Searching…")).toBeDefined();
  expect(screen.queryByText("1001.txt")).toBeNull();
  socket.event({ stage: "done" });
  expect(screen.queryByText("Searching…")).toBeNull();
  expect(screen.queryByTestId("spinner")).toBeNull();
  expect(screen.getByText("parallel computing")).toBeDefined();
  expect(row("results")).toBe(`results${"1"}${"12 ms search"}`);
  expect(screen.getByText("1001.txt")).toBeDefined();
  expect(screen.getByText("2.41")).toBeDefined();
  expect(screen.getByText(resultData.results[0].snippet)).toBeDefined();
  expect(view.container.querySelector("img, b")).toBeNull();
  expect(socket.close).toHaveBeenCalledOnce();
  act(() => socket.onclose?.({ code: 1000 }));
  expect(screen.queryByRole("alert")).toBeNull();
});

test("fallback warns and continues without claiming successful expansion", () => {
  render(<SearchPanel />);
  const socket = submit();
  socket.event({
    stage: "query_expansion",
    data: {
      ...expansion.data,
      expanded_terms: [],
      fallback: true,
      warning: "Model unavailable <b>retry</b>",
    },
  });
  expect(screen.queryByText("added")).toBeNull();
  expect(row("fallback")).toContain("Model unavailable <b>retry</b>");
  socket.event({ stage: "keyword_search", data: { results: [], time_ms: 0 } });
  socket.event({ stage: "done" });
  expect(row("results")).toContain("none");
});

test.each([1000, 1006])(
  "closure %i without done is an incomplete-search error, including after results",
  (code) => {
    render(<SearchPanel />);
    const socket = submit();
    socket.event(expansion);
    socket.event({ stage: "keyword_search", data: resultData });
    act(() => socket.onclose?.({ code }));
    expect(screen.getByRole("alert").textContent).toContain(
      "closed before done",
    );
    expect(screen.queryByText("Searching…")).toBeNull();
    expect(screen.queryByText("1001.txt")).toBeNull();
    expect(screen.queryByText("results")).toBeNull();
    submit();
    expect(screen.queryByRole("alert")).toBeNull();
  },
);

test.each(
  [
    [{ stage: "done" }],
    [{ stage: "keyword_search", data: resultData }],
    [expansion, expansion],
    [
      expansion,
      { stage: "keyword_search", data: resultData },
      { stage: "keyword_search", data: resultData },
    ],
    [{ ...expansion, data: { ...expansion.data, original: "wrong query" } }],
    [{ stage: "unknown" }],
    [{ stage: "query_expansion", data: {} }],
  ].map((events) => ({ events })),
)("rejects invalid payloads and stage order %#", ({ events }) => {
  render(<SearchPanel />);
  const socket = submit();
  for (const event of events) socket.event(event);
  expect(screen.getByRole("alert").textContent).toMatch(/Invalid|Unexpected/);
  expect(socket.close).toHaveBeenCalledOnce();
});

test("handles invalid JSON and explicit server error without replacing it on close", () => {
  render(<SearchPanel />);
  const socket = submit();
  act(() => socket.onmessage?.({ data: "not json" }));
  expect(screen.getByRole("alert").textContent).toContain("Invalid");
  const next = submit();
  next.event({
    stage: "error",
    data: {
      code: "index_unavailable",
      message: "Build the index before searching",
    },
  });
  act(() => next.onclose?.({ code: 1000 }));
  expect(screen.getByRole("alert").textContent).toContain(
    "index_unavailable: Build the index before searching",
  );
  expect(screen.queryByText("Expanding query…")).toBeNull();
});

test("server error after expansion marks the pending stage as failed", () => {
  render(<SearchPanel />);
  const socket = submit();
  socket.event(expansion);
  socket.event({
    stage: "error",
    data: { code: "internal_error", message: "Search failed" },
  });
  expect(screen.getByText("added")).toBeDefined();
  expect(screen.queryByText("Searching…")).toBeNull();
  expect(screen.getByRole("alert").textContent).toContain(
    "internal_error: Search failed",
  );
});

test("fallback without an optional server warning still explains original-keyword search", () => {
  render(<SearchPanel />);
  const socket = submit();
  socket.event({
    stage: "query_expansion",
    data: {
      original: "parallel computing",
      expanded_terms: [],
      fallback: true,
    },
  });
  expect(screen.queryByText("added")).toBeNull();
  expect(
    screen.getByText("Expansion unavailable; searching original keywords"),
  ).toBeDefined();
});

test("switching modes on a new submission cancels the previous transport", async () => {
  vi.mocked(fetch).mockImplementation(() => new Promise(() => {}));
  render(<SearchPanel />);
  const socket = submit();
  keyword();
  submit();
  expect(socket.close).toHaveBeenCalledOnce();
  const signal = vi.mocked(fetch).mock.calls[0][1]?.signal;
  fireEvent.click(screen.getByRole("radio", { name: "Expanded search" }));
  const next = submit();
  expect(signal?.aborted).toBe(true);
  expect(next).not.toBe(socket);
  await flush();
  expect(screen.getByText("Expanding query…")).toBeDefined();
});

test("times out waiting connections and ignores all late events", () => {
  vi.useFakeTimers();
  render(<SearchPanel />);
  const socket = submit();
  act(() => vi.advanceTimersByTime(SEARCH_TIMEOUT_MS));
  expect(screen.getByRole("alert").textContent).toContain("timed out");
  act(() => socket.onopen?.());
  socket.event(expansion);
  expect(socket.send).not.toHaveBeenCalled();
  expect(screen.queryByText("added")).toBeNull();
});

test("handles socket errors, constructor failure and send failure", () => {
  render(<SearchPanel />);
  const socket = submit();
  act(() => socket.onerror?.());
  expect(screen.getByRole("alert").textContent).toContain("connection failed");
  const next = submit();
  next.send.mockImplementation(() => {
    throw new Error("send failed");
  });
  act(() => next.onopen?.());
  expect(screen.getByRole("alert").textContent).toContain("connection failed");
  vi.stubGlobal(
    "WebSocket",
    class {
      constructor() {
        throw new Error("blocked");
      }
    },
  );
  submit();
  expect(screen.getByRole("alert").textContent).toContain("connection failed");
});

test("new search resets state, closes old socket and ignores superseded/unmounted events", () => {
  const view = render(<SearchPanel />);
  const old = submit();
  old.event(expansion);
  const next = submit("new query");
  expect(old.close).toHaveBeenCalledOnce();
  old.event({ stage: "error", data: { code: "bad", message: "stale" } });
  act(() => {
    old.onopen?.();
    old.onclose?.({ code: 1006 });
    old.onerror?.();
  });
  expect(old.send).not.toHaveBeenCalled();
  expect(screen.queryByRole("alert")).toBeNull();
  expect(screen.queryByText("<b>concurrency</b>")).toBeNull();
  expect(screen.getByText("new query")).toBeDefined();
  view.unmount();
  expect(next.close).toHaveBeenCalledOnce();
  next.event(expansion);
});

test("keyword alternative uses REST, displays results and distinguishes empty from failure", async () => {
  render(<SearchPanel />);
  keyword();
  submit();
  expect(Socket.instances).toHaveLength(0);
  expect(fetch).toHaveBeenCalledWith(
    "/api/search",
    expect.objectContaining({
      method: "POST",
      body: JSON.stringify({ query: "parallel computing", mode: "keyword" }),
      headers: { "Content-Type": "application/json" },
    }),
  );
  await flush();
  expect(screen.queryByText("Expanding query…")).toBeNull();
  expect(screen.queryByText("added")).toBeNull();
  expect(row("mode")).toContain("keyword search, no expansion");
  expect(row("results")).toContain("12 ms");
  expect(row("results")).not.toContain("search");
  expect(screen.getByText("1001.txt")).toBeDefined();
  vi.mocked(fetch).mockResolvedValueOnce(response({ results: [], time_ms: 1 }));
  submit();
  expect(screen.queryByText("1001.txt")).toBeNull();
  await flush();
  expect(row("results")).toContain("none");
  vi.mocked(fetch).mockResolvedValueOnce(
    response(
      { error: { code: "index_unavailable", message: "Build first" } },
      false,
    ),
  );
  submit();
  await flush();
  expect(screen.getByRole("alert").textContent).toContain(
    "index_unavailable: Build first",
  );
  expect(screen.queryByText("results")).toBeNull();
});

test.each(["network", "invalid", "http", "json"])(
  "handles REST %s failure",
  async (kind) => {
    render(<SearchPanel />);
    keyword();
    if (kind === "network")
      vi.mocked(fetch).mockRejectedValueOnce(new Error("offline"));
    if (kind === "invalid")
      vi.mocked(fetch).mockResolvedValueOnce(
        response({ results: [], time_ms: "12" }),
      );
    if (kind === "http")
      vi.mocked(fetch).mockResolvedValueOnce(response({}, false));
    if (kind === "json")
      vi.mocked(fetch).mockResolvedValueOnce({
        ok: true,
        json: async () => {
          throw new Error("bad json");
        },
      } as unknown as Response);
    submit();
    await flush();
    expect(screen.getByRole("alert")).toBeDefined();
    expect(screen.queryByText("Searching…")).toBeNull();
  },
);

test("aborts REST on replacement/unmount, ignores late results and times out even if fetch ignores abort", async () => {
  vi.useFakeTimers();
  let resolveOld: (response: Response) => void = () => {};
  vi.mocked(fetch).mockImplementationOnce(
    () =>
      new Promise((resolve) => {
        resolveOld = resolve;
      }),
  );
  const view = render(<SearchPanel />);
  keyword();
  submit();
  const signal = vi.mocked(fetch).mock.calls[0][1]?.signal;
  vi.mocked(fetch).mockImplementation(() => new Promise(() => {}));
  submit("next");
  expect(signal?.aborted).toBe(true);
  await act(async () => resolveOld(response(resultData)));
  expect(screen.queryByText("1001.txt")).toBeNull();
  const nextSignal = vi.mocked(fetch).mock.calls[1][1]?.signal;
  act(() => vi.advanceTimersByTime(SEARCH_TIMEOUT_MS));
  expect(nextSignal?.aborted).toBe(true);
  expect(screen.getByRole("alert").textContent).toContain("timed out");
  submit();
  const lastSignal = vi.mocked(fetch).mock.calls[2][1]?.signal;
  view.unmount();
  expect(lastSignal?.aborted).toBe(true);
});

test("rejects empty and overlong queries without opening a connection", () => {
  render(<SearchPanel />);
  submit("   ");
  expect(screen.getByRole("alert").textContent).toContain("Enter a query");
  submit("a".repeat(513));
  expect(screen.getByRole("alert").textContent).toContain("512");
  expect(Socket.instances).toHaveLength(0);
});

test.each(
  (["expanded", "keyword"] as const).flatMap((mode) =>
    [
      {
        name: "512 supplementary characters",
        query: "😀".repeat(512),
        accepted: true,
      },
      {
        name: "513 supplementary characters",
        query: "😀".repeat(513),
        accepted: false,
      },
      {
        name: "512 mixed characters",
        query: `${"a😀é".repeat(170)}中😀`,
        accepted: true,
      },
      {
        name: "513 mixed characters",
        query: "a😀é".repeat(171),
        accepted: false,
      },
      { name: "512 ascii characters", query: "a".repeat(512), accepted: true },
      { name: "513 ascii characters", query: "a".repeat(513), accepted: false },
      { name: "empty trimmed query", query: "", accepted: false },
    ].map((boundary) => ({ mode, ...boundary })),
  ),
)("$mode validates $name after trimming", async ({ mode, query, accepted }) => {
  render(<SearchPanel />);
  const input = screen.getByRole("textbox", { name: "Query" });
  expect(input.hasAttribute("maxlength")).toBe(false);
  if (mode === "keyword") keyword();
  const socket = submit(` \t${query}\n `);
  if (!accepted) {
    expect(screen.getByRole("alert").textContent).toContain(
      query ? "512" : "Enter a query",
    );
    expect(Socket.instances).toHaveLength(0);
    expect(fetch).not.toHaveBeenCalled();
  } else {
    expect(screen.queryByRole("alert")).toBeNull();
    if (mode === "expanded") {
      expect(Socket.instances).toHaveLength(1);
      act(() => socket.onopen?.());
      expect(socket.send).toHaveBeenCalledExactlyOnceWith(
        JSON.stringify({ query }),
      );
      expect(fetch).not.toHaveBeenCalled();
    } else {
      expect(Socket.instances).toHaveLength(0);
      expect(fetch).toHaveBeenCalledWith(
        "/api/search",
        expect.objectContaining({
          body: JSON.stringify({ query, mode: "keyword" }),
        }),
      );
    }
  }
  await flush();
});

test("the loading spinner animates and stops when the search ends", () => {
  vi.useFakeTimers();
  render(<SearchPanel />);
  const socket = submit();
  const spinner = screen.getByTestId("spinner");
  expect(spinner.getAttribute("aria-hidden")).toBe("true");
  expect(spinner.textContent).toBe(SPINNER_FRAMES[0]);
  act(() => vi.advanceTimersByTime(SPINNER_INTERVAL_MS));
  expect(screen.getByTestId("spinner").textContent).toBe(SPINNER_FRAMES[1]);
  socket.event(expansion);
  socket.event({ stage: "keyword_search", data: resultData });
  socket.event({ stage: "done" });
  expect(screen.queryByTestId("spinner")).toBeNull();
});

test("the spinner holds still when reduced motion is preferred", () => {
  vi.useFakeTimers();
  vi.stubGlobal(
    "matchMedia",
    vi.fn(() => ({ matches: true }) as unknown as MediaQueryList),
  );
  render(<SearchPanel />);
  submit();
  expect(screen.getByTestId("spinner").textContent).toBe("…");
  act(() => vi.advanceTimersByTime(SPINNER_INTERVAL_MS * 3));
  expect(screen.getByTestId("spinner").textContent).toBe("…");
});

test("formats timings compactly", () => {
  expect(formatMs(0.1415)).toBe("0.1 ms");
  expect(formatMs(12)).toBe("12 ms");
  expect(formatMs(484.254833)).toBe("484 ms");
  expect(formatDuration(999)).toBe("999 ms");
  expect(formatDuration(8309.24)).toBe("8.3 s");
});

test("the log keeps three rows in every state, so nothing below it moves", () => {
  render(<SearchPanel />);
  const rows = () =>
    screen.getByRole("list", { name: "Search pipeline" }).children.length;
  expect(rows()).toBe(3);
  const socket = submit();
  expect(rows()).toBe(3);
  socket.event(expansion);
  expect(rows()).toBe(3);
  socket.event({ stage: "keyword_search", data: resultData });
  socket.event({ stage: "done" });
  expect(rows()).toBe(3);
  submit("   ");
  expect(rows()).toBe(3);
});

test("uses words, not tick symbols, for stage results", () => {
  render(<SearchPanel />);
  const socket = submit();
  socket.event(expansion);
  socket.event({ stage: "keyword_search", data: resultData });
  socket.event({ stage: "done" });
  const log = screen.getByRole("list", { name: "Search pipeline" }).textContent;
  expect(log).not.toMatch(/[✓✗!]/);
});

test("results are a keyboard-scrollable, labelled region", () => {
  render(<SearchPanel />);
  const socket = submit();
  socket.event(expansion);
  socket.event({ stage: "keyword_search", data: resultData });
  socket.event({ stage: "done" });
  const list = screen.getByRole("list", { name: "Search results" });
  expect(list.tabIndex).toBe(0);
  expect(list.classList.contains("scroll-area")).toBe(true);
});
