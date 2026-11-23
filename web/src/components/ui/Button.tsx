import type { ComponentProps } from "react";

export function Button({
  type = "button",
  className = "",
  ...props
}: ComponentProps<"button">) {
  return (
    <button
      type={type}
      className={`disabled:cursor-not-allowed disabled:opacity-60 ${className}`}
      {...props}
    />
  );
}
