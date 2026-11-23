import { type ReactNode, useId } from "react";

interface PanelProps {
  title: string;
  as?: "section" | "aside";
  id?: string;
  focusable?: boolean;
  className?: string;
  children: ReactNode;
}

export function Panel({
  title,
  as: Element = "section",
  id,
  focusable = false,
  className = "",
  children,
}: PanelProps) {
  const titleId = useId();
  return (
    <Element
      id={id}
      tabIndex={focusable ? -1 : undefined}
      aria-labelledby={titleId}
      className={`panel ${className}`}
    >
      <h2 id={titleId}>{title}</h2>
      {children}
    </Element>
  );
}
