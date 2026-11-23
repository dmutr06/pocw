import type { ReactNode } from "react";
import { Spinner } from "./Spinner";

interface NoticeProps {
  tone?: "muted" | "warn";
  busy?: boolean;
  role?: "status" | "alert";
  children?: ReactNode;
}

export function Notice({
  tone = "muted",
  busy = false,
  role,
  children,
}: NoticeProps) {
  return (
    <span
      role={role}
      className={`flex gap-2 ${tone === "warn" ? "text-warn" : "text-muted"}`}
    >
      {busy && <Spinner />}
      {children}
    </span>
  );
}
