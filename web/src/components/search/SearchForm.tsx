import { useState } from "react";
import type { SearchMode } from "../../hooks/useSearch";
import { Button, TextInput } from "../ui";

interface SearchFormProps {
  onSearch: (query: string, mode: SearchMode) => void;
}

export function SearchForm({ onSearch }: SearchFormProps) {
  const [query, setQuery] = useState("");
  const [mode, setMode] = useState<SearchMode>("expanded");
  return (
    <form
      aria-label="Search documents"
      className="mt-3 space-y-3"
      onSubmit={(event) => {
        event.preventDefault();
        onSearch(query, mode);
      }}
    >
      <label htmlFor="search-query" className="block">
        Query
      </label>
      <div className="flex flex-wrap gap-2">
        <TextInput
          id="search-query"
          type="text"
          value={query}
          onChange={(event) => setQuery(event.target.value)}
          className="flex-1"
          aria-describedby="search-help"
        />
        <Button type="submit">Search</Button>
      </div>
      <fieldset className="flex flex-wrap gap-x-4 gap-y-1">
        <legend className="sr-only">Search mode</legend>
        <label className="flex items-center gap-2">
          <input
            type="radio"
            name="search-mode"
            checked={mode === "expanded"}
            onChange={() => setMode("expanded")}
          />
          Expanded search
        </label>
        <label className="flex items-center gap-2">
          <input
            type="radio"
            name="search-mode"
            checked={mode === "keyword"}
            onChange={() => setMode("keyword")}
          />
          Keyword search
        </label>
      </fieldset>
      <p id="search-help" className="text-muted">
        Press Enter to search.
      </p>
    </form>
  );
}
