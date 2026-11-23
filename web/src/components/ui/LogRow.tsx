import type { ReactNode } from "react";

interface LogRowProps {
  label?: ReactNode;
  labelTone?: "muted" | "warn";
  alert?: boolean;
  children?: ReactNode;
}

// One row of a terminal-style log: a fixed label column and the value. Every
// row keeps at least one line of height, so rows never shift when their
// content arrives. Use inside a <ul>.
export function LogRow({
  label,
  labelTone = "muted",
  alert = false,
  children,
}: LogRowProps) {
  return (
    <li
      role={alert ? "alert" : undefined}
      className="pipeline-line min-h-[1.6em]"
    >
      {label !== undefined && (
        <span
          className={`w-[8ch] shrink-0 ${labelTone === "warn" ? "text-warn" : "text-muted"}`}
        >
          {label}
        </span>
      )}
      <span className="min-w-0 flex-1">{children}</span>
    </li>
  );
}
