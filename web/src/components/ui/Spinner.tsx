import { useEffect, useState } from "react";

// Braille-dot spinner, as in terminal UIs. Decorative: the line it sits on
// carries the text, so screen readers never hear the frames.
export const SPINNER_FRAMES = [
  "⠋",
  "⠙",
  "⠹",
  "⠸",
  "⠼",
  "⠴",
  "⠦",
  "⠧",
  "⠇",
  "⠏",
];
export const SPINNER_INTERVAL_MS = 80;

function prefersReducedMotion() {
  return (
    typeof window.matchMedia === "function" &&
    window.matchMedia("(prefers-reduced-motion: reduce)").matches
  );
}

export function Spinner() {
  const [frame, setFrame] = useState(0);
  const [still] = useState(prefersReducedMotion);
  useEffect(() => {
    if (still) return;
    const timer = window.setInterval(
      () => setFrame((current) => (current + 1) % SPINNER_FRAMES.length),
      SPINNER_INTERVAL_MS,
    );
    return () => window.clearInterval(timer);
  }, [still]);
  return (
    <span aria-hidden="true" className="text-accent" data-testid="spinner">
      {still ? "…" : SPINNER_FRAMES[frame]}
    </span>
  );
}
