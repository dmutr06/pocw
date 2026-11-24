#include "search_socket.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include "wire_format.h"

namespace {

// Per-connection state shared between Crow's I/O thread and the worker that
// runs the pipeline. The mutex makes "is the connection still open" and
// "use the connection" one step.
class Session {
public:
    explicit Session(crow::websocket::connection& connection) : connection_(&connection) {}

    // True for the first message only; a connection carries one query.
    bool begin() { return !started_.exchange(true); }

    bool send(const std::string& message) {
        std::lock_guard lock(mutex_);
        if (!open_) return false;
        connection_->send_text(message);
        return true;
    }

    void close() {
        std::lock_guard lock(mutex_);
        if (open_) connection_->close("", 1000);
    }

    void mark_closed() {
        std::lock_guard lock(mutex_);
        open_ = false;
    }

private:
    std::mutex mutex_;
    crow::websocket::connection* connection_;
    bool open_ = true;
    std::atomic<bool> started_{false};
};

using SessionHandle = std::shared_ptr<Session>;

}  // namespace

SearchSocket::SearchSocket(SearchPipeline& pipeline, ThreadPool& executor)
    : pipeline_(pipeline), executor_(executor) {}

void SearchSocket::attach(crow::SimpleApp& app) {
    CROW_WEBSOCKET_ROUTE(app, "/ws/search")
        .max_payload(max_body_size)
        .onopen([](crow::websocket::connection& connection) {
            connection.userdata(new SessionHandle(std::make_shared<Session>(connection)));
        })
        .onmessage([this](crow::websocket::connection& connection, const std::string& data, bool) {
            auto* holder = static_cast<SessionHandle*>(connection.userdata());
            if (!holder) return;
            const SessionHandle session = *holder;
            if (!session->begin()) return;

            const auto admitted = executor_.try_submit([this, session, request = data] {
                try {
                    pipeline_.run(request, [&session](const std::string& message) {
                        return session->send(message);
                    });
                } catch (...) {
                }
                session->close();
            });
            if (!admitted) {
                session->send(stage_error("server_busy", "Too many searches; try again shortly"));
                session->close();
            }
        })
        .onclose([](crow::websocket::connection& connection, const std::string&, uint16_t) {
            auto* holder = static_cast<SessionHandle*>(connection.userdata());
            if (!holder) return;
            (*holder)->mark_closed();
            delete holder;
            connection.userdata(nullptr);
        });
}
