#pragma once

#include "crow/crow_all.h"

#include "thread_pool.h"
#include "ws_pipeline.h"

// The /ws/search route. Each connection carries one query. The pipeline runs
// on `executor`, so waiting for Ollama never blocks Crow's I/O threads; when
// the executor queue is full the client gets a server_busy error. Messages
// for a closed connection are dropped, and a client that leaves mid-query
// never leaves a dangling reference behind.
//
// The pipeline and executor must outlive the app.
class SearchSocket {
public:
    SearchSocket(SearchPipeline& pipeline, ThreadPool& executor);

    void attach(crow::SimpleApp& app);

private:
    SearchPipeline& pipeline_;
    ThreadPool& executor_;
};
