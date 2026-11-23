import { useSearch } from "../../hooks/useSearch";
import { Panel } from "../ui";
import { PipelineLog } from "./PipelineLog";
import { ResultList } from "./ResultList";
import { SearchForm } from "./SearchForm";

// Search form, pipeline log, and results. Results appear only once the
// search completed, so an interrupted search never looks successful.
export function SearchPanel() {
  const { state, search } = useSearch();
  return (
    <div className="min-w-0 md:flex md:min-h-0 md:flex-col">
      <Panel
        title="Search"
        id="search"
        focusable
        className="border-b border-line"
      >
        <SearchForm onSearch={search} />
      </Panel>
      <Panel
        title="Results"
        className="min-h-64 md:flex md:min-h-0 md:flex-1 md:flex-col"
      >
        <PipelineLog state={state} />
        {state.status === "completed" && state.results && (
          <ResultList results={state.results.results} />
        )}
      </Panel>
    </div>
  );
}
