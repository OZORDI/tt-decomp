/**
 * requests.hpp - work for the online service that goes on in the background
 * Rockstar Presents Table Tennis
 */
#pragma once

#include <cstdint>
#include <functional>

#include "xam/content.h"

namespace xlive::requests {

/** What is in one queue happens one after the other. */
enum class Queue { kSessions, kReads, kReports, kCount };

/** The end of a piece of work. */
struct Outcome {
    uint32_t m_error = 0;               // of Windows
    uint32_t m_result = 0;              // for XGetOverlappedResult
    std::function<void()> m_deliver;    // writes the results; not called if the game has cancelled the request
};

/**
 * With an XOVERLAPPED the work is only started. Without one this waits for its end; the error is in GetLastError() then as
 * well. What `work` needs of the caller's arguments has to be copied into it.
 */
uint32_t Start(Queue queue, XOVERLAPPED* overlapped, std::function<Outcome()> work);
/** Nobody waits for this. */
void Post(Queue queue, std::function<void()> work);

}  // namespace xlive::requests
