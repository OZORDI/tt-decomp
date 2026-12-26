/**
 * requests.cpp - work for the online service that goes on in the background
 * Rockstar Presents Table Tennis
 */
#include "xam/live/requests.hpp"

#include <array>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include "crt/crt_internal.h"
#include "xam/overlapped.h"
#include "xam/voice.h"

namespace xlive::requests {
namespace {

constexpr uint32_t kErrorOperationAborted = 995;

struct Request {
    XOVERLAPPED* m_pOverlapped = nullptr;   // null when the game has been told of the end
    std::function<Outcome()> m_work;
};

/** Never destroyed: its threads run until the end of the program. */
struct State {
    std::mutex m_mutex;                     // for everything here
    std::condition_variable m_changed;
    std::array<std::deque<std::shared_ptr<Request>>, static_cast<size_t>(Queue::kCount)> m_queues;
    std::array<bool, static_cast<size_t>(Queue::kCount)> m_isRunning{};
    std::deque<std::shared_ptr<Request>> m_pending;     // those with an XOVERLAPPED
};

State& GetState() {
    static State& s_state = *new State;
    return s_state;
}

void FinishLocked(Request& request, uint32_t error, uint32_t result) {
    XOVERLAPPED* const overlapped = request.m_pOverlapped;
    request.m_pOverlapped = nullptr;
    std::deque<std::shared_ptr<Request>>& pending = GetState().m_pending;
    for (auto entry = pending.begin(); entry != pending.end(); ++entry) {
        if (entry->get() == &request) {
            pending.erase(entry);
            break;
        }
    }
    FinishOverlapped(overlapped, error, result);
}

void Run(size_t queue) {
    State& state = GetState();
    std::unique_lock lock(state.m_mutex);
    for (;;) {
        state.m_changed.wait(lock, [&] { return !state.m_queues[queue].empty(); });
        const std::shared_ptr<Request> request = state.m_queues[queue].front();
        state.m_queues[queue].pop_front();
        lock.unlock();
        const Outcome outcome = request->m_work();
        lock.lock();
        if (request->m_pOverlapped != nullptr) {
            if (outcome.m_deliver) {
                outcome.m_deliver();
            }
            FinishLocked(*request, outcome.m_error, outcome.m_result);
        }
    }
}

void Add(Queue queue, XOVERLAPPED* overlapped, std::function<Outcome()> work) {
    State& state = GetState();
    const auto index = static_cast<size_t>(queue);
    const auto request = std::make_shared<Request>(Request{overlapped, std::move(work)});
    const std::lock_guard lock(state.m_mutex);
    if (overlapped != nullptr) {
        overlapped->InternalLow = kErrorIoPending;
        state.m_pending.push_back(request);
    }
    state.m_queues[index].push_back(request);
    if (!state.m_isRunning[index]) {
        state.m_isRunning[index] = true;
        std::thread(Run, index).detach();
    }
    state.m_changed.notify_all();
}

}  // namespace

uint32_t Start(Queue queue, XOVERLAPPED* overlapped, std::function<Outcome()> work) {
    if (overlapped != nullptr) {
        Add(queue, overlapped, std::move(work));
        return kErrorIoPending;
    }
    struct Waiting {
        std::mutex m_mutex;
        std::condition_variable m_changed;
        bool m_isDone = false;
        Outcome m_outcome;
    };
    const auto waiting = std::make_shared<Waiting>();
    Add(queue, nullptr, [waiting, work = std::move(work)] {
        Outcome outcome = work();
        const std::lock_guard lock(waiting->m_mutex);
        waiting->m_outcome = std::move(outcome);
        waiting->m_isDone = true;
        waiting->m_changed.notify_all();
        return Outcome{};
    });
    std::unique_lock lock(waiting->m_mutex);
    waiting->m_changed.wait(lock, [&] { return waiting->m_isDone; });
    if (waiting->m_outcome.m_deliver) {
        waiting->m_outcome.m_deliver();
    }
    Crt_SetLastError(static_cast<int32_t>(waiting->m_outcome.m_error));
    return waiting->m_outcome.m_error;
}

void Post(Queue queue, std::function<void()> work) {
    Add(queue, nullptr, [work = std::move(work)] {
        work();
        return Outcome{};
    });
}

}  // namespace xlive::requests

/** The game may use the memory of the request again as soon as this returns. @ 0x825867FC */
uint32_t XMsgCancelIORequest(void* overlapped, uint32_t /*bWait*/) {
    using namespace xlive::requests;
    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    for (const std::shared_ptr<Request>& request : state.m_pending) {
        if (request->m_pOverlapped == overlapped) {
            const std::shared_ptr<Request> found = request;
            FinishLocked(*found, kErrorOperationAborted, 0);
            break;
        }
    }
    return 0;
}
