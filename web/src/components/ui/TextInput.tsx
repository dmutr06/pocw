import type { ComponentProps } from "react";

export function TextInput({
  className = "",
  ...props
}: ComponentProps<"input">) {
  return (
    <input
      className={`min-w-0 border border-line bg-canvas px-2 py-1 text-ink disabled:opacity-60 ${className}`}
      {...props}
    />
  );
}
