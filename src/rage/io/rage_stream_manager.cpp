/**
 * rage_stream_manager.cpp — stream buffer reset and tokenizer bootstrap logic
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/rage_stream_manager.hpp"

namespace rage {

// Compatibility name retained for existing tokenizer callers. All buffered IO
// behavior is implemented once, in fiStreamBuf.cpp.
int ResetStreamBuffer(fiStreamBuf* stream, std::int32_t position) {
    if (stream == nullptr || stream->m_pDevice == nullptr || stream->m_pDevice->m_pDispatch == nullptr) {
        return -1;
    }
    return fiStreamBuf_Reset(stream, position);
}

} // namespace rage
