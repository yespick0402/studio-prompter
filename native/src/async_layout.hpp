#pragma once
#include "layout.hpp"
#include <future>
#include <optional>
#include <chrono>
#include <mutex>

namespace prompter {
struct LayoutResult {
    quint64 generation=0;
    SnapshotPtr snapshot;
    QString error;
    bool cancelled=false;
    double milliseconds=0;
};
// At most one worker. Requests are captured on GUI thread and moved into worker.
// Owner cancels superseded jobs and polls; only a matching revision may publish.
class AsyncLayout {
public:
    ~AsyncLayout(){cancel();if(job_.valid())job_.wait();}
    bool busy()const{return job_.valid();}
    void cancel(){if(cancel_)cancel_->store(true,std::memory_order_relaxed);}
    void start(LayoutInput input,quint64 generation,SnapshotPtr previous={},bool allowPriority=false,int anchor=0);
    void requestPriority(int anchor);
    SnapshotPtr takeViewport();
    std::optional<LayoutResult> poll();
private:
    struct PriorityState {
        std::atomic_int anchor{0};
        std::mutex mutex;
        SnapshotPtr viewport;
    };
    std::shared_ptr<PriorityState> priority_;
    std::future<LayoutResult> job_;
    std::shared_ptr<std::atomic_bool> cancel_;
};
}
