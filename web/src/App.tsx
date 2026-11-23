import { useState } from "react";
import { IndexPanel } from "./components/IndexPanel";
import { StatusBar } from "./components/StatusBar";
import { SearchPanel } from "./components/search/SearchPanel";
import { Button } from "./components/ui";
import { useSystemStatus } from "./hooks/useSystemStatus";
import { useTheme } from "./hooks/useTheme";

export default function App() {
  const { theme, toggleTheme } = useTheme();
  const { health, stats, refresh } = useSystemStatus();
  const [building, setBuilding] = useState(false);
  // On desktop the card fills the viewport minus the page padding and panels
  // scroll inside it. On phones the page scrolls as usual.
  return (
    <main className="min-h-screen p-3 md:h-dvh md:min-h-0 md:p-8">
      <a href="#search" className="skip-link">
        Skip to search
      </a>
      <div className="mx-auto max-w-6xl border border-line bg-surface md:flex md:h-full md:flex-col">
        <header className="flex flex-wrap items-center justify-between gap-3 border-b border-line px-4 py-3">
          <h1 className="text-base font-semibold">parallel-search</h1>
          <Button
            onClick={toggleTheme}
            aria-label={`Switch to ${theme === "light" ? "dark" : "light"} theme`}
          >
            theme: {theme}
          </Button>
        </header>
        <div className="grid md:min-h-0 md:flex-1 md:grid-cols-[minmax(0,1fr)_19rem] md:grid-rows-[minmax(0,1fr)]">
          <SearchPanel />
          <IndexPanel
            stats={stats}
            onRefresh={refresh}
            onBuildingChange={setBuilding}
          />
        </div>
        <StatusBar health={health} stats={stats} building={building} />
      </div>
    </main>
  );
}
