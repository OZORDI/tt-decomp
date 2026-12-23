/**
 * xhv.cpp - the voice library of the console, not available on the host
 * Rockstar Presents Table Tennis
 */

#include "xam/xhv.h"

extern "C" {

const XHV_PROCESSING_MODE XHV_VOICECHAT_MODE = nullptr;

int32_t XHVCreateEngine(const XHV_INIT_PARAMS* params, void** workerThread, IXHVEngine** engine) {
    constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);   // E_NOTIMPL

    (void)params;
    *workerThread = nullptr;
    *engine = nullptr;
    return kNotImplemented;
}

}  // extern "C"
